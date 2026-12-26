<#
.SYNOPSIS
    使用所配置引擎的 UnrealBuildTool 生成 VS Code 工程数据。
.DESCRIPTION
    优先读取 local.config 中的 UE_ROOT。未配置时自动检测并保存路径。
    由 Build.bat 准备 UBT。若源码版缺少 UBT 且生成失败，尝试单独构建 UBT 后重试一次。
    生成后核对工作区、IntelliSense 配置和编译数据库。
.PARAMETER ForceDetect
    忽略已配置的引擎路径，检测成功后更新 UE_ROOT。
.PARAMETER ValidateOnly
    解析引擎配置后仅检查已有 VS Code 工程，不启动 UBT。
#>
param([switch]$ForceDetect, [switch]$ValidateOnly)

. "$PSScriptRoot/ue-paths.ps1" -ForceDetect:$ForceDetect

# UBT 会覆盖 .ignore，使用原有首行标记识别并还原手工维护的版本。
$IgnoreHeader = '# Wind: hand-maintained. UBT overwrites this during -projectfiles; Tools\setup-vscode.ps1 restores it.'

function Read-KeptIgnore([string]$path) {
    if (-not (Test-Path $path)) { return $null }
    if ((Get-Content $path -TotalCount 1) -ne $IgnoreHeader) { return $null }
    return [System.IO.File]::ReadAllText($path)
}

function Assert-VSCodeOutput([string]$ue, [string]$proj) {
    $workspace = Join-Path $proj 'Wind.code-workspace'
    $properties = Join-Path $proj '.vscode\c_cpp_properties.json'
    foreach ($path in @($workspace, $properties)) {
        if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "UBT 已退出，但缺少 $path。请检查上方日志中的工程生成格式。"
        }
    }
    $data = Get-Content -LiteralPath $workspace -Raw -Encoding UTF8 | ConvertFrom-Json
    $config = Get-Content -LiteralPath $properties -Raw -Encoding UTF8 | ConvertFrom-Json
    if (!$data.folders -or !$config.configurations) { throw '工作区或 IntelliSense 配置为空。' }

    # 部分安装版只列出项目目录。对包含引擎目录的工作区，核对实际目录而非显示名。
    $expected = [IO.Path]::GetFullPath($ue).TrimEnd('\')
    foreach ($folder in $data.folders) {
        $dir = $folder.path
        if (!$dir) { continue }
        if (![IO.Path]::IsPathRooted($dir)) { $dir = Join-Path $proj $dir }
        $dir = [IO.Path]::GetFullPath($dir).TrimEnd('\')
        if ((Test-Path -LiteralPath (Join-Path $dir 'Engine\Build\BatchFiles\Build.bat')) -and $dir -ne $expected) {
            throw "工作区引用了其他引擎 $dir，当前 UE_ROOT 为 $expected。"
        }
    }
    $databases = Get-ChildItem -LiteralPath (Join-Path $proj '.vscode') -Filter 'compileCommands_*.json' -File |
        Where-Object { $_.Length -gt 0 }
    if (!$databases) { throw '未生成编译数据库，请检查上方日志中的目标和工具链错误。' }
}

function Invoke-GenerateProjectFiles([string]$ue, [string]$proj) {
    # 由引擎选择配套的 .NET SDK，并在需要时编译 UnrealBuildTool。
    $build    = Join-Path $ue 'Engine\Build\BatchFiles\Build.bat'
    $uproject = Join-Path $proj 'Wind.uproject'
    $ignore   = Join-Path $proj '.ignore'

    foreach ($tool in @($build, $uproject)) {
        if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) { throw "缺少文件 $tool" }
    }

    # UBT 从项目的 BuildConfiguration.xml 读取工程格式。
    if (-not (Test-Path (Join-Path $proj 'Build\BuildConfiguration.xml'))) {
        throw "缺少项目配置 $proj\Build\BuildConfiguration.xml。"
    }

    $keptIgnore = Read-KeptIgnore $ignore

    $source = Join-Path $ue 'Engine\Source'
    $bootstrap = Join-Path $ue 'Engine\Build\BatchFiles\BuildUBT.bat'
    $ubt = Join-Path $ue 'Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll'
    $arguments = @('-projectfiles', '-game', '-vscode', "-project=$uproject")
    Push-Location -LiteralPath $source
    try {
        # 源码版引擎可能采用默认的 Visual Studio 格式，显式指定项目和 VS Code。
        & $build @arguments
        $exitCode = $LASTEXITCODE
        # 只恢复缺少 UBT 的源码树。安装版及其他生成错误保留原有诊断。
        if ($exitCode -ne 0 -and !(Test-Path -LiteralPath $ubt) -and
            !(Test-Path -LiteralPath (Join-Path $ue 'Engine\Build\InstalledBuild.txt')) -and
            (Test-Path -LiteralPath (Join-Path $source 'Programs\UnrealBuildTool\UnrealBuildTool.csproj')) -and
            (Test-Path -LiteralPath $bootstrap -PathType Leaf)) {
            Write-Warning '未找到 UnrealBuildTool，正在使用当前源码引擎的 BuildUBT.bat 构建工具。'
            & $bootstrap
            if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $ubt -PathType Leaf)) {
                throw "准备 UnrealBuildTool 失败，请检查 $ue 的源码依赖和 .NET SDK。"
            }
            Write-Host 'UnrealBuildTool 已就绪，重新生成 VS Code 工程。'
            & $build @arguments
            $exitCode = $LASTEXITCODE
        }
    } finally {
        Pop-Location
        if ($null -ne $keptIgnore) {
            [System.IO.File]::WriteAllText($ignore, $keptIgnore, [System.Text.UTF8Encoding]::new($false))
            Write-Host '已还原 .ignore'
        } else {
            Write-Warning '未找到带手工维护标记的 .ignore，未执行还原。'
        }
    }

    if ($exitCode -ne 0) {
        throw "生成 VS Code 工程失败，退出码 $exitCode。请检查上方日志，当前引擎为 $ue。"
    }
}

Write-Host "UE_ROOT      = $engineRoot"
Write-Host "PROJECT_ROOT = $projRoot"
Write-Host ''

if (!$ValidateOnly) {
    Invoke-GenerateProjectFiles $engineRoot $projRoot
}
Assert-VSCodeOutput $engineRoot $projRoot

Write-Host ''
Write-Host 'VS Code 工程检查通过，请打开 Wind.code-workspace。'
Write-Host 'Result: Succeeded'

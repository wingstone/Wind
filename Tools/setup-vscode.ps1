<#
.SYNOPSIS
    使用所配置引擎的 UnrealBuildTool 生成 VS Code 工程数据。
.DESCRIPTION
    优先读取 local.config 中的 UE_ROOT。未配置时自动检测并保存路径。
    工作区、IntelliSense 配置和编译数据库均由 UBT 生成。
.PARAMETER ForceDetect
    忽略已配置的引擎路径，检测成功后更新 UE_ROOT。
#>
param([switch]$ForceDetect)

. "$PSScriptRoot/ue-paths.ps1" -ForceDetect:$ForceDetect

# UBT 会覆盖 .ignore，使用原有首行标记识别并还原手工维护的版本。
$IgnoreHeader = '# Wind: hand-maintained. UBT overwrites this during -projectfiles; Tools\setup-vscode.ps1 restores it.'

function Read-KeptIgnore([string]$path) {
    if (-not (Test-Path $path)) { return $null }
    if ((Get-Content $path -TotalCount 1) -ne $IgnoreHeader) { return $null }
    return [System.IO.File]::ReadAllText($path)
}

function Invoke-GenerateProjectFiles([string]$ue, [string]$proj) {
    # 由引擎选择配套的 .NET SDK，并在需要时编译 UnrealBuildTool。
    $build    = Join-Path $ue 'Engine\Build\BatchFiles\Build.bat'
    $uproject = Join-Path $proj 'Wind.uproject'
    $ignore   = Join-Path $proj '.ignore'

    foreach ($tool in @($build, $uproject)) {
        if (-not (Test-Path $tool)) { throw "Not found: $tool" }
    }

    # UBT 从项目的 BuildConfiguration.xml 读取工程格式。
    if (-not (Test-Path (Join-Path $proj 'Build\BuildConfiguration.xml'))) {
        throw "Missing Build\BuildConfiguration.xml, which selects the VisualStudioCode project file format."
    }

    $keptIgnore = Read-KeptIgnore $ignore

    Push-Location (Join-Path $ue 'Engine\Source')
    try {
        # 源码版引擎可能采用默认的 Visual Studio 格式，显式指定项目和 VS Code。
        & $build -projectfiles -game -vscode "-project=$uproject"
        $exitCode = $LASTEXITCODE
    } finally {
        Pop-Location
        if ($null -ne $keptIgnore) {
            [System.IO.File]::WriteAllText($ignore, $keptIgnore, [System.Text.UTF8Encoding]::new($false))
            Write-Host '  restored .ignore'
        } else {
            Write-Warning '.ignore was rewritten by UBT and had no hand-maintained header to restore from; recover it with: git checkout -- .ignore'
        }
    }

    if ($exitCode -ne 0) {
        throw "UnrealBuildTool -projectfiles failed with exit code $exitCode"
    }
}

Write-Host "UE_ROOT      = $engineRoot"
Write-Host "PROJECT_ROOT = $projRoot"
Write-Host ''

Invoke-GenerateProjectFiles $engineRoot $projRoot

Write-Host ''
Write-Host 'Done. Open Wind.code-workspace in VSCode.'

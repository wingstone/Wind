# 初始化、构建和测试共用的引擎路径解析逻辑。
param([switch]$ForceDetect)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$projectFile = Join-Path $projectRoot 'Wind.uproject'
$configFile = Join-Path $projectRoot 'local.config'

# 按工具入口判断目录是否可用，不按版本号或发行方式过滤。
function Test-UERoot([string]$path) {
    if ($path -notmatch '^(?:[A-Za-z]:[\\/]|\\\\)') { return $false }
    try {
        return Test-Path -LiteralPath (Join-Path $path 'Engine\Build\BatchFiles\Build.bat') -PathType Leaf
    } catch { return $false }
}

# 收集注册过的官方版、源码版以及常见目录下的候选路径。
function Get-UECandidates {
    foreach ($key in @(
        'HKLM:\SOFTWARE\EpicGames\Unreal Engine',
        'HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine'
    )) {
        foreach ($entry in Get-ChildItem -LiteralPath $key -ErrorAction SilentlyContinue) {
            $entry.GetValue('InstalledDirectory')
        }
    }
    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $manifest) {
        try {
            $data = Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json
            foreach ($entry in $data.InstallationList) {
                if ($entry.AppName -like 'UE_*') { $entry.InstallLocation }
            }
        } catch { Write-Warning "无法读取启动器清单：$manifest" }
    }
    $builds = Get-Item -LiteralPath 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    if ($builds) {
        foreach ($name in $builds.GetValueNames()) { $builds.GetValue($name) }
    }
    # 以下仅用于首次发现候选，不能覆盖已配置的路径。
    Get-ChildItem -LiteralPath (Split-Path $projectRoot -Parent) -Filter 'UnrealEngine*' -Directory -ErrorAction SilentlyContinue |
        Select-Object -ExpandProperty FullName
    foreach ($drive in Get-PSDrive -PSProvider FileSystem) {
        foreach ($dir in @('Program Files\Epic Games', 'ProgramFiles\Epic Games', 'Epic Games', 'Program', 'Games', '.')) {
            $parent = Join-Path $drive.Root $dir
            foreach ($pattern in @('UE_*', 'UnrealEngine*')) {
                Get-ChildItem -LiteralPath $parent -Filter $pattern -Directory -ErrorAction SilentlyContinue |
                    Select-Object -ExpandProperty FullName
            }
        }
    }
}

function Find-UERoot {
    if (Test-UERoot $env:UE_ROOT) { return $env:UE_ROOT }
    $roots = @(Get-UECandidates | Where-Object { Test-UERoot $_ } |
        ForEach-Object { (Get-Item -LiteralPath $_).FullName.TrimEnd('\') } | Sort-Object -Unique)
    if ($roots.Count -gt 1) {
        throw ("检测到多个引擎，请在 local.config 中指定 UE_ROOT：" + [Environment]::NewLine + ($roots -join [Environment]::NewLine))
    }
    return $roots[0]
}

# 只有缺少引擎路径或显式要求重新检测时才写入配置。
$engineRoot = $null
$projRoot = $projectRoot
$lines = @()
if (Test-Path -LiteralPath $configFile) {
    $lines = @(Get-Content -LiteralPath $configFile -Encoding UTF8)
    foreach ($line in $lines) {
        if ($line -match '^\s*UE_ROOT\s*=(.*)$') {
            if ($null -ne $engineRoot) { throw 'local.config 中存在重复的 UE_ROOT，请只保留一项。' }
            $engineRoot = $Matches[1].Trim()
        } elseif ($line -match '^\s*PROJECT_ROOT\s*=\s*(\S.*?)\s*$') {
            $projRoot = $Matches[1]
        }
    }
}

if ($ForceDetect -or !$engineRoot) {
    $engineRoot = Find-UERoot
    if (!$engineRoot) {
        throw '未找到 Unreal Engine，请在 local.config 中设置 UE_ROOT。'
    }

    # 保留已有的注释和其他配置项。
    [string[]]$updated = @(foreach ($line in $lines) {
        if ($line -match '^\s*UE_ROOT\s*=') { "UE_ROOT=$engineRoot" }
        else { $line }
    })
    if (!($lines -match '^\s*UE_ROOT\s*=')) { $updated += "UE_ROOT=$engineRoot" }
    if (!($lines -match '^\s*PROJECT_ROOT\s*=')) { $updated += "PROJECT_ROOT=$projRoot" }
    [System.IO.File]::WriteAllLines($configFile, [string[]]$updated, [System.Text.UTF8Encoding]::new($false))
    Write-Host "已写入 $configFile"
} elseif (!(Test-UERoot $engineRoot)) {
    throw "local.config 中的 UE_ROOT 无效，请检查路径或运行 Tools/setup-vscode.ps1 -ForceDetect。当前值为 $engineRoot"
}

if (!(Test-Path -LiteralPath $projectFile -PathType Leaf)) {
    throw "Missing $projectFile"
}

<#
.SYNOPSIS
    Regenerate this project's VS Code data with the engine's own tool.

.DESCRIPTION
    Same entry point as the engine's GenerateProjectFiles.bat, pinned to the UE 5.8
    install recorded in local.config: run UnrealBuildTool.dll -projectfiles from
    Engine\Source with the bundled dotnet SDK.

    Everything that ends up on disk is written by UBT, not templated here:
        Wind.code-workspace           folders, settings, build tasks, launch configs
        .vscode\c_cpp_properties.json IntelliSense database
        .vscode\compileCommands_*.json
    The one exception is .ignore: UBT rewrites it, so the hand-tuned copy (recognised
    by its first line) is restored afterwards.
    The VisualStudioCode format is selected by Build\BuildConfiguration.xml, so the
    editor's own "Generate Project Files" produces the same result.

    First-time / new machine:
        Run: .\Tools\setup-vscode.ps1
        The script auto-detects UE 5.8 and writes local.config. On detection
        failure it tells you what to fill.

.PARAMETER ForceDetect
    Re-detect UE_ROOT and overwrite local.config even if it already exists.
#>
param(
    [switch]$ForceDetect
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent

# ---- Read key=value config (ignore blanks and # comments) -----------------
function Read-Config([string]$path) {
    $cfg = [ordered]@{}
    foreach ($line in Get-Content $path -Encoding UTF8) {
        if ($line -match '^\s*([A-Z_]+)\s*=\s*(.+?)\s*$') {
            $cfg[$Matches[1]] = $Matches[2]
        }
    }
    return $cfg
}

# ---- Validate a UE 5.8 install root ---------------------------------------
function Test-UERoot([string]$path) {
    if (-not $path) { return $false }
    if (-not (Test-Path (Join-Path $path 'Engine\Build\BatchFiles\Build.bat'))) {
        return $false
    }
    $verFile = Join-Path $path 'Engine\Build\Build.version'
    if (Test-Path $verFile) {
        try {
            $v = Get-Content $verFile -Raw | ConvertFrom-Json
            return ($v.MajorVersion -eq 5 -and $v.MinorVersion -eq 8)
        } catch { return $false }
    }
    return $true
}

# ---- Auto-detect UE 5.8 root ----------------------------------------------
function Find-UERoot {
    if ($env:UE_ROOT -and (Test-UERoot $env:UE_ROOT)) {
        Write-Host "  detect: env UE_ROOT -> $env:UE_ROOT"
        return $env:UE_ROOT
    }
    foreach ($k in @(
        'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.8',
        'HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\5.8'
    )) {
        try {
            $v = (Get-ItemProperty $k -ErrorAction Stop).InstalledDirectory
            if (Test-UERoot $v) { Write-Host "  detect: registry -> $v"; return $v }
        } catch {}
    }
    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $manifest) {
        try {
            $data = Get-Content $manifest -Raw | ConvertFrom-Json
            foreach ($entry in $data.InstallationList) {
                if ($entry.AppName -eq 'UE_5.8' -and (Test-UERoot $entry.InstallLocation)) {
                    Write-Host "  detect: LauncherInstalled.dat -> $($entry.InstallLocation)"
                    return $entry.InstallLocation
                }
            }
        } catch {}
    }
    try {
        $builds = Get-ItemProperty 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction Stop
        foreach ($prop in $builds.PSObject.Properties) {
            if ($prop.Name -like 'PS*') { continue }
            if (Test-UERoot $prop.Value) {
                Write-Host "  detect: HKCU\Builds -> $($prop.Value)"
                return $prop.Value
            }
        }
    } catch {}
    $drives = Get-PSDrive -PSProvider FileSystem | ForEach-Object { $_.Root.TrimEnd('\') }
    $patterns = @(
        'Program Files\Epic Games\UE_5.8',
        'ProgramFiles\Epic Games\UE_5.8',
        'Epic Games\UE_5.8',
        'Program\UE_5.8',
        'Games\UE_5.8',
        'UE_5.8'
    )
    foreach ($d in $drives) {
        foreach ($p in $patterns) {
            $candidate = Join-Path $d $p
            if (Test-UERoot $candidate) {
                Write-Host "  detect: path scan -> $candidate"
                return $candidate
            }
        }
    }
    return $null
}

# ---- Write local.config ---------------------------------------------------
function Write-LocalConfig([string]$ueRoot, [string]$projRoot) {
    $localPath = Join-Path $projRoot 'local.config'
    $content = @"
# Wind project - per-machine path configuration.
# This file is .gitignored and never committed.
# Generated/maintained by Tools\setup-vscode.ps1; you can also edit by hand.

# Unreal Engine 5.8 root (no trailing backslash)
UE_ROOT=$ueRoot

# Project root, i.e. directory that contains Wind.uproject
PROJECT_ROOT=$projRoot
"@
    [System.IO.File]::WriteAllText($localPath, $content, [System.Text.UTF8Encoding]::new($false))
    Write-Host "  wrote local.config"
}

# ---- Engine-bundled dotnet and UnrealBuildTool -----------------------------
# Engine-relative paths, so a UE_ROOT containing spaces needs no quoting.
$DotnetExe = 'Engine\Binaries\ThirdParty\DotNet\10.0\win-x64\dotnet.exe'
$UbtDll    = 'Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll'

# ---- Generate VS Code project data via UBT --------------------------------
# UBT always rewrites .ignore when generating VS Code data, but this project keeps a
# hand-tuned copy (it deliberately leaves .github and .vscode/*.json searchable). The
# first line below marks such a copy, so it can be carried across a regeneration.
$IgnoreHeader = '# Wind: hand-maintained. UBT overwrites this during -projectfiles; Tools\setup-vscode.ps1 restores it.'

function Read-KeptIgnore([string]$path) {
    if (-not (Test-Path $path)) { return $null }
    if ((Get-Content $path -TotalCount 1) -ne $IgnoreHeader) { return $null }
    return [System.IO.File]::ReadAllText($path)
}

function Invoke-GenerateProjectFiles([string]$ue, [string]$proj) {
    $dotnet   = Join-Path $ue $DotnetExe
    $ubt      = Join-Path $ue $UbtDll
    $uproject = Join-Path $proj 'Wind.uproject'
    $ignore   = Join-Path $proj '.ignore'

    foreach ($tool in @($dotnet, $ubt, $uproject)) {
        if (-not (Test-Path $tool)) { throw "Not found: $tool" }
    }

    # UBT picks the project file format from the project's BuildConfiguration.xml.
    if (-not (Test-Path (Join-Path $proj 'Build\BuildConfiguration.xml'))) {
        throw "Missing Build\BuildConfiguration.xml, which selects the VisualStudioCode project file format."
    }

    $keptIgnore = Read-KeptIgnore $ignore

    Push-Location (Join-Path $ue 'Engine\Source')
    try {
        # Source builds default to the engine workspace unless -game is explicit.
        & $dotnet $ubt -projectfiles -game "-project=$uproject"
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

# ---- Main -----------------------------------------------------------------
$localPath = Join-Path $projectRoot 'local.config'
$local = if (Test-Path $localPath) { Read-Config $localPath } else { [ordered]@{} }

$needsDetect = $ForceDetect -or (-not (Test-UERoot $local['UE_ROOT']))

if ($needsDetect) {
    Write-Host 'Auto-detecting UE 5.8 install location...'
    $detected = Find-UERoot
    if (-not $detected) {
        Write-Error @"
Could not locate UE 5.8 automatically.
Create local.config (copy from local.config.example) and set:
    UE_ROOT=<folder that contains Engine\Build\BatchFiles\Build.bat>
    PROJECT_ROOT=$projectRoot
Or set the env var and rerun:  `$env:UE_ROOT = 'X:\path\to\UE_5.8'
"@
        exit 1
    }
    $local['UE_ROOT']      = $detected
    $local['PROJECT_ROOT'] = $projectRoot
    Write-LocalConfig $local['UE_ROOT'] $local['PROJECT_ROOT']
}

$ueRoot   = $local['UE_ROOT']
$projRoot = if ($local['PROJECT_ROOT']) { $local['PROJECT_ROOT'] } else { $projectRoot }

Write-Host "UE_ROOT      = $ueRoot"
Write-Host "PROJECT_ROOT = $projRoot"
Write-Host ''

Invoke-GenerateProjectFiles $ueRoot $projRoot

Write-Host ''
Write-Host 'Done. Open Wind.code-workspace in VSCode.'

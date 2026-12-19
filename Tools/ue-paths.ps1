param()
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$projectFile = Join-Path $projectRoot 'Wind.uproject'
$configFile = Join-Path $projectRoot 'local.config'
$engineRoot = $null
if (Test-Path -LiteralPath $configFile) {
    foreach ($line in Get-Content -LiteralPath $configFile -Encoding UTF8) {
        if ($line -match '^\s*UE_ROOT\s*=\s*(.+?)\s*$') {
            $engineRoot = $Matches[1]
        }
    }
}
if (!$engineRoot -or !(Test-Path -LiteralPath $engineRoot -PathType Container)) {
    throw 'Invalid UE_ROOT in local.config. Run Tools/setup-vscode.ps1 first.'
}
if (!(Test-Path -LiteralPath $projectFile -PathType Leaf)) {
    throw "Missing $projectFile"
}

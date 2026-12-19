. "$PSScriptRoot/ue-paths.ps1"
Push-Location -LiteralPath $engineRoot
try {
    & '.\Engine\Build\BatchFiles\Build.bat' WindEditor Win64 Development $projectFile -waitmutex
    $code = $LASTEXITCODE
} finally {
    Pop-Location
}
exit $code

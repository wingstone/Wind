. "$PSScriptRoot/ue-paths.ps1"
Push-Location -LiteralPath $engineRoot
try {
    & '.\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $projectFile '-ExecCmds=Automation RunTests Wind.;Quit' -unattended -nopause -nullrhi -log -stdout
    $code = $LASTEXITCODE
} finally {
    Pop-Location
}
exit $code

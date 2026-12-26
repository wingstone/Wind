# 地图可为包名、文件、逗号分隔的列表或 *。后续参数原样交给命令行工具。
if (!$args.Count) {
    Write-Host '用法：Tools\bake-offline-heightmap.bat /Game/ArtLab/Rain/Demo_Rain [-Verbose]'
    exit 2
}
$mapArgs = $args
. "$PSScriptRoot/ue-paths.ps1"
$editor = Join-Path $engineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if (!(Test-Path -LiteralPath $editor -PathType Leaf)) {
    Write-Error "找不到 $editor，请先构建 WindEditor。" -ErrorAction Continue
    exit 4
}
# 烘焙会保存地图，运行前关闭编辑器中的目标地图。场景捕获需要真实渲染。
Write-Host "引擎目录 $engineRoot"
& $editor $projectFile -run=WorldPartitionBuilderCommandlet @mapArgs -Builder=WorldPartitionOfflineHeightMapBuilder -unattended -nopause -nosplash -AllowCommandletRendering -stdout -FullStdOutLogOutput
$code = $LASTEXITCODE
if ($code) { Write-Warning "烘焙失败，退出码 $code。请查看 $projectRoot\Saved\Logs\Wind.log" }
exit $code

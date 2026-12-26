# 比对源码树与指定的官方基线，同时检查已暂存和未暂存的改动。
param([string]$Base = 'HEAD')
. "$PSScriptRoot/ue-paths.ps1"
$revision = git -C $engineRoot rev-parse --verify --end-of-options "$Base^{commit}"
if ($LASTEXITCODE) { throw '无法解析引擎基线，请确认 UE_ROOT 指向引擎 Git 源码树。' }
$paths = @('Engine/**/*.h','Engine/**/*.hpp','Engine/**/*.inl','Engine/**/*.cpp','Engine/**/*.cs','Engine/**/*.usf','Engine/**/*.ush')
$files = @(git -C $engineRoot -c core.quotePath=false diff --no-renames --name-only $revision -- @paths)
if ($LASTEXITCODE) { throw '读取引擎差异失败。' }
$files += @(git -C $engineRoot -c core.quotePath=false ls-files --others --exclude-standard -- @paths)
if ($LASTEXITCODE) { throw '读取新增文件失败。' }
if (!$files.Count) { throw '未找到可检查的引擎源码改动。' }
$issues = 0
foreach ($file in $files) {
    $path = Join-Path $engineRoot $file
    $diff = @(git -C $engineRoot diff --no-renames --no-color --unified=0 $revision -- $file)
    if ($LASTEXITCODE) { throw "无法读取 $file 的差异。" }
    $changed = [Collections.Generic.HashSet[int]]::new()
    foreach ($line in $diff) {
        if ($line -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
            $start = [int]$Matches[1]
            $count = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
            if (!$count) { Write-Warning "${file}:$start 纯删除需人工核对官方分支"; $issues++ }
            for ($i = 0; $i -lt $count; $i++) { [void]$changed.Add($start + $i) }
        }
    }
    if (!(Test-Path -LiteralPath $path)) { continue }
    $active = $null
    $untagged = @()
    $number = 0
    foreach ($line in Get-Content -LiteralPath $path -Encoding UTF8) {
        $number++
        if ($line -cmatch '^\s*// \[Wind\]\[([A-Z][A-Za-z0-9]*)\] (BEGIN|END)(.*)$') {
            $feature = $Matches[1]
            $kind = $Matches[2]
            $suffix = $Matches[3]
            # 先识别操作类型，再分别检查首尾格式，避免旧标签引发整块误报。
            $operation = $null
            if ($suffix -cmatch '^ (ADD|CHANGE|DELETE)\.(.*)$') {
                $operation = $Matches[1]
                $suffix = $Matches[2]
            } else {
                Write-Warning "${file}:$number $kind 后必须是 ADD.、CHANGE. 或 DELETE."
                $issues++
            }
            if ($kind -eq 'BEGIN') {
                if ($active) {
                    Write-Warning "${file}:$number 标签嵌套，上一块从第 $($active.Line) 行开始"
                    $issues++
                }
                if ($operation -and $suffix -cnotmatch '^ Reason=\S.* Fallback=\S+\s*$') {
                    Write-Warning "${file}:$number BEGIN $operation. 后须填写 Reason 和不含空格的 Fallback"
                    $issues++
                }
                $active = @{ Feature = $feature; Operation = $operation; Line = $number }
            } else {
                if (!$active) {
                    Write-Warning "${file}:$number END 缺少对应的 BEGIN"
                    $issues++
                } elseif ($active.Feature -cne $feature -or ($operation -and $active.Operation -and $active.Operation -cne $operation)) {
                    Write-Warning "${file}:$number 与第 $($active.Line) 行不匹配，应为 [Wind][$($active.Feature)] END $($active.Operation)."
                    $issues++
                }
                if ($operation -and $suffix.Trim()) {
                    Write-Warning "${file}:$number END $operation. 后不能附加内容"
                    $issues++
                }
                $active = $null
            }
        } elseif ($line -match '^\s*//\s*\[Wind\]') {
            Write-Warning "${file}:$number 标签格式错误"
            $issues++
        } elseif (!$active -and $line.Trim() -and (!$diff.Count -or $changed.Contains($number))) {
            $untagged += $number
        }
    }
    if ($active) { Write-Warning "${file}:$($active.Line) 缺少对应的 END 标签"; $issues++ }
    if ($untagged.Count) { Write-Warning "$file 未标记行 $($untagged -join ',')"; $issues++ }
}
if ($issues) { throw "Result: Failed ($issues)" }
Write-Host "Result: Passed ($($files.Count) files)"

# TMC Suite: расчёт всех заданий комплекта / computes every task of the kit.
#
#   run_all.bat                  весь комплект / the whole kit
#   run_all.bat plane            только задания, в пути которых есть "plane" / only tasks whose path contains "plane"
#   run_all.bat -Cpu             без видеокарты / without the graphics card
#   run_all.bat -Force           пересчитать и готовые / recompute finished tasks as well
#   run_all.bat -Bin "D:\TMC"    папка с программами / folder with the programs
#
# Готовые задания пропускаются: прерванный расчёт продолжается с места остановки.
# Finished tasks are skipped: an interrupted run continues from where it stopped.
param([string]$Only = '', [switch]$Cpu, [switch]$Force, [string]$Bin = '')
$here = $PSScriptRoot
$log = Join-Path $here 'run_log.csv'
$out = Join-Path $here 'kernel_output.txt'
# Русские буквы в консоли / Cyrillic letters in the console
$enc = [Console]::OutputEncoding
try { [Console]::OutputEncoding = [Text.Encoding]::UTF8 } catch {}

# После двойного щелчка окно не закрывается сразу / the window stays open after a double click
function Wait-Reader {
    try { [Console]::OutputEncoding = $enc } catch {}
    try {
        $cmdId = (Get-CimInstance Win32_Process -Filter "ProcessId=$PID").ParentProcessId
        $topId = (Get-CimInstance Win32_Process -Filter "ProcessId=$cmdId").ParentProcessId
        if ((Get-Process -Id $topId -ErrorAction Stop).ProcessName -eq 'explorer') { Read-Host 'Enter' | Out-Null }
    } catch {}
}
function Stop-Run($text) { $text | ForEach-Object { Write-Host $_ }; Wait-Reader; exit 1 }

# Ядра открывают файлы в системной кодировке / the kernels open files in the system code page
$ansi = [Text.Encoding]::Default
if ($ansi.GetString($ansi.GetBytes($here)) -cne $here) {
    Stop-Run "В пути к папке есть буквы, которых нет в системной кодировке. Перенесите комплект, например, в C:\TMC_Kits",
             'The folder path contains letters missing from the system code page. Move the kit, for example, to C:\TMC_Kits'
}
$saved = '@BIN@'
foreach ($d in @($Bin, $env:TMC_SUITE_DIR, $saved, (Join-Path $env:ProgramFiles 'TMC Suite Qt'))) {
    if ($d -and (Test-Path -LiteralPath (Join-Path $d 'planarrt_h.exe'))) { $dir = $d; break }
}
if (-not $dir) {
    Stop-Run 'Не найдена программа planarrt_h.exe. Укажите папку: run_all.bat -Bin "папка"',
             'planarrt_h.exe not found. Give its folder: run_all.bat -Bin "folder"'
}
# Без окон, если в поставке есть нужный модуль Qt / without windows when the Qt plugin is there
if (Test-Path -LiteralPath (Join-Path $dir 'platforms\qoffscreen.dll')) { $env:QT_QPA_PLATFORM = 'offscreen' }
$done = @{}
if (Test-Path -LiteralPath $log) {
    foreach ($l in [IO.File]::ReadAllLines($log)) { $p = $l.Split(';'); if ($p.Count -ge 2 -and $p[1] -eq '0') { $done[$p[0]] = 1 } }
}
$all = @([IO.File]::ReadAllLines((Join-Path $here 'tasks.txt')) | Where-Object { $_ -and -not $_.StartsWith('#') } |
         Where-Object { -not $Only -or $_.Split(';')[1].Contains($Only) })
if (-not $all.Count) { Stop-Run "Нет заданий / no tasks: $Only" }
$i = 0; $bad = 0; $t00 = Get-Date
$gpu = if ($Cpu) { '/CPU' } else { '/GPU' }
foreach ($l in $all) {
    $i++
    $kernel, $task, $sfiles = $l.Split(';')
    if ($done[$task] -and -not $Force) { continue }
    $full = Join-Path $here $task
    $wd = Split-Path -Parent $full
    # Ядро дописывает .s, поэтому прежний файл удаляется / the kernel appends to .s files
    foreach ($s in $sfiles) { if ($s) { Remove-Item -LiteralPath (Join-Path $wd $s) -ErrorAction SilentlyContinue } }
    Write-Host -NoNewline ('[{0}/{1}] {2} ... ' -f $i, $all.Count, $task)
    $t0 = Get-Date
    $p = Start-Process -FilePath (Join-Path $dir "planarrt_$($kernel.ToLower()).exe") -WorkingDirectory $wd `
         -ArgumentList ('"{0}" /Arb {1}' -f (Split-Path -Leaf $full), $gpu) -PassThru -RedirectStandardOutput $out
    $null = $p.Handle
    $p.WaitForExit()
    $sec = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
    $c = $p.ExitCode
    [IO.File]::AppendAllText($log, "$task;$c;$sec`r`n")
    if ($c -eq 0) { Write-Host "$sec s" } else {
        $bad++
        Write-Host "ОШИБКА / ERROR, code $c"
        [IO.File]::ReadAllLines($out, $ansi) | Where-Object { $_ -match 'ERROR' } | ForEach-Object { Write-Host "    $_" }
    }
}
Write-Host ('Готово / done: {0:N1} min, ошибок / errors: {1}' -f ((Get-Date) - $t00).TotalMinutes, $bad)
Remove-Item -LiteralPath $out -ErrorAction SilentlyContinue
Wait-Reader
if ($bad) { exit 2 }

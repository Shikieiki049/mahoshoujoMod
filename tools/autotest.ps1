# Headless-style test run: no input, no focus. The game is launched minimized, DredMod\autotest.txt
# drives it from inside (see src/dll/autotest.cpp), the game quits itself, AT: lines are printed.
# Usage: autotest.ps1 <script.txt> [fixture save name] [timeout seconds]
param([Parameter(Mandatory=$true)][string]$Script, [string]$Save = "mg_witch_lv4", [int]$Timeout = 300, [switch]$NoSave, [switch]$Visible)
$root = "C:\fz\claudemenu\DredgersMod"; $d = "$root\work\test"; $mod = "$d\DredMod"
# Never touch a game the user is playing: killing it loses its settings (saved only on a normal exit) and
# its run, and the autosave slot is swapped below. Only a stale instance this script started may be killed.
$pidFile = "$mod\autotest.pid"; $mine = -1; if (Test-Path $pidFile) { $mine = [int](Get-Content $pidFile) }
foreach ($g in @(Get-Process Dredgers -ErrorAction SilentlyContinue)) {
    if ($g.Id -eq $mine) { Stop-Process -Id $g.Id -Force; Start-Sleep 1 }
    else { "AT: skipped - the game is running (pid $($g.Id), started by the user); close it first"; exit 2 }
}
# fixture save -> the game's autosave slot (the real autosave is backed up once and restored after)
$saves = "$env:LOCALAPPDATA\Dredgers\saves"; $slot = "$saves\autosave"; $bak = "$saves\autosave.before-autotest"
if ((Test-Path $slot) -and -not (Test-Path $bak)) { Copy-Item $slot $bak -Recurse }
New-Item -ItemType Directory -Force $slot | Out-Null
# settings.ini holds the user's race tokens (and options): a test run must leave it as it was
$set = "$env:LOCALAPPDATA\Dredgers\settings.ini"; $setBak = "$set.before-autotest"
if ((Test-Path $set) -and -not (Test-Path $setBak)) { Copy-Item $set $setBak }
if ($NoSave) { Get-ChildItem $slot | Remove-Item -Recurse -Force }   # no save: main menu offers New Game (real autosave is in $bak)
else { Copy-Item "$root\work\testsaves\$Save\state.dat" "$slot\state.dat" -Force }
Copy-Item $Script "$mod\autotest.txt" -Force
$log = "$mod\log.txt"; $before = 0; if (Test-Path $log) { $before = (Get-Content $log).Count }
$p = Start-Process "$d\Dredgers.exe" -WorkingDirectory $d -WindowStyle $(if ($Visible) { "Normal" } else { "Minimized" }) -PassThru
Set-Content $pidFile $p.Id
if (-not $p.WaitForExit($Timeout * 1000)) { "AT: runner timeout, killing"; Stop-Process -Id $p.Id -Force }
Remove-Item "$mod\autotest.txt" -Force
if (Test-Path $setBak) { Move-Item $setBak $set -Force }
if (Test-Path $bak) { if (Test-Path $slot) { Remove-Item $slot -Recurse -Force }; Move-Item $bak $slot }
$lines = Get-Content $log; if ($lines.Count -lt $before) { $before = 0 }   # log was restarted
$lines | Select-Object -Skip $before | Where-Object { $_ -match "AT:|SPELL:|WITCH|ABTEST|HOOK FAIL|mismatch|failed" }

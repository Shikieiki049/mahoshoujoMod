# never kill a running game: its settings are only saved on a normal exit
if (Get-Process Dredgers -ErrorAction SilentlyContinue) { "the game is already running - close it first"; exit 2 }
$d="C:\fz\claudemenu\DredgersMod\work\test"; Start-Process "$d\Dredgers.exe" -WorkingDirectory $d; Start-Sleep 9
& C:\fz\claudemenu\DredgersMod\tools\focus.ps1 | Out-Null
"instances: " + (Get-Process Dredgers).Count

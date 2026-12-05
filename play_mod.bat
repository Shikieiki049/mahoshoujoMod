@echo off
rem Start the modded Dredgers (test install in work\test, mod already deployed there).
chcp 65001 >nul
set "GAME=%~dp0work\test"
tasklist /FI "IMAGENAME eq Dredgers.exe" | find /I "Dredgers.exe" >nul && (echo 游戏已经在运行了。& pause & exit /b)
rem a leftover autotest script would make the game run a test and quit
if exist "%GAME%\DredMod\autotest.txt" del "%GAME%\DredMod\autotest.txt"
start "" /D "%GAME%" "%GAME%\Dredgers.exe"

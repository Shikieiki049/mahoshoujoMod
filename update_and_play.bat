@echo off
rem Rebuild the DLL from the current source, deploy it to work\test, then start the game.
rem (Art / sound / text changes need the full build: run "sh build.sh" in Git Bash first.)
chcp 65001 >nul
cd /d "%~dp0"
tasklist /FI "IMAGENAME eq Dredgers.exe" | find /I "Dredgers.exe" >nul && (echo 请先关闭游戏再更新。& pause & exit /b)
"C:\Program Files\Git\bin\bash.exe" -c "sh src/dll/build.sh && cp build/d3dx9_43.dll build/stage/ && sh tools/deploy_test.sh" || (echo 构建失败，见上面的错误。& pause & exit /b)
call "%~dp0play_mod.bat"

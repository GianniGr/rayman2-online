@echo off
setlocal
cd /d "%~dp0" || exit /b 1
title OpenSpace controller setup
"client\build\Release\map_pad.exe"
set "result=%errorlevel%"
pause
exit /b %result%

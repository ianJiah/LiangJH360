@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_cores.ps1" -Platform "Xbox 360" -Rebuild
exit /b %errorlevel%

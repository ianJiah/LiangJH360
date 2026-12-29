@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_cores.ps1" -Platform Win32 -Rebuild
exit /b %errorlevel%

@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\..\scripts\build_cores.ps1" -LibrariesOnly -Rebuild
exit /b %errorlevel%

@echo off
cd /d "%~dp0.."
del /a:h *.suo 2>nul
del *.sdf 2>nul
del /S /Q ipch 2>nul
del /S /Q *.tlog 2>nul
echo IntelliSense cache cleaned.
pause
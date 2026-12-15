@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
rem ============================================================
rem LiangJH360 净化发行包一键导出脚本
rem 用法：
rem   tools\package_release.bat [pure|full] [--skip-build]
rem   默认 pure（纯净程序包，不含 ROM 与受版权封面，剔除 *.pdb/*.ilk/*.log/存档等调试残留）
rem ============================================================

set ROOT=%~dp0..
set MODE=pure
set SKIP_BUILD=0

for %%A in (%*) do (
    if /I "%%~A"=="full" set MODE=full
    if /I "%%~A"=="pure" set MODE=pure
    if /I "%%~A"=="--skip-build" set SKIP_BUILD=1
)

if "%SKIP_BUILD%"=="1" (
    call "%~dp0package_distro.bat" --skip-build
) else (
    call "%~dp0package_distro.bat"
)
if errorlevel 1 exit /b 1

powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\create_release_pkg.ps1" -Mode %MODE%
if errorlevel 1 exit /b 1

echo.
echo Release packaging completed (mode=%MODE%).

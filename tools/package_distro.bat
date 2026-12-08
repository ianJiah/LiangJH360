@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
rem ============================================================
rem LiangJH360 一键打包脚本（2026-12-08，第三优先级 P3a）
rem 用法：tools\package_distro.bat
rem 职责：
rem   1. 双端增量构建（前端；核心构建由 Salvia.vcxproj 各配置单独执行）
rem   2. 双端产物拷贝（前端 + 4 个 core_* 核心）到部署运行目录
rem   3. 清理历史旧名核心残留（Nestopia/Gambatte/Genesis-Plus-GX/fbneo）
rem   4. 调用 scripts\check_assets_utf8.ps1 校验资产 UTF-8 编码
rem   5. FATX 42 字符文件名长度检查（真机 U 盘兼容）
rem ============================================================

set ROOT=%~dp0..
if "%MSBUILD%"=="" set MSBUILD=D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe

set XBOX_OUT=%ROOT%\build\bin\Xbox 360
set DEPLOY_XBOX=%ROOT%\build\bin\Xbox360\Release
set DEPLOY_WIN=%ROOT%\build\bin\Win32\Release

echo [1/5] 构建双端前端（增量）...
"%MSBUILD%" "%ROOT%\src\frontend\LiangJH360.vcxproj" /t:Build /p:Configuration=Release /p:Platform=Win32 /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%ROOT%\src\frontend\LiangJH360.vcxproj" /t:Build /p:Configuration=Release /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail

echo [2/5] 同步双端产物到部署目录...
rem --- Xbox 360 前端与核心（Nestopia/mGBA 配置有独立输出子目录） ---
copy /Y "%XBOX_OUT%\Release\LiangJH360.xex" "%DEPLOY_XBOX%\LiangJH360.xex" >nul
if exist "%XBOX_OUT%\Release_Nestopia\core_nes.xex" copy /Y "%XBOX_OUT%\Release_Nestopia\core_nes.xex" "%DEPLOY_XBOX%\cores\core_nes.xex" >nul
if exist "%XBOX_OUT%\Release\core_sega.xex" copy /Y "%XBOX_OUT%\Release\core_sega.xex" "%DEPLOY_XBOX%\cores\core_sega.xex" >nul
if exist "%XBOX_OUT%\Release_mgba\core_gba.xex" copy /Y "%XBOX_OUT%\Release_mgba\core_gba.xex" "%DEPLOY_XBOX%\cores\core_gba.xex" >nul
rem --- 街机核心（FBNeo 配置名多候选，存在即拷） ---
if exist "%XBOX_OUT%\Release_fbneo2021\core_arcade.xex" copy /Y "%XBOX_OUT%\Release_fbneo2021\core_arcade.xex" "%DEPLOY_XBOX%\cores\core_arcade.xex" >nul
if exist "%XBOX_OUT%\Release_fbanext\core_arcade.xex" copy /Y "%XBOX_OUT%\Release_fbanext\core_arcade.xex" "%DEPLOY_XBOX%\cores\core_arcade.xex" >nul
if exist "%XBOX_OUT%\Release_finalburn\core_arcade.xex" copy /Y "%XBOX_OUT%\Release_finalburn\core_arcade.xex" "%DEPLOY_XBOX%\cores\core_arcade.xex" >nul
rem --- Win32 前端 ---
copy /Y "%ROOT%\build\bin\Win32\Release\LiangJH360.exe" "%DEPLOY_WIN%\LiangJH360.exe" >nul
if exist "%ROOT%\build\bin\Win32\Release_Nestopia\core_nes.exe" copy /Y "%ROOT%\build\bin\Win32\Release_Nestopia\core_nes.exe" "%DEPLOY_WIN%\core_nes.exe" >nul
if exist "%ROOT%\build\bin\Win32\Release_mgba\core_gba.exe" copy /Y "%ROOT%\build\bin\Win32\Release_mgba\core_gba.exe" "%DEPLOY_WIN%\core_gba.exe" >nul

echo [3/5] 清理历史旧名核心残留...
del /Q "%DEPLOY_XBOX%\cores\Nestopia.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\Gambatte.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\Genesis-Plus-GX.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\fbneo.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\FBNeo.xex" 2>nul

echo [4/5] 资产 UTF-8 编码校验（scripts\check_assets_utf8.ps1）...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\check_assets_utf8.ps1" "%DEPLOY_XBOX%\assets"

echo [5/5] FATX 42 字符文件名检查...
powershell -NoProfile -Command "$d='%DEPLOY_XBOX%'; $long=Get-ChildItem -Recurse -File $d | Where-Object { $_.Name.Length -gt 42 }; if($long){ $long | ForEach-Object { Write-Host ('FATX 超长: ' + $_.FullName) } } else { Write-Host 'FATX check OK: no file exceeds 42 chars.' }"

echo.
echo Package completed: %DEPLOY_XBOX%
goto :eof

:fail
echo BUILD FAILED - 打包中止（部署目录未更新）。
exit /b 1
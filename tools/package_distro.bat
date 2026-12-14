@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
rem ============================================================
rem LiangJH360 v1.0 一键打包脚本（FC / MD / GBA 三平台收敛版）
rem 用法：tools\package_distro.bat
rem 职责：
rem   1. 双端前端 + 三核心构建（Release=core_sega / Release_Nestopia=core_nes / Release_mgba=core_gba）
rem   2. 双端产物拷贝到部署运行目录
rem   3. 版本库资产（db 索引 + i18n 文案）同步到双端
rem   4. 建空 system\ 目录（可选放 gba_bios.bin）+ 清理历史旧名与街机残留
rem   5. 资产 UTF-8 编码校验（scripts\check_assets_utf8.ps1）
rem   6. FATX 42 字符文件名检查（真机 U 盘兼容）
rem ============================================================

set ROOT=%~dp0..
if "%MSBUILD%"=="" set MSBUILD=D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe

set XBOX_OUT=%ROOT%\build\bin\Xbox 360
set DEPLOY_XBOX=%ROOT%\build\bin\Xbox360\Release
set DEPLOY_WIN=%ROOT%\build\bin\Win32\Release
set SALVIA_PROJ=%ROOT%\src\salvia\Salvia.vcxproj
set FRONT_PROJ=%ROOT%\src\frontend\LiangJH360.vcxproj

echo [1/6] 构建双端前端 + 三核心（增量）...
rem --- Win32 ---
"%MSBUILD%" "%FRONT_PROJ%" /t:Build /p:Configuration=Release /p:Platform=Win32 /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_Nestopia /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_mgba /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
rem --- Xbox 360 ---
"%MSBUILD%" "%FRONT_PROJ%" /t:Build /p:Configuration=Release /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_Nestopia /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_mgba /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail

echo [2/6] 同步双端产物到部署目录...
rem --- Xbox 360 前端与核心（必须与 assets/Roms 同在根目录，保证 game:\ 挂载一致） ---
copy /Y "%XBOX_OUT%\Release\LiangJH360.xex" "%DEPLOY_XBOX%\LiangJH360.xex" >nul
copy /Y "%XBOX_OUT%\Release\core_sega.xex" "%DEPLOY_XBOX%\core_sega.xex" >nul
copy /Y "%XBOX_OUT%\Release_Nestopia\core_nes.xex" "%DEPLOY_XBOX%\core_nes.xex" >nul
copy /Y "%XBOX_OUT%\Release_mgba\core_gba.xex" "%DEPLOY_XBOX%\core_gba.xex" >nul
rem --- Win32：core_sega.exe 由默认 Release 配置直接输出到 DEPLOY_WIN，无需拷贝 ---
copy /Y "%ROOT%\build\bin\Win32\Release_Nestopia\core_nes.exe" "%DEPLOY_WIN%\core_nes.exe" >nul
copy /Y "%ROOT%\build\bin\Win32\Release_mgba\core_gba.exe" "%DEPLOY_WIN%\core_gba.exe" >nul

echo [3/6] 同步版本库资产（db 索引 + i18n 文案）到双端...
xcopy /Y /I "%ROOT%\assets\db" "%DEPLOY_XBOX%\assets\db" >nul
xcopy /Y /I "%ROOT%\assets\i18n" "%DEPLOY_XBOX%\assets\i18n" >nul
xcopy /Y /I "%ROOT%\assets\db" "%DEPLOY_WIN%\assets\db" >nul
xcopy /Y /I "%ROOT%\assets\i18n" "%DEPLOY_WIN%\assets\i18n" >nul

echo [4/6] 清理历史旧名残留 + 创建空 system/tmp 目录...
rem --- Xbox 旧名核心与旧 cores 子目录残留 ---
del /Q "%DEPLOY_XBOX%\cores\Nestopia.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\Gambatte.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\Genesis-Plus-GX.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\fbneo.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\FBNeo.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\core_arcade.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\core_nes.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\core_sega.xex" 2>nul
del /Q "%DEPLOY_XBOX%\cores\core_gba.xex" 2>nul
rmdir "%DEPLOY_XBOX%\cores" 2>nul
del /Q "%DEPLOY_XBOX%\core_arcade.xex" 2>nul
rem --- Win32 旧架构与街机残留 ---
del /Q "%DEPLOY_WIN%\CoreRunner_NES.exe" 2>nul
del /Q "%DEPLOY_WIN%\core_arcade.exe" 2>nul
rem --- 空 system / tmp 目录 ---
if not exist "%DEPLOY_XBOX%\system" mkdir "%DEPLOY_XBOX%\system"
if not exist "%DEPLOY_WIN%\system" mkdir "%DEPLOY_WIN%\system"
if not exist "%DEPLOY_XBOX%\tmp" mkdir "%DEPLOY_XBOX%\tmp"
if not exist "%DEPLOY_WIN%\tmp" mkdir "%DEPLOY_WIN%\tmp"
rem README.txt 用 powershell 写入：chcp 65001 下 cmd echo 重定向会路径错乱（实测复现）
powershell -NoProfile -Command "Set-Content -Path '%DEPLOY_XBOX%\system\README.txt' -Value 'Put optional gba_bios.bin here for better GBA compatibility.'"
powershell -NoProfile -Command "Set-Content -Path '%DEPLOY_WIN%\system\README.txt' -Value 'Put optional gba_bios.bin here for better GBA compatibility.'"

echo [5/6] 资产 UTF-8 编码校验（scripts\check_assets_utf8.ps1）...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\check_assets_utf8.ps1" "%DEPLOY_XBOX%\assets"

echo [6/6] FATX 42 字符文件名检查...
powershell -NoProfile -Command "$d='%DEPLOY_XBOX%'; $long=Get-ChildItem -Recurse -File $d | Where-Object { $_.Name.Length -gt 42 }; if($long){ $long | ForEach-Object { Write-Host ('FATX 超长: ' + $_.FullName) } } else { Write-Host 'FATX check OK: no file exceeds 42 chars.' }"

echo.
echo Package completed: %DEPLOY_XBOX%
goto :eof

:fail
echo BUILD FAILED - 打包中止（部署目录未更新）。
exit /b 1
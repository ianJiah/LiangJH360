@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
rem ============================================================
rem LiangJH360 v2.0.2 一键打包脚本（FC / MD / GBA / SFC / 街机 / PS1 / NGP / N64 十二分类版）
rem 用法：tools\package_distro.bat [--skip-build]
rem 职责：
rem   1. 双端前端 + 十核心构建（Release=core_sega / Release_Nestopia=core_nes / Release_mgba=core_gba / Release_Snes9x_latest=core_snes / Release_finalburn=core_arcade / Release_fbanext=core_fba / Release_mame=core_mame / Release_pcsxr_360=core_psx / Release_beetle_ngp=core_ngp / Release_xbox64=core_n64）
rem   2. 双端产物及 Win32 运行时 DLL 拷贝到部署运行目录
rem   3. 版本库必需资产（db/gbk_map/i18n/shaders/fonts/extra）同步到双端
rem   4. 建目录（system/tmp/data\cheats/Roms/covers）+ 清理历史旧名残留
rem   5. 资产 UTF-8 编码校验（scripts\check_assets_utf8.ps1）
rem   6. FATX 42 字符文件名检查（真机 U 盘兼容）
rem ============================================================

set ROOT=%~dp0..

set DEPLOY_XBOX=%ROOT%\build\bin\Xbox360\Release
set DEPLOY_WIN=%ROOT%\build\bin\Win32\Release
set LIBS_DIR=%ROOT%\third_party\libs
set "SKIP="
if /I "%~1"=="--skip-build" set "SKIP=-SkipBuild"
echo [1/6] Building the core libraries and runners...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\build_cores.ps1" -Deploy %SKIP%
if errorlevel 1 goto :fail
echo [2/6] Installing Win32 runtime DLLs...
rem --- Win32 运行时 DLL（从 third_party/libs 自动收集） ---
copy /Y "%LIBS_DIR%\SDL-1.2.14\lib\SDL.dll" "%DEPLOY_WIN%\SDL.dll" >nul
copy /Y "%LIBS_DIR%\SDL_image-1.2.12\lib\x86\SDL_image.dll" "%DEPLOY_WIN%\SDL_image.dll" >nul
copy /Y "%LIBS_DIR%\SDL_image-1.2.12\lib\x86\libpng15-15.dll" "%DEPLOY_WIN%\libpng15-15.dll" >nul
copy /Y "%LIBS_DIR%\SDL_image-1.2.12\lib\x86\libjpeg-8.dll" "%DEPLOY_WIN%\libjpeg-8.dll" >nul
copy /Y "%LIBS_DIR%\SDL_image-1.2.12\lib\x86\libtiff-5.dll" "%DEPLOY_WIN%\libtiff-5.dll" >nul
copy /Y "%LIBS_DIR%\SDL_image-1.2.12\lib\x86\libwebp-2.dll" "%DEPLOY_WIN%\libwebp-2.dll" >nul
copy /Y "%LIBS_DIR%\SDL_image-1.2.12\lib\x86\zlib1.dll" "%DEPLOY_WIN%\zlib1.dll" >nul
copy /Y "%LIBS_DIR%\SDL_ttf-2.0.11\lib\x86\SDL_ttf.dll" "%DEPLOY_WIN%\SDL_ttf.dll" >nul
copy /Y "%LIBS_DIR%\SDL_ttf-2.0.11\lib\x86\libfreetype-6.dll" "%DEPLOY_WIN%\libfreetype-6.dll" >nul

echo [3/6] 同步版本库必需资产（db/gbk_map/i18n/shaders/fonts/extra）到双端...
if not exist "%ROOT%\assets\db\gbk_map.dat" (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\gen_gbk_map.ps1" "%ROOT%\assets\db"
    if errorlevel 1 goto :fail
)
xcopy /E /Y /I /Q "%ROOT%\assets\db" "%DEPLOY_XBOX%\assets\db" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\i18n" "%DEPLOY_XBOX%\assets\i18n" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\shaders" "%DEPLOY_XBOX%\assets\shaders" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\extra" "%DEPLOY_XBOX%\assets\extra" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\ui" "%DEPLOY_XBOX%\assets\ui" >nul
if exist "%ROOT%\assets\fonts\NotoSansSC-Regular.ttf" (
    xcopy /E /Y /I /Q "%ROOT%\assets\fonts" "%DEPLOY_XBOX%\assets\fonts" >nul
) else (
    echo [WARN] 缺少 assets\fonts\NotoSansSC-Regular.ttf，跳过字体同步。
)

xcopy /E /Y /I /Q "%ROOT%\assets\db" "%DEPLOY_WIN%\assets\db" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\i18n" "%DEPLOY_WIN%\assets\i18n" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\shaders" "%DEPLOY_WIN%\assets\shaders" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\extra" "%DEPLOY_WIN%\assets\extra" >nul
xcopy /E /Y /I /Q "%ROOT%\assets\ui" "%DEPLOY_WIN%\assets\ui" >nul
if exist "%ROOT%\assets\fonts\NotoSansSC-Regular.ttf" (
    xcopy /E /Y /I /Q "%ROOT%\assets\fonts" "%DEPLOY_WIN%\assets\fonts" >nul
)

echo [4/6] 清理历史旧名残留 + 创建运行基础目录（system/tmp/cheats/Roms/covers）...
rem --- Xbox 旧名核心与旧 cores 子目录残留 ---
if exist "%DEPLOY_XBOX%\cores" (
    del /Q "%DEPLOY_XBOX%\cores\Nestopia.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\Gambatte.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\Genesis-Plus-GX.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\fbneo.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\FBNeo.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\core_arcade.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\core_nes.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\core_sega.xex" >nul 2>&1
    del /Q "%DEPLOY_XBOX%\cores\core_gba.xex" >nul 2>&1
    rmdir "%DEPLOY_XBOX%\cores" >nul 2>&1
)
del /Q "%DEPLOY_XBOX%\LiangJH360.xex" >nul 2>&1
del /Q "%DEPLOY_XBOX%\Snes9x.xex" >nul 2>&1
del /Q "%DEPLOY_XBOX%\fbneo.xex" >nul 2>&1
del /Q "%DEPLOY_XBOX%\FBNeo.xex" >nul 2>&1
del /Q "%DEPLOY_XBOX%\pcsxr-360.xex" >nul 2>&1
rem --- Win32 旧架构残留 ---
del /Q "%DEPLOY_WIN%\CoreRunner_NES.exe" >nul 2>&1
del /Q "%DEPLOY_WIN%\Snes9x.exe" >nul 2>&1
del /Q "%DEPLOY_WIN%\fbneo.exe" >nul 2>&1
del /Q "%DEPLOY_WIN%\pcsxr-360.exe" >nul 2>&1

for %%D in ("%DEPLOY_XBOX%" "%DEPLOY_WIN%") do (
    if not exist "%%~D\system" mkdir "%%~D\system"
    if not exist "%%~D\tmp" mkdir "%%~D\tmp"
    if not exist "%%~D\data\cheats" mkdir "%%~D\data\cheats"
    powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\init_game_layout.ps1" -InstallDir "%%~D"
    if errorlevel 1 exit /b 1
)


echo [5/6] 资产 UTF-8 编码校验（scripts\check_assets_utf8.ps1）...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\check_assets_utf8.ps1" "%DEPLOY_XBOX%\assets"
if errorlevel 1 goto :fail

echo [6/6] FATX 42 字符文件名检查...
powershell -NoProfile -Command "$d='%DEPLOY_XBOX%'; $long=Get-ChildItem -Recurse -File $d | Where-Object { $_.Name.Length -gt 42 }; if($long){ $long | ForEach-Object { Write-Host ('FATX 超长: ' + $_.FullName) }; exit 1 } else { Write-Host 'FATX check OK: no file exceeds 42 chars.' }"
if errorlevel 1 goto :fail

echo.
echo Package completed: %DEPLOY_XBOX%
echo Package completed: %DEPLOY_WIN%
goto :eof

:fail
echo BUILD FAILED - 打包中止（部署目录未更新）。
exit /b 1

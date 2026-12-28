@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
rem ============================================================
rem LiangJH360 v2.0.1 一键打包脚本（FC / MD / GBA / SFC / 街机 / PS1 / NGP / N64 十二分类版）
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
if "%MSBUILD%"=="" set MSBUILD=D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe

set XBOX_OUT=%ROOT%\build\bin\Xbox 360
set DEPLOY_XBOX=%ROOT%\build\bin\Xbox360\Release
set DEPLOY_WIN=%ROOT%\build\bin\Win32\Release
set SALVIA_PROJ=%ROOT%\src\salvia\Salvia.vcxproj
set FRONT_PROJ=%ROOT%\src\frontend\LiangJH360.vcxproj
set LIBS_DIR=%ROOT%\third_party\libs

if /I "%~1"=="--skip-build" (
    echo [1/6] 跳过编译（--skip-build）...
    goto :sync_bins
)

echo [1/6] 构建双端前端 + 十核心（增量）...
rem Build the core libraries before linking the runners.
set "FBNEO_DIR=%ROOT%\third_party\libretro\FBNeo\projectfiles\visualstudio-2010-libretro-360"
set "FBA_DIR=%ROOT%\third_party\libretro\fbanext\projectfiles\visualstudio-2010-libretro-360"
set "MAME_DIR=%ROOT%\third_party\libretro\mame-2003-plus"
set "NGP_DIR=%ROOT%\third_party\libretro\beetle-ngp-libretro"
set "N64_DIR=%ROOT%\third_party\libretro\xbox64\360\Xdk\xbox64"
set "PCSXR_DIR=%ROOT%\third_party\libretro\pcsxr-360\360\Xdk"
for %%P in (Win32 "Xbox 360") do (
    "%MSBUILD%" "%NGP_DIR%\beetle-ngp-libretro.vcxproj" "/p:SolutionDir=%NGP_DIR%/" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
    "%MSBUILD%" "%N64_DIR%\xbox64.vcxproj" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
    "%MSBUILD%" "%FBNEO_DIR%\fba_vs2010_libretro_360.vcxproj" "/p:SolutionDir=%FBNEO_DIR%/" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
    "%MSBUILD%" "%FBA_DIR%\fba_vs2010_libretro_360.vcxproj" "/p:SolutionDir=%FBA_DIR%/" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
    "%MSBUILD%" "%MAME_DIR%\mame2003_plus_libretro.vcxproj" "/p:SolutionDir=%MAME_DIR%/" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
    "%MSBUILD%" "%PCSXR_DIR%\cdrom\cdrom.vcxproj" "/p:SolutionDir=%PCSXR_DIR%\pcsxr/" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
    "%MSBUILD%" "%PCSXR_DIR%\pcsxr\pcsxr.vcxproj" "/p:SolutionDir=%PCSXR_DIR%\pcsxr/" /p:Configuration=Release "/p:Platform=%%~P" /m /v:q /nologo
    if errorlevel 1 goto :fail
)
rem --- Win32 ---
"%MSBUILD%" "%FRONT_PROJ%" /t:Build /p:Configuration=Release /p:Platform=Win32 /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_Nestopia /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_mgba /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_Snes9x_latest /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_finalburn /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_fbanext /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_beetle_ngp /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_xbox64 /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_mame /p:Platform=Win32 /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_pcsxr_360 /p:Platform=Win32 /m /v:q /nologo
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
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_Snes9x_latest /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_finalburn /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_fbanext /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_beetle_ngp /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_xbox64 /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_mame /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail
"%MSBUILD%" "%SALVIA_PROJ%" /t:Build /p:Configuration=Release_pcsxr_360 /p:Platform="Xbox 360" /p:DeployOnBuild=false /m /v:q /nologo
if errorlevel 1 goto :fail

:sync_bins
echo [2/6] 同步双端产物与 Win32 运行时 DLL 到部署目录...
if not exist "%DEPLOY_XBOX%" mkdir "%DEPLOY_XBOX%"
if not exist "%DEPLOY_WIN%" mkdir "%DEPLOY_WIN%"

rem --- Xbox 360 前端与核心（必须与 assets/Roms 同在根目录，保证 game:\ 挂载一致；前端输出 default.xex 供 Aurora 扫描） ---
copy /Y "%XBOX_OUT%\Release\default.xex" "%DEPLOY_XBOX%\default.xex" >nul
copy /Y "%XBOX_OUT%\Release\core_sega.xex" "%DEPLOY_XBOX%\core_sega.xex" >nul
copy /Y "%XBOX_OUT%\Release_Nestopia\core_nes.xex" "%DEPLOY_XBOX%\core_nes.xex" >nul
copy /Y "%XBOX_OUT%\Release_mgba\core_gba.xex" "%DEPLOY_XBOX%\core_gba.xex" >nul
copy /Y "%XBOX_OUT%\Release_Snes9x_latest\core_snes.xex" "%DEPLOY_XBOX%\core_snes.xex" >nul
copy /Y "%XBOX_OUT%\Release_finalburn\core_arcade.xex" "%DEPLOY_XBOX%\core_arcade.xex" >nul
if errorlevel 1 goto :fail
copy /Y "%XBOX_OUT%\Release_fbanext\core_fba.xex" "%DEPLOY_XBOX%\core_fba.xex" >nul
if errorlevel 1 goto :fail
copy /Y "%XBOX_OUT%\Release_beetle_ngp\core_ngp.xex" "%DEPLOY_XBOX%\core_ngp.xex" >nul
if errorlevel 1 goto :fail
copy /Y "%XBOX_OUT%\Release_xbox64\core_n64.xex" "%DEPLOY_XBOX%\core_n64.xex" >nul
if errorlevel 1 goto :fail
copy /Y "%XBOX_OUT%\Release_mame\core_mame.xex" "%DEPLOY_XBOX%\core_mame.xex" >nul
if errorlevel 1 goto :fail
copy /Y "%XBOX_OUT%\Release_pcsxr_360\core_psx.xex" "%DEPLOY_XBOX%\core_psx.xex" >nul

rem --- Win32：core_sega.exe 由默认 Release 配置直接输出到 DEPLOY_WIN，无需拷贝 ---
copy /Y "%ROOT%\build\bin\Win32\Release_Nestopia\core_nes.exe" "%DEPLOY_WIN%\core_nes.exe" >nul
copy /Y "%ROOT%\build\bin\Win32\Release_mgba\core_gba.exe" "%DEPLOY_WIN%\core_gba.exe" >nul
copy /Y "%ROOT%\build\bin\Win32\Release_Snes9x_latest\core_snes.exe" "%DEPLOY_WIN%\core_snes.exe" >nul
copy /Y "%ROOT%\build\bin\Win32\Release_finalburn\core_arcade.exe" "%DEPLOY_WIN%\core_arcade.exe" >nul
if errorlevel 1 goto :fail
copy /Y "%ROOT%\build\bin\Win32\Release_fbanext\core_fba.exe" "%DEPLOY_WIN%\core_fba.exe" >nul
if errorlevel 1 goto :fail
copy /Y "%ROOT%\build\bin\Win32\Release_beetle_ngp\core_ngp.exe" "%DEPLOY_WIN%\core_ngp.exe" >nul
if errorlevel 1 goto :fail
copy /Y "%ROOT%\build\bin\Win32\Release_xbox64\core_n64.exe" "%DEPLOY_WIN%\core_n64.exe" >nul
if errorlevel 1 goto :fail
copy /Y "%ROOT%\build\bin\Win32\Release_mame\core_mame.exe" "%DEPLOY_WIN%\core_mame.exe" >nul
if errorlevel 1 goto :fail
copy /Y "%ROOT%\build\bin\Win32\Release_pcsxr_360\core_psx.exe" "%DEPLOY_WIN%\core_psx.exe" >nul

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

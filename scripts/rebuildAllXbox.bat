@echo off
cd /d "%~dp0.."

:: Locate VS2022 MSBuild
set "VSROOT="
for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\Microsoft\VisualStudio\SxS\VS7" /v "17.0" 2^>nul ^| find "17.0"') do set "VSROOT=%%b"
if not defined VSROOT for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\Wow6432Node\Microsoft\VisualStudio\SxS\VS7" /v "17.0" 2^>nul ^| find "17.0"') do set "VSROOT=%%b"
if not defined VSROOT echo ERROR: VS2022 not found & exit /b 1
set "MSBUILD=%VSROOT%MSBuild\Current\Bin\MSBuild.exe"

:: --- CONFIG ---
set PROJECT="src\salvia\Salvia.vcxproj"
set PLATFORM="Xbox 360"
set MS_OPTS=/t:Rebuild /p:Platform=%PLATFORM% /v:q /nologo /clp:NoSummary /p:DeployOnBuild=false

set CORES=Release Release_xbox64 Release_beetlepce Release_beetlepcefast Release_beetlepce_fx ^
Release_Gambatte Release_Nestopia Release_Snes9x Release_Snes9x_latest ^
Release_vbanext Release_picodrive Release_prboom ReleaseTyrQuake Release_pcsxr_360 ^
Release_3DOX Release_Wonderswan Release_VirtualBoy Release_DosboxPure Release_mame ^
Release_beetle_lynx Release_atari800 Release_c64frodo Release_c64frodoSC ^
Release_beetle_ngp Release_x68k Release_fbanext Release_cannonball Release_uae ^
Release_uae2021 Release_finalburn Release_mgba Release_bluemsx Release_stella2014 ^
Release_scummvm Release_default

echo =======================================================
echo Building all Xbox 360 cores (quiet mode)
echo Output: build\bin\Xbox360\^<Configuration^>
echo =======================================================

for %%C in (%CORES%) do (
    echo [+] Processing: %%C...
    %MSBUILD% %PROJECT% %MS_OPTS% /p:Configuration=%%C > nul
    if errorlevel 1 (
        echo.
        echo [X] ERROR in: %%C. Retrying with details:
        echo.
        %MSBUILD% %PROJECT% /t:Build /p:Platform=%PLATFORM% /p:Configuration=%%C /v:m /nologo
        goto :error
    )
)

echo.
echo =======================================================
echo [OK] ALL CORES COMPLETED
echo =======================================================
echo.
echo =======================================================
echo Building PLUGINS
echo =======================================================

echo [+] Processing: hidmouse...
%MSBUILD% "third_party\plugins\hidmouse\hidmouse.vcxproj" %MS_OPTS% /p:Configuration=Release > nul

echo.
echo =======================================================
echo [OK] ALL PLUGINS COMPLETED
echo =======================================================

pause
exit /b 0

:error
echo.
echo [!] Build aborted.
pause
exit /b 1
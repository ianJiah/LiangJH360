param(
    [string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release"
)
# Check common BIOS files under <InstallDir>\system\ and arcade ROM folders.
$ErrorActionPreference = 'Stop'
$sysDir = Join-Path $InstallDir 'system'
$items = @(
    @{ Group='Sega CD (by region)'; Files=@('bios_CD_J.bin','bios_CD_U.bin','bios_CD_E.bin'); AnyOne=$false; Dirs=@($sysDir) },
    @{ Group='PC Engine CD (default)'; Files=@('syscard3.pce'); AnyOne=$false; Dirs=@($sysDir) },
    @{ Group='PS1 (Recommended)'; Files=@('scph5500.bin','scph5501.bin','scph5502.bin','scph1001.bin'); AnyOne=$true; Dirs=@($sysDir) },
    @{ Group='Arcade NeoGeo';     Files=@('neogeo.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $sysDir 'fba'), (Join-Path $sysDir 'mame2003-plus'), (Join-Path $InstallDir 'Roms\arcade'), (Join-Path $InstallDir 'Roms\fba'), (Join-Path $InstallDir 'Roms\mame')) },
    @{ Group='Arcade IGS PGM';    Files=@('pgm.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $sysDir 'fba'), (Join-Path $sysDir 'mame2003-plus'), (Join-Path $InstallDir 'Roms\arcade'), (Join-Path $InstallDir 'Roms\fba'), (Join-Path $InstallDir 'Roms\mame')) },
    @{ Group='Arcade Kaneko SKNS';Files=@('skns.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $InstallDir 'Roms\arcade')) },
    @{ Group='Arcade Capcom QSound'; Files=@('qsound.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $sysDir 'mame2003-plus'), (Join-Path $InstallDir 'Roms\arcade'), (Join-Path $InstallDir 'Roms\mame')) },
    @{ Group='Arcade Taito C-Chip'; Files=@('cchip.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $InstallDir 'Roms\arcade')) },
    @{ Group='Arcade NMK004';     Files=@('nmk004.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $InstallDir 'Roms\arcade')) },
    @{ Group='Arcade YM2608';     Files=@('ym2608.zip'); AnyOne=$false; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $InstallDir 'Roms\arcade')) },
    @{ Group='Arcade Namco C69/70/75'; Files=@('namcoc69.zip','namcoc70.zip','namcoc75.zip'); AnyOne=$true; Dirs=@($sysDir, (Join-Path $sysDir 'fbneo'), (Join-Path $InstallDir 'Roms\arcade')) },
    @{ Group='GBA (Optional)';    Files=@('gba_bios.bin'); AnyOne=$false; Dirs=@($sysDir) },
    @{ Group='FDS (Optional)';    Files=@('disksys.rom'); AnyOne=$false; Dirs=@($sysDir) }
)

Write-Host "Checking BIOS files under: $InstallDir"
$present = 0
foreach ($item in $items) {
    $hits = @()
    foreach ($f in $item.Files) {
        foreach ($d in $item.Dirs) {
            $p = Join-Path $d $f
            if (Test-Path -LiteralPath $p) {
                $hits += $p
                break
            }
        }
    }
    if ($hits.Count -gt 0) {
        $present++
        Write-Host ("[OK]   {0,-24} -> {1}" -f $item.Group, ($hits[0]))
    } else {
        Write-Host ("[MISS] {0,-24} (expected: {1})" -f $item.Group, ($item.Files -join ' / '))
    }
}
Write-Host ("Summary: {0}/{1} BIOS groups present." -f $present, $items.Count)

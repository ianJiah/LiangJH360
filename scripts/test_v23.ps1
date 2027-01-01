param([string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release")
$ErrorActionPreference = 'Stop'
$root = (New-Item -ItemType Directory "$PSScriptRoot\..\build\library-$([guid]::NewGuid())").FullName
# Self-looping Z80 and HuC6280 cartridges, with no commercial game data.
foreach ($sys in 'sms','gg','sg1000','pce','sgx') {
    $ext = if ($sys -eq 'sg1000') { 'sg' } else { $sys }
    $rom = New-Object byte[] 32768
    if ($sys -in 'pce','sgx') {
        $rom[0] = 0x80
        $rom[1] = 0xfe
        $rom[0x1fff] = 0xe0
    } else {
        $rom[0] = 0x18
        $rom[1] = 0xfe
        if ($sys -ne 'sg1000') {
            [Text.Encoding]::ASCII.GetBytes('TMR SEGA').CopyTo($rom,0x7ff0)
            $rom[0x7fff] = if ($sys -eq 'gg') { 0x6c } else { 0x4c }
        }
    }
    [IO.File]::WriteAllBytes("$root\loop.$ext", $rom)
    & "$PSScriptRoot\test_arcade.ps1" -Platform $sys -Rom "$root\loop.$ext" -InstallDir $InstallDir
}

# Exercise the real sidebar, DATs, playlists and Salvia ZIP reader in an isolated library.
Copy-Item "$InstallDir\LiangJH360.exe","$InstallDir\core_sega.exe","$InstallDir\*.dll" $root
foreach ($sub in 'db','fonts','ui','i18n','shaders','extra') {
    New-Item -ItemType Directory -Force "$root\assets" | Out-Null
    Copy-Item "$PSScriptRoot\..\assets\$sub" "$root\assets" -Recurse
}
foreach ($sys in "pce","sgx","ngp","n64") {
    $romDir = New-Item -ItemType Directory "$root\Roms\$sys"
    Set-Content "$root\marker.$sys" "test" -Encoding ascii
    Compress-Archive "$root\marker.$sys" "$romDir\@set.zip"
    Copy-Item "$romDir\@set.zip" "$romDir\unmarked.zip"
}
foreach ($sys in 'arcade','fba','mame','sms','gg','pcecd','segacd') {
    $romDir = "$root\Roms\$sys"
    New-Item -ItemType Directory $romDir | Out-Null
    if ($sys -eq 'sms') {
        foreach ($name in 'a','b') {
            New-Item -ItemType Directory "$root\$name" | Out-Null
            if ($name -eq "b") {
                New-Item -ItemType Directory "$root\b\sub" | Out-Null
                Copy-Item "$root\loop.sms" "$root\b\sub\same.sms"
            } else { Set-Content "$root\a\same.sms" $name -Encoding ascii }
            Set-Content "$root\$name\ignore.gg" 'ignored' -Encoding ascii
        }
        New-Item -ItemType Directory "$root\ignored" | Out-Null
        Set-Content "$root\ignored\other.gg" "wrong platform" -Encoding ascii
        Compress-Archive "$root\a","$root\b","$root\ignored" "$romDir\@collection.zip"
    } elseif ($sys -eq "gg") {
        Set-Content "$romDir\@broken.zip" "invalid archive" -Encoding ascii
    } elseif ($sys -in 'pcecd','segacd') {
        New-Item -ItemType File "$romDir\one.cue","$romDir\two.chd" | Out-Null
        'one.cue','two.chd' | Set-Content "$romDir\set.m3u" -Encoding ascii
    } else {
        New-Item -ItemType File "$romDir\sf2.zip","$romDir\sf2j.zip","$romDir\@unknown.zip" | Out-Null
    }
}
$previous = $env:LIANGJH_LIBRARY_TEST
try {
    $env:LIANGJH_LIBRARY_TEST = '1'
    $p = Start-Process "$root\LiangJH360.exe" -WorkingDirectory $root -WindowStyle Hidden -PassThru -ArgumentList '--test-library --screenshot folders.png'
    $null = $p.Handle
    if (!$p.WaitForExit(60000)) { $p.Kill(); throw "Library timeout in $root" }
    if ($p.ExitCode -ne 0) { throw "Library test failed in $root" }
    if ((Get-Content "$root\core-test.txt") -notmatch '^core_sega\|Genesis Plus GX\|120\|\d+\|1\|1$') { throw "ZIP core test failed in $root" }
    if (Get-ChildItem "$root\data\zipcache\sms" -File) { throw "Temporary ZIP member retained in $root" }
} finally {
    $env:LIANGJH_LIBRARY_TEST = $previous
}
Write-Output 'PASS filters, ZIP navigation, return, favorites, extraction, playlist grouping'
'd1.cue','d2.cue' | Set-Content "$root\pair.m3u" -Encoding ascii
foreach ($sys in 'segacd','pcecd') {
    & "$PSScriptRoot\test_arcade.ps1" -Platform $sys -Rom "$root\pair.m3u" -InstallDir $InstallDir
}

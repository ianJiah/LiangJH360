param([string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release")
$ErrorActionPreference = 'Stop'
$root = (New-Item -ItemType Directory "$PSScriptRoot\..\build\cartridges-$([guid]::NewGuid())").FullName

# Minimal programs for exercising the Windows runner, not game compatibility tests.
$ngp = New-Object byte[] 524288
[BitConverter]::GetBytes(0x200040).CopyTo($ngp, 0x1c)
$ngp[64] = 0x68  # TLCS-900/H JR true, -2
$ngp[65] = 0xfe
foreach ($ext in 'ngp','ngc','ngpc','npc') {
    if ($ext -ne 'ngp') { $ngp[35] = 0x10 }
    [IO.File]::WriteAllBytes("$root\loop.$ext", $ngp)
    & "$PSScriptRoot\test_arcade.ps1" -Platform ngp -Rom "$root\loop.$ext" -InstallDir $InstallDir -TestCheats:($ext -eq 'ngp')
}

# MIPS program initializes the VI registers and loops with a delay slot.
$rom = New-Object byte[] 4194304
$rom[62] = 69
[Text.Encoding]::ASCII.GetBytes('LJH TEST'.PadRight(20)).CopyTo($rom,32)
$code = '3c08a440 34093202 ad090000 3c090010 ad090004 34090140 ad090008 3409020c ad090018 34090200 ad090030 34090400 ad090034 25290001 1000fffe 00000000'
# Only the header and program words are nonzero.
foreach ($offset in 0,64,4096) {
    $words = if ($offset -eq 0) { '80371240 0000000f 80000400' } else { $code }
    $pos = $offset
    foreach ($word in $words.Split(' ')) {
        $bytes = [BitConverter]::GetBytes([Convert]::ToUInt32($word,16))
        [Array]::Reverse($bytes)
        $bytes.CopyTo($rom,$pos)
        $pos += 4
    }
}
foreach ($ext in 'z64','v64','n64') {
    $output = $rom.Clone()
    $stride = @{z64=1;v64=2;n64=4}[$ext]
    if ($stride -gt 1) {
        foreach ($offset in 0,4096) {
            for ($i=$offset; $i -lt $offset+128; $i+=$stride) {
                [Array]::Reverse($output,$i,$stride)
            }
        }
    }
    [IO.File]::WriteAllBytes("$root\video.$ext", $output)
    & "$PSScriptRoot\test_arcade.ps1" -Platform n64 -Rom "$root\video.$ext" -InstallDir $InstallDir
}

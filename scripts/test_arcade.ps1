param(
    [Parameter(Mandatory=$true)][string]$Rom,
    [string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release",
    [ValidateSet("arcade","ngp","n64")][string]$Platform = "arcade",
    [switch]$TestCheats
)
# Supply a common arcade parent ZIP or an uncompressed NGP/N64 cartridge. Use isolated data, never player slots.
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\core_manifest.ps1"
$table = Get-LiangJHPlatform
$source = Get-Item -LiteralPath $Rom
if ($TestCheats) {
    # Known test RAM for the parent set and the synthetic loop cartridge only.
    if ($Platform -eq 'arcade' -and $source.Name -eq 'snowbros.zip') { $address = 0x103B20 }
    elseif ($Platform -eq 'ngp' -and $source.Name -eq 'loop.ngp') { $address = 0x5100 }
    else { throw 'Use snowbros.zip or the loop.ngp fixture for -TestCheats' }
}
$systems = switch ($Platform) {
    'arcade' { if ($source.Extension -ne '.zip') { throw 'Expected an arcade ZIP' }; 'arcade','fba','mame' }
    'ngp' { if ($source.Extension -notin '.ngp','.ngc','.ngpc','.npc') { throw 'Expected an NGP ROM' }; 'ngp' }
    'n64' { if ($source.Extension -notin '.n64','.z64','.v64') { throw 'Expected an N64 ROM' }; 'n64' }
}
$test = if ($Platform -eq 'arcade') { 'arcade-test' } else { 'core-test' }
$root = (New-Item -ItemType Directory -Path "$PSScriptRoot\..\build\$Platform-$([guid]::NewGuid())").FullName
$names = @{arcade='FinalBurn Neo'; fba='FB Alpha'; mame='MAME 2003-Plus'; ngp='Beetle NeoPop'; n64='xbox64'}
$previous = $env:LIANGJH_NO_RELAUNCH
$previousCheatTest = $env:LIANGJH_CHEAT_TEST
try {
    $env:LIANGJH_NO_RELAUNCH = '1'
    $env:LIANGJH_CHEAT_TEST = if ($TestCheats) { '1' } else { $null }
    foreach ($sys in $systems) {
        $dir = Join-Path $root $sys
        $romDir = "$dir\Roms\$sys"
        New-Item -Type Directory $romDir,"$dir\assets","$dir\system","$dir\data" | Out-Null
        Copy-Item -LiteralPath $source.FullName -Destination $romDir
        if ($TestCheats) {
            $cheats = New-Item -ItemType Directory "$dir\data\cheats\core_$sys"
            $values = 'D3','72','AB','64','C5','36','E7','58'
            $writes = for ($i = 0; $i -lt $values.Count; $i++) {
                '0:{0:X}:{1}' -f ($address + $i), $values[$i]
            }
            @('cheat0_enable = true', ('cheat0_code = "' + ($writes -join '+') + '"'),
              'cheat1_code = "0:FFFFFFFF:FF"', 'cheat2_code = "invalid"') |
                Set-Content -Encoding ascii -LiteralPath "$($cheats.FullName)\$($source.BaseName).cht"
        }
        Copy-Item "$InstallDir\core_$sys.exe","$InstallDir\*.dll" $dir
        foreach ($sub in 'fonts','i18n','db','extra','shaders') {
            Copy-Item "$InstallDir\assets\$sub" "$dir\assets" -Recurse
        }
        # Match the packed LaunchContext from include/liangjh/launch_context.h.
        $ctx = New-Object byte[] 512
        [BitConverter]::GetBytes(0x4c4a3336).CopyTo($ctx,0)
        $ctx[4] = 1
        $romPath = "$romDir\$($source.Name)"
        if ($romPath.Length -ge 260 -or $romPath -match '[^\x00-\x7F]') { throw 'Use a short ASCII path' }
        [Text.Encoding]::ASCII.GetBytes($romPath).CopyTo($ctx,8)
        [Text.Encoding]::ASCII.GetBytes('zh_CN').CopyTo($ctx,268)
        $ctx[278] = 255
        $ctx[280] = ($table | Where-Object { $_.Name -eq $sys }).Category
        [IO.File]::WriteAllBytes("$dir\test.bin",$ctx)
        $process = Start-Process "$dir\core_$sys.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList "--launch-context test.bin --$test"
        $null = $process.Handle  # Keep ExitCode available after WaitForExit on Windows PowerShell.
        if (!$process.WaitForExit(45000)) { $process.Kill(); throw "$sys timeout" }
        $result = [IO.File]::ReadAllBytes("$dir\test.bin")
        if (!(Test-Path "$dir\$test.txt")) {
            throw "$sys did not complete 120 frames (exit $($process.ExitCode), mode $($result[4])). Check the ROM set and dependencies in $dir."
        }
        $report = (Get-Content "$dir\$test.txt" -Raw).Trim()
        $expected = [regex]::Escape("core_$sys|$($names[$sys])|120|")
        if ((Test-Path "$dir\crash.log") -or $process.ExitCode -ne 0 -or $result[4] -ne 2 -or $result[280] -ne $ctx[280] -or
            $report -notmatch "^$expected[1-9]\d*\|1\|1$" -or
            !(Test-Path "$dir\data\states\core_$sys") -or !(Test-Path "$dir\data\saves\core_$sys")) {
            throw "$sys test failed in $dir ($report)"
        }
        if ($TestCheats) {
            if (!(Test-Path "$dir\cheat-test.txt") -or (Get-Content "$dir\cheat-test.txt") -ne 'PASS') {
                throw "$sys cheat activation or reset failed in $dir"
            }
            Write-Output "PASS $sys cheat activation and reset"
        }
        Write-Output "PASS $report"
    }
} finally {
    $env:LIANGJH_NO_RELAUNCH = $previous
    $env:LIANGJH_CHEAT_TEST = $previousCheatTest
}

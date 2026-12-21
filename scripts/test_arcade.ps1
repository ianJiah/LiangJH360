param(
    [Parameter(Mandatory=$true)][string]$Rom,
    [string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release"
)
# Supply a parent ZIP compatible with all three cores. Use isolated data, never player slots.
$ErrorActionPreference = 'Stop'
$source = Get-Item -LiteralPath $Rom
if ($source.Extension -ne '.zip') { throw 'Expected an arcade ZIP' }
$root = (New-Item -ItemType Directory -Path "$PSScriptRoot\..\build\arcade-$([guid]::NewGuid())").FullName
$names = @{arcade='FinalBurn Neo'; fba='FB Alpha'; mame='MAME 2003-Plus'}
$previous = $env:LIANGJH_NO_RELAUNCH
try {
    $env:LIANGJH_NO_RELAUNCH = '1'
    foreach ($sys in 'arcade','fba','mame') {
        $dir = Join-Path $root $sys
        $romDir = "$dir\Roms\$sys"
        New-Item -Type Directory $romDir,"$dir\assets","$dir\system","$dir\data" | Out-Null
        Copy-Item -LiteralPath $source.FullName -Destination $romDir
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
        $ctx[280] = @{arcade=4;fba=5;mame=6}[$sys]
        [IO.File]::WriteAllBytes("$dir\test.bin",$ctx)
        $process = Start-Process "$dir\core_$sys.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList '--launch-context test.bin --arcade-test'
        if (!$process.WaitForExit(45000)) { $process.Kill(); throw "$sys timeout" }
        $result = [IO.File]::ReadAllBytes("$dir\test.bin")
        if (!(Test-Path "$dir\arcade-test.txt")) {
            throw "$sys did not complete 120 frames (exit $($process.ExitCode), mode $($result[4])). Check the ROM set and dependencies in $dir."
        }
        $report = (Get-Content "$dir\arcade-test.txt" -Raw).Trim()
        $expected = [regex]::Escape("core_$sys|$($names[$sys])|120|")
        if ($process.ExitCode -ne 0 -or $result[4] -ne 2 -or $result[280] -ne $ctx[280] -or
            $report -notmatch "^$expected[1-9]\d*\|1\|1$" -or
            !(Test-Path "$dir\data\states\core_$sys") -or !(Test-Path "$dir\data\saves\core_$sys")) {
            throw "$sys test failed in $dir ($report)"
        }
        Write-Output "PASS $report"
    }
} finally {
    $env:LIANGJH_NO_RELAUNCH = $previous
}

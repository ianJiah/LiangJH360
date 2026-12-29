param(
    [Parameter(Mandatory=$true)][string[]]$Rom,
    [string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release",
    [string]$Runner = "$InstallDir\core_nes.exe",
    [switch]$AlsoZip,
    [switch]$ExpectLoadFailure
)
# No player data or external BIOS. A new process and unique save key per case.
$ErrorActionPreference = 'Stop'
$dir = (New-Item -ItemType Directory "$PSScriptRoot\..\build\nes-$([guid]::NewGuid().ToString('N'))").FullName
New-Item -ItemType Directory "$dir\Roms\nes","$dir\assets","$dir\system","$dir\data","$dir\tmp" | Out-Null
Copy-Item -LiteralPath $Runner -Destination "$dir\core_nes.exe"
Copy-Item "$InstallDir\*.dll" $dir
foreach ($sub in 'fonts','i18n','db','extra','shaders') {
    Copy-Item "$InstallDir\assets\$sub" "$dir\assets" -Recurse
}
$previous = $env:LIANGJH_NO_RELAUNCH
$case = 0
try {
    $env:LIANGJH_NO_RELAUNCH = '1'
    foreach ($path in $Rom) {
        $source = Get-Item -LiteralPath $path
        if ($source.Extension -notin '.nes','.zip') { throw 'Expected an NES or ZIP file' }
        $formats = @($source.Extension)
        if ($AlsoZip -and $source.Extension -eq '.nes') { $formats += '.zip' }
        foreach ($ext in $formats) {
            $case++
            $target = "$dir\Roms\nes\game$case$ext"
            if ($target.Length -ge 260 -or $target -match '[^\x00-\x7f]') { throw 'Use a short ASCII test directory' }
            if ($ext -eq $source.Extension) { Copy-Item -LiteralPath $source.FullName -Destination $target }
            else { Compress-Archive -LiteralPath $source.FullName -DestinationPath $target }
            $ctx = New-Object byte[] 512
            [BitConverter]::GetBytes(0x4c4a3336).CopyTo($ctx,0)
            $ctx[4] = 1
            [Text.Encoding]::ASCII.GetBytes($target).CopyTo($ctx,8)
            [Text.Encoding]::ASCII.GetBytes('zh_CN').CopyTo($ctx,268)
            $ctx[278] = 255
            [IO.File]::WriteAllBytes("$dir\test.bin",$ctx)
            $p = Start-Process "$dir\core_nes.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList '--launch-context test.bin --core-test'
            $null = $p.Handle  # Keep ExitCode available after WaitForExit on Windows PowerShell.
            if (!$p.WaitForExit(45000)) { $p.Kill(); throw "Timeout $target" }
            $mode = [IO.File]::ReadAllBytes("$dir\test.bin")[4]
            if ($p.ExitCode -ne 0 -or $mode -ne 2 -or (Test-Path "$dir\crash.log")) { throw "Core fault $target" }
            if ($ExpectLoadFailure) {
                if ((Test-Path "$dir\core-test.txt") -or (Test-Path "$dir\nes-video.txt")) { throw "Unexpected load $target" }
            } else {
                $result = (Get-Content "$dir\core-test.txt" -Raw).Trim()
                $video = (Get-Content "$dir\nes-video.txt" -Raw).Trim()
                if ($result -notmatch '^core_nes\|Nestopia\|(\d+)\|[1-9]\d*\|1\|1$' -or
                    [int]$Matches[1] -lt 360 -or $video -notmatch '^\d+\|[1-9]\d*\|0$') {
                    throw "FC video, CPU or save failure $target ($result, $video)"
                }
                Rename-Item "$dir\core-test.txt" "core-$case.txt"
                Rename-Item "$dir\nes-video.txt" "video-$case.txt"
            }
            Remove-Item -LiteralPath $target
            Write-Output "PASS $($source.Name) $ext $video"
        }
    }
} finally {
    $env:LIANGJH_NO_RELAUNCH = $previous
}

param(
    [string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release",
    [ValidateRange(128,50000)][int]$Games = 2000,
    [switch]$Stress
)
# Synthetic library only. Never open the player's ROMs or use their save slots.
$ErrorActionPreference = 'Stop'
$dir = (New-Item -ItemType Directory "$PSScriptRoot\..\build\covers-$([guid]::NewGuid().ToString('N').Substring(0,8))").FullName
Write-Output $dir
$covers = "$dir\assets\covers\nes"
New-Item -ItemType Directory "$dir\Roms\nes",$covers | Out-Null
Copy-Item "$InstallDir\LiangJH360.exe","$InstallDir\*.dll" $dir
foreach ($sub in 'fonts','db','i18n','ui','shaders') {
    Copy-Item "$PSScriptRoot\..\assets\$sub" "$dir\assets" -Recurse
}
$art = @(Get-ChildItem "$dir\assets\ui\platform_*.png" -File)
for ($i = 0; $i -lt $Games; $i++) {
    $name = 'cart{0:00000}' -f $i
    [IO.File]::WriteAllBytes("$dir\Roms\nes\$name.nes", [byte[]]@())
    [IO.File]::Copy($art[$i % $art.Count].FullName, "$covers\$name.png")
}
# An empty DDS fails during read. A malformed one fails later during texture creation.
[IO.File]::WriteAllBytes("$covers\cart00000.dds", [byte[]]@())
[IO.File]::WriteAllText("$covers\cart00001.dds", "invalid DDS")
function Invoke-CoverTest([string]$Name, [int]$Frames, [string]$Options) {
    $log = "$dir\$Name.log"
    $p = Start-Process "$dir\LiangJH360.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput $log -ArgumentList "--frames $Frames --no-input --category 0 --stats --dump-cache $Options"
    $null = $p.Handle
    if (!$p.WaitForExit(120000)) { $p.Kill(); throw "Timeout $Name" }
    $output = Get-Content -LiteralPath $log -Raw
    Write-Output $Name
    $output -split '\r?\n' | Where-Object { $_ -match '^\[(render|stats|covers|dump-cache)\]' }
    if ($p.ExitCode -ne 0 -or $output -notmatch 'bound=8 pending=0 ' -or
        $output -notmatch 'entries=(\d+) ' -or [int]$Matches[1] -gt 64) { throw "Cover failure in $log" }
    if ($Options -match '--async-covers' -and
        ($output -notmatch 'async=1 .*ready_peak=[1-4] uploads_peak=[1-3] ' -or
         $output -notmatch 'retries=[1-9]')) { throw "Queue or DDS fallback failure in $log" }
    if ($Name -eq 'idle' -and ($output -notmatch 'draws=(\d+) ' -or [int]$Matches[1] -ge ($Frames / 2))) {
        throw "Idle redraws in $log"
    }
    if ($Name -eq 'evict' -and ($output -notmatch 'entries=64 ' -or $output -notmatch 'released=[1-9]')) {
        throw "Did not exercise eviction in $log"
    }
}
Invoke-CoverTest sync 3 '--screenshot sync.png'
Invoke-CoverTest idle 120 '--async-covers --test-idle --screenshot idle.png'
if ((Get-FileHash "$dir\sync.png").Hash -ne (Get-FileHash "$dir\idle.png").Hash) {
    throw "Async and synchronous screenshots differ in $dir"
}
Invoke-CoverTest evict 340 '--async-covers --sweep-pages 13 --sweep-hold 12 --test-idle'
Invoke-CoverTest rapid 140 '--async-covers --sweep-pages 16 --sweep-hold 2 --test-idle --shape-backend=hlsl'
if ($Stress) {
    if ($Games -lt 4008) { throw 'Use -Games 4008 or more for 1000 page changes' }
    Invoke-CoverTest stress 1120 '--async-covers --sweep-pages 501 --sweep-hold 1 --test-idle'
}

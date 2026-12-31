param(
    [string]$InstallDir = "$PSScriptRoot\..\build\bin\Win32\Release",
    [ValidateRange(2,1200)][int]$Frames = 120
)
$ErrorActionPreference = 'Stop'
$dir = (New-Item -ItemType Directory "$PSScriptRoot\..\build\wall-$([guid]::NewGuid().ToString('N'))").FullName
Copy-Item "$InstallDir\LiangJH360.exe","$InstallDir\*.dll" $dir
New-Item -ItemType Directory "$dir\assets\covers\nes","$dir\Roms\nes","$dir\data\states\core_nes" | Out-Null
foreach ($sub in 'fonts','db','i18n','ui','shaders') {
    Copy-Item "$PSScriptRoot\..\assets\$sub" "$dir\assets" -Recurse
}
# The scanner only needs filenames. Never launch these dummy files.
foreach ($i in 1..16) { New-Item -ItemType File ("$dir\Roms\nes\card{0:00}.nes" -f $i) | Out-Null }
function Test-WallCase([string]$Label, [int]$ExpectedTextures, [int]$ExpectedSaves, [string]$Extra) {
    $log = "$dir\$Label.log"
    $p = Start-Process "$dir\LiangJH360.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput $log -ArgumentList "--frames $Frames --category 0 --no-input --stats --dump-cache --shape-stats $Extra"
    $null = $p.Handle  # Keep ExitCode available after WaitForExit on Windows PowerShell.
    if (!$p.WaitForExit(45000)) { $p.Kill(); throw "Timeout $Label" }
    $output = Get-Content -LiteralPath $log
    $output | Where-Object { $_ -match '^\[(wall|stats|dump-cache)\]' -or $_ -match "^\[shape-stats\] frame=$($Frames-1) " }
    $misses = if ($Label -eq 'pages') { 16 } else { 8 }
    if (!($output -match "miss=$misses ")) { throw "Repeated cover probes, see $log" }
    if ($p.ExitCode -ne 0 -or !($output -match "placeholders=$ExpectedTextures scans=1 probes=0 saves=$ExpectedSaves")) {
        throw "$Label failed, see $log"
    }
}
Write-Output $dir
Test-WallCase missing 2 0 '--screenshot missing.png'
$sidebar = Start-Process "$dir\LiangJH360.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -Wait -ArgumentList '--test-sidebar --screenshot sidebar.png'
if ($sidebar.ExitCode -ne 0) { throw "Sidebar input test failed in $dir" }
foreach ($i in 1..8) {
    Copy-Item "$dir\assets\ui\platform_nes.png" ("$dir\assets\covers\nes\card{0:00}.png" -f $i)
    if ($i -eq 4) { Test-WallCase half 2 0 '' }
}
Test-WallCase full 0 0 ''
foreach ($name in 'CARD01.STATE','card02.state1','card03.state2','card04.state.png','card05.state3','card06.STATE9','card07.state10','card08.state0') {
    New-Item -ItemType File "$dir\data\states\core_nes\$name" | Out-Null
}
Test-WallCase slots 0 5 ''
Test-WallCase pages 2 $(if ($Frames % 2) { 5 } else { 0 }) '--cycle-pages'

# Verify the platform table against the compiled scanner, including mixed-case extensions.
. "$PSScriptRoot\core_manifest.ps1"
$table = Get-LiangJHPlatform
$expected = @()
foreach ($platform in $table) {
    $romDir = "$dir\Roms\$($platform.Name)"
    [IO.Directory]::CreateDirectory($romDir) | Out-Null
    foreach ($extension in $platform.Extensions) {
        $base = 'probe_' + $extension.Substring(1)
        $file = $base + $extension.ToUpperInvariant()
        New-Item -ItemType File -Path "$romDir\$file" | Out-Null
        $expected += "$($platform.Name)/$base"
    }
    New-Item -ItemType File "$romDir\probe_invalid.binbad" | Out-Null
}
$log = "$dir\scanner.log"
$p = Start-Process "$dir\LiangJH360.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput $log -ArgumentList '--dump-roms'
$null = $p.Handle  # Keep ExitCode available after WaitForExit on Windows PowerShell.
if (!$p.WaitForExit(30000)) { $p.Kill(); throw 'Scanner timeout' }
$actual = foreach ($line in Get-Content $log) {
    if ($line -match '^SYSTEM=(\w+) PATH=.* SHORT=(probe_\w+) ') { "$($Matches[1])/$($Matches[2])" }
}
if ($p.ExitCode -ne 0 -or (Compare-Object $expected $actual)) { throw "Scanner mismatch, see $log" }
Write-Output "PASS $($table.Count) platforms, $($expected.Count) extension cases"

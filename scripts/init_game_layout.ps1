param(
    [Parameter(Mandatory=$true)][string]$InstallDir,
    [switch]$ReleasePackage
)
$ErrorActionPreference = 'Stop'
$template = Join-Path $PSScriptRoot 'games.example.txt'
$name = if ($ReleasePackage) { 'games.example.txt' } else { 'games.txt' }
foreach ($platform in 'nes','md','gb','gbc','gba','snes','arcade','fba','mame','psx','ngp','n64') {
    $romDir = Join-Path $InstallDir "Roms\$platform"
    [IO.Directory]::CreateDirectory($romDir) | Out-Null
    [IO.Directory]::CreateDirectory((Join-Path $InstallDir "assets\covers\$platform")) | Out-Null
    $file = Join-Path $romDir $name
    if (-not [IO.File]::Exists($file)) {
        [IO.File]::Copy($template, $file, $false)
    }
}
foreach ($entry in @{
    'system' = 'Place optional BIOS files here. For arcade games use the BIOS set required by your core.'
    'data\cheats' = 'Place RetroArch .cht files under <core_key>\<rom_short_name>.cht.'
}.GetEnumerator()) {
    $dir = Join-Path $InstallDir $entry.Key
    [IO.Directory]::CreateDirectory($dir) | Out-Null
    $readme = Join-Path $dir 'README.txt'
    if (![IO.File]::Exists($readme)) {
        [IO.File]::WriteAllText($readme, $entry.Value)
    }
}

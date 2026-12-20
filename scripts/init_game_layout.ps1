param(
    [Parameter(Mandatory=$true)][string]$InstallDir,
    [switch]$ReleasePackage
)
$ErrorActionPreference = 'Stop'
$template = Join-Path $PSScriptRoot 'games.example.txt'
$name = if ($ReleasePackage) { 'games.example.txt' } else { 'games.txt' }
foreach ($platform in 'nes','md','gb','gbc','gba','snes','arcade','psx') {
    $romDir = Join-Path $InstallDir "Roms\$platform"
    [IO.Directory]::CreateDirectory($romDir) | Out-Null
    [IO.Directory]::CreateDirectory((Join-Path $InstallDir "assets\covers\$platform")) | Out-Null
    $file = Join-Path $romDir $name
    if (-not [IO.File]::Exists($file)) {
        [IO.File]::Copy($template, $file, $false)
    }
}

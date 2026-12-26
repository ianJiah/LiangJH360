param(
    [string]$Path = "$PSScriptRoot\..\build\bin\Xbox360\Release\data\cheats",
    [switch]$Backup,
    [switch]$OverwriteZh
)
$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot '..\build\release\Organizer\LiangJH360-Organizer.exe'
if (!(Test-Path -LiteralPath $exe)) {
    & (Join-Path $PSScriptRoot 'organizer\build.ps1')
}
$argsList = @('--translate-cheats', $Path)
if ($Backup) { $argsList += '--backup' }
if ($OverwriteZh) { $argsList += '--overwrite-zh' }
& $exe @argsList | Out-Host
if ($LASTEXITCODE -ne 0) {
    throw "Cheat translation failed with exit code $LASTEXITCODE"
}

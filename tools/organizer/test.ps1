param([switch]$Preview)
$ErrorActionPreference='Stop'
$exe=Join-Path $PSScriptRoot '..\..\build\release\Organizer\LiangJH360-Organizer.exe'
if($Preview){$exe=Join-Path $PSScriptRoot '..\..\build\release\Organizer-Preview\LiangJH360-Organizer.exe'}
$dir=Join-Path (Resolve-Path "$PSScriptRoot\..\..\build").Path ("import-"+[guid]::NewGuid())
$s=Join-Path $dir '来源'
$d=Join-Path $dir '目标'
New-Item -ItemType Directory $s | Out-Null
function Import-Fixture($platform,$expected=0){
    & $exe --import $platform $s $d | Out-Host
    if($LASTEXITCODE -ne $expected){throw "$platform exit $LASTEXITCODE"}
}
Add-Type -AssemblyName System.Drawing
$img=[Drawing.Bitmap]::new(320,200)
$img.Save("$s\魂斗罗.jpg",[Drawing.Imaging.ImageFormat]::Jpeg)
$img.Dispose()
Set-Content "$s\魂斗罗.zip" 'fixture'
Import-Fixture nes
$mapping=Get-Content "$d\Roms\nes\games.txt" -Encoding UTF8
if($mapping -notmatch '^nes_[0-9a-f]{16}=魂斗罗$'){throw 'title'}
$key=$mapping.Split('=')[0]
$pic=[Drawing.Image]::FromFile("$d\assets\covers\nes\$key.png")
if($pic.Width -ne 256 -or $pic.Height -ne 256){throw 'cover'}
$pic.Dispose()
Set-Content "$d\Roms\nes\games.txt" "$key=自定义" -Encoding utf8
Import-Fixture nes
if((Get-Content "$d\Roms\nes\games.txt" -Encoding UTF8) -ne "$key=自定义"){throw 'overwrite'}
Set-Content "$s\新游戏.nes" 'another'
Import-Fixture nes
if((Get-Content "$d\Roms\nes\games.txt.bak" -Encoding UTF8) -ne "$key=自定义"){throw 'backup'}
$updated=Get-Content "$d\Roms\nes\games.txt" -Encoding UTF8
if($updated.Count -ne 2 -or $updated[0] -ne "$key=自定义" -or $updated[1] -notmatch '=新游戏$'){throw 'merge'}
Set-Content "$s\怒之铁拳.md" 'md'
Import-Fixture md
if(!(Select-String "$d\Roms\md\games.txt" -Pattern '=怒之铁拳$')){throw 'md'}
Set-Content "$s\第一轨.bin" 'bin'
Set-Content "$s\光盘.cue" 'FILE "第一轨.bin" BINARY' -Encoding UTF8
Set-Content "$s\合集.m3u" '光盘.cue' -Encoding UTF8
Import-Fixture psx
$ps="$d\Roms\psx"
$cue=Get-Content "$ps\*.m3u" -Encoding UTF8
$track=(Get-Content "$ps\$cue" -Encoding UTF8).Split('"')[1]
if(!(Test-Path "$ps\$track") -or (Get-Content "$ps\games.txt" -Encoding utf8) -notmatch '=合集$'){throw 'disc'}
Set-Content "$s\残缺.cue" 'FILE "missing.bin" BINARY'
Import-Fixture psx 1
Set-Content "$s\kof97.zip" 'archive'
foreach($platform in 'arcade','fba','mame'){
    Import-Fixture $platform 1
    $target="$d\Roms\$platform"
    if(!(Test-Path "$target\kof97.zip") -or (Test-Path "$target\魂斗罗.zip")){throw $platform}
    if(Test-Path "$target\games.txt"){throw "unexpected title $platform"}
}
# Incremental import into a library created before the organizer existed.
$s=Join-Path $dir 'batch'
$d=Join-Path $dir 'library'
$lib=Join-Path $d 'Roms/nes'
New-Item -ItemType Directory $s,$lib | Out-Null
1..100 | ForEach-Object { Set-Content "$lib/old$_.nes" "rom-$_" }
1..100 | ForEach-Object { "old$_=玩家标题$_" } | Set-Content "$lib/games.txt" -Encoding UTF8
Copy-Item "$lib/old1.nes" "$s/旧版.nes"
1..5 | ForEach-Object { Set-Content "$s/新增$_.nes" "new-$_" }
Import-Fixture nes
Import-Fixture nes
$lines=Get-Content "$lib/games.txt" -Encoding UTF8
if($lines.Count -ne 105 -or $lines[0] -ne 'old1=玩家标题1' -or
   @(Get-ChildItem "$lib/*.nes").Count -ne 105){throw 'legacy dedup'}
Set-Content "$s/旧版.nes" 'different edition'
Import-Fixture nes
if(@(Get-ChildItem "$lib/*.nes").Count -ne 106 -or (Get-Content "$lib/old1.nes") -ne 'rom-1'){throw 'edition'}
$s=Join-Path $dir 'cartridges'
New-Item -ItemType Directory $s | Out-Null
foreach($ext in 'ngp','ngpc','npc','ngc','n64','z64','v64','zip'){
    Set-Content "$s/测试-$ext.$ext" "rom-$ext"
}
foreach($platform in 'ngp','n64'){
    Import-Fixture $platform
    Import-Fixture $platform
    $files=Get-ChildItem "$d/Roms/$platform" -File | Where-Object Name -ne games.txt
    $expected=if($platform -eq 'ngp') {'.ngp','.ngpc','.ngc','.npc'} else {'.n64','.z64','.v64'}
    if(Compare-Object $expected $files.Extension){throw "$platform formats or dedup"}
}
'PASS'

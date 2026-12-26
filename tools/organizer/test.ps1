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
# --- Cheat import tests (sidecar, GBK->UTF8, batch matching, handler=2, MAME dat) ---
$cs = Join-Path $dir 'cheats_src'
$cd = Join-Path $dir 'cheats_dst'
New-Item -ItemType Directory "$cs\rom_in", "$cs\pack\Nintendo - Nintendo Entertainment System", "$cd\Roms\nes", "$cd\Roms\mame", "$cd\assets\db" | Out-Null
# 1. Sidecar .cht auto-import with GBK encoding during --import nes
Set-Content "$cs\rom_in\魂斗罗.nes" 'contra-rom'
$gbk = [Text.Encoding]::GetEncoding(936)
[IO.File]::WriteAllBytes("$cs\rom_in\魂斗罗.cht", $gbk.GetBytes("cheats = 1`r`ncheat0_desc = `"无限生命`"`r`ncheat0_code = `"SXIOPO`"`r`n"))
& $exe --import nes "$cs\rom_in" $cd | Out-Host
if($LASTEXITCODE -ne 0){throw "sidecar import exit $LASTEXITCODE"}
$sideKey = ((Get-Content "$cd\Roms\nes\games.txt" -Encoding UTF8) | Select-Object -First 1).Split('=')[0]
$sideCht = "$cd\data\cheats\core_nes\$sideKey.cht"
if(!(Test-Path $sideCht)){throw "missing sidecar cht $sideCht"}
$sideBytes = [IO.File]::ReadAllBytes($sideCht)
if($sideBytes.Length -ge 3 -and $sideBytes[0] -eq 0xEF -and $sideBytes[1] -eq 0xBB -and $sideBytes[2] -eq 0xBF){throw "BOM found in imported cht"}
if((Get-Content $sideCht -Encoding UTF8 -Raw) -notmatch '无限生命'){throw "GBK->UTF8 desc failed"}

# 2. Standalone --import-cheats all (exact, games.txt zh, games_index.dat en + variant priority, handler=2, .bak)
Set-Content "$cd\Roms\nes\battle_city.nes" 'bc'
Set-Content "$cd\Roms\nes\adventure_island.nes" 'ai'
Set-Content "$cd\Roms\nes\games.txt" "$sideKey=魂斗罗`r`n" -Encoding UTF8
Set-Content "$cd\assets\db\games_index.dat" "# crc32,short_name,title_zh,title_en`r`n4231698798,adventure_island,冒险岛,Adventure Island`r`n" -Encoding UTF8
Set-Content "$cs\pack\battle_city.cht" "cheats = 1`r`ncheat0_desc = `"无敌`"`r`ncheat0_handler = `"2`"`r`ncheat0_address = `"100`"`r`ncheat0_value = `"99`"`r`ncheat0_memory_search_size = `"3`"`r`n" -Encoding UTF8
Set-Content "$cs\pack\魂斗罗.cht" "cheats = 1`r`ncheat0_desc = `"新版无限命`"`r`ncheat0_code = `"SXIOPO+GXABCD`"`r`n" -Encoding UTF8
Set-Content "$cs\pack\Nintendo - Nintendo Entertainment System\Adventure Island (USA) (Game Buster).cht" "cheats = 1`r`ncheat0_desc = `"Bad`"`r`ncheat0_code = `"BAD`"`r`n" -Encoding UTF8
Set-Content "$cs\pack\Nintendo - Nintendo Entertainment System\Adventure Island (USA) (Game Genie).cht" "cheats = 1`r`ncheat0_desc = `"Infinite Lives`"`r`ncheat0_code = `"SLAAXX`"`r`n" -Encoding UTF8
Set-Content "$cs\pack\Nintendo - Nintendo Entertainment System\Adventure Island (USA) (Action Replay).cht" "cheats = 1`r`ncheat0_desc = `"AR Lives`"`r`ncheat0_code = `"00100009`"`r`n" -Encoding UTF8
& $exe --import-cheats all "$cs\pack" $cd | Out-Host
if($LASTEXITCODE -ne 0){throw "import-cheats exit $LASTEXITCODE"}
if((Get-Content "$cd\data\cheats\core_nes\battle_city.cht" -Encoding UTF8 -Raw) -notmatch 'cheat0_handler = "2"'){throw "handler=2 lost"}
if(!(Test-Path "$sideCht.bak")){throw "missing cheat .bak backup"}
if((Get-Content $sideCht -Encoding UTF8 -Raw) -notmatch '新版无限命'){throw "zh title cheat update failed"}
if((Get-Content "$cd\data\cheats\core_nes\adventure_island.cht" -Encoding UTF8 -Raw) -notmatch 'SLAAXX'){throw "variant preference or index match failed"}

# 3. MAME cheat.dat batch matching (only installed Roms\mame\*.zip, decimal CPU -> hex, mixed group skipped)
Set-Content "$cd\Roms\mame\snowbros.zip" 'sb'
Set-Content "$cs\cheat.dat" "snowbros:0:100195:09:000:Infinite Credits`r`nsnowbros:10:001234:05:000:Hex CPU`r`nsnowbros:0:101591:0A:000:Mixed Bad`r`nsnowbros:0:101592:01:600:`r`nothergame:0:001000:01:000:Skip Me`r`n" -Encoding UTF8
& $exe --import-cheats mame "$cs\cheat.dat" $cd | Out-Host
if($LASTEXITCODE -ne 0){throw "mame dat import exit $LASTEXITCODE"}
$sbCht = Get-Content "$cd\data\cheats\core_mame\snowbros.cht" -Encoding UTF8 -Raw
if($sbCht -notmatch '0:100195:09' -or $sbCht -notmatch 'A:001234:05' -or $sbCht -match 'Mixed Bad'){throw "mame dat conversion mismatch: $sbCht"}
if($sbCht -notmatch '无限投币'){throw "mame dat Chinese translation failed: $sbCht"}
if(Test-Path "$cd\data\cheats\core_mame\othergame.cht"){throw "uninstalled game should not be exported"}

# 4. GB/GBC isolation + Chinese cheat translation + --no-translate + --translate-cheats
New-Item -ItemType Directory "$cd\Roms\gb", "$cd\Roms\gbc", "$cs\trans_in" | Out-Null
Set-Content "$cd\Roms\gb\tetris.gb" 'gb-rom'
Set-Content "$cd\Roms\gbc\tetris.gbc" 'gbc-rom'
$rawEn = "cheats = 6`r`ncheat0_desc = `"Infinite Lives PL1`"`r`ncheat0_code = `"0101:09`"`r`ncheat1_desc = `"Infinite &amp; Max HP`"`r`ncheat1_code = `"0102:99`"`r`ncheat2_desc = `"Enable Code (Must Be On)`"`r`ncheat2_code = `"0103:01`"`r`ncheat3_desc = `"Sound Test - 12`"`r`ncheat3_code = `"0104:0C`"`r`ncheat4_desc = `"Select Region - USA`"`r`ncheat4_code = `"0105:00`"`r`ncheat5_desc = `"已有中文描述`"`r`ncheat5_code = `"0106:01`"`r`n"
New-Item -ItemType Directory "$cs\gb_in\gb", "$cs\gb_in\gbc" | Out-Null
Set-Content "$cs\gb_in\gb\tetris.cht" $rawEn -Encoding UTF8
Set-Content "$cs\gb_in\gbc\tetris.cht" $rawEn -Encoding UTF8
& $exe --import-cheats gb "$cs\gb_in\gb" $cd | Out-Host
if($LASTEXITCODE -ne 0){throw "gb cheat import exit $LASTEXITCODE"}
& $exe --import-cheats gbc "$cs\gb_in\gbc" $cd --no-translate | Out-Host
if($LASTEXITCODE -ne 0){throw "gbc cheat import exit $LASTEXITCODE"}
$gbChtPath = "$cd\data\cheats\gb\tetris.cht"
$gbcChtPath = "$cd\data\cheats\gbc\tetris.cht"
if(!(Test-Path $gbChtPath) -or !(Test-Path $gbcChtPath)){throw "gb/gbc cheat path not isolated"}
if(Test-Path "$cd\data\cheats\core_gba\tetris.cht"){throw "gb/gbc cheat should not write to core_gba"}
$gbCht = Get-Content $gbChtPath -Encoding UTF8 -Raw
foreach($want in '玩家1 无限生命','无限且最大 HP','必开前置码','音效测试 - 12','选择区域 - 美版','已有中文描述'){
    if($gbCht -notmatch [regex]::Escape($want)){throw "missing translated entry '$want' in: $gbCht"}
}
$gbcCht = Get-Content $gbcChtPath -Encoding UTF8 -Raw
if($gbcCht -notmatch 'Infinite Lives PL1' -or $gbcCht -notmatch 'Infinite & Max HP'){throw "--no-translate failed: $gbcCht"}
& $exe --translate-cheats $gbcChtPath | Out-Host
if($LASTEXITCODE -ne 0){throw "translate-cheats exit $LASTEXITCODE"}
$gbcAfter = Get-Content $gbcChtPath -Encoding UTF8 -Raw
if($gbcAfter -notmatch '玩家1 无限生命' -or $gbcAfter -notmatch '选择区域 - 美版'){throw "translate-cheats failed: $gbcAfter"}
'PASS'

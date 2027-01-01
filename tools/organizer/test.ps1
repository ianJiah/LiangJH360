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
foreach($platform in 'segacd','pcecd'){
    Import-Fixture $platform
    $target="$d\Roms\$platform"
    $disc=Get-Content "$target\*.m3u" -Encoding UTF8
    $audio=(Get-Content "$target\$disc" -Encoding UTF8).Split('"')[1]
    if(!(Test-Path "$target\$audio")){throw "$platform missing track"}
}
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
Set-Content "$s\@set.zip" 'rom-zip'
foreach($platform in 'sms','gg','sg1000','pce','sgx','ngp','n64'){
    $ext=if($platform -eq 'sg1000'){'sg'}else{$platform}
    if($platform -notin "ngp","n64"){Set-Content "$s\sample.$ext" "cart-$ext"}
    Import-Fixture $platform
    Import-Fixture $platform
    $target="$d\Roms\$platform"
    if(@(Get-ChildItem "$target\*.$ext").Count -ne 1){throw "$platform cartridge"}
    if(@(Get-ChildItem "$target\@*.zip").Count -ne 1){throw "$platform collection marker"}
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
if($sbCht -notmatch 'cheat0_desc = "Infinite Credits"' -or $sbCht -notmatch 'cheat0_desc_zh = "无限投币"'){throw "mame dat bilingual output failed: $sbCht"}
if(Test-Path "$cd\data\cheats\core_mame\othergame.cht"){throw "uninstalled game should not be exported"}

# 4. GB/GBC isolation + bilingual cheat output (cheatN_desc + cheatN_desc_zh) + --no-translate + --translate-cheats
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
foreach($want in 'cheat0_desc = "Infinite Lives PL1"','cheat0_desc_zh = "玩家1 无限生命"','cheat1_desc = "Infinite & Max HP"','cheat1_desc_zh = "无限且最大 HP"','cheat2_desc_zh = "必开前置码"','cheat3_desc_zh = "音效测试 - 12"','cheat4_desc_zh = "选择区域 - 美版"','cheat5_desc = "已有中文描述"'){
    if($gbCht -notmatch [regex]::Escape($want)){throw "missing bilingual entry '$want' in: $gbCht"}
}
if($gbCht -match 'cheat5_desc_zh'){throw "Chinese-only cheat5_desc should not emit duplicate cheat5_desc_zh: $gbCht"}
$gbcCht = Get-Content $gbcChtPath -Encoding UTF8 -Raw
if($gbcCht -notmatch 'Infinite Lives PL1' -or $gbcCht -notmatch 'Infinite & Max HP' -or $gbcCht -match '_desc_zh'){throw "--no-translate failed: $gbcCht"}
& $exe --translate-cheats $gbcChtPath | Out-Host
if($LASTEXITCODE -ne 0){throw "translate-cheats exit $LASTEXITCODE"}
$gbcAfter = Get-Content $gbcChtPath -Encoding UTF8 -Raw
if($gbcAfter -notmatch 'cheat0_desc = "Infinite Lives PL1"' -or $gbcAfter -notmatch 'cheat0_desc_zh = "玩家1 无限生命"' -or $gbcAfter -notmatch 'cheat4_desc_zh = "选择区域 - 美版"'){throw "translate-cheats bilingual failed: $gbcAfter"}

# Preserve existing manual desc_zh and desc_en on subsequent runs
$keepCht = "$cs\keep_bilingual.cht"
Set-Content $keepCht "cheats = 1`r`ncheat0_desc = `"Infinite Lives PL1`"`r`ncheat0_desc_zh = `"手动精翻无限命`"`r`ncheat0_desc_en = `"Manual English Lives`"`r`ncheat0_code = `"0101:09`"`r`n" -Encoding UTF8
& $exe --translate-cheats $keepCht | Out-Host
if($LASTEXITCODE -ne 0){throw "keep bilingual exit $LASTEXITCODE"}
$keepOut = Get-Content $keepCht -Encoding UTF8 -Raw
if($keepOut -notmatch 'cheat0_desc_zh = "手动精翻无限命"' -or $keepOut -notmatch 'cheat0_desc_en = "Manual English Lives"'){throw "existing bilingual fields not preserved: $keepOut"}

# 5. Expanded dictionary high-frequency entries + proper-noun / word-boundary protection (bilingual)
$regCht = "$cs\regression.cht"
$regText = @"
cheats = 25
cheat0_desc = "Select Fire Element Resistant PL1 - 50%"
cheat0_code = "0101:01"
cheat1_desc = "Select Thunder Element Resistan PL2 - Max"
cheat1_code = "0102:02"
cheat2_desc = "Select Player Size PL1 - Big"
cheat2_code = "0103:03"
cheat3_desc = "Select 1st Item PL1 - 3"
cheat3_code = "0104:04"
cheat4_desc = "Select Starting Lap (Buggy) - 2"
cheat4_code = "0105:05"
cheat5_desc = "Sound Test (Use In Test Mode) - 107"
cheat5_code = "0106:06"
cheat6_desc = "Always Have Power Up"
cheat6_code = "0107:07"
cheat7_desc = "Start on Level 5"
cheat7_code = "0108:08"
cheat8_desc = "Have Maximum STR"
cheat8_code = "0109:09"
cheat9_desc = "Enable Hard Mode"
cheat9_code = "010A:0A"
cheat10_desc = "Never Get Dizzied"
cheat10_code = "010B:0B"
cheat11_desc = "Select Character - Ryu"
cheat11_code = "010C:0C"
cheat12_desc = "Infinite Cutman"
cheat12_code = "010D:0D"
cheat13_desc = "Easy Gerdenheim3"
cheat13_code = "010E:0E"
cheat14_desc = "Start on Round 2 - Riverside"
cheat14_code = "010F:0F"
cheat15_desc = "Infinite Classics"
cheat15_code = "0110:10"
cheat16_desc = "Inventory Modifier Slot 3"
cheat16_code = "0111:11"
cheat17_desc = "Extra Life Every 50 Coins"
cheat17_code = "0112:12"
cheat18_desc = "Timer Starts At 400"
cheat18_code = "0113:13"
cheat19_desc = "Score always set to 0 PL1"
cheat19_code = "0114:14"
cheat20_desc = "Infinite Lives (2-Player Game) PL2"
cheat20_code = "0115:15"
cheat21_desc = "Always Have Helmet PL1"
cheat21_code = "0116:16"
cheat22_desc = "1 Hit Kills Bosses"
cheat22_code = "0117:17"
cheat23_desc = "Enemy Health Mod 5"
cheat23_code = "0118:18"
cheat24_desc = "Rapid Fire - Shot PL1"
cheat24_code = "0119:19"
"@
Set-Content $regCht $regText -Encoding UTF8
& $exe --translate-cheats $regCht --backup | Out-Host
if($LASTEXITCODE -ne 0){throw "regression translate-cheats exit $LASTEXITCODE"}
if(!(Test-Path "$regCht.bak")){throw "missing backup from --translate-cheats --backup"}
$regOut = Get-Content $regCht -Encoding UTF8 -Raw
foreach($want in 'cheat0_desc = "Select Fire Element Resistant PL1 - 50%"','cheat0_desc_zh = "玩家1 选择火元素抗性 - 50%"','cheat1_desc_zh = "玩家2 选择雷元素抗性 - 最大"','cheat2_desc_zh = "玩家1 选择玩家体型 - 大"','cheat3_desc_zh = "玩家1 选择第1道具 - 3"','cheat4_desc_zh = "选择起始圈数(有缺陷) - 2"','cheat5_desc_zh = "音效测试 - 107"','cheat6_desc_zh = "始终拥有强化道具"','cheat7_desc_zh = "从第 5 关开始"','cheat8_desc_zh = "拥有最大力量"','cheat9_desc_zh = "启用困难模式"','cheat10_desc_zh = "永不眩晕"','cheat11_desc = "Select Character - Ryu"','cheat11_desc_zh = "选择角色 - Ryu"','cheat12_desc = "Infinite Cutman"','cheat13_desc = "Easy Gerdenheim3"','cheat14_desc = "Start on Round 2 - Riverside"','cheat15_desc = "Infinite Classics"','cheat16_desc_zh = "背包栏 3 修改"','cheat17_desc_zh = "每 50 硬币加一命"','cheat18_desc_zh = "计时器初始值 400"','cheat19_desc_zh = "玩家1 分数始终为 0"','cheat20_desc_zh = "玩家2 无限生命 (双人模式)"','cheat21_desc_zh = "玩家1 始终拥有头盔"','cheat22_desc_zh = "一击必杀头目"','cheat23_desc_zh = "敌人血量修改 5"','cheat24_desc_zh = "玩家1 自动连发 - 射击"'){
    if($regOut -notmatch [regex]::Escape($want)){throw "regression missing '$want' in: $regOut"}
}
foreach($forbid in 'cheat12_desc_zh','cheat13_desc_zh','cheat14_desc_zh','cheat15_desc_zh'){
    if($regOut -match [regex]::Escape($forbid)){throw "proper noun must not emit '$forbid' in: $regOut"}
}
'PASS'

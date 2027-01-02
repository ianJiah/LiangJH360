<#
.SYNOPSIS
    生成净化后的 LiangJH360 双端发行包目录与 ZIP 归档。
.DESCRIPTION
    从 build\bin\Win32\Release 与 build\bin\Xbox360\Release 导出净化发行包：
    - 剔除调试与运行残留：*.pdb / *.ilk / *.exp / *.lib / regress_*.png / core_out.txt /
      quick_overlay.bmp / menu.tmp / log / logs / data/saves / data/states / shadercache /
      tmp 内容 / liangjh360.cfg / salvia.cfg。
    - pure 模式（默认，合规发布）：不含任何 ROM 与受版权保护封面，仅保留 Roms\{nes,md,gba,snes,arcade,fba,mame,psx,gb,gbc,ngp,n64,sms,gg,sg1000,segacd,pce,sgx,pcecd}
      和对应的封面目录，各平台附带 games.example.txt。
    - full 模式：保留本地已部署 ROM 与封面（仅供个人真机/本地自测）。
    - 自动生成 README_使用与存放说明.txt 并打包为 ZIP。
#>
param(
    [ValidateSet("pure", "full")]
    [string]$Mode = "pure",
    [string]$Version = "v2.3.2",
    [switch]$CheckOnly,
    [switch]$Preview
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\core_manifest.ps1"
$ReleaseRoot = Join-Path $Root "build\release"
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

function Test-ReleaseConsistency([string]$ExpectedVersion) {
    $errors = @()
    $docPrefix = if ($ExpectedVersion.EndsWith("-dev")) { "开发版 " } else { "releases/tag/" }
    $checks = @(
        @{ File = 'src\frontend\poster_wall.cpp';     Pattern = ('LiangJH360 ' + [regex]::Escape($ExpectedVersion)) },
        @{ File = 'scripts\create_release_pkg.ps1';   Pattern = ('\[string\]\$Version\s*=\s*"' + [regex]::Escape($ExpectedVersion) + '"') },
        @{ File = 'tools\package_distro.bat';         Pattern = ('LiangJH360 ' + [regex]::Escape($ExpectedVersion)) },
        @{ File = 'README.md';                        Pattern = ($docPrefix + [regex]::Escape($ExpectedVersion)) },
        @{ File = 'docs\游戏添加教程.md';             Pattern = ($docPrefix + [regex]::Escape($ExpectedVersion)) }
    )
    foreach ($c in $checks) {
        $p = Join-Path $Root $c.File
        if (!(Test-Path -LiteralPath $p)) {
            $errors += "Missing version file: $($c.File)"
            continue
        }
        $txt = [System.IO.File]::ReadAllText($p, [System.Text.Encoding]::UTF8)
        if ($txt -notmatch $c.Pattern) {
            $errors += "Version mismatch in $($c.File): expected $ExpectedVersion"
        }
    }
    $readmeText = [System.IO.File]::ReadAllText((Join-Path $Root 'README.md'), [System.Text.Encoding]::UTF8)
    if ($readmeText -match '八个平台|十个平台|10 核心 / 12 平台') {
        $errors += "README.md contains stale platform count (use '11 核心 / 19 平台')"
    }
    if ($readmeText -match '\(GPL-3\.0\)') {
        $errors += "README.md contains conflicting GPL-3.0 wording (LICENSE is AGPL-3.0)"
    }
    if ($readmeText -notmatch 'AGPL-3\.0') {
        $errors += "README.md missing AGPL-3.0 license statement"
    }
    foreach ($req in @('LICENSE', 'THIRD_PARTY_NOTICES.txt')) {
        if (!(Test-Path -LiteralPath (Join-Path $Root $req))) {
            $errors += "Missing root compliance file: $req"
        }
    }
    if ($errors.Count -gt 0) {
        $msg = "Release consistency check FAILED:`n - " + ($errors -join "`n - ")
        throw $msg
    }
    Write-Output "Release consistency check OK ($ExpectedVersion, 5 files, AGPL-3.0, 11 核心 / 19 平台)."
}

Test-ReleaseConsistency $Version
$releaseCores = @(Get-LiangJHCore)
foreach ($job in $releaseCores) {
    if (!(Test-Path -LiteralPath "$Root\third_party\libretro\$($job.Project)")) { throw "Missing $($job.Project)" }
}
if ($CheckOnly) { exit 0 }
if ($Preview) {
    $ReleaseRoot = Join-Path $Root ("build\preview-" + [guid]::NewGuid().ToString('N').Substring(0,8))
    New-Item -ItemType Directory -Path $ReleaseRoot -ErrorAction Stop | Out-Null
}

$ExcludeFilePatterns = @(
    "*.pdb", "*.ilk", "*.exp", "*.lib", "*.xdb", "*.log",
    "regress_*.png", "core_out.txt", "quick_overlay.bmp", "menu.tmp",
    "liangjh360.cfg", "salvia.cfg", "CoreRunner_NES.*", "rom_crc.cache", "rom_crc.cache.tmp"
)
$ExcludeDirNames = @("log", "logs", "saves", "states", "stats", "shadercache", "tmp", "zipcache")

$ReadmeText = @"
LiangJH360 $Version 使用与目录存放说明
========================================

一、目录结构说明
----------------
1. 主程序与核心（请勿拆分子目录，保持同级根目录放置）
   - Windows 端：LiangJH360.exe、core_nes.exe、core_sega.exe、core_gba.exe、core_snes.exe、core_arcade.exe、core_fba.exe、core_mame.exe、core_psx.exe、core_ngp.exe、core_n64.exe、core_pce.exe 及配套 SDL/图像 DLL
   - Xbox 360 端：default.xex（前端主程序，TitleID: FF4C0360，内嵌图标与标题供 Aurora 识别）、core_nes.xex、core_sega.xex、core_gba.xex、core_snes.xex、core_arcade.xex、core_fba.xex、core_mame.xex、core_psx.xex、core_ngp.xex、core_n64.xex、core_pce.xex
   - Aurora 部署建议：将本目录改名为 LiangJH360 放入 Hdd1:\LiangJH360\（根目录扫描仅显示 default.xex 一项）；如需为 Aurora CoverFlow 展示完整 3D 盒装封面，请使用发行根目录旁附带的 aurora_cover\ 资产通过 Aurora Asset Editor 导入。

2. 游戏 ROM 目录（Roms\）
   - 自定义中文标题时，在游戏所在目录将 games.example.txt 复制为 games.txt（已有则直接编辑），每行写一个映射，如 contra=魂斗罗。建议保存为 UTF-8，重启前端生效。升级时保留 games.txt、游戏、封面和存档。
   - Roms\nes\    ：FC / 红白机游戏（.nes / .zip）
   - Roms\md\     ：世嘉 MD 游戏（.md / .bin / .gen / .smd / .zip）
   - Roms\gb\     ：Game Boy（.gb / .zip）
   - Roms\sms、gg、sg1000 分别使用 .sms、.gg、.sg 或 ZIP。卡带平台均支持 @ 开头的 ZIP 合集，A 进入目录，B 返回上级。街机 ZIP 保持整包加载。
   - Roms\pce、sgx 分别使用 .pce、.sgx。
   - Roms\segacd、pcecd 支持 CUE、CHD、M3U。system 目录放入对应地区的 bios_CD_J.bin、bios_CD_U.bin 或 bios_CD_E.bin，PC Engine CD 默认使用 syscard3.pce。
   - 在侧栏选中街机平台按 X 筛选，A 应用，X 重置，B 取消。
   - Roms\ngp\    ：Neo Geo Pocket / Color（.ngp / .ngc / .ngpc / .npc）
   - Roms\n64\    ：Nintendo 64（.z64 / .v64 / .n64）
   - Roms\gbc\    ：Game Boy Color（.gbc / .zip）
   - Roms\gba\    ：GBA 掌机游戏（.gba / .zip）
   - Roms\snes\   ：SFC / 超任游戏（.sfc / .smc / .fig / .swc / .zip）
   - Roms\arcade\ ：街机游戏（FBNeo，请使用 FBNeo 对应版本完整 .zip 包，切勿解压）
   - Roms\fba\    ：FB Alpha 0.2.97.30 的 ZIP 集
   - Roms\mame\   ：MAME 2003-Plus 的 ZIP 集
   - 街机请保留集名和压缩格式。母版、BIOS 和游戏须匹配所选核心，存档不能跨核心使用。
   - Roms\psx\    ：PS1 光盘镜像（仅扫描 .chd / .m3u / .pbp / .cue；严禁单独放无 .cue 音轨 .bin）。多碟游戏请建 .m3u 列出各碟文件名，前端会自动隐藏分碟只展示 1 张封面并在菜单提供【换盘】。推荐在仓库根目录用 tools\convert_psx_to_chd.ps1 将 .cue/.bin 压缩为单文件 .chd。
   * 重要规范：为兼容 Xbox 360 FATX 文件系统，物理文件名请使用短英文/拼音 ASCII 命名（长度 ≤ 42 字符，例如 super_mario.nes、dino.zip、ff7.m3u）。中文显示标题通过 assets\db\games_index.dat 自动映射。

3. 封面目录（assets\covers\）
   - assets\covers\<平台>\，平台目录名与 Roms 一致。
   - 封面尺寸为 256x256 PNG（或 DXT1 DDS），文件名与 ROM 主名一致（如 super_mario.png、ff7.png）。
   - 未提供封面时，前端将自动渲染内置复古像素占位插画。

4. BIOS、记忆卡与街机配套文件（system\ / data\）
   - GBA 可选 BIOS：system\gba_bios.bin（建议校验 MD5: a860e8c0b6d573d191e4ec7db1b1e4f6，缺失时 mGBA 回退内置 HLE）。
   - NeoGeo / PGM 街机必需 BIOS：将 neogeo.zip、pgm.zip 等放入 system\ 或 Roms\arcade\，请使用与 FBNeo 匹配的完整 romset。
   - PS1 BIOS（强烈推荐）：放入 system\scph5501.bin / scph1001.bin / scph5500.bin 等（全小写/大写 scph*.bin 均可，缺失时将使用兼容 HLE 但部分游戏会报错）。
   - PS1 虚拟记忆卡：统一保存于 data\saves\core_psx\Memcard1.mcd 与 Memcard2.mcd，多碟游戏共用同一套记忆卡存档。

5. 金手指导入说明（data\cheats\）
   - 中英双语字段（兼容 RetroArch）：支持在同一 .cht 内同时保存 cheatN_desc（标准/英文原文）、可选 cheatN_desc_zh（简体中文）与可选 cheatN_desc_en（英文覆盖）；游戏内悬浮菜单按当前界面语言自动切换，缺失时自动回退到 cheatN_desc。
   - 推荐直接打开 Windows 工具 LiangJH360-Organizer.exe，切到「导入金手指」标签页，拖入单个 .cht、整个金手指文件夹或 MAME cheat.dat，工具会自动按英文短名、games.txt 中文名与内置索引匹配、转为 UTF-8，并默认将英文描述翻译为中文（覆盖前自动备份 .cht.bak）；整理游戏时也可同时导入同名 .cht。
   - 支持 RetroArch 标准 .cht 文本格式（同时兼容 cheatN_code 与 handler=2 内存直写条目 cheatN_address / cheatN_value，自动识别 UTF-8 BOM 及 Windows / Xbox 端 GBK 编码中文描述）。
   - 手动放置路径（按以下优先级自动探测，文件名与 ROM 短名一致；共用核心的平台如 GB / GBC、SMS / GG / SG-1000 / Sega CD、PCE / SGX / PCE CD 建议放在各自平台目录，避免同名游戏冲突）：
       data\cheats\<核心名>\<rom_short_name>.cht   （核心名：Nestopia / Genesis Plus GX / mgba / Snes9x / FinalBurn Neo / FinalBurn Alpha / MAME 2003-Plus / PCSXR-360 / Beetle NeoPop / Xbox64 / Beetle PCE）
       data\cheats\<平台目录>\<rom_short_name>.cht （如 data\cheats\gb\tetris.cht、data\cheats\gbc\tetris.cht、data\cheats\sms\sonic.cht、data\cheats\pce\bomberman.cht）
       data\cheats\<core_key>\<rom_short_name>.cht （core_key：core_nes / core_sega / core_gba / core_snes / core_arcade / core_fba / core_mame / core_psx / core_ngp / core_n64 / core_pce）
       与 ROM 同级目录（如 Roms\nes\contra.cht）
   - 进入游戏后按 Back + Y / Esc 呼出悬浮菜单 ->【画面设置】->【金手指】（暂无金手指时也可进入查看推荐放置路径）：A 开关、LB/RB 翻页、X 全部关闭、Y 重新加载、B 返回。
   - FBNeo、FBA、MAME、NGP 支持每帧写入字节的代码，格式为 CPU编号:地址:数值 或 地址:数值（默认 CPU 0），均为十六进制。多次写入用 + 连接，最多 32 次。
   - NGP 工作内存地址为 4000 至 7FFF。街机请核对驱动和 ROM 版本，只使用已知的 RAM 地址。关闭后停止写入，已修改的数值不会自动还原。

核心许可见根目录 LICENSE（前端 AGPL-3.0）、THIRD_PARTY_NOTICES.txt 及 licenses 目录（11 核心清单与非商业条款声明），源码见 https://github.com/ianJiah/LiangJH360/tree/$Version
二、真机与快捷键操作
--------------------
- 前端选游戏：方向键/左摇杆移动，A 默认启动，Y 预览 10 槽存档（LB/RB 翻页）并直达读档，B 返回侧栏，LB/RB 切机种，LB+RB 热刷新列表。
- 按 R3 或键盘 I 查看详情，LB/RB 切换栏目，LT/RT 翻页，成就页按 Y 切筛选。详情页按 A 继续最近进度，存档页按 A 启动所选槽，Start 从头启动。备份时保留 data\stats。请同时升级全部核心与前端。
- 搜索结果按 A 定位游戏，再按 A 启动、X 收藏或 Y 预览存档。快速翻页时请稍等封面补齐，更换封面后按 LB+RB 刷新。
- 管理员设置与速查卡：侧栏底部绿色 Xbox 图标按 A 进入（可切换语言、默认 4:3/3:2/16:9/全屏、画面滤镜、界面音效、打开大字「手柄速查」卡）。
- 游戏内悬浮菜单：手柄按 Back + Y / 键盘按 Esc 呼出（继续游戏 / [街机] 投币 (+1) / [多碟] 换盘 / 保存进度 / 读取进度 / 画面设置 [含高级设置、按键、金手指与手柄速查] / 换个游戏）。
- 街机一键投币：手柄在游戏内直接按右摇杆 R3（未按住 Back 时）、或呼出菜单选择【投币 (+1)】，键盘可直接按 5 或 Shift 投币。
- 高级设置：整数缩放、快进倍率、FPS、核心选项与快捷键。按键设置中左右选择 P1～P4，X 切换连发，Y 保存本游戏。
- PS1 多碟换盘：使用 .m3u 启动多碟游戏后，呼出悬浮菜单选择【换盘 (X/N)】即可可视化切换光盘并自动开关仓。
- 键盘映射：方向键或 WASD 移动，Z=B，X=A，C=Y，V=X，Shift=Select（投币），5=街机快捷投币，Enter=Start，Q/E=L/R，1/2/3/4=L2/R2/L3/R3，F5=即时存档，F7=读档。
"@

function Export-CleanPackage([string]$SrcDir, [string]$DstDir, [string]$PlatformTag) {
    if (-not (Test-Path $SrcDir)) {
        throw "Source deploy directory not found: $SrcDir"
    }
    if (Test-Path $DstDir) {
        Remove-Item -Path $DstDir -Recurse -Force
    }
    New-Item -ItemType Directory -Path $DstDir -Force | Out-Null

    # 纯净包仅取明确列出的程序及仓库资源。不要从玩家目录递归收集 BIOS 或配置。
    $xbox = $PlatformTag -eq 'Xbox360'
    $ext = if ($xbox) { 'xex' } else { 'exe' }
    [string[]]$runtime = if ($xbox) { @('default.xex') } else {
        @('LiangJH360.exe','SDL.dll','SDL_image.dll','SDL_ttf.dll','libfreetype-6.dll',
          'libjpeg-8.dll','libpng15-15.dll','libtiff-5.dll','libwebp-2.dll','zlib1.dll')
    }
    foreach ($key in $releaseCores.Key) {
        $runtime += "core_$key.$ext"
    }
    foreach ($name in $runtime) {
        Copy-Item -LiteralPath (Join-Path $SrcDir $name) -Destination $DstDir
    }
    $assets = New-Item -ItemType Directory -Path (Join-Path $DstDir 'assets')
    foreach ($sub in 'db','fonts','shaders','extra','i18n','ui') {
        Copy-Item -LiteralPath (Join-Path $Root "assets\$sub") -Destination $assets.FullName -Recurse
    }
    Copy-Item -LiteralPath (Join-Path $Root 'LICENSE') -Destination $DstDir
    Copy-Item -LiteralPath (Join-Path $Root 'THIRD_PARTY_NOTICES.txt') -Destination $DstDir
    $licenses = New-Item -ItemType Directory -Path (Join-Path $DstDir 'licenses')
    $cores = Join-Path $Root 'third_party\libretro'
    Copy-Item -LiteralPath "$cores\nestopia\COPYING"              -Destination "$licenses\Nestopia.txt"
    Copy-Item -LiteralPath "$cores\genesis-plus-gx\LICENSE.txt"   -Destination "$licenses\Genesis-Plus-GX.txt"
    Copy-Item -LiteralPath "$cores\mgba\LICENSE"                  -Destination "$licenses\mGBA.txt"
    Copy-Item -LiteralPath "$cores\snes9x\LICENSE"                -Destination "$licenses\Snes9x.txt"
    Copy-Item -LiteralPath "$cores\beetle-pce\COPYING" -Destination "$licenses\Beetle-PCE.txt"
    Copy-Item -LiteralPath "$cores\beetle-ngp-libretro\COPYING"   -Destination "$licenses\Beetle-NGP.txt"
    Copy-Item -LiteralPath "$cores\FBNeo\src\license.txt"         -Destination "$licenses\FBNeo.txt"
    Copy-Item -LiteralPath "$cores\fbanext\src\license.txt"       -Destination "$licenses\FBA.txt"
    Copy-Item -LiteralPath "$cores\mame-2003-plus\LICENSE.md"     -Destination "$licenses\MAME-2003-Plus.md"
    $srcFull = (Resolve-Path $SrcDir).Path
    $files = if ($Mode -eq "full") { Get-ChildItem -Path $srcFull -Recurse -File }
    foreach ($f in $files) {
        $rel = $f.FullName.Substring($srcFull.Length).TrimStart('\')
        $parts = $rel.Split('\')

        # 过滤运行期调试/存档目录
        $skipDir = $false
        foreach ($part in $parts[0..([Math]::Max(0, $parts.Length - 2))]) {
            if ($ExcludeDirNames -contains $part.ToLower()) {
                $skipDir = $true
                break
            }
        }
        if ($skipDir) { continue }
        # 两种发行模式都不分发本机玩家的标题文件。
        if ($parts.Length -eq 3 -and $parts[0] -eq 'Roms' -and
            $f.Name -in @('games.txt', 'games.example.txt')) { continue }

        # 过滤调试符号与临时输出
        $skipFile = $false
        foreach ($pat in $ExcludeFilePatterns) {
            if ($f.Name -like $pat) {
                $skipFile = $true
                break
            }
        }
        if ($skipFile) { continue }

        # Xbox 包不混入 Win32 文件
        if ($PlatformTag -eq "Xbox360" -and ($f.Extension -in @(".exe", ".dll"))) {
            continue
        }
        # Win32 包不混入 xex
        if ($PlatformTag -eq "Win32" -and $f.Extension -eq ".xex") {
            continue
        }

        $targetPath = Join-Path $DstDir $rel
        $targetDir = Split-Path -Parent $targetPath
        if (-not (Test-Path $targetDir)) {
            New-Item -ItemType Directory -Path $targetDir -Force | Out-Null
        }
        Copy-Item -Path $f.FullName -Destination $targetPath -Force
    }

    & (Join-Path $PSScriptRoot 'init_game_layout.ps1') -InstallDir $DstDir -ReleasePackage
    foreach ($sub in @("system", "tmp", "data\cheats", "data\saves", "data\states")) {
        New-Item -ItemType Directory -Path (Join-Path $DstDir $sub) -Force | Out-Null
    }

    [System.IO.File]::WriteAllText((Join-Path $DstDir "README_使用与存放说明.txt"), $ReadmeText, $utf8NoBom)

    # 生成 ZIP 压缩包
    $zipPath = if ($Preview) { "$DstDir-preview.zip" } else { "$DstDir.zip" }
    if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
    Compress-Archive -Path (Join-Path $DstDir "*") -DestinationPath $zipPath -CompressionLevel Optimal
    $count = (Get-ChildItem -Path $DstDir -Recurse -File).Count
    Write-Output "Release package ready ($Mode): $DstDir ($count files) -> $zipPath"
}

$winSrc = Join-Path $Root "build\bin\Win32\Release"
$xboxSrc = Join-Path $Root "build\bin\Xbox360\Release"
$suffix = if ($Mode -eq "pure") { "pure" } else { "full" }

Export-CleanPackage $winSrc (Join-Path $ReleaseRoot "LiangJH360-$Version-Win32-$suffix") "Win32"
Export-CleanPackage $xboxSrc (Join-Path $ReleaseRoot "LiangJH360-$Version-Xbox360-$suffix") "Xbox360"

# 同步输出 Aurora 定制封面包到 build\release\aurora_cover\（独立存放，不混入 Xbox360 主机运行目录）
$auroraSrc = Join-Path $Root "assets\aurora"
$auroraDst = Join-Path $ReleaseRoot "aurora_cover"
if (Test-Path $auroraSrc) {
    if (Test-Path $auroraDst) { Remove-Item -Path $auroraDst -Recurse -Force }
    New-Item -ItemType Directory -Path $auroraDst -Force | Out-Null
    Copy-Item -Path (Join-Path $auroraSrc "*.png") -Destination $auroraDst -Force
    $auroraReadme = @"
Xbox 360 封面导入说明（Aurora CoverFlow / 原生桌面 GOD 快捷方式）
=================================================================
1. default.xex 已内嵌 TitleID (FF4C0360)、应用名称 (LiangJH360) 与 64x64 图标。
   将 Xbox360 运行目录改名为 LiangJH360 放入 Hdd1:\LiangJH360\ 后，Aurora 根目录扫描只会收录 default.xex 一项。
   * 注意：自制软件 TitleID 不在 Xbox Unity 库内，且 Aurora 不直接读取游戏目录内的散装图片，因此未导入封面时会显示黑/空白占位图。

2. 方式 A：Aurora 主界面导入（推荐，支持两种做法）
   - 免电脑（U 盘直导）：将本目录 PNG 拷入 U 盘，在 Aurora 中选中 LiangJH360 按 Y → Artwork → 从 U 盘选择对应图片。
   - PC 批量导入：使用 Aurora Asset Editor 通过 FTP 连接主机，针对 TitleID FF4C0360 导入：
     * Boxart (3D 盒装全封面 900x600): aurora_boxart_900x600.png
     * Front Cover (仅正面封面 600x840): aurora_front_600x840.png
     * Background (详情背景 1280x720): aurora_bg_1280x720.png
     * Banner (横幅 420x95): aurora_banner_420x95.png
     * Icon (图标 64x64): aurora_icon_64.png

3. 方式 B：原生 Xbox 360 桌面（类似 GOD 磁贴封面）
   - 使用 PC 工具 QuickBoot 或 Shortcut360，创建指向 Hdd1:\LiangJH360\default.xex 的 CON 快捷启动容器，
     将封面图片选为 xbox_cover_256.png（或 aurora_front_600x840.png），输出拷贝至：
     Hdd1:\Content\0000000000000000\FF4C0360\
"@
    [System.IO.File]::WriteAllText((Join-Path $auroraDst "README_Aurora封面导入.txt"), $auroraReadme, $utf8NoBom)
}

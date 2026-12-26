# 前言

**感谢开源项目：[danibiker/Salvia: Simple libretro frontend capable of running on Xbox 360 and Windows](https://github.com/danibiker/Salvia)**

**感谢Gemini、GPT6.3**



​	之前，在xbox360主机上面游玩模拟器游戏使用的Retroarch 360 V3。最近，发现了Salvia模拟器，但是这两个模拟器都有一个共同点，就是界面老旧并且是英文，操作对于中年老登过于复杂了。

​	所以，我在Salvia的基础上进行了二次开发。目的是将所有模拟器核心统一到一个前端界面，动态加载不同模拟器核心。并且实现一个更为现代化的界面。（AI神力！！！）

​	**欢迎各大xbox360主机玩家使用，如果有任何问题，可以随时留言。**

​	注：本人不是专业的，不能解决所有问题。

# LiangJH360

​	Xbox 360 / Windows 双平台复古游戏前端，基于开源项目 [Salvia](https://github.com/danibiker/Salvia) 重构（**AGPL-3.0**）。

​	**目前覆盖 10 核心 / 12 平台**：FC（红白机 / Nestopia）、世嘉 MD（Genesis-Plus-GX）、GB、GBC、GBA（共用 mGBA）、SFC（超级任天堂 / Snes9x）、街机（FBNeo、FBA、MAME 2003-Plus）、PS1（PlayStation / PCSXR-360）、NGP / NGPC（Beetle NeoPop）、N64（Xbox64）。

## 特性

- 海报墙主界面：12 个游戏分类 + 4x2 卡片网格，中文标题由 `assets/db/games_index.dat` 离线索引映射，256x256 封面（ASCII 文件名，Xenia 兼容）
- 多 xex 进程接力架构：前端与核心为独立进程（Xbox 360 无动态库加载能力），游戏内 Back + Y（键盘 Esc）呼出动态悬浮菜单（街机含一键投币、PS1 多碟含可视换盘）
- 即时存档 3 槽位：保存/读取进度并生成 PNG 缩略图，换游戏返回主界面自动恢复光标
- 双语界面（简体中文 / English），管理员设置页切换，悬浮窗文案走 `assets/i18n/zh.ini` / `en.ini`
- 长辈友好：侧栏"选择 + A 确认"防误触、底部隐藏式管理员设置入口

# 界面预览

​	以下为 Windows 版界面截图，xbox360一样。

​	首先是前端主界面：

![主页海报墙与主机分类](docs/images/v17-home.png)

​	我的收藏：

![收藏游戏列表](docs/images/v17-favorites.png)

​	系统设置：

![语言、画面与音效设置](docs/images/v17-settings.png)

​	游戏内菜单：

![游戏内悬浮菜单](docs/images/v17-overlay.png)

​	游戏内存档：

![游戏内三个即时存档槽位](docs/images/v17-slot.png)

​	主界面存档预览：在主页选中游戏后按 **Y** 可以预览三个槽位。选中已有存档的槽位，按 **A** 即可从该进度继续游戏。

![主页存档预览面板](docs/images/v17-saves.png)

# 游戏添加教程

有一批中文文件名的游戏，推荐用 **Windows 游戏整理工具**。只想加一两款游戏，也可以**手动复制**。两种方法都适用于 Xbox 360 和 Windows。

先找到 LiangJH360 的安装根目录，也就是放着 `default.xex`（Xbox 360）或 `LiangJH360.exe`（Windows）的文件夹。`Roms` 和 `assets` 都在这一层。

## 方法一：用 Windows 工具批量导入

以世嘉 MD 的《怒之铁拳》为例。

> **给主机上的旧游戏库追加游戏时，先备份再整理。** 建议把主机上的 `Roms/md/` 和 `assets/covers/md/` 复制到电脑安装目录的相同位置。这样工具可以识别相同内容并沿用旧文件名，保留存档关联。如果电脑上没有完整游戏库，至少先复制主机最新的 `Roms/md/games.txt`，避免回传时覆盖原有标题。

1. **下载工具。** 从 [v2.0.0 发布页](https://github.com/ianJiah/LiangJH360/releases/tag/v2.0.0) 下载 `Organizer.zip`，解压后双击 `LiangJH360-Organizer.exe`。
2. **准备游戏。** 新建一个来源文件夹，把 `怒之铁拳.md` 放进去。有封面的话，把 `怒之铁拳.jpg` 也放在同一层。封面可选，支持 PNG、JPG 和 JPEG。工具只读取这一层，每次整理一个平台，不同平台的 ZIP 请分开放。
3. **选择平台和目录。** 平台选「世嘉 MD」，「游戏来源」选刚才的文件夹，「目标目录」选电脑上的 LiangJH360 根目录，选到能看到 `Roms` 的那一层即可。
4. **点击「开始整理」。** 查看日志中有没有跳过或失败的项目。工具会保留源文件，给新游戏副本生成英文短名，将中文名写入 `Roms/md/games.txt`，并把同名封面居中裁剪为 256×256 的 PNG。修改已有标题表前，工具会备份为 `games.txt.bak`。
5. **进入游戏。** Windows 玩家重启前端即可。Xbox 360 玩家先将电脑上的 `Roms/md/` 和 `assets/covers/md/` 分别合并到主机的同名目录，再启动 `default.xex`，进入「世嘉 MD」查看游戏。

## 方法二：手动添加游戏、中文名和封面

以 FC 的《魂斗罗》为例。如果只想先玩游戏，完成第 1 步就可以重启前端查看。

1. **复制游戏。** 给游戏取一个简短的英文文件名，例如 `contra.nes`，直接放进 `Roms/nes/`。
2. **设置中文名（可选）。** 打开同一目录下的 `games.txt`（如果没有，先将 `games.example.txt` 复制为 `games.txt`），在末尾另起一行添加 `contra=魂斗罗`。等号左边填去掉扩展名的文件名，每行一款游戏。建议保存为 UTF-8，也支持 GBK。
3. **添加封面（可选）。** 将图片保存为 256×256 的 PNG，命名为 `contra.png`，放进 `assets/covers/nes/`。重启前端，进入 FC 分类查看。

```text
LiangJH360/
├── Roms/
│   └── nes/
│       ├── contra.nes
│       └── games.txt
└── assets/
    └── covers/
        └── nes/
            └── contra.png
```

## 各平台游戏目录与支持格式

| 平台 | 游戏目录 | 封面目录 | 支持的游戏格式 |
|---|---|---|---|
| FC / NES | `Roms/nes/` | `assets/covers/nes/` | `.nes`、`.zip` |
| 世嘉 MD | `Roms/md/` | `assets/covers/md/` | `.md`、`.bin`、`.gen`、`.smd`、`.zip` |
| GB | `Roms/gb/` | `assets/covers/gb/` | `.gb`、`.zip` |
| NGP / NGPC | `Roms/ngp/` | `assets/covers/ngp/` | `.ngp`、`.ngc`、`.ngpc`、`.npc`（先解压） |
| N64 | `Roms/n64/` | `assets/covers/n64/` | `.z64`、`.v64`、`.n64`（先解压） |
| GBC | `Roms/gbc/` | `assets/covers/gbc/` | `.gbc`、`.zip` |
| GBA | `Roms/gba/` | `assets/covers/gba/` | `.gba`、`.zip` |
| SFC / SNES | `Roms/snes/` | `assets/covers/snes/` | `.sfc`、`.smc`、`.fig`、`.swc`、`.zip` |
| 街机 / FBNeo | `Roms/arcade/` | `assets/covers/arcade/` | `.zip` |
| 街机 / FBA | `Roms/fba/` | `assets/covers/fba/` | `.zip` |
| 街机 / MAME 2003-Plus | `Roms/mame/` | `assets/covers/mame/` | `.zip` |
| PS1 | `Roms/psx/` | `assets/covers/psx/` | `.chd`、`.pbp`、`.cue`、`.m3u` |

### 街机游戏怎么选核心？

1. 原来放在 `Roms/arcade/` 的游戏继续选 **FBNeo**，升级无需移动文件。FB Alpha 0.2.97.30 游戏集选 **FBA**，MAME 2003-Plus 游戏集选 **MAME**。整理工具里也要选择相同的分类。
2. 保留原始 ZIP 集名，不要解压。以 `kof97.zip` 为例，在对应分类的 `games.txt` 中写入 `kof97=拳皇97`。同名 ZIP 的内容可能不同，缺少母版或 BIOS 时请先核对游戏集版本。三个核心的即时存档独立，不能互换。
3. 在左侧用方向键上下移动，按 A 确认。列表会随光标滚动，Windows 也能把鼠标放到侧栏上滚动。进入游戏后短按 R3 投币，按 Back + Y 打开菜单。

### 其他常见问题

- **PS1** 使用 CUE 时要带齐它引用的 BIN 等轨道文件，只有 BIN 不会出现在列表里。多碟游戏可用 M3U 列出各张光盘。用工具整理时，清单中的相对路径要指向来源目录内的文件。
- **中文名或封面没显示？** 以 `contra.nes` 为例，标题表里应写 `contra=魂斗罗`，封面应叫 `contra.png`。检查三处的 `contra` 是否一致。中文界面优先显示自定义标题，英文界面优先显示内置英文名。

更多导入规则见[整理工具说明](tools/organizer/README.md)，标题匹配规则见[游戏添加优化方案](docs/游戏添加优化方案.md)。

# 构建与部署

​	**首先，下载源码。需要下载vs2010、vs2022、RXDK 360、XDKSetupXenon21256.3。**

- Windows：Visual Studio 2022（Win32 平台）
- Xbox 360：Visual Studio 2022 + RXDK（Xbox 360 平台）
- 一键打包：`tools\package_distro.bat`——构建双端前端与 `core_nes` / `core_sega` / `core_gba` / `core_snes` / `core_arcade` / `core_fba` / `core_mame` / `core_psx` / `core_ngp` / `core_n64` 十个核心，同步产物与资产到部署目录，并执行 UTF-8 编码校验与 FATX 42 字符文件名检查
- 上游历史构建说明见 `docs/COMPILING.md`（VS2010 时代，仅作参考）
- 街机回归测试：完成 Windows 部署后，运行 `.\scripts\test_arcade.ps1 -Rom <三个核心均支持的独立街机ZIP路径>`。脚本在 build 下隔离运行，检查核心身份、120 帧运行、内存存读档、独立存档目录和返回菜单状态。
- 运行 `scripts/test_ngp_n64.ps1` 可生成测试 ROM 并验证 7 种扩展名的加载、120 帧运行、存读档和回跳。使用自己的游戏可运行 `scripts/test_arcade.ps1 -Platform ngp -Rom <ROM路径>`，N64 使用 `-Platform n64`。
- 整理工具：在项目根目录用 PowerShell 运行 `.\tools\organizer\build.ps1`，生成 `build/release/Organizer.zip`。

## 部署目录结构

​	编译完成后，执行文件在build/bin/*/Release目录下。目录具体结构如下：

```
default.xex / LiangJH360.exe            前端（Xbox 360 为 default.xex，TitleID: FF4C0360）
core_nes.xex / core_nes.exe             FC 核心
core_sega.xex / core_sega.exe           MD 核心
core_ngp.xex / core_ngp.exe             NGP / NGPC 共用核心
core_n64.xex / core_n64.exe             Nintendo 64 核心
core_gba.xex / core_gba.exe             GB / GBC / GBA 共用核心
core_snes.xex / core_snes.exe           SFC 核心
core_arcade.xex / core_arcade.exe       街机核心（FBNeo）
core_fba.xex / core_fba.exe             街机核心（FB Alpha）
core_mame.xex / core_mame.exe           街机核心（MAME 2003-Plus）
core_psx.xex / core_psx.exe             PS1 核心（PCSXR-360）
system\                                 BIOS（可选 gba_bios.bin；街机 neogeo.zip/pgm.zip；PS1 放入 scph*.bin）
Roms\nes / md / gb / gbc / gba / snes / arcade / fba / mame / psx / ngp / n64    游戏 ROM（PS1 仅扫描 .chd/.m3u/.pbp/.cue，多碟用 .m3u）
assets\covers\nes / md / gb / gbc / gba / snes / arcade / fba / mame / psx / ngp / n64 256x256 PNG 封面（<short_name>.png）
assets\db\games_index.dat               中文标题索引（crc32,short_name,title_zh,title_en）
assets\i18n\*.ini                       多语言文案
```

> Aurora 主页部署：将 `build/bin/Xbox360/Release/` 改名为 `LiangJH360` 放到 `Hdd1:\LiangJH360\`，Aurora 扫描根目录时仅显示 `default.xex` 一项（同级 `core_*.xex` 自动忽略）。封面资产位于仓库 `assets/aurora/`（发布页亦提供 `aurora_cover.zip`），按下方教程导入即可显示。

## Xbox 360 封面导入教程（Aurora / 原生桌面）

`default.xex` 已内嵌 TitleID（`FF4C0360`）、应用名称（`LiangJH360`）与 `64×64` 图标。由于自制软件 TitleID 不在 Xbox Unity 封面库中，且 Aurora 不会直接读取游戏目录内的散装图片，未导入封面时会显示空白/黑色占位图。

1. **准备封面文件**：从 [v2.0.0 发布页](https://github.com/ianJiah/LiangJH360/releases/tag/v2.0.0) 下载并解压 `aurora_cover.zip`（或直接使用仓库 `assets/aurora/` 目录）。封面已替换为经典白色 Xbox 360 手柄插画，且不含旧版本号文字。
2. **方式一：Aurora CoverFlow 主界面导入（推荐）**
   - **免电脑（U 盘直导）**：将解压后的 PNG 文件拷入 U 盘，在 Aurora 中选中 `LiangJH360`，按 **Y** → **Artwork**，从 U 盘依次选择对应封面图片即可。
   - **PC 批量导入**：使用 **Aurora Asset Editor** 通过 FTP 连接主机，针对 TitleID `FF4C0360` 分别导入以下资产：

| Aurora 槽位 | 文件名 | 尺寸 |
|---|---|---|
| Boxart（3D 盒装全封面） | `aurora_boxart_900x600.png` | 900×600 |
| Front Cover（正面封面） | `aurora_front_600x840.png` | 600×840 |
| Background（详情背景） | `aurora_bg_1280x720.png` | 1280×720 |
| Banner（横幅） | `aurora_banner_420x95.png` | 420×95 |
| Icon（图标） | `aurora_icon_64.png` | 64×64 |

3. **方式二：原生 Xbox 360 桌面快捷方式**
   - 使用 PC 工具 **QuickBoot** 或 **Shortcut360**，创建指向 `Hdd1:\LiangJH360\default.xex` 的 `CON` 快捷启动容器，封面选择 `xbox_cover_256.png`（或 `aurora_front_600x840.png`）。
   - 将生成的快捷方式拷贝至 `Hdd1:\Content\0000000000000000\FF4C0360\` 即可在原生桌面看到带封面的磁贴。

封面批量生成：`python tools/make_covers.py <源图目录> <输出目录>`（需 Pillow，输出 256x256 PNG，文件名 = short_name）。

PS1 镜像压缩：`powershell -ExecutionPolicy Bypass -File tools/convert_psx_to_chd.ps1 -InputDir <源镜像目录>`（调用 `chdman` 生成单文件 `.chd`）。

​	将Release目录直接拷贝到xbox360主机硬盘的根目录即可，然后运行default.xex。

# 游戏收藏

​	在海报墙选中游戏后，按手柄 X 或键盘 X 收藏，再按一次取消。已收藏的游戏左上角显示红心。在侧栏“最近”下方选择“收藏”即可跨平台浏览和启动游戏。

​	收藏记录按平台和 ROM 文件名保存在可写数据目录的 `favorites.txt`。暂时未连接的游戏盘重新接入后，按 LB + RB 刷新即可恢复显示。

# 手柄键位

| 操作 | 手柄 | 键盘 |
|---|---|---|
| 方向 / 移动 | 十字键 / 左摇杆 | 方向键 或 W/A/S/D |
| B（跳跃/取消） | B | Z |
| A（射击/确认） | A | X |
| Y / X | Y / X | C / V |
| SELECT / START | Back / Start（街机短按右摇杆 R3 快捷投币） | Shift / Enter（街机按 5 或 Shift 投币） |
| L / R / L2 / R2 / L3 / R3 | LB / RB / LT / RT / L3 / R3 | Q / E / 1 / 2 / 3 / 4 |
| 退出游戏回前端 | Back + Start | Alt+F4 |
| 即时存档 / 读档 | Back + LB / Back + RB | F5 / F7 |

​	游戏内悬浮菜单：手柄 Back + Y/ 键盘 Esc 呼出（继续游戏 / [街机] 投币 (+1) / [多碟] 换盘 / 保存进度 / 读取进度 / 画面与辅助 / 换个游戏）。

# 终版已知边界与自助排错

- **FATX 42 字节文件名上限**：Xbox 360 磁盘/U 盘 FATX 文件系统单文件名不得超过 42 字节。请使用短英文/拼音 ASCII 命名（或交给 Windows 整理工具自动生成），打包脚本会自动校验超长文件。
- **字节写入型金手指不自动还原**：FBNeo、FBA、MAME、NGP 使用的每帧字节写入型金手指（`CPU:地址:数值`）在关闭开关后仅停止继续写入，已被改写的内存数值不会自动回滚；如需恢复开启前状态，请先保存即时存档，再通过读档恢复。
- **Xenia Canary 下 N64 / PS1 解释器模式**：Xbox 360 真机默认启用 `PPC_DYNAREC`。在 PC 端 Xenia Canary 下，`core_n64.xex` 会自动探测并回退至解释器模式；若使用可写挂载需手动强制切换，可在 `config/core_xbox64.opt` 写入 `xbox64_cpu=1`。PS1 如需在 Xenia 下切换解释器，可在 `config/core_PCSXR-360.opt` 写入 `pcsxr360_cpu_core=1`。
- **PS1 多碟 `.m3u` 配置规范**：`Roms/psx/` 仅扫描 `.chd`、`.m3u`、`.pbp`、`.cue`（单独放置 `.bin` 不会显示）。多碟游戏请使用 `.m3u` 逐行列出分碟**相对路径**，并带齐对应 `.cue`/`.bin` 轨道文件；推荐用 `tools/convert_psx_to_chd.ps1` 压成单文件 `.chd`。
- **各平台 BIOS 放置路径**（均位于安装根目录 `system/` 下）：
  - PS1（强烈推荐）：`system/scph5501.bin`、`scph1001.bin`、`scph5500.bin` 等（大小写 `scph*.bin` 均可）
  - 街机（NeoGeo / PGM 必需）：`system/neogeo.zip`、`system/pgm.zip`（或放在对应 `Roms/<核心>/` 目录，版本须与所选核心匹配）
  - GBA（可选）：`system/gba_bios.bin`（缺失时自动使用内置 HLE）
- **速查卡入口**：在前端「设置」页或游戏内悬浮菜单「画面与辅助」中打开「手柄速查」，可随时查看 6 组大字高频操作。

# 分支约定与文档导航

- **分支策略**：
  - `main`：稳定发布主线，与远端 `origin/main` 严格对齐，仅合入经验证的提交与版本 Tag（历史旧分叉提交 `a03fe0ce` 已永久留存于备份 Tag `backup/local-main-pre-v2`）。
  - `test`：日常开发与回归验证分支，确认通过后快进推送至 `origin/main` 并同步对齐本地 `main`。
- **常用文档与发布记录**：
  - [使用说明](docs/使用说明.md) ｜ [游戏添加教程](docs/游戏添加教程.md) ｜ [v2.0.0 开发与发布计划](docs/liangjh360_v2_0_0.md)
  - 历史发布记录：[v1.5](docs/发布记录/v1.5.md) ｜ [v1.6](docs/发布记录/v1.6.md) ｜ [v1.7](docs/发布记录/v1.7.md) ｜ [v1.8](docs/发布记录/v1.8.md) ｜ [v1.9](docs/发布记录/v1.9.md) ｜ [v2.0.0](docs/发布记录/v2.0.0.md)
  - *早期设计文档、开发进度文档与迁移指南已于文首标注「历史文档，已归档」，仅用于历史追溯。*

# 许可

- 前端与共享启动器采用 **AGPL-3.0**（与上游 [Salvia](https://github.com/danibiker/Salvia) 一致），详见根目录 [LICENSE](LICENSE)。
- 前端与 10 个核心以多 `.xex` / `.exe` 独立进程方式运行，全部 10 核心的上游来源、版权归属、非商业条款与溯源说明详见 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) 及发行包 `licenses/` 目录。
- `FBNeo`、`FB Alpha`、`MAME 2003-Plus`、`Snes9x` 与 `Genesis-Plus-GX` 均含非商业条款约束，发行包仅限非商业分发。
- 仓库及纯净发行包不含任何游戏 ROM、BIOS 或受版权保护的游戏资产。


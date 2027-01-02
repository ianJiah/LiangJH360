# 1. 前言

**感谢开源项目：[danibiker/Salvia: Simple libretro frontend capable of running on Xbox 360 and Windows](https://github.com/danibiker/Salvia)**

**感谢 Gemini、GPT6.3**

之前在 Xbox 360 主机上玩模拟器游戏一直用的是 RetroArch 360 V3，最近又发现了 Salvia 模拟器。但这两者都有一个共同点：界面老旧、默认英文，操作对家庭客厅和怀旧老玩家来说过于复杂。

所以我在 Salvia 的基础上进行了二次开发，把所有模拟器核心统一整合到同一个前端界面中，动态加载不同核心，并重新设计了一套更现代化、大字易读的界面。（AI 神力！！！）

**欢迎各位 Xbox 360 与 Windows 玩家体验，遇到任何问题欢迎随时提交 Issue 或留言反馈。**

注：本人不是专业开发者，无法保证解决所有问题。

# 2. LiangJH360

Xbox 360 / Windows 双平台复古游戏前端，基于开源项目 [Salvia](https://github.com/danibiker/Salvia) 重构（**AGPL-3.0**）。

v2.3.2 支持 **11 核心 / 19 平台**。在海报墙选中游戏按 **R3**（键盘 **I**）查看游玩时长、近七天趋势、十项离线成就、即时存档和游戏档案。按 **A** 默认仍直接启动，可在设置中改为「先看详情」。升级时请同时更新前端和核心。

搜索结果按 **A** 定位到游戏卡片，再按 **A** 启动、**X** 收藏或 **Y** 预览存档。全平台搜索可以直达 ZIP 合集中的游戏，必要时会清除目标街机平台的筛选。

更多说明：[使用说明](docs/使用说明.md) ｜ [游戏整理工具](tools/organizer/README.md) ｜ [v2.3.2 发布记录](docs/发布记录/v2.3.2.md)

# 3. 特性

- **海报墙主界面**：19 个平台分类（另含「收藏」「最近」快捷入口）+ 4×2 圆角卡片网格，内置离线中文标题索引（`assets/db/games_index.dat`）与 256×256 PNG 封面显示（短 ASCII 文件名，兼容 FATX 与 Xenia）。
- **多 `.xex` / `.exe` 独立进程接力架构**：前端与 11 个核心互不干扰，游戏内按 `Back + Y`（键盘 `Esc`）呼出动态悬浮菜单（街机含一键投币，PS1 / Sega CD / PC Engine CD 多碟含可视换盘）。
- **游戏库增强**：支持全拼、简拼、混拼、多音字与英文搜索、街机多条件筛选（厂商 / 年份 / 系统 / 仅父集），以及卡带平台 `@合集名.zip` 多级浏览与按需解压启动。
- **游戏内设置**：支持画面比例、17 套滤镜、P1～P4 独立改键和连发、整数缩放、快进倍率、FPS、核心选项及组合快捷键。详见[使用说明](docs/使用说明.md)。
- **即时存档与跨平台收藏**：支持 10 槽即时存档与 PNG 缩略图预览（主页选中游戏按 `Y` 预览并直达读档）；按 `X` 收藏游戏并在「收藏」分类跨平台统一启动，换游戏返回主界面自动恢复光标。
- **双语界面与大字速查卡**：支持简体中文 / English 实时切换（英文界面下仍可正确回退中文字体）；前端设置页与游戏内悬浮菜单均内置 6 组高频操作的大字「手柄与组合键速查卡」。
- **中英双语金手指**：兼容 RetroArch 标准 `.cht` 与街机 / NGP 内存直写金手指，内置 1,332 条中文词典并支持按界面语言自动切换显示。
- **长辈友好与防漂移**：侧栏采用“选择 + `A` 确认”防误触，底部隐藏式管理员设置入口，并统一前端与游戏内左摇杆死区为 `10000`。

# 4. 界面预览

以下为 Windows 版界面截图，Xbox 360 端保持一致。

前端主界面（海报墙与主机分类）：

![主页海报墙与主机分类](docs/images/v17-home.png)

我的收藏：

![收藏游戏列表](docs/images/v17-favorites.png)

系统设置：

![语言、画面与音效设置](docs/images/v17-settings.png)

手柄与组合键速查卡（设置页 / 悬浮菜单均提供）：

![手柄与组合键速查卡](docs/images/v20-frontend-guide-zh.png)

游戏内悬浮菜单：

![游戏内悬浮菜单](docs/images/v17-overlay.png)

游戏内金手指列表（中英双语切换）：

![金手指中文界面](docs/images/v20-overlay-cheats-zh.png)

![金手指英文界面](docs/images/v20-overlay-cheats-en.png)

游戏内存档：

![游戏内三个即时存档槽位](docs/images/v17-slot.png)

主界面存档预览（选中游戏按 **Y** 打开 10 个槽位，用 LB/RB 翻页，按 **A** 直接读档继续）：

![主页存档预览面板](docs/images/v17-saves.png)

# 5. 游戏添加教程

有一批中文文件名的游戏，推荐使用 **Windows 游戏整理工具**；只想加一两款游戏，也可以**手动复制**。两种方法都适用于 Xbox 360 和 Windows。

先找到 LiangJH360 安装根目录（放着 `default.xex` 或 `LiangJH360.exe` 的文件夹），`Roms/`、`assets/`、`system/` 与 `data/` 都在这一层。

### 游戏库增强

- **街机筛选**　在侧栏选中 FBNeo、FBA 或 MAME，按 X 打开。上下选厂商、年份、系统或仅父集，左右切换，A 应用，X 重置，B 取消。卡片区 X 仍为收藏。保留原始 ZIP 短名，FBA 共用 FBNeo 资料，MAME 使用独立索引。未匹配的游戏只在不限条件时显示。LB+RB 刷新会重置筛选。
- **ZIP 合集**　在卡带平台目录放入 `@合集名.zip`，例如 `Roms/sms/@Sega.zip`。海报墙会显示一张合集卡片。按 A 打开合集或子目录，按 B 逐级返回。选中游戏后可按 X 收藏、Y 读档或 A 启动。搜索和最近游玩可直接定位包内游戏。只显示含有当前平台游戏的目录，忽略嵌套 ZIP 和超过 64 MiB 的单个文件。启动时只解压选中项，需可写的 data 目录。存档按合集文件名和包内路径区分，改名后原有存档不会自动关联。街机 ZIP 保持整包加载。
- **光盘**　CUE 与音轨一起放入，M3U 每行写一张光盘的相对路径。已列入 M3U 的分碟不单独显示。Sega CD 按地区使用 `system/bios_CD_J.bin`、`bios_CD_U.bin` 或 `bios_CD_E.bin`，PC Engine CD 默认使用 `system/syscard3.pce`。请自行准备固件。

## 方法一：用 Windows 工具批量导入（推荐）

以世嘉 MD 的《怒之铁拳》为例。

> **给主机旧游戏库追加游戏时，先备份再整理。** 建议先将主机的 `Roms/md/` 与 `assets/covers/md/` 复制到电脑安装目录对应位置，以便工具识别相同内容并沿用原短名、保留存档关联；若电脑无完整游戏库，至少先复制最新的 `games.txt`。

1. **下载工具**：从 [v2.3.2 发布页](https://github.com/ianJiah/LiangJH360/releases/tag/v2.3.2) 下载 `Organizer.zip`，解压后双击 `LiangJH360-Organizer.exe`。
2. **准备游戏**：新建来源文件夹，放入 `怒之铁拳.md` 及可选同名封面 `怒之铁拳.jpg`（支持 PNG / JPG / JPEG）。每次只整理一个平台，不同平台的 ZIP 请分开放。
3. **选择平台和目录**：平台选「世嘉 MD」，「游戏来源」选刚才的文件夹，「目标目录」选电脑上能看到 `Roms` 的 LiangJH360 根目录。
4. **点击「开始整理」**：工具会保留源文件，自动生成符合 Xbox 360 **FATX 42 字节上限**的英文短名，将中文标题写入 `Roms/md/games.txt`（修改前备份为 `games.txt.bak`），并将封面居中裁剪为 256×256 PNG。默认勾选「同时导入同名金手指 (.cht)」。
5. **进入游戏**：Windows 端重启前端即可；Xbox 360 端将电脑上的 `Roms/md/`、`assets/covers/md/`（及 `data/cheats/`）合并到主机同名目录后启动 `default.xex`。

## 方法二：手动添加游戏、中文名和封面

以 FC 的《魂斗罗》为例：

1. 将游戏重命名为简短英文文件名（≤ 42 字节），例如 `contra.nes`，放入 `Roms/nes/`。
2. （可选）在同目录编辑 `games.txt`（没有则复制 `games.example.txt` 改名），新增一行 `contra=魂斗罗`（推荐 UTF-8，亦支持 GBK）。
3. （可选）准备 256×256 PNG 封面，命名为 `contra.png`，放入 `assets/covers/nes/`。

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

## 各平台目录与支持格式

| 平台 | 游戏目录 | 封面目录 | 支持格式 |
| --- | --- | --- | --- |
| FC / NES | `Roms/nes/` | `assets/covers/nes/` | `.nes`、`.zip` |
| 世嘉 MD | `Roms/md/` | `assets/covers/md/` | `.md`、`.bin`、`.gen`、`.smd`、`.zip` |
| GB | `Roms/gb/` | `assets/covers/gb/` | `.gb`、`.zip` |
| GBC | `Roms/gbc/` | `assets/covers/gbc/` | `.gbc`、`.zip` |
| GBA | `Roms/gba/` | `assets/covers/gba/` | `.gba`、`.zip` |
| SFC / SNES | `Roms/snes/` | `assets/covers/snes/` | `.sfc`、`.smc`、`.fig`、`.swc`、`.zip` |
| 街机 / FBNeo | `Roms/arcade/` | `assets/covers/arcade/` | `.zip`（保留原始集名，勿解压） |
| 街机 / FBA | `Roms/fba/` | `assets/covers/fba/` | `.zip`（FB Alpha 0.2.97.30） |
| 街机 / MAME 2003-Plus | `Roms/mame/` | `assets/covers/mame/` | `.zip`（MAME 2003-Plus） |
| PS1 | `Roms/psx/` | `assets/covers/psx/` | `.chd`、`.pbp`、`.cue`、`.m3u` |
| NGP / NGPC | `Roms/ngp/` | `assets/covers/ngp/` | `.ngp`、`.ngc`、`.ngpc`、`.npc` 或 `@合集名.zip` |
| N64 | `Roms/n64/` | `assets/covers/n64/` | `.z64`、`.v64`、`.n64` 或 `@合集名.zip` |
| Master System | `Roms/sms/` | `assets/covers/sms/` | `.sms`、`.zip` |
| Game Gear | `Roms/gg/` | `assets/covers/gg/` | `.gg`、`.zip` |
| SG-1000 | `Roms/sg1000/` | `assets/covers/sg1000/` | `.sg`、`.zip` |
| Sega CD | `Roms/segacd/` | `assets/covers/segacd/` | `.cue`、`.chd`、`.m3u` |
| PC Engine | `Roms/pce/` | `assets/covers/pce/` | `.pce` 或 `@合集名.zip` |
| SuperGrafx | `Roms/sgx/` | `assets/covers/sgx/` | `.sgx` 或 `@合集名.zip` |
| PC Engine CD | `Roms/pcecd/` | `assets/covers/pcecd/` | `.cue`、`.chd`、`.m3u` |

## 常见说明与 BIOS 路径

- **街机核心选择**：原 `Roms/arcade/` 游戏继续选 **FBNeo**；FB Alpha 0.2.97.30 与 MAME 2003-Plus 游戏集分别对应 `fba/` 与 `mame/`。三者存档与 BIOS 版本互不通用。
- **PS1 多碟游戏**：`Roms/psx/` 仅扫描 `.chd` / `.m3u` / `.pbp` / `.cue`（单独 `.bin` 不显示）。多碟可用 `.m3u` 逐行列出相对路径，或用 `tools/convert_psx_to_chd.ps1` 压成单文件 `.chd`。
- **BIOS 放置路径**（均位于安装根目录 `system/` 下）：
  - PS1（强烈推荐）：`scph5500.bin` / `scph5501.bin` / `scph5502.bin`（或 `scph1001.bin` 等）。
  - Sega CD（光盘必需）：按游戏地区放入 `bios_CD_J.bin`、`bios_CD_U.bin` 或 `bios_CD_E.bin`。
  - PC Engine CD（光盘必需）：默认使用 `syscard3.pce`。
  - 街机（NeoGeo / PGM 必需）：`neogeo.zip`、`pgm.zip`（须与所用 romset 版本匹配，亦可放于 `Roms/arcade/`）。
  - GBA / GB / MD / FDS（可选）：`gba_bios.bin`、`gb_bios.bin`、`sgb_bios.bin`、`bios_MD.bin`、`disksys.rom`（缺失时支持 HLE 的核心自动回退）。
- **Xenia Canary 兼容模式**：PS1 默认自动选择 CPU 模式。检测到 Xenia Canary 默认内核版本 `2.0.1888.0` 时使用解释器，其他版本使用 PPC 动态重编译器。若自定义了模拟器内核版本，可在 `config/core_PCSXR-360.opt` 写入 `pcsxr360_cpu_core=1` 强制使用解释器，改回 `0` 恢复自动选择。N64 仍可自动回退或在 `config/core_xbox64.opt` 写入 `xbox64_cpu=1`。

# 6. 金手指功能

v2.3.2 完整支持 RetroArch 标准 `.cht` 文本格式（同时兼容 `cheatN_code` 与 `handler=2` 内存直写条目，支持街机 FBNeo / FBA / MAME 与 NGP 每帧字节写入型金手指），自动识别 UTF-8 BOM 及 GBK 编码并解码 HTML 转义符。

## 游戏内操作

进入游戏后按 **Back + Y**（键盘 **Esc**）呼出悬浮菜单 →【画面设置】→【金手指】：

- **A**：开关当前金手指条目
- **LB / RB**：快速翻页（右侧附翻页滚动条）
- **X**：全部关闭
- **Y**：热重载 `.cht` 文件
- **B**：返回

> **提示**：FBNeo、FBA、MAME、NGP 的每帧字节写入型金手指（`CPU:地址:数值`）在关闭开关后仅停止继续写入，已改写的数值不会自动还原；如需恢复开启前状态，请先保存即时存档，再通过读档恢复。

## 中英双语与词典

- 内置中文词典（`cheat_zh_dict.txt`）已扩充至 **1,332 条**（按本地 1,996 个 `.cht` 实测中文覆盖率 **65.2%**）。
- 采用兼容 RetroArch 的双语格式：在同一 `.cht` 内保留英文 `cheatN_desc`，写入简体中文 `cheatN_desc_zh` 与可选英文覆盖 `cheatN_desc_en`；游戏内按当前界面语言自动切换，缺失对应语言时自动回退至 `cheatN_desc`。

## 导入与目录隔离

- **推荐方式**：使用 `LiangJH360-Organizer.exe` 的「导入金手指」标签页，支持拖入单个 `.cht`、整个金手指文件夹或 MAME `cheat.dat`，自动匹配游戏并生成双语 UTF-8 `.cht`（默认保留已有译文，覆盖前备份 `.cht.bak`）。命令行也支持 `--import-cheats`、`--translate-cheats [--backup] [--overwrite-zh]` 与 `--no-translate`。
- **手动放置优先级**（文件名与 ROM 短名一致；共用核心的平台如 GB / GBC、SMS / GG / SG-1000 / Sega CD、PCE / SGX / PCE CD 建议放入各自平台目录，避免同名游戏冲突）：
  1. `data\cheats\<核心名>\<rom_short_name>.cht`
  2. `data\cheats\<平台目录>\<rom_short_name>.cht`（如 `data\cheats\gb\tetris.cht`、`data\cheats\gbc\tetris.cht`、`data\cheats\sms\sonic.cht`、`data\cheats\pce\bomberman.cht`）
  3. `data\cheats\<core_key>\<rom_short_name>.cht`（如 `core_nes`、`core_arcade`、`core_pce`）
  4. 与 ROM 同级目录（如 `Roms\nes\contra.cht`）

# 7. 封面导入教程

`default.xex` 已内嵌 TitleID（`FF4C0360`）、应用名称（`LiangJH360`）与 `64×64` 图标。因自制软件不在 Xbox Unity 封面库中，且 Aurora 不直接读取目录内的散装图片，未导入时主界面会显示空白占位图。

1. **准备封面文件**：从 [v2.3.2 发布页](https://github.com/ianJiah/LiangJH360/releases/tag/v2.3.2) 下载并解压 `aurora_cover.zip`（或直接使用仓库 `assets/aurora/` 目录）。封面已更新为经典白色 Xbox 360 手柄插画且不含旧版本号文字。
2. **方式一：Aurora CoverFlow 主界面导入（推荐）**
   - **U 盘直导（免电脑）**：将 PNG 拷入 U 盘，在 Aurora 中选中 `LiangJH360`，按 **Y** → **Artwork**，依次选择对应图片。
   - **PC 批量导入**：使用 **Aurora Asset Editor** 通过 FTP 连接主机，对 TitleID `FF4C0360` 导入以下槽位：

| Aurora 槽位 | 文件名 | 尺寸 |
| --- | --- | --- |
| Boxart（3D 盒装全封面） | `aurora_boxart_900x600.png` | 900×600 |
| Front Cover（正面封面） | `aurora_front_600x840.png` | 600×840 |
| Background（详情背景） | `aurora_bg_1280x720.png` | 1280×720 |
| Banner（横幅） | `aurora_banner_420x95.png` | 420×95 |
| Icon（图标） | `aurora_icon_64.png` | 64×64 |

3. **方式二：原生 Xbox 360 桌面快捷方式**
   - 使用 **QuickBoot** 或 **Shortcut360** 创建指向 `Hdd1:\LiangJH360\default.xex` 的 `CON` 快捷容器，封面选 `xbox_cover_256.png`（或 `aurora_front_600x840.png`），拷入 `Hdd1:\Content\0000000000000000\FF4C0360\` 即可。

> 游戏卡片封面批量转换工具：`python tools/make_covers.py <源图目录> <输出目录>`（需 Pillow，输出 256×256 PNG，文件名 = ROM 短名）。

# 8. 手柄键位

| 操作 | Xbox 360 手柄 | 键盘 |
| --- | --- | --- |
| 方向 / 移动 | 十字键 / 左摇杆 | 方向键 或 W / A / S / D |
| 游戏内 RetroPad B / A（下 / 右：FC B/A、PS1 ×/○、街机 1/2） | A / B（菜单中仍为 A 确认 / B 返回） | Z / X |
| 游戏内 RetroPad Y / X（左 / 上：FC 连发 B/A、PS1 □/△、街机 3/4） | X / Y（海报墙：X 收藏 / Y 预览存档） | C / V |
| SELECT / START | Back / Start（街机短按 R3 快捷投币） | Shift / Enter（街机按 5 或 Shift 投币） |
| L / R / L2 / R2 / L3 / R3 | LB / RB / LT / RT / L3 / R3 | Q / E / 1 / 2 / 3 / 4 |
| 海报墙切换分类 / 金手指翻页 | LB / RB | — |
| 刷新游戏库与外置盘收藏 | LB + RB | — |
| 海报墙打开游戏详情 | R3 | I |
| 详情切换栏目、成就或存档翻页 | LB / RB、LT / RT | Q / E、Z / C |
| 有即时存档时从详情页从头启动 | Start | F |
| 呼出 / 关闭游戏内悬浮菜单 | Back + Y | Esc |
| 即时存档 / 读档 | Back + LB / Back + RB | F5 / F7 |
| 退出游戏返回海报墙 | Back + Start | Alt + F4 |

- **PS1 渲染器**：游戏中按手柄 `Back + Y` 或键盘 `Esc`，进入【画面设置】→【PS1 专属设置】→【渲染器】。左右切换后选择【保存给当前游戏】或【保存为 PS1 默认】，退出游戏再进入。单游戏设置优先。
  - 默认使用 SwanStation HW。遇到文字黑块时，可先试 SwanStation 软件渲染，再试 Peops 或 Unai。仅硬件模式支持内部倍数、PGXP 和纹理过滤。外层画面滤镜对所有渲染器可用。
  - 若 Xenia 禁止写入游戏目录，菜单会提示保存失败。也可以在游戏同名的 `.opt` 文件中设置 `pcsxr360_gpu_renderer`，值 `0/1/2/3` 依次对应 Unai、Peops、SwanStation、SwanStation HW。多碟游戏以启动用的 `.m3u` 文件名为准。
- **游戏内悬浮菜单**：包含继续游戏 / [街机] 投币 (+1) / [多碟] 换盘 / 保存进度 / 读取进度 / 画面设置（含高级设置、按键、金手指与手柄速查）/ 换个游戏。
- **大字速查卡**：在前端侧栏底部绿色 Xbox 图标「设置」页或游戏内悬浮菜单「画面设置」中打开「手柄速查」，可随时查看 6 组常用组合键。

# 9. 许可

见 [LICENSE](LICENSE)（AGPL-3.0）。

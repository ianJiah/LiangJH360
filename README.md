# 前言

**感谢开源项目：[danibiker/Salvia: Simple libretro frontend capable of running on Xbox 360 and Windows](https://github.com/danibiker/Salvia)**

**感谢Gemini、GPT6.3**



​	之前，在xbox360主机上面游玩模拟器游戏使用的Retroarch 360 V3。最近，发现了Salvia模拟器，但是这两个模拟器都有一个共同点，就是界面老旧并且是英文，操作对于中年老登过于复杂了。

​	所以，我在Salvia的基础上进行了二次开发。目的是将所有模拟器核心统一到一个前端界面，动态加载不同模拟器核心。并且实现一个更为现代化的界面。（AI神力！！！）

​	**欢迎各大xbox360主机玩家使用，如果有任何问题，可以随时留言。**

​	注：本人不是专业的，不能解决所有问题。

# LiangJH360

​	Xbox 360 / Windows 双平台复古游戏前端，基于开源项目 [Salvia](https://github.com/danibiker/Salvia) 重构（GPL-3.0）。

​	**目前覆盖八个平台**：FC（红白机 / Nestopia）、世嘉 MD（Genesis-Plus-GX）、GB、GBC、GBA（共用 mGBA）、SFC（超级任天堂 / Snes9x）、街机（FBNeo）、PS1（PlayStation / PCSXR-360）。

## 特性

- 海报墙主界面：8 主机分类 + 4x2 卡片网格，中文标题由 `assets/db/games_index.dat` 离线索引映射，256x256 封面（ASCII 文件名，Xenia 兼容）
- 多 xex 进程接力架构：前端与核心为独立进程（Xbox 360 无动态库加载能力），游戏内 Back + Y（键盘 Esc）呼出动态悬浮菜单（街机含一键投币、PS1 多碟含可视换盘）
- 即时存档 3 槽位：保存/读取进度并生成 PNG 缩略图，换游戏返回主界面自动恢复光标
- 双语界面（简体中文 / English），管理员设置页切换，悬浮窗文案走 `assets/i18n/zh.ini` / `en.ini`
- 长辈友好：侧栏"选择 + A 确认"防误触、底部隐藏式管理员设置入口

# 界面预览

​	以下为 Windows 版界面截图，xbox360一样。

​	首先是前端主界面：

![主页海报墙与主机分类](docs/images/v12-home.png)

​	我的收藏：

![收藏游戏列表](docs/images/v12-favorites.png)

​	系统设置：

![语言、画面与音效设置](docs/images/v12-settings.png)

​	游戏内菜单：

![游戏内悬浮菜单](docs/images/v12-overlay.png)

​	游戏内存档：

![游戏内三个即时存档槽位](docs/images/v12-slot.png)

​	主界面存档预览：在主页选中游戏后按 **Y** 可以预览三个槽位。选中已有存档的槽位，按 **A** 即可从该进度继续游戏。

![主页存档预览面板](docs/images/v12-saves.png)

## 构建

​	**首先，下载源码。需要下载vs2010、vs2022、RXDK 360、XDKSetupXenon21256.3。**

- Windows：Visual Studio 2022（Win32 平台）
- Xbox 360：Visual Studio 2022 + RXDK（Xbox 360 平台）
- 一键打包：`tools\package_distro.bat`——构建双端前端与 `core_nes` / `core_sega` / `core_gba` / `core_snes` / `core_arcade` / `core_psx` 六个核心，同步产物与资产到部署目录，并执行 UTF-8 编码校验与 FATX 42 字符文件名检查
- 上游历史构建说明见 `docs/COMPILING.md`（VS2010 时代，仅作参考）

## 在 Windows 上批量导入中文游戏

解压 `Organizer.zip`，双击 `LiangJH360-Organizer.exe`。从源码构建时，在项目根目录用 PowerShell 运行 `.\tools\organizer\build.ps1`，压缩包会生成在 `build/release/`。

1. 每个平台准备一个来源文件夹。例如把 `怒之铁拳.md` 和 `怒之铁拳.jpg` 放在同一层。封面可选，支持 PNG、JPG 和 JPEG。
2. 在工具中选择「世嘉 MD」，再选择上述来源文件夹。一次只导入一个平台，尤其要分开存放不同平台的 ZIP。
3. 目标选择电脑上 LiangJH360 的安装根目录，也就是包含 `Roms` 和 `assets` 的那一层。点击「开始整理」，检查日志中的跳过或失败提示。
4. 将整理后的 `Roms/md/` 和 `assets/covers/md/` 合并到主机对应目录，重启前端。若电脑上没有完整的游戏库，先从主机复制该平台最新的 `games.txt` 到目标目录下的 `Roms/md/`，再整理，以免覆盖原来的标题。

工具保留来源文件，给游戏副本生成英文短名，并在 `Roms/md/games.txt` 写入 `短名=怒之铁拳`。同名封面居中裁剪为 256×256 PNG。重新导入时保留已有的自定义标题，修改前的标题表可从 `games.txt.bak` 恢复。

街机请保留 FBNeo 标准 ZIP 集名。PS1 多碟游戏请带齐 M3U、CUE 和对应轨道文件，清单使用来源目录内的相对路径。详见[整理工具说明](tools/organizer/README.md)。

## 部署目录结构

在 ROM 同目录编辑 `games.txt`，每行写一个标题，如 `contra=魂斗罗`。首次使用可将 `games.example.txt` 复制为 `games.txt`。保存后重启前端生效。各平台可单独命名，中文标题优先使用玩家设置，英文界面优先保留内置英文名。详见[游戏添加优化方案](docs/游戏添加优化方案.md)。

​	编译完成后，执行文件在build/bin/*/Release目录下。目录具体结构如下：

```
default.xex / LiangJH360.exe            前端（Xbox 360 为 default.xex，TitleID: FF4C0360）
core_nes.xex / core_nes.exe             FC 核心
core_sega.xex / core_sega.exe           MD 核心
core_gba.xex / core_gba.exe             GB / GBC / GBA 共用核心
core_snes.xex / core_snes.exe           SFC 核心
core_arcade.xex / core_arcade.exe       街机核心（FBNeo）
core_psx.xex / core_psx.exe             PS1 核心（PCSXR-360）
system\                                 BIOS（可选 gba_bios.bin；街机 neogeo.zip/pgm.zip；PS1 放入 scph*.bin）
Roms\nes / md / gb / gbc / gba / snes / arcade / psx    游戏 ROM（PS1 仅扫描 .chd/.m3u/.pbp/.cue，多碟用 .m3u）
assets\covers\nes / md / gb / gbc / gba / snes / arcade / psx 256x256 PNG 封面（<short_name>.png）
assets\db\games_index.dat               中文标题索引（crc32,short_name,title_zh,title_en）
assets\i18n\*.ini                       多语言文案
```

> Aurora 主页部署：将 `build/bin/Xbox360/Release/` 改名为 `LiangJH360` 放到 `Hdd1:\LiangJH360\`，Aurora 扫描根目录时仅显示 `default.xex` 一项（同级 `core_*.xex` 自动忽略）。`assets/aurora/` 附带完整 Aurora CoverFlow 封面、横幅与背景图。

封面批量生成：`python tools/make_covers.py <源图目录> <输出目录>`（需 Pillow，输出 256x256 PNG，文件名 = short_name）。

PS1 镜像压缩：`powershell -ExecutionPolicy Bypass -File tools/convert_psx_to_chd.ps1 -InputDir <源镜像目录>`（调用 `chdman` 生成单文件 `.chd`）。

​	将Release目录直接拷贝到xbox360主机硬盘的根目录即可，然后运行default.xex。

## 游戏收藏

​	在海报墙选中游戏后，按手柄 X 或键盘 X 收藏，再按一次取消。已收藏的游戏左上角显示红心。在侧栏“最近”下方选择“收藏”即可跨平台浏览和启动游戏。

​	收藏记录按平台和 ROM 文件名保存在可写数据目录的 `favorites.txt`。暂时未连接的游戏盘重新接入后，按 LB + RB 刷新即可恢复显示。

## 手柄键位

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

## 许可

- 本项目遵循 GPL-3.0（见 LICENSE）。
- 仓库不含任何游戏 ROM、BIOS 或受版权保护的资产。


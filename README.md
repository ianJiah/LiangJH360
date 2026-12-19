# LiangJH360

Xbox 360 / Windows 双平台复古游戏前端，基于开源项目 [Salvia](https://github.com/danibiker/Salvia) 重构（GPL-3.0）。

**目前覆盖八个平台**：FC（红白机 / Nestopia）、世嘉 MD（Genesis-Plus-GX）、GB、GBC、GBA（共用 mGBA）、SFC（超级任天堂 / Snes9x）、街机（FBNeo）、PS1（PlayStation / PCSXR-360）。

## 特性

- 海报墙主界面：8 主机分类 + 4x2 卡片网格，中文标题由 `assets/db/games_index.dat` 离线索引映射，256x256 封面（ASCII 文件名，Xenia 兼容）
- 多 xex 进程接力架构：前端与核心为独立进程（Xbox 360 无动态库加载能力），游戏内 Back + Y（键盘 Esc）呼出动态悬浮菜单（街机含一键投币、PS1 多碟含可视换盘）
- 即时存档 3 槽位：保存/读取进度并生成 PNG 缩略图，换游戏返回主界面自动恢复光标
- 双语界面（简体中文 / English），管理员设置页切换，悬浮窗文案走 `assets/i18n/zh.ini` / `en.ini`
- 长辈友好：侧栏"选择 + A 确认"防误触、底部隐藏式管理员设置入口

## 构建

- Windows：Visual Studio 2022（Win32 平台）
- Xbox 360：Visual Studio 2022 + RXDK（Xbox 360 平台）
- 一键打包：`tools\package_distro.bat`——构建双端前端与 `core_nes` / `core_sega` / `core_gba` / `core_snes` / `core_arcade` / `core_psx` 六个核心，同步产物与资产到部署目录，并执行 UTF-8 编码校验与 FATX 42 字符文件名检查
- 上游历史构建说明见 `docs/COMPILING.md`（VS2010 时代，仅作参考）

## 部署目录结构（build/bin/*/Release）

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

## GB 与 GBC

将 `.gb` 放入 `Roms\gb`，将 `.gbc` 放入 `Roms\gbc`，各自也可扫描单游戏 ZIP。封面分别放在 `assets\covers\gb` 和 `assets\covers\gbc`。两个平台复用 `core_gba`，原生存档和即时存档分别使用 `core_gb`、`core_gbc` 子目录，原有 GBA 存档仍在 `core_gba` 下。

## 游戏收藏

在海报墙选中游戏后，按手柄 X 或键盘 X 收藏，再按一次取消。已收藏的游戏左上角显示红心。在侧栏“最近”下方选择“收藏”即可跨平台浏览和启动游戏。

收藏记录按平台和 ROM 文件名保存在可写数据目录的 `favorites.txt`。暂时未连接的游戏盘重新接入后，按 LB + RB 刷新即可恢复显示。

## 手柄键位（docs/使用说明.md 6.1）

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

游戏内悬浮菜单：手柄 Back + Y/ 键盘 Esc 呼出（继续游戏 / [街机] 投币 (+1) / [多碟] 换盘 / 保存进度 / 读取进度 / 画面与辅助 / 换个游戏）。

## 许可

- 本项目遵循 GPL-3.0（见 LICENSE）；上游 Salvia 同为 GPL。
- 仓库不含任何游戏 ROM、BIOS 或受版权保护的资产；测试 ROM 目录（`test/roms/`、原始封面素材 `test/covers/`）已被 .gitignore 排除。

# LiangJH360 游戏整理工具

双击 LiangJH360-Organizer.exe，每次选一个平台和一个来源文件夹。将游戏和同名 PNG 或 JPG 放在同一层，例如「怒之铁拳.md」与「怒之铁拳.jpg」。选择包含 Roms 的安装根目录，点「开始整理」。建议先在电脑上的完整游戏库整理，重启前端即可刷新。

工具复制原文件，按内容生成短名，封面居中裁剪到 256×256。标题保存在 Roms/<平台>/games.txt，已有标题和封面优先。修改前会备份到 games.txt.bak。使用空目录输出时，避免直接覆盖主机已有的 games.txt，应先将原映射复制到目标平台目录再整理。

NGP 和 NGPC 共用 ngp 目录（.ngp、.ngc、.ngpc、.npc），N64 使用 n64 目录（.z64、.v64、.n64）。两者均需先解压。

街机请按游戏集版本选择 FBNeo、FBA 或 MAME 2003-Plus，分别导入 arcade、fba、mame 目录。保留原始 ZIP 集名，不要解压。中文名可写进 games.txt，工具保留内置标题。PS1 请将 M3U、CUE 和所有引用文件放在来源目录内，使用相对路径。工具会改写副本中的引用。缺失或无法解析的引用会显示在日志里。

向已有库追加时，请选择完整安装根目录。FC、MD、GB、GBC、GBA、SFC、NGP 和 N64 会在当前平台按文件内容查重。相同内容沿用原文件名，保留存档关联，缺少封面时可以补图。压缩包按整个文件比较，重新打包可能被识别为新游戏。街机和 PS1 继续按集名和光盘引用规则处理。

## 金手指导入

- **整理游戏时顺带导入**：勾选「同时导入同名金手指 (.cht)」（默认开启），将 `魂斗罗.cht` 与游戏放在同一层，工具会自动转为 UTF-8 并写入 `data/cheats/<目标目录>/<短名>.cht`（GB / GBC 分别写入 `gb/`、`gbc/` 目录，避免共用 `core_gba` 时同名游戏冲突）。
- **独立「导入金手指」标签页**：支持选择或直接拖入单个 `.cht`、整个 `.cht` 文件夹，或 MAME `cheat.dat`。工具会自动识别 UTF-8 / BOM / GBK 编码，按英文短名、`games.txt` 中文名和 `assets/db/games_index.dat` 匹配已导入的游戏（优先 GameShark / Game Genie，自动跳过 Game Buster），默认勾选「自动将英文金手指描述翻译为中文」（内置 `cheat_zh_dict.txt` 词典并自动解码 HTML 转义符；采用兼容 RetroArch 的**中英双语格式**：保留英文 `cheatN_desc` 并将中文写入 `cheatN_desc_zh`，游戏内按界面语言自动切换，缺失时自动回退），覆盖前备份为 `.cht.bak`。选择 `cheat.dat` 时仅导出 `Roms/mame/` 中已存在的街机游戏。
- 命令行模式：
  - 导入：`LiangJH360-Organizer.exe --import-cheats <平台或 all> <文件或目录> <LiangJH360 根目录> [--no-translate]`
  - 单独双语化/翻译：`LiangJH360-Organizer.exe --translate-cheats <文件或目录> [--backup] [--overwrite-zh]`

开发者可在 PowerShell 运行 tools/organizer/build.ps1 构建，再运行 tools/organizer/test.ps1 验证。

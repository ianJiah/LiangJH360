# LiangJH360 游戏整理工具

双击 LiangJH360-Organizer.exe，每次选一个平台和一个来源文件夹。将游戏和同名 PNG 或 JPG 放在同一层，例如「怒之铁拳.md」与「怒之铁拳.jpg」。选择包含 Roms 的安装根目录，点「开始整理」。建议先在电脑上的完整游戏库整理，重启前端即可刷新。

工具复制原文件，按内容生成短名，封面居中裁剪到 256×256。标题保存在 Roms/<平台>/games.txt，已有标题和封面优先。修改前会备份到 games.txt.bak。使用空目录输出时，避免直接覆盖主机已有的 games.txt，应先将原映射复制到目标平台目录再整理。

街机请使用标准 FBNeo 集名，中文名可写进 games.txt，工具保留内置标题。PS1 请将 M3U、CUE 和所有引用文件放在来源目录内，使用相对路径。工具会改写副本中的引用。缺失或无法解析的引用会显示在日志里。

开发者可在 PowerShell 运行 tools/organizer/build.ps1 构建，再运行 tools/organizer/test.ps1 验证。

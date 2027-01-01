# LiangJH360 与 Salvia 功能差距

## 比较范围与最新进展

初始差距基线以 `84c23f22`（相对 v2.1.0）对照上游 Salvia ([bd7a0567](https://github.com/danibiker/Salvia/tree/bd7a0567ac7b949412c57e30cc0918499e80c64c)) 整理。随后 **v2.2.0 (`55f7a5d6`)** 与当前开发版 **v2.3.0-dev** 已陆续补齐大部分高频差距，下表按最新实现状态同步标注：

- **已在 v2.2.0 补齐**：10 槽即时存档统一与直读、P1～P4 独立改键与连发、通用核心选项页（单游戏/默认覆盖）、整数缩放 / 2～5 倍快进 / FPS 显示 / 组合快捷键编辑。
- **已在 v2.3.0-dev 补齐**：街机四项筛选（厂商 / 年份 / 系统 / 仅父集）、卡带平台 `@合集名.zip` 多级浏览与按需解压、复用 Genesis Plus GX 扩展 4 个世嘉平台（SMS / Game Gear / SG-1000 / Sega CD）、新增 Beetle PCE 核心覆盖 PC Engine / SuperGrafx / PC Engine CD（共计 **11 核心 / 19 平台**）。

按“海报墙启动 → 核心运行 → 新版悬浮菜单 → 回到海报墙”判断普通玩家能否使用功能；新增核心与光盘平台在 Windows 自动化链路已验证，Xbox 360 真机与 Xenia 仍需单独实测。

## 为什么工程里有代码，玩家却找不到功能

[Salvia.vcxproj](../src/salvia/Salvia.vcxproj#L2036) 同时编译旧菜单、新悬浮菜单和部分网络模块。[updateMenuOverlay](../src/salvia/io/inputsmenu.h#L594) 优先调用 [liangjhQuickOverlayUpdate](../src/salvia/menus/quickoverlay.cpp#L2082)，正常悬浮状态下会提前返回。新版只定义了[九种界面状态](../src/salvia/menus/quickoverlay.cpp#L32)。此外，[核心启动](../src/salvia/salvia.cpp#L3722) 在有 LiangJH 启动上下文时跳过旧网络初始化块。恢复在线功能时要独立检查网络初始化、资源路径和服务可用性。

## 现有平台功能对照状态

| 功能 | 当前状态 | 备注 / 可复用位置 |
|---|---|---|
| 即时存档 | **已完成（v2.2.0）** | 统一为 10 槽（`.state`～`.state9`），海报墙 Y 键预览、游戏内翻页选槽与启动直读均已对齐。 |
| 多手柄与连发 | **已完成（v2.2.0）** | 游戏内「按键设置」支持 P1～P4 独立改键与单键连发及单游戏/默认保存；「高级设置」支持组合快捷键调整。 |
| 核心选项 | **已完成（v2.2.0）** | 新增通用「核心选项」浏览、修改及单游戏/核心默认覆盖保存；PS1 另保留专属画质与渲染器页。 |
| 画面与性能 | **已完成（v2.2.0）** | 「高级设置」已接入整数缩放（自动/1～5x）、2～5 倍快进、FPS 显示与快捷键；仍缺超扫描及部分平台 50 Hz 细项入口。 |
| PS1 光盘与记忆卡 | **部分支持** | 支持 `.m3u` 换盘；海报墙系统设置已移除多余的 PS1 BIOS 入口（底层 `@bios-only` 仍保留），缺旧菜单「按文件临时挑盘」路径。 |
| 街机筛选 | **已完成（v2.3.0-dev）** | 侧栏选中 FBNeo / FBA / MAME 按 `X` 可按厂商、年份、系统、仅父集筛选（`assets/db/arcade.tsv`、`mame.tsv`）。 |
| 压缩包合集 | **基本完成（v2.3.0-dev）** | 卡带平台已支持 `@合集名.zip` 多级浏览、收藏/存档/搜索与按需解压；`.7z` 尚未注册。 |
| 外设 | **未完成** | 保留鼠标、光枪回调和 `hidmouse` 目录，缺新版端口设备选择（如 DualShock / GunCon）与准星设置。[设备输入](../src/salvia/salvia.cpp#L2210)、[旧菜单](../src/salvia/menus/gestormenus.cpp#L824) |
| 在线资料 | **未完成** | 缺 ScreenScraper 抓取、GameFAQs 攻略、在线金手指/BIOS 更新入口；保留本地索引、封面与整理工具导入。[抓取模块](../src/salvia/http/scrapper.cpp)、[攻略模块](../src/salvia/http/gamefaqs.cpp) |
| 前端个性化 | **部分支持** | 已有中英文切换与统一菜单背景音乐；缺原版 16 语种完整覆盖、按系统选曲、动态/静态背景切换。[语言资源](../assets/i18n)、[菜单音乐](../src/frontend/ui_audio.cpp#L315) |

> **说明**：快进默认使用 `Back + R3` 触发，默认 3 倍（可在「高级设置」改为 2～5 倍），实际倍率受核心与设备性能影响；街机短按 `R3`（未按 `Back` 时）投币与组合键已做区分。

## 已移除的模块和平台

Git 提交 733abbd9 删除了成就、徽章下载、CHD 成就识别、SQLite 相关文件和 MIDI 合成器等。[v2.1.0 发布记录](发布记录/v2.1.0.md#L10) 明确说明曾精简核心。需要恢复时可先比较该提交的父版本，避免把旧前端一起引回。

| 类别 | 缺少内容或替代情况 |
|---|---|
| RetroAchievements | 登录、游戏识别、成就进度、徽章与硬核模式相关集成已移除。需重新验证存读档限制和联网生命周期。 |
| MIDI | 前端 MIDI 合成、SC-55、MT-32 等实现已移除。主要关联 DOS、X68000、Doom，现有平台优先级较低。 |
| 可评估复用现有核心 | **已完成（v2.3.0-dev）**：[Genesis Plus GX](../third_party/libretro/genesis-plus-gx/libretro/libretro.c#L3131) 已在[平台表](../include/liangjh/platforms.inc#L15) 开放 Master System、Game Gear、SG-1000、Sega CD。32X 仍需另评 PicoDrive。 |
| 主机与掌机 | PC Engine / SuperGrafx / PC Engine CD **已完成（v2.3.0-dev，Beetle PCE）**；仍缺 WonderSwan / Color、Virtual Boy、Lynx、3DO、Atari 2600 / 5200、32X 等独立入口。 |
| 电脑与其他系统 | MSX 系列、Spectrum、DOSBox Pure、ScummVM、C64、X68000、Amiga、Atari 8 位电脑等未按原版提供。FBNeo 的其他系统模式也未独立注册。 |
| 独立游戏引擎 | TyrQuake、PrBoom、Cannonball 未纳入。 |
| 备选核心 | GB/GBC 已由 mGBA 覆盖，缺 Gambatte。另缺 VBA-Next、Snes9x 2010、PicoDrive 等备选路径。NGP 有 Beetle NGP，未单列 FBNeo 版 NGP 入口。 |

以上按 Salvia README 宣称的功能与重制版当前[19 个平台、11 个核心](../include/liangjh/platforms.inc) 对照。上游工程中仅残留配置名的实验性核心不计入。扩展名声明也不能替代双端启动验证。

## 后续建议方向

1. **界面与真机打磨**：优化 19 平台扩展后的侧栏与海报墙 UI 交互体验，并在 Xbox 360 真机与 Xenia 上实测 `core_pce.xex`、Sega CD / PCE CD（含 BIOS、音轨与换盘）及 `@*.zip` 合集。
2. **外设与进阶画质**：按需补齐端口设备选择（如 PS1 DualShock / GunCon）与超扫描、同步策略等细项入口。
3. **联网、成就与其余核心**：资料抓取可优先在 Windows 整理工具端评估；RetroAchievements 需独立评估 Xbox 360 网络、内存及硬核模式；其余主机/电脑核心按玩家需求逐步引入。

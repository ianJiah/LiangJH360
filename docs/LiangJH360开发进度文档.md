# LiangJH360 开发进度文档

> [!NOTE]
> **历史文档，已归档。** 本文档记录早期阶段（含 `v1.1` / `SFC` 四平台时期）开发日志。后续版本变更请查阅 `docs/发布记录/`（[v1.5](发布记录/v1.5.md)、[v1.6](发布记录/v1.6.md)、[v1.7](发布记录/v1.7.md)、[v1.8](发布记录/v1.8.md)、[v1.9](发布记录/v1.9.md)）及 [liangjh360_v2_0_0.md](liangjh360_v2_0_0.md)。

- 文档版本：v1.1
- 更新日期：2026-12-15
- 对应设计文档：`docs/LiangJH360设计文档v1.2.md`
- 当前阶段：阶段二（SFC / `core_snes` 扩展）完成（FC / MD / GBA / SFC 四平台双端构建、Win32 与 Xenia 验证通过）

---

## 一、项目概况

LiangJH360 是基于 Salvia 源码基线的 Xbox 360 复古游戏模拟器前端，目标是运行在 RGH/JTAG 自制系统主机上，同时保留 Windows 开发调试能力。

核心架构：

- **独立前端 + 多核心执行器**：`LiangJH360.xex/.exe` 负责海报墙与调度，各机种独立核心执行器 `core_nes` / `core_sega` / `core_gba` / `core_snes` 与前端同置运行根目录（`build/bin/*/Release/`），保证双端 `game:\` 挂载一致。
- **LaunchContext 进程接力**：前端通过 Xbox `XSetLaunchData` / Windows `--launch-context` 传递 512 字节启动上下文，核心执行器静默加载 ROM；退出时回写 `MODE_RETURN_MENU` 并回跳前端。
- **技术栈**：C++03、D3D9、SDL 1.2、SDL_ttf、SDL_image、XAudio2、RXDK-360、VS2022。
- **语言**：默认简体中文，支持中英文切换；新增源文件统一 UTF-8 BOM。

---

## 二、分阶段完成情况

### 阶段一：工程基线与环境验证

**目标**：验证 Salvia 源码可在 VS2022 + RXDK-360 下完成 Windows / Xbox 360 双端构建，并建立 LiangJH 自有工程骨架。

已完成：

- 克隆并整理 Salvia 源码树，确认原版工程结构与多 xex 架构。
- 完成双端依赖库构建：
  - zlib、libSDLx360、SDL_ttf360、libjpeg、libpng、SDL_image、wolfssl、libcurl、minizip、rcheevos。
- 完成 Salvia `Release_Nestopia` 双端基线构建：
  - Windows：`DistroWin\Nestopia.exe`
  - Xbox 360：`Distro360\Nestopia.xex`
- 新建 `liangjh\LiangJH360.sln` 工程骨架：
  - `LiangJH_Common`：LaunchContext、跨端小端序读写、PlatformLauncher、LocaleManager
  - `LiangJH360`：前端主程序骨架
  - `CoreRunner_NES`：核心执行器模板骨架
- 建立部署目录：`DistroWin\`、`Distro360\`。

**关键修复**：

- RXDK-360 的 `VectorIntrinsics.h` 补充 `__SIZE_TYPE__` 兼容定义。
- `xbox_intellisense_platform.h` 补充 `__builtin_constant_p` 兼容定义。
- 修复 `src\io\keyboard.h` 的坏字符并补充 `#pragma once`。
- 修复 `src\utils\langmanager.h` 的 Latin-1 `ñ` 吞掉 `get` 声明问题。
- 补齐 Windows 端 SDL 1.2.14 / SDL_image 1.2.12 / SDL_ttf 2.0.11 开发包。
- Windows 端采用 Windows SDK 7.0A + NuGet `Microsoft.DXSDK.D3DX`（解压至 `libs\dxsdk`），并补充 `winapifamily.h` 兼容头。
- `libpng.vcxproj` 补充 PCH 输出路径。
- `Salvia.vcxproj` 增加 RXDK/SDK 路径宏。

**验证结果**：

- `LiangJH_Common`、`LiangJH360`、`CoreRunner_NES` Win32 / Xbox 360 均构建成功。
- Windows 端运行验证：`LaunchContext size = 512 bytes`，核心运行器可读取 ROM 路径、语言、存档槽。

---

### 阶段二：海报墙 UI 原型

**目标**：完成 15% 侧边栏 + 85% 海报墙的 Windows 可交互原型。

已完成：

- 新增 `D3D9Canvas` 渲染层：
  - 圆角矩形填充、描边、荧光绿外发光；
  - D3DX 字体渲染（20/24/26/34/64px）；
  - PNG 截图输出能力。
- 新增 `PosterWall` 主界面：
  - 1280×720 基准分辨率；
  - 左侧 192px 分类栏：红白机 / 世嘉 / GBA / 街机；
  - 右侧 4×2 卡片网格：236×276 卡片、圆角 16px、投影；
  - 焦点卡片：4px `#107C10` 边框 + `#22C55E` 外发光 + 1.05 倍平滑放大；
  - 底部 A/Y/B 操作提示与右上角语言提示。
- 交互：
  - 方向键 / WASD 移动焦点；
  - Q/E 切换分类；
  - A/Enter 启动核心执行器；
  - Y 显示存档提示；
  - B 返回分类栏；
  - L 切换中英文；
  - Esc 退出。
- 中文/英文双语渲染验证。

**验证结果**：

- Windows UI 自测 `--frames 60` 通过，无崩溃。
- 截图：
  - `liangjh\bin\Release\Win32\ui_preview.png`（中文）
  - `liangjh\bin\Release\Win32\ui_preview_en.png`（英文）

---

### 阶段三：核心运行器与游戏内悬浮菜单

**目标**：完成 NES 核心执行器、LaunchContext 静默启动、5 按钮悬浮菜单和回跳前端闭环。

已完成：

- Salvia 核心运行器接入 LaunchContext：
  - Xbox：`XGetLaunchDataSize` / `XGetLaunchData`
  - Windows：`--launch-context <file>`
  - 读取成功后自动 `launchGame(ctx.rom_path)`，并按 `lang_code` 设置菜单语言。
- 新增 `src\menus\quickoverlay.cpp/.h`：
  - Back(SELECT) 单键呼出；
  - 5 按钮：继续游戏 / 保存进度 / 读取进度 / 画面与辅助 / 换个游戏；
  - 左右切换焦点、A 确认、B/SELECT 返回；
  - 保存/读取复用 Salvia `StateSram`；
  - “换个游戏”保存 SRAM 后回跳 `LiangJH360.xex/.exe`。
- 前端 A 键启动目标切换为实际核心执行器：
  - Windows：`Nestopia.exe`
  - Xbox 360：`game:\cores\Nestopia.xex`
- 增加 `--auto-launch` 与 `--overlay-test` 自测参数。

**验证结果**：

- Windows 下 `LiangJH360.exe --auto-launch` 成功拉起 `Nestopia.exe`，核心加载返回成功，进程稳定运行。
- 5 按钮悬浮菜单截图验证：`DistroWin\quick_overlay.bmp`（后续阶段已被 3 槽存档界面截图覆盖，当前该文件为 3 槽界面示例）。
- 悬浮菜单中文、绿色选中框显示正常。

---

### 阶段四：多核心覆盖与三槽存档界面

**目标**：补齐多机种核心执行器、完善存档 UI、完成部署目录。

已完成：

- 构建四个机种核心执行器（Win32 + Xbox 360 全部成功）：

| 机种 | 核心 | Win32 产物 | Xbox 360 产物 |
|---|---|---|---|
| NES | Nestopia | `DistroWin\Nestopia.exe` | `Distro360\cores\Nestopia.xex` |
| GBA | Gambatte | `DistroWin\Gambatte.exe` | `Distro360\cores\Gambatte.xex` |
| SEGA | Genesis-Plus-GX | `DistroWin\Genesis-Plus-GX.exe` | `Distro360\cores\Genesis-Plus-GX.xex` |
| 街机 | FBNeo | `DistroWin\fbneo.exe` | `Distro360\cores\fbneo.xex` |

- FBNeo 旧版 VS2010 工程修复：
  - 补充 `st018.cpp` 到 360 工程；
  - 在 `cart.cpp` 增加 `snes_st018_init` 可见声明，解决编译错误。
- 前端按分类映射核心与 ROM 目录：
  - 红白机 → `Nestopia`，`Roms\nes`
  - 世嘉 → `Genesis-Plus-GX`，`Roms\md`
  - GBA → `Gambatte`，`Roms\gba`
  - 街机 → `fbneo`，`Roms\arcade`
- 新增 `--category 0~3` 自测参数。
- 三槽缩略图存档界面：
  - 保存/读取进度进入 3 槽选择；
  - 读取 `StateSram` 保存的 PNG 缩略图；
  - 无存档显示“无缩略图”；
  - A 确认、左右切换、B/SELECT 返回。
- 部署目录：
  - `Distro360\LiangJH360.xex`
  - `Distro360\cores\{Nestopia,Gambatte,Genesis-Plus-GX,fbneo}.xex`
  - `Distro360\assets\`（含 `NotoSansSC-Regular.ttf`）
  - `DistroWin\LiangJH360.exe`
  - `DistroWin\{Nestopia,Gambatte,Genesis-Plus-GX,fbneo}.exe`
  - Windows 运行所需 SDL DLL 与 assets。

**验证结果**：

- 四机种核心执行器 Win32 / Xbox 360 构建均成功（EXIT 0）。
- 前端 Win32 / Xbox 360 构建均成功。
- 3 槽存档界面截图验证通过：`DistroWin\quick_overlay.bmp`。
- NES 的 LaunchContext 静默启动链路已实测通过。
- GBA / 世嘉 / 街机目前完成构建与启动路径映射验证，尚无实际 ROM 做运行时验收。

---

### 阶段五：下一步开发指导文档第 1～3 步落地（2026-12-07）

**目标**：按 `doc/LiangJH360 下一步开发与真机适配指导文档.md` 第 1～3 步，完成核心改名、GBA 核心修正、动态数据链路、手柄导航、封面缓存与 Xbox 端文字渲染。

已完成：

- **核心改名三处联动**：
  - `Salvia.vcxproj` 新增 `EMU_OUT_NES/SEGA/GBA/ARCADE=core_*` 输出宏，四个目标配置的 `TargetName`/`ImageXexOutput`/`EMU_LIB_NAME` 全部切换为规范名。
  - 运行器 `emuCanLaunchGame()` 增加规范名自匹配兜底；`initObjects` 将 `ConfigEmu::executable` 回填为实际文件名实现配置自愈。
  - 新增 `CoreIdentity`（`core_identity.h/.cpp`）：核心名映射与旧存档目录幂等迁移（Nestopia/Gambatte/Genesis-Plus-GX/fbneo → core_*）。
- **四核心规范名产物（Win32 + Xbox 360 全部构建成功）**：
  - `DistroWin\core_nes.exe` / `core_sega.exe` / `core_gba.exe` / `core_arcade.exe`
  - `Distro360\cores\core_nes.xex` / `core_sega.xex` / `core_gba.xex` / `core_arcade.xex`
- **GBA 核心切换 mgba**：
  - 修复 mgba 源码 UTF-8 无 BOM 编译错误（`gb\overrides.c`、`gba\overrides.c`、`libretro_core_options_intl.h` 等）。
  - 补齐 `libretro/mgba/src/platform/xbox360/version.c` 与 D3DX 头路径。
  - `mgba.lib` Win32 + Xbox 360 构建成功，`core_gba.exe/.xex` 产出。
- **前端视觉修复**：
  - 首卡首帧即渲染 4px `#107C10` 描边 + `#22C55E` 外发光 + 1.05 倍缩放（`Init()` 直接置 `focus_scale_=1.05`）。
  - 占位卡封面区改画机种手柄简笔画，标题仅在底部显示一次。
  - `MODE_RETURN_MENU` 回跳时按 `last_category_idx/last_game_page/last_game_slot` 恢复分类、页码与卡片焦点。
- **真实数据链路**：
  - 新增 `RomScanner`：程序同级 `Roms\<sys>\` 优先、工作目录回退；扩展名白名单、隐藏/临时文件过滤、稳定排序、FATX 42 字符告警、CRC32。
  - 新增 `OfflineIndex`：`assets/db/games_index.dat`（二进制小端或 UTF-8 CSV）加载，CRC32→短名两级匹配，缺失/损坏降级。
  - `PosterWall` 改为动态列表 + 8 卡分页 + 右上角“第 X/Y 页”；分类切换回第 1 页；空分类显示“该分类暂无游戏”。
  - `TriggerLaunch` 使用真实 ROM 绝对路径 + 规范核心名启动；ROM/核心缺失时 Toast 提示并记录日志。
- **XInput 手柄前端导航**：
  - 新增 `GamepadInput`：动态加载 `xinput1_4/1_3/9_1_0.dll`，0 号手柄轮询，未连接自动回退键盘。
  - 死区 8000（斜向只取主轴）；`DirRepeater` 连发节流（首次立即、350ms 后每 120ms）。
  - A 启动 / Y 存档入口 / B 返回侧栏（再次按 B 弹出退出确认框）/ LB·RB 切换分类；退出确认框屏蔽背景输入。
- **封面纹理 LRU**：
  - 新增 `TextureLRUCache`：24 槽 LRU，DDS(DXT1) 优先 → PNG，等比缩放居中裁剪，加载失败降级占位并记录 `cover load failed`。
  - 退出时 `created == released`、条目 0。
- **Xbox 端文字渲染（SDL_ttf360）**：
  - `D3D9Canvas::DrawText` Xbox 分支使用 `TTF_RenderUTF8_Blended` 生成字形表面 → `D3DFMT_A8R8G8B8` 纹理 → `LockRect` 逐像素 `SwizzleARGB` 大端重排。
  - 文字纹理缓存上限 128 条，LRU 淘汰；字体缺失/渲染失败跳过绘制并记录日志。
  - 新增最小 HLSL quad 管线（vs_3_0/ps_3_0）用于 Xbox 端文字与封面纹理绘制。
- **诊断参数**：
  - `--dump-roms` / `--dump-cache` / `--input-log` / `--stats` / `--dump-launch` / `--test-pixel-swizzle` / `--test-dir-repeater`。
  - `--page N` 用于分页自测；`--launch-context` 返回上下文恢复自测。

**验证结果**：

- `LiangJH360.sln` Win32 与 Xbox 360 Rebuild 均 EXIT 0。
- 四核心 Win32 + Xbox 360 构建 EXIT 0。
- 首帧截图：首卡绿框/外发光/1.05 倍正常；中英文标题显示正常；占位图标与真实封面混排正常。
- `--test-pixel-swizzle` 输出 `0x80FF0000`；`--test-dir-repeater` 三项节流用例全部通过。
- `--dump-roms` 正确扫描 22 个 NES 文件并命中中文索引；`--dump-launch` 输出 `core_nes.exe + 真实 ROM 路径 ok=1`。
- 返回上下文截图：GBA 分类第 2 张卡片恢复绿框。
- 容错：索引缺失、空分类、0 字节封面均不崩溃且有日志。
- 性能：`--frames 60 --stats` 平均帧时间 2.85ms（首帧 46ms 含初始化）。
- **测试 ROM 已就位**：`test_rom\` 共 19 个真实 ROM（NES 5 / SEGA 8 / GBA 6），可用于真实 ROM 加载、画面与音频验收。文件名含中文与空格：Windows/Xenia 端可直接使用；Xbox FATX 部署前需按 42 字符限制短名化。阶段七已把 5 个 NES ROM 同步到 `Distro360\Roms\nes`。

---

### 阶段六：Xbox 端形状绘制 HLSL 管线（2026-12-07）

**目标**：解决 Xbox 360 D3D9 无固定功能顶点管线导致海报墙形状（圆角矩形/描边/外发光）不显示的问题；Windows 默认固定管线零回归。

已完成：

- **新增 `ShapePipeline` 模块**（`liangjh/common/include/shape_pipeline.h`、`src/shape_pipeline.cpp`）：
  - 独立于文字/封面管线的 VS、PS、顶点声明对象，互不污染。
  - `ShapeVertex` = `float4 POSITION + D3DCOLOR COLOR`（20 字节，编译期断言）。
  - 同一份 HLSL 源码双端编译：Xbox `vs_3_0/ps_3_0`；Windows 探针 `vs_3_0 → vs_2_0` 降级。
  - 常量寄存器 `g_proj=(2/W,-2/H,-1,1)`，不硬编码 1280×720；`SetViewport` 支持设备重建。
  - 状态脏标记 + 惰性重设：文字/纹理绘制后置脏，下一形状批次前重设 decl/VS/PS/常量。
- **`D3D9Canvas` 双后端分派**：
  - Windows 默认 `SHAPE_BACKEND_FIXED`，`DrawTriangleFan/DrawTriangleList` 原固定管线语句逐句保留，像素零回归。
  - Xbox 使用 `SHAPE_BACKEND_HLSL`，`Vertex → ShapeVertex` 逐字段转换后提交。
  - 新增 `FillTriangle`、`SetShapeBackend`、`SetShapeForceCompileFail`、`FrameShapeStats`、`ShapeResources`、`DumpShapeStats`、`DumpShapeTotals`。
- **探针页与诊断**：
  - `PosterWall::RenderShapeProbe`：红三角、蓝方块、radius 0/12/16/28/48、alpha 128/42、thickness 1/2/4 × radius 8/16/28、glow_layers 1/3/6、文字/形状交替带。
  - 新增参数：`--shape-probe`、`--shape-backend=fixed|hlsl`、`--shape-stats`、`--device-cycle=N`、`--shape-force-compile-fail`、`--test-shape-transform`、`--test-shape-shader`、`--test-shape-degenerate`。
  - Xbox 端文件开关：`game:\shape_probe.flag`、`game:\shape_force_compile_fail.flag`。
- **异常降级**：
  - 着色器编译失败 → `shape shader compile failed` 日志、形状跳过、文字/封面/清屏继续。
  - 空顶点/顶点不足/退化参数全部安全返回；`--test-shape-degenerate` 覆盖通过。

**验证结果**：

- Win32 与 Xbox 360 构建均 EXIT 0，`LiangJH360.xex` 生成。
- `--test-shape-transform` 输出 `shape transform ok`；`--test-shape-shader` 输出 `shape shader ok`；`--test-shape-degenerate` 输出 `SHAPE_DEGENERATE_OK`。
- `--shape-probe --shape-backend=fixed` 与 `--shape-probe --shape-backend=hlsl` 截图布局/颜色一致（红三角、5 档圆角、2 档 alpha、9 组描边、3 档发光、交替带均正常）。
- `--shape-stats --shape-backend=hlsl --frames 5`：每帧 3678 顶点、71 次调用、单次峰值 192、decl/vs/ps 各 15 次、rs 5 次，全部满足预算（≤8000/≤96/≤512/≤48/≤32）。
- `--device-cycle=3`：`last_created=3 last_released=3 total_created=9 total_released=9 outstanding=0`。
- `--shape-stats` 退出后 `created=3 released=3 outstanding=0`。
- `--shape-force-compile-fail`：日志 `shape shader compile failed`，程序继续运行。
- 默认 fixed 后端 `--frames 60 --screenshot win_regress.png` 与改造前基线 `final_zh.png` 像素差异 0（230400 采样点全部一致）。
- `--stats --frames 600`：平均 2.64ms、最大 16ms，优于改造前基线。

**已知待办**：Xbox 真机/Xenia 实机验证（无真机环境）；Xbox 端 `D3DRS_HALFPIXELOFFSET` 半像素补偿需在 Xenia 确认。

---

### 阶段七：Xbox 端中文乱码修复 / UTF-8 全链路（2026-12-07）

**目标**：修复 Xenia 运行 Xbox 前端时侧栏、卡片标题、底部提示中文乱码；统一 Windows / Xbox 两端字符串与文本纹理编码。

**根因**：
- XDK 编译器不支持 `#pragma execution_character_set`（构建日志 `C4068 unknown pragma`），Xbox 端中文字面量实际为本地 GBK；obj 中 `红白机`=`BA EC B0 D7 BB FA`、`大金刚`=`B4 F3 BD F0 B8 D5` 可证。
- 首次修复把 Xbox 文本渲染改为 `TTF_RenderUTF8_Blended`，GBK 字节被当 UTF-8 解码，中文显示为方块/乱码；ASCII 正常，因此表现为“部分文字异常”。
- `Distro360\assets\db\games_index.dat` 原为 UTF-8，与 Xbox 端 GBK 渲染链路不匹配。
- XDK 运行时对 CP936 的 `MultiByteToWideChar` 支持不可靠（早期 `GbkToUnicode` 版本仍乱码），不能依赖系统代码页。

**已完成**：
- Windows 编译单元继续 UTF-8（VS2022 支持 pragma）；Xbox 端移除该 pragma，避免 C4068 警告。
- Xbox 端改用内置 GBK→Unicode 码表（`assets/db/gbk_map.dat`，23940 项、47880 字节），运行时转 Unicode 后走 `TTF_RenderUNICODE_Blended`，不依赖 XDK 的 CP936。
- `games_index.dat` 按平台部署：阶段七时 `DistroWin` 为 UTF-8、`Distro360` 为 GBK；阶段八起两端统一 UTF-8。
- 文字纹理改为 2 次幂尺寸、内容区外清零，UV 只映射实际字形区域；采样改为 `D3DTEXF_POINT`，规避 Xbox/Xenia 非 2 次幂线性纹理采样异常并保证 1:1 清晰。
- `RomEntry` / `DisplayCard` 新增 `display_name`：Windows 端 ANSI（CP_ACP）→UTF-8（阶段八起已是 UTF-8 的文件名跳过转码），Xbox 端保持 GBK；标题回退与马里奥/大金刚关键字判断使用 `display_name`。
- 卡片标题按字符数选择字号，超宽时按字符边界截断并追加省略号，修复首卡长标题左侧裁切。
- 长标题的长度统计与截断在阶段七按平台字符集处理（Windows UTF-8 / Xbox GBK）；阶段八改为按字符串实际编码自适应，UTF-8 资产与 GBK 字面量共用一套边界逻辑。
- Windows 窗口标题改用 `SetWindowTextW`，避免 UTF-8 字面量经 ANSI 窗口 API 乱码。
- 新增工具 `tools/gen_gbk_map.ps1` 生成 GBK 码表。

**验证结果**：
- Win32 / Xbox 360 Rebuild 均 EXIT 0，`error` 计数 0，Xbox 构建不再出现 C4068。
- obj 编码验证：Xbox 中文字面量为 GBK；Windows 为 UTF-8。
- Windows 首帧截图回归正常（`DistroWin\regress_after_gbk.png`、`regress_after_truncate.png`），侧栏、卡片标题、底部提示完整。
- GBK 码表抽查：机=`673A`、语=`8BED`、言=`8A00`、魂=`9B42`、红=`7EA2` 等全部正确。
- `Distro360\LiangJH360.xex`（23:05）、`assets/db/gbk_map.dat`、GBK 版 `games_index.dat` 已同步更新。

**待验证/注意**：
- Xenia / Xbox 真机中文显示与字体清晰度待复测。
- Xbox 端 ROM 文件名回退标题的编码取决于主机文件系统；建议使用短英文名并命中索引，真机 FATX 亦要求短名。
- Windows 日志文件为 UTF-8 字面量与 ANSI 路径混合编码，控制台中文日志可能乱码，不影响 UI 与日志文件内容。

---

### 阶段八：UTF-8 资产强校验与汉字右侧裁切修复（2026-12-08）

**目标**：消除 Xbox 端对游戏名等外部字符串的无条件代码页转码，统一外部资产为 UTF-8；修复「红白机」「魂斗罗」「切换语言」等末字右侧 1~2 像素裁切。

**已完成**：
- 新增 `liangjh/common/include/text_encoding.h`：严格 `IsValidUtf8`（拒绝超长编码、代理区、越界码点、截断序列）与 `SanitizeToUtf8`（合法 UTF-8 原样返回；Windows 端兼容旧 GBK 资产；Xbox 端非法字节过滤为 `?`）。
- Xbox `D3D9Canvas::GetTextTexture` 改为双路径：`IsValidUtf8` 通过时走 `TTF_RenderUTF8_Blended`，不再对 UTF-8 资产做二次转码；仅源码内联 GBK 字面量回退 `GbkToUnicode` + `TTF_RenderUNICODE_Blended`。
- `Distro360/assets/db/games_index.dat` 由 GBK 转为 UTF-8，与 `DistroWin` 完全一致；`OfflineIndex::Load`、`LocaleManager::Load` 对非法 UTF-8 值兜底并记录 `index/locale encoding` 警告。
- `RomScanner::AnsiToUtf8` 先校验 UTF-8，已是 UTF-8 的文件名不再二次转码；Xbox FatX 名保持原样，由渲染层分流。
- 卡片标题 `TextLength` / `TextTruncate` 改为按实际编码自适应：UTF-8 按码点边界、GBK 按双字节边界，省略号分别为 `E2 80 A6` / `A1 AD`。
- 文字纹理右侧预留 4 像素透明边距（`kTextRightPad`）：纹理内容宽 = 逻辑文本宽 + 4，仅拷贝 `0 .. 逻辑宽 + 3` 列，其余透明；渲染时尾随半角空格（GBK 路径沿用全角补位）给最后一个字形的右 bearing 留位，四边形宽按“逻辑宽 + 4”绘制，UV 仍只覆盖内容区。
- 新增 `--test-encoding` 自测（`ENCODING_OK`）与 `tools/check_assets_utf8.ps1` 资产校验脚本。
- 新增 LB+RB 组合键热刷新 ROM 列表（`poster_wall.cpp::PollInput`）：同时按下不触发单键切分类，刷新后 toast 显示「已刷新：N 个游戏/Refreshed: N games」，底部状态栏增加 `LB+RB 刷新 ROM` 提示。
- Xbox 前端日志落盘：启动时依次尝试 `game:\log\liangjh360.log`、`Usb0:\log\liangjh360.log`，可写则启用；顺带修复 Windows 日志路径缺反斜杠、误写为 `logsliangjh360.log` 的问题。

**验证结果**：
- 前端 `Release|Win32`、`Release|Xbox 360` 构建均 EXIT 0，无新增 warning。
- `--test-encoding` 通过：合法 UTF-8 / GBK 字面量 / 超长编码 / 代理区 / 截断 / 越界码点 / Sanitize 往返全部符合预期。
- `tools/check_assets_utf8.ps1`：50 个文本资产严格 UTF-8，fail=0。
- Windows 首帧截图（`DistroWin\regress_utf8_assets.png`）：索引 28 条加载，无 `index encoding` 警告；「红白机」「切换语言」「超级马里奥兄弟」「大金刚 3」显示完整。
- Windows 日志 `liangjh\bin\Release\Win32\logs\liangjh360.log` 正常落盘，包含 `index loaded` 与两次 `rom scan: nes: 5 rom(s)`；刷新提示截图见 `DistroWin\regress_rom_refresh.png`。

**待验证**：
- Xenia / 真机复测末字右侧 4 像素边距是否彻底消除裁切。
- Xbox FatX 中文 ROM 文件名按原样走 GBK 兜底路径的显示效果。
- 真机验证 LB+RB 热刷新（运行中向 `UsbN:\Roms\<sys>` 拷入 ROM 后无需重启）与 `game:\log\liangjh360.log` 是否可写。

---

### 阶段九：目标界面视觉对齐（2026-12-08）

**目标**：按用户提供的最终界面设计稿对齐前端视觉：窄侧栏白色横条卡片、侧栏底部 Xbox 管理员设置入口、卡片封面统一 1:1 规格。

**已完成**：

- **侧栏重构**（`src/frontend/poster_wall.cpp::RenderSidebar`）：
  - `kSidebarW` 192→148，网格 `kGridX` 相应 216→172；
  - 分类条目改为白色圆角横条卡片（132×84，圆角 16）：图标居左（`DrawCategoryIcon` 新增 `scale` 参数，0.55 缩放）、文字居右（24px，垂直居中），符合"主交互文字 ≥20px"规范；
  - 选中态：柔和投影 + 纯白胶囊；未选中：70 alpha 淡白横条；
  - 交互改为"选择 + A 确认"模式：`MoveFocus` 侧栏分支上下移动 `sidebar_sel_`（0~3 分类、4 = Xbox 入口），不再"上下即切分类"，防长辈误触；右推返回卡片区保留。
- **侧栏底部 Xbox 设置入口**（绿圆 `#107C10` + 白色 X，56×56）：
  - `sidebar_sel_ == 4` 选中时显示白胶囊底 + 绿描边；
  - A 键打开管理员设置页（替代原纯装饰品牌图标）。
- **新增管理员设置页**（`RenderSettings`）：
  - 全屏 `#F7F6F2` 面板，3 个菜单项：界面语言（A 切换中英文并热重载）、刷新游戏列表、返回海报墙；
  - 焦点项绿描边 + 外发光；B 返回；`PollInput` 前置独立分支，输入不穿透到底层海报墙；
  - 页脚版本号；渲染顺序置于 `RenderToast` 之前，语言切换 toast 在设置页上可见。
- **卡片封面统一 1:1（256×256 资源规格）**：
  - `RenderCards` 中 `cover_h = cover_w`（220×220），标题条下移至 `y+h-44 .. y+h-4`，正方形封面 + 底部白色名条与设计稿一致；
- 新增成员：`sidebar_sel_` / `settings_open_` / `settings_sel_` / `prev_up_` / `prev_down_`（`src/frontend/poster_wall.h`）。

**验证结果**：

- `Release|Win32` 构建 EXIT 0（仅 Windows SDK 7.0A 固有 C4005 警告，非本次新增）；
- 首帧截图（`build/bin/Win32/Release/regress_sidebar.png`）PowerShell 像素采样：侧栏 `#EFECE6`、选中胶囊 `#FFFFFF`、未选中淡白混合值与 70 alpha 理论值吻合、Xbox 入口 `#107C10`、焦点卡绿描边/外发光落位正确、封面纹理与标题条渲染正常；
- `--frames 120 --stats`：avg 3.93ms / max 16ms，无崩溃，性能与阶段六基线同量级。

**Xenia Canary 实测反馈（2026-12-08，canary_experimental@47c5fe5dc，D3D12 + XAudio2，55.86 FPS）**：

- 前端 UI 全链路在 Xenia 上成功运行：新侧栏横条卡片、4×2 网格、焦点绿描边、中文渲染、底部按键提示均正常，帧率接近满帧。
- **问题 1：卡片封面全部为占位插画。** 根因：`CoverPath` 硬编码特判名（`super_mario_cover` / `donkey_kong_3_cover`）与 `assets/covers/nes/` 实际文件名（`super_mario.png` 等）不匹配，全部降级占位。
  **修复**：特判名改为与实际文件一致（`super_mario` / `donkey_kong_3`）；Win32 验证 `--dump-cache` 输出 `entries=4 hit=116 miss=4 created=4`，封面真实加载。
- **问题 2：侧栏分类名末字被裁**（"红白机"→"红白"+残迹、"世嘉"→"世"+残迹）。这是阶段八"末字右侧裁切"问题的 Xenia 实测结论：全角补位方案**未能根治**。
  **根因分析**：卡片标题（索引资产 UTF-8 路径）尾字完整，仅 GBK 分支（`TTF_RenderUNICODE_Blended` + `TTF_SizeUNICODE`）缺尾字——问题锁定在 GBK 渲染分叉。
  **修复**：`d3d9_canvas.cpp` 消灭 GBK 渲染分叉——新增 `GbkToUtf8()`（内置码表 GBK→Unicode→UTF-8 重编码，纯算法），GBK 字面量渲染前统一转 UTF-8，两条路径共用 `TTF_RenderUTF8_Blended` + `TTF_SizeUTF8`；补位字符从半角空格升级为全角空格（U+3000 UTF-8 编码，一整字宽余量）。
- **附带修复**：`main.cpp` 中 `--dump-cache` 参数解析后从未消费（阶段五遗漏），退出前输出封面 LRU 统计。
- Xenia 运行目录已就绪：`build/bin/Xbox360/Release/`（阶段九版本 .xex + 7 个 NES ROM + log/ 目录）。

**Windows 端实测反馈：连按回车多开游戏（2026-12-08 修复）**：

- **现象**：Win32 端按回车启动游戏后，主循环继续响应回车，连按即启动多个核心进程实例；且核心退出时 `ReturnToMenu` 会再启动一个前端实例（双前端）。
- **根因**：Windows 端 `CreateProcessA` 异步返回后前端不等待核心（`hProcess` 直接 `CloseHandle`）；Xbox 端 `XLaunchNewImage` 为替换进程语义，天然无此问题。
- **修复**（改动收敛在 `platform_launcher_win32.cpp`，调用方零改动）：
  - `LaunchGame` 新增 `wait_exit` 参数：前端阻塞等待核心退出（每 50ms `WaitForSingleObject` + 泵消息防窗口假死），期间输入无响应，连按回车不再多开；
  - `ReturnToMenu` 环境变量协调：父前端启动核心前设置 `LIANGJH_NO_RELAUNCH=1`，核心退出时检测到标记则**写回归跳上下文到 `--launch-context` 文件**而非启动新前端；父前端等待返回后读同一文件 `ApplyReturnContext` 恢复海报墙焦点（对齐 Xbox 端 `XGetLaunchData` 闭环）；
  - 双端接口统一：`platform_launcher_xbox.cpp` 签名加第三参（忽略）。

**键盘 → 手柄默认绑定（2026-12-08 新增）**：

- **背景**：Salvia 基线的游戏输入只读 SDL_Joystick（`retro_input_state` 的 JOYPAD 分支仅 `getCoreBtn`），PC 端没有手柄的用户无法操作游戏；键盘仅用于菜单 Esc 和核心键盘回调。
- **实现**（`src/salvia/salvia.cpp`）：新增 `keyboardPadBtn()`（RetroArch 惯例键位：Z=B、X=A、A/Y、S/X、Shift=SELECT、Enter=START、方向键、Q/E=L/R），在 `retro_input_state` 的 JOYPAD 单查询与 MASK 两个分支与物理手柄状态 OR 合并，仅 port 0 生效；Xbox 端无键盘事件恒 false，无行为影响（core_*.xex 待下次统一构建带上）。
- **重建产物**：`Release_Nestopia`→core_nes.exe、`Release`→core_sega.exe、`Release_mgba`→core_gba.exe（Win32，已复制至运行目录）。
- 键盘版热键（存/读档/退出）尚未接入，键盘用户暂用 Alt+F4 退出。

**Xenia 封面编码根因定位与修复（2026-12-08）**：

- **实验闭环**：Xenia 下 ASCII 名对照（test.nes + test.png）封面正常加载、中文名封面全部失败 → **编码问题实锤**，加载管线（fopen/InMemory/D3DX）无恙。
- **根因**：Xenia 的 `FindFirstFileA` 返回的 cFileName 为宿主码页字节（short_name 非 UTF-8），而 fopen 路径按 UTF-8 解释——两者不自洽，中文路径全部找不到（ASCII 无码页差异故 test 成功；Win32 端两者同用 ACP 自洽故正常）。
- **诊断手段沉淀**：Xenia 下 printf 不进 xenia.log（需 `--config` toml 开 `log_to_file` 落盘到 exe 目录）、`game:\` 写打开被拒（`w> Attempted to open the file/dir for create/write`，LJLog 不落盘）、`NtQueryAttributesFile` 不可用（GetFileAttributesA 恒 false，已全面移除前置检查改用 fopen）、`LoadTextureFile` 入口探测 fopen（Xenia 日志 ResolvePath 计数）可验证代码执行。
- **修复**（`src/frontend/poster_wall.cpp` CoverPath）：Xbox 分支对 short_name 做 `IsValidUtf8` 分流，非法（宿主码页字节）时经 `GbkToUtf8`（内置码表，已从 d3d9_canvas 匿名命名空间导出包装）转 UTF-8 再拼路径；ASCII 名直通不受影响；Win32 分支不变。
- 同步修复 `Salvia.vcxproj` 的 `Release|Xbox 360` 配置：libchdr include 路径指向已丢失的 `include_2`（重构时未入 git），改指 `include`，core_sega.xex 恢复可编译。

**方向 A 定案与收尾（2026-12-08 用户拍板）**：

- **决策**：资产文件名 ASCII 化 + games_index.dat 映射中文标题（RetroArch 惯例）。理由：① 规避 Xenia/XDK CRT 对非 ASCII 路径打开失败的模拟层缺陷（ANSI/宽字符均绕不开）；② 规避真机 FATX 42 字节文件名限制与自制系统 FTP 多字节支持差的问题；③ 双端 100% 确定性（test 实验已证明 ASCII 全链路零损耗）；④ 与索引库原始设计一致。
- **根因闭环**（遗留矛盾点）：Xenia 宿主 VFS 的 ANSI 桥接按宿主 CP_ACP 转换——FindFirstFileA 枚举给 GBK 原始字节、核心的 ROM 路径原样字节往返（NtOpenFile 按 CP_ACP 还原）所以能打开；而前端 short_name 在扫描器中归一化为 UTF-8（显示层需要），fopen 传 UTF-8 字节被按 GBK 解码成乱码路径。v2（short_name 已是合法 UTF-8，IsValidUtf8 直通）与 v3（XDK CRT _wfopen 退化到 CP1252 窄字符）均无法触达正确字节。
- **收尾执行**：
  - 回退 v2/v3 补丁：CoverPath 恢复纯 short_name 拼接；texture_lru_cache 恢复 fopen（移除 _wfopen 分支与探测块）；删除 text_encoding.h 的 Utf8ToWide16、d3d9_canvas 的 GbkToUtf8 导出包装与头声明。**渲染层保留**：GbkToUtf8Impl（GetTextTexture 的 GBK 兜底）、中文末字边距、统一 UTF-8 渲染路径。
  - 资产规范化（两运行目录同步）：test.nes/test.png 删除；5 ROM + 5 封面重命名（castlevania2/smb1/smb2/smb3/super_contra）。
  - games_index.dat 追加 5 条（UTF-8 文本 CSV）：castlevania2→恶魔城II、smb1/2/3→超级马里奥兄弟 1/2/3、super_contra→超级魂斗罗。
  - 双端全链重建（前端 + 三核心 × 双平台，8 构建 EXIT 0）+ 部署同步（.xex/cores 22:08+）。
- **Win32 数据级回归**：`--dump-roms` 全部 HIT=1（中文标题正确）；`--dump-cache` created=5（封面全加载）。
- **未来可选兜底**（未实现，5 行级）：扫描器保留 raw_stem（cFileName 原始字节），封面探测按 `<short_name>.png → <raw_stem>.png` 顺序——支持中文散装 ROM 的封面命中（原样字节往返与核心同原理）。

- **Xenia 最终验证通过（2026-12-08 22:35 用户实测）**：5 张卡片封面全部显示（恶魔城II 卡带图、超级马里奥系列、超级魂斗罗）、卡片标题中文映射全部正确、59.30 FPS 接近满帧。Xenia 封面问题闭环。

**待验证/待办**：

- Xenia / Xbox 360 真机复测：确认统一 UTF-8 渲染路径后侧栏分类名末字完整、封面正常显示（新侧栏与设置页视觉一并确认）；
- 管理员设置页手柄实测：侧栏 Xbox 入口 → A → 三项菜单 → B 返回；
- 封面资源批量补齐（256×256 DXT1/PNG，目标图 8 款中赤色要塞/双截龙/冒险岛/松鼠大战/沙罗曼蛇缺 5 款）；
- `CoverPath` 中马里奥/大金刚硬编码特判迁入 `games_index.dat` 封面字段。

---

## 三、当前项目结构

```text
F:\ljh\projects\LiangJH360-remake\
├── LiangJH360.sln                  # 根解决方案（前端 + 公共库 + Salvia + 依赖库）
├── docs\                           # 设计、进度、后续规划与使用说明文档
├── include\liangjh\                # 跨平台公共头文件（LaunchContext、Canvas、Scanner 等）
├── src\
│   ├── common\                     # LiangJH_Common 静态库源码
│   ├── frontend\                   # 海报墙前端主程序（main.cpp / poster_wall.cpp）
│   └── salvia\                     # 独立核心执行器源码（salvia.cpp / menus/quickoverlay.cpp）
├── assets\                         # 版本库资产（db/games_index.dat、gbk_map.dat、i18n、shaders、fonts、extra）
├── third_party\                    # libretro 核心源码、SDL/D3DX/curl/rcheevos 依赖库
├── scripts\                        # 编码校验、GBK 码表生成、发行包导出辅助脚本
├── tools\                          # package_distro.bat、package_release.bat、make_covers.py、sync_games_index.ps1
└── build\bin\                      # 双端编译与部署目录（Win32\Release、Xbox360\Release）
```

---

## 四、构建方式

### 一键构建与发行打包（推荐）

```bat
REM 构建 Win32 + Xbox 360 前端与三核心，并同步资产与 Win32 运行时 DLL
tools\package_distro.bat

REM 导出净化发行包（默认 pure 纯净程序包，不含 ROM 与受版权封面，剔除调试残留）
tools\package_release.bat pure
```

### 单独构建 LiangJH 前端

```bat
"D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" ^
  src\frontend\LiangJH360.vcxproj /t:Build /p:Configuration=Release /p:Platform=Win32

"D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" ^
  src\frontend\LiangJH360.vcxproj /t:Build /p:Configuration=Release "/p:Platform=Xbox 360" /p:DeployOnBuild=false
```

### 单独构建 Salvia 核心执行器

```bat
REM FC / NES (core_nes)
MSBuild.exe src\salvia\Salvia.vcxproj /t:Build /p:Configuration=Release_Nestopia /p:Platform=Win32 /p:DeployOnBuild=false

REM 世嘉 MD (core_sega)
MSBuild.exe src\salvia\Salvia.vcxproj /t:Build /p:Configuration=Release /p:Platform=Win32 /p:DeployOnBuild=false

REM GBA (core_gba)
MSBuild.exe src\salvia\Salvia.vcxproj /t:Build /p:Configuration=Release_mgba /p:Platform=Win32 /p:DeployOnBuild=false
```

Xbox 360 构建将 `/p:Platform=Win32` 替换为 `/p:Platform="Xbox 360"`，并保留 `/p:DeployOnBuild=false`。
构建完成后请将前端与核心统一部署至运行根目录 `build\bin\Win32\Release\` 与 `build\bin\Xbox360\Release\`（可由 `tools\package_distro.bat` 自动完成）。

---

## 五、已知问题与限制

### 5.1 Xbox 前端文字渲染（已实现，待 Xenia/真机确认）

`D3D9Canvas::DrawText` 的 Xbox 分支已通过 SDL_ttf360 + HLSL quad 纹理实现。阶段七曾统一为单一 UTF-8 渲染，但 XDK 源码字面量仍为 GBK；阶段八改为按 `IsValidUtf8` 双路径：外部资产（UTF-8）走 `TTF_RenderUTF8_Blended`，源码内联 GBK 字面量回退内置码表 + `TTF_RenderUNICODE_Blended`。当前待执行 Xenia/真机上的字体清晰度、末字右侧 bearing 与完整性视觉确认。

### 5.2 真机验收未执行

当前环境没有可用的 Xbox 360 RGH/JTAG 主机，因此以下项目尚未完成：

- 真机部署并启动 `LiangJH360.xex`
- 手柄按键映射校准
- 8 小时稳定性/内存泄漏测试
- 真实游戏 ROM 加载与满帧验证

### 5.3 部分核心运行时未验收

GBA（mGBA）、世嘉（Genesis-Plus-GX）、街机（FBNeo）已完成编译和前端路径映射；`test_rom\` 已有真实 ROM（SEGA 8 / GBA 6），但尚未部署到 `DistroWin\Roms`，`md/gba/arcade` 目录当前仍是 0 字节占位文件，实际运行验收未执行。

### 5.4 前端手柄导航（已接入，真机校准待执行）

前端已接入 `GamepadInput`（XInput 动态加载、死区 8000、连发节流），Windows 端已用键盘与手柄自测。Xbox 真机手柄映射校准仍待执行。

### 5.5 封面与时序（已接入，资源待补全）

已接入 `TextureLRUCache`（24 槽 LRU、DDS→PNG 回退、等比居中裁剪）。当前 `assets/covers` 仅有少量封面，大部分卡片仍显示像素插画占位；真实 DXT1 封面资源待补全。

### 5.6 核心文件命名（已完成）

四个核心执行器已统一为 `core_nes` / `core_sega` / `core_gba` / `core_arcade`（Win32 与 Xbox 360）。`DistroWin` / `Distro360` 中残留的旧名产物（`Nestopia`、`Gambatte`、`Genesis-Plus-GX`、`fbneo`）仅为历史副本，前端不会选中，建议在打包脚本中清理。

---

## 六、接下来的工作清单

### P0：真机可用性

- [ ] **Xbox 前端文字渲染（已实现，待 Xenia/真机确认）**
  - [x] 采用 SDL_ttf360 动态字形纹理 + HLSL quad 管线（不再使用 DDS 字库图集）
  - [x] UTF-8 全链路编码统一（阶段七）
  - [x] 外部资产 UTF-8 强校验与汉字右 bearing 修复（阶段八）
  - [x] ROM 目录 LB+RB 热刷新与 Xbox 日志落盘（阶段八）
  - [ ] 验证 `LiangJH360.xex` 在 Xenia/真机显示中文/英文
  - 验收：主页、侧栏、卡片、底部提示全部正确显示中文，无缺字。

- [ ] **Xbox 真机部署**
  - [ ] 将 `Distro360` 内容复制到主机 `Usb0:\LiangJH360\` 或 `game:\LiangJH360\`
  - [ ] 验证 `LiangJH360.xex` → `cores\core_nes.xex` → 返回前端闭环
  - 验收：可连续启动/退出至少 20 次，无死机、无黑屏。

- [ ] **手柄映射校准**
  - [ ] 前端 XInput：方向键/左摇杆、A/B、LB/RB、Back
  - [ ] 核心执行器内手柄映射与前端一致
  - 验收：不使用键盘可完成选游戏、启动、悬浮菜单、换游戏、返回。

- [ ] **8 小时稳定性测试**
  - [ ] 循环启动不同核心、加载不同 ROM、开/关悬浮菜单
  - [ ] 监控内存、纹理缓存、音频缓冲
  - 验收：连续 8 小时无崩溃、无内存持续增长、无画面撕裂/卡死。

### P1：核心覆盖与体验完善

- [ ] **GBA / 世嘉 / 街机实际运行验收**
  - [x] 准备测试 ROM：`test_rom\`（NES 4 / SEGA 10 / GBA 7，共 21 个真实 ROM）
  - [ ] 核心配置（BIOS、区域、视频参数）与实机运行验证
  - [ ] 验证音频、存档、快进、悬浮菜单
  - 验收：各核心至少 3 款游戏稳定运行 30 分钟。

- [ ] **核心文件命名与打包规范化**
  - [x] 统一输出 `core_nes.xex` / `core_gba.xex` / `core_sega.xex` / `core_arcade.xex`
  - [x] 调整 `EMU_LIB_NAME` 或 `initPathAndLog` 以匹配实际文件名
  - [ ] 编写一键打包脚本 `tools\package_distro.bat`

- [ ] **真实封面资源**
  - [x] 接入 24 槽 LRU 纹理缓存（DDS/PNG 回退）
  - [ ] 生成 256×320 DXT1 封面（当前仅少量样张）
  - 验收：翻页/切换分类无明显卡顿，内存占用低于 1 MB 封面缓存预算。

- [ ] **三槽存档缩略图**
  - [ ] 验证真实存档 PNG 缩略图加载与缩放
  - [ ] 保存/读取后刷新槽位状态
  - [ ] 增加存档覆盖确认/删除操作（可选）

- [ ] **国际化完善**
  - [ ] 将 `quickoverlay` 中的硬编码中文迁移到语言资源
  - [ ] 前端分类/游戏名支持中英文热切换并持久化

### P2：工程质量与发布

- [ ] **构建自动化**
  - [ ] 编写 `build_all_win.bat` / `build_all_xbox.bat`
  - [ ] 自动构建依赖库、四机种核心、前端并复制到 Distro 目录

- [ ] **错误处理与日志**
  - [ ] 统一 LaunchContext 读取失败、核心启动失败、ROM 加载失败的日志
  - [ ] Xbox 端崩溃日志写入 `Usb0:\LiangJH360\logs\`

- [ ] **设计文档更新 v1.3**
  - [ ] 修正 LaunchContext padding 为 220（当前代码已按 512 字节实现）
  - [ ] 修正字体图集规格（1024×1024 仅适合小字号；建议 2048×2048 或字符子集）
  - [ ] 明确固定 4 分类 + 动态分类规则

---

## 七、建议里程碑

| 里程碑 | 目标 | 预计主要工作 |
|---|---|---|
| M1 | Xbox 真机可运行 NES | 前端文字渲染、真机部署、手柄校准 |
| M2 | 四机种稳定运行 | GBA/SEGA/Arcade ROM 验收、存档与音频 |
| M3 | 发布候选版 | 封面资源、打包脚本、8 小时稳定性测试 |

---

### 阶段十：高优 Bug 修复、体验闭环与工程清理（2026-12-14）

**已完成**：

- **高优 Bug 与流程闭环**：
  - 修复 `assets/i18n/en.ini` 第 375 行缺失换行导致英文悬浮菜单首项显示 `[overlay.resume]` 的问题，并补全画面与辅助/金手指/覆盖确认多语言词条。
  - 彻底打通 Win32 防双开与焦点回跳闭环：`platform_launcher_win32.cpp` 记录上次写出的上下文临时文件路径并供父前端在 `wait_exit` 返回后读取；`Salvia.vcxproj` 接入 `platform_launcher_win32.cpp/.cpp_xbox`，`liangjhReturnToFrontend()` 改为调用 `PlatformLauncher::ReturnToMenu(ctx)` 并在回跳前等待异步 SRAM 写入落盘。
  - 修复 `PosterWall::PollInput` 中 `prev_up_/prev_down_/prev_left_/prev_right_` 在设置页和存档面板边沿检测前被覆盖的 Bug；修复 `SetCategory` / `ApplyReturnContext` 分类索引越界（3→2）。
  - 打通“前端 Y 键存档预览 → `auto_load_slot` 直达读档”全链路：`OpenSavePanel` 改为按当前聚焦游戏精确探测 `.state{,1,2}` 与 `.png`（去除 `_findfirst` 通配扫描），`salvia.cpp::loadGameAtStart` 在游戏加载后自动读取指定存档槽。
  - 实现 `liangjh360.cfg` 配置持久化（语言 / 默认画面比例 / 怀旧扫描线），设置页版本号更新为 `LiangJH360 v1.0`。
- **现代化 UI / 体验升级**：
  - 海报墙新增顶部机种标题与游戏总数/页码信息栏，已有存档的卡片右上角显示“存档”绿标，设置页扩展至 5 项（语言/比例/扫描线/刷新/返回）。
  - 游戏内悬浮菜单（`quickoverlay.cpp`）全面升级为圆角卡片与绿色焦点描边现代视觉（复用 `SDL_gfxPrimitives`），支持 PC 键盘导航、保存覆盖二次确认弹窗、以及【画面与辅助】二级子面板（画面比例 / 怀旧扫描线实时切换 / `CheatManager` 金手指开关）。
- **工程瘦身与脚本对齐**：
  - 移除未接入解决方案的阶段一空骨架 `src/corerunner/`；更新 `scripts/check_assets_utf8.ps1` 校验路径至 `build/bin/*`；更新 `docs/使用说明.md` 与 `.gitignore`（排除本地 `resource/`）。
- **Xenia Canary 启动跳转与游戏运行打通（重大里程碑）**：
  - **问题 1（跳转后崩溃 `Access violation at 0x0000000181F00000`）**：`libSDLx360`（`SDL_xboxhidmouse.cpp::LocateShared`）在视频初始化时强读未映射的 DashLaunch 鼠标插件基址 `0x81F00000` 探测 `'HMSE'` 魔数，Xenia Canary 不将其交由客体 SEH 处理而直接崩溃；通过 `#ifdef SALVIA_ENABLE_HIDMOUSE` 禁用裸读并修正 `SDL_xboxvideo.c` 迁移遗留的 `HLSLBackground.h`/`salvia_shader_api.h` 相对路径，重编 `libSDLx360` 后解决。
  - **问题 2（黑屏 + `[menu.main.options]` + `[msg.direrror]game:\tmp` + `[msg.romopenerror]`）**：
    1. 前端从 `cores\` 子目录调用 `XLaunchNewImage("game:\\cores\\core_nes.xex")` 后，系统将核心进程的 `game:\` 重映射为 `.xex` 所在目录（`cores\`），导致核心内 `game:\assets\`、`game:\Roms\`、`game:\tmp` 全部失效。将三核心 `.xex` 统一部署至根目录（与 `LiangJH360.xex` 同级）后彻底解决。
    2. Xenia 下 `game:\` 对建目录/写文件为只读，`salvia.cpp::extractAndLoadGame` 对未压缩 ROM 仍强行 `CreateDirectoryA("game:\\tmp")` 并在失败时中止加载；放宽 `createDir` 前置拦截（非压缩 ROM 与内存解压 `!info.need_fullpath` 直接加载）并在 `LaunchContext` 阶段同步重载 `zh.ini` / `en.ini`。
  - **无手柄测试适配**：完成 `E:\xenia_canary\xenia-canary.config.toml` 的 `[HID]`（`hid = "keyboard"`、`keyboard_mode = 1`）与 `[HID.Key]` 键位映射。
  - **实测结果**：Xenia Canary 成功完成 `LiangJH360.xex` → `XLaunchNewImage` → `core_nes.xex` → 加载 NES 游戏并稳定 **59.99 FPS** 运行（D3D12 + XAudio2）。

### 阶段十一（规划 Stage 1 & Stage 2）：v1.0 发布收口与 SFC (`core_snes`) 扩展（2026-12-14 ~ 2026-12-15，已完成）

- **Stage 1（v1.0 收口，commit `e9366dd9`）**：
  - 修复 `cfgloader.cpp` 默认 `hardcoreRA=false` 误判导致的【快速连按暂停锁定】与【静默读档失败】；修复 `quickoverlay.cpp` 3 槽存档缩略图 24→32 位缩放触发 Win32 `SDL.dll` `SDL_SoftStretch` DEP 崩溃（改用纯 C++ `StretchSurfaceNearest32`）；补充 `.cht` 的 `core_key` 回退查找与 `NotoSansSC-Regular.ttf` / `gbk_map.dat` 归档。
  - 清理 `poster_wall.cpp` 遗留硬编码标题特判与 `main.cpp` CLI 参数跳过 bug；新增 `tools/package_release.bat` 与 `scripts/create_release_pkg.ps1` 一键净化发行打包。
  - 完成 Win32 三核心 6 游戏回归、Y 键存档预览与 Xenia Canary 三核心启动/写盘/回跳验证。
- **Stage 2（SFC 扩展，`core_snes`）**：
  - 双端静态编译 `third_party/libretro/snes9x` (`snes9x.lib` Win32 `/MD` + Xbox 360 `/MT`)，在 `Salvia.vcxproj` 绑定 `Release_Snes9x_latest` → `core_snes.exe/.xex`。
  - 在 `CoreIdentity`、`RomScanner`（`SYS_SNES` → `snes`，支持 `.sfc/.smc/.fig/.swc/.zip`）注册超级任天堂；将 `PosterWall` 重构为统一 `SystemPlatformSpec` 配置表并新增 SFC 狗骨头手柄图标与紫金占位插画。
  - Win32（《三国志3》《46亿年物语》三槽存取/4:3/扫描线/回跳）与 Xenia Canary（4 分类切换/`core_snes.xex` 启动/悬浮窗/回跳恢复焦点）验证通过；净化发行包升级至 `v1.1`。
- **Stage 3（街机扩展，`core_arcade` / FBNeo，v1.2）**：
  - 恢复并启用 `Salvia.vcxproj` 的 `Release_finalburn` 双端目标（输出 `core_arcade.exe` / `core_arcade.xex`）；`extractAndLoadGame` 尊重 `info.block_extract` 直接向 FBNeo 传入完整 `.zip` 路径，跳过解包破坏。
  - 在 `CoreIdentity` 注册 `FinalBurn Neo` 等核心别名；在 `PosterWall` 的 `SystemPlatformSpec` 接入第 5 机种 `SYS_ARCADE`（“街机 · FBNeo”），新增街机摇杆台图标与霓虹夜空像素占位插画。
  - 扩展 `quickoverlay.cpp` 为动态主栏按钮：当 `liangjhIsArcadeCore()` 为真时插入【投币 (+1)】（6 按钮自适应居中布局）；在 `salvia.cpp` 实现 `g_liangjhCoinPulseFrames` 投币脉冲（`JOYPAD_SELECT`）+ 右摇杆 `R3`（未按 Select 时）/ 键盘 `5` 一键投币 + Toast `已投币 +1` 提示，并禁用 `core_*` 下的 `CurlClient` 5 秒网络阻塞检测，加载失败时展示 BIOS/ZIP 指引页并安全回跳前端。
  - Win32（`dino.zip` / `captcomm.zip` 启动、悬浮窗与 5 键投币→`CREDIT 1` + 三槽存档/扫描线 + 异常包安全回退 `exitCode=0`/`retMode=2`）与 Xenia Canary（`街机` 分类→`core_arcade.xex` 启动→6 按钮悬浮窗投币→`CREDIT 1`→回跳 `LiangJH360.xex`）验证通过；`tools/package_distro.bat` 与 `v1.2` 净化发行包已对齐五核心。
- **Stage 4（PS1 扩展，`core_psx` / `pcsxr-360`，v1.5）**：
  - 修复 `pcsxr-360`（`pcsxr`/`core`/`cdrom`/`audio`/`input`/`video`）Win32 Release 运行库 `/MD` 对齐与 `dxsdk\build\native\include` 路径，双端编通 `pcsxr.lib`，并在 `Salvia.vcxproj` 绑定 `EMU_OUT_PSX=core_psx`（输出 `core_psx.exe` / `core_psx.xex`）。
  - 注册 `CoreIdentity`（`core_psx` / `pcsxr-360`）与 `RomScanner`（`SYS_PSX`→`psx`，仅扫描 `.chd/.m3u/.pbp/.cue`，禁用 `.bin` 并自动解析 `.m3u` 折叠隐藏分碟）；`PosterWall` 收紧 6 分类侧栏高度与间距（`548 < 640`），新增 PS1 光盘主机图标与灰蓝占位插画；`tools/convert_psx_to_chd.ps1` 提供 `chdman` 批量转换脚本。
  - 在 `quickoverlay.cpp` 实现多碟【换盘 (X/N)】按钮与可视化 `MODE_DISC_SELECT` 选盘面板（封装 `dischelper.h::swapDisc` + `saveLastDiscIndex`）；在 `salvia.cpp` 补全 PC 键盘 `1/2/3/4`→`L2/R2/L3/R3` 映射与缺失 `system\scph*.bin` 时的非阻断兼容提示。
  - Win32（双碟 `valkyrie.m3u` 隐藏分碟、`we99` 无 BIOS HLE 提示、`valkyrie` 实测 BIOS 启动、换盘 `1/2→2/2`、三槽存档、`Memcard1.mcd`、4:3/扫描线与回跳）及 Xenia Canary（配置 `config\core_PCSXR-360.opt` `pcsxr360_cpu_core=1` 绕开 Xenia 静态 `.bss` JIT 限制后，6 分类海报墙→`core_psx.xex` 启动→多碟【换盘】面板→回跳 `LiangJH360.xex` 全通过；实机仍保持默认 Dynarec 全速运行）验证通过，导出 `v1.5` 六核心净化发行包（物理 RGH/JTAG 真机实测待实机环境验证）。

---

## 八、 下一步开发建议

### P0：Xenia Canary 全链路功能与三机种验收（立即可做）

1. **游戏内悬浮窗与回跳闭环实测**：
   - 在运行 NES 游戏时按 `Esc` / `左 Shift`（Back 键）验证新圆角悬浮菜单、画面比例（4:3 / 全屏）与怀旧扫描线（`04-scanlines`）实时切换；
   - 点击【换个游戏】测试 `XLaunchNewImage("game:\\LiangJH360.xex")` 能否从核心无缝跳回海报墙并恢复上次选中的分类与卡片焦点。
2. **补齐 MD 与 GBA 核心的 Xenia 运行验收**：
   - 使用实际 MD ROM（`core_sega.xex`）与 GBA ROM（`core_gba.xex`）在 Xenia 中逐一验证启动、画面缩放、XAudio2 声音及帧率表现。
3. **只读 `game:\` 下的存档路径兼容性**：
   - 目前 Xenia 对 `game:\` 写文件会拒写；若需在 Xenia 中测试存档/缩略图功能，可在 `gamemenu.cpp` 的 `statesDir` / `sramDir` 增加优先可写目录探测（如真机/Xenia 可写目录或 `Usb0:\` 回退）。

### P1：Xbox 360 真机联调与资产工具链完善

1. **Xbox 360 RGH/JTAG 真机实机验收**：
   - 将 `build\bin\Xbox360\Release\` 完整部署至 FAT32 格式 U 盘或主机硬盘，测试真实手柄（十字键/摇杆连发、LB/RB、Back 呼出、Select+Start）、3 槽带缩略图即时存档、Y 键直达读档（`auto_load_slot`）以及连续跨核心切换 20 次稳定性。
2. **ROM / 封面自动化整理与索引生成**：
   - 在 `tools/make_covers.py` 基础上补充一键整理脚本：扫描 `resource/` 等散装中文素材，自动完成 FATX 短名化（≤32 字符 ASCII）、256×256 PNG/DXT1 `.dds` 批量转换，并自动生成 `assets/db/games_index.dat`（含 CRC32 校验值）。
   - 清理 `poster_wall.cpp` 中遗留的 `IsMarioRom` / `IsDonkeyKongRom` / `ResolveRomTitle` 硬编码特判，完全由 `games_index.dat` 驱动。

### P2：工程瘦身与客厅主机体验打磨（阶段五已完成 — 2026-12-15）

1. **只读介质可写回退与子核心冷启动提速**：
   - `CoreIdentity::GetCandidateDataDirs` / `ResolveWritableDataDir`（`include/liangjh/core_identity.h`、`src/common/core_identity.cpp`）：按 `game:\data` -> `Usb0:\LiangJH360\data` -> `Usb1:\LiangJH360\data` -> `Hdd1:\LiangJH360\data` 探测写入权限并自动创建 `saves/` 与 `states/` 子目录，供核心运行时（`src/salvia/io/cfgloader.cpp`）与主海报墙存档预览及配置保存复用。
   - 独立子核心（`core_*`）在直启模式下跳过 `findAllBgMusic()`、`findAllSoundfonts()`、`MenuAssetLoader` 预加载及 `MusicPlayer` / `tileMap` 菜单资源加载（`cfgloader.cpp`、`gamemenu.cpp`、`salvia.cpp`），Win32 六核心冷启动窗口就绪耗时实测 343–388 ms。
2. **客厅视听、混排标题截断、最近游玩与设置页 v1.5**：
   - 新增 `src/frontend/ui_audio.h/.cpp`（接入 `src/frontend/LiangJH360.vcxproj` + `rmp3.c`）：程序化合成 16-bit PCM UI 轻音效（移动/确认/返回），并支持流式播放可选 `assets\music\menu.mp3` 或 `menu.wav`；Win32 使用 `waveOut`（启动子核心前自动 `Pause(true)` 释放设备），Xbox 360 使用 `XAudio2`；自测无头模式静默跳过硬件打开。
   - `PosterWall`（`src/frontend/poster_wall.h/.cpp`）新增视觉宽度感知截断（ASCII 计 55、宽字符计 100，预算 935），修复如 `a_altered_beast`（15 字符 = 825 单位）等纯英文名在中文模式下被误截断的问题，并微调顶部标题对齐避免与焦点边框轻触。
   - 左侧分类栏扩展为 7 项（6 主机 + `最近` 时钟图标），`liangjh360.cfg` 持久化 `ui_sound_enabled` 与最多 8 条 `recent_0..7` 跨平台历史；设置面板升级至 6 项（新增 `界面音效`）与 `LiangJH360 v1.5` 尾注。
3. **资源整理脚本工具化**：
   - 升级 `tools/make_covers.py`（支持 `--dds` 调用 `texconv` 或内置 DXT1 编码器导出 `.dds`、`--gravity` 裁切对齐、`--organize-rom-dir` FATX <=32 字符短名规范化）与 `tools/sync_games_index.ps1`（适配 PS1 `.chd/.m3u/.pbp/.cue`、跳过 `.bin` 与 `.m3u` 内分盘、新增 `-OrganizeFrom` 与 `-LiteralPath` 安全拷贝）。
4. **双端与脚本验证结果（`test` 分支实测，所有断言均为最新代码构建后实跑输出）**：
   - 全量构建 `tools/package_distro.bat`（Win32 + Xbox 360 全 14 目标）：退出码 `0`，资产 UTF-8 `checked 17 file(s), fail=0`，`FATX check OK`。
   - Win32 前端 7 项 CLI 自测（含新增 `--test-p2`）全部通过；`--dump-roms` 6 机种识别准确；交互链路实测设置静音落盘、`adventure_island.nes` 与 `dino.zip` 跨核心切换写入 `最近游玩` 并从 `最近` 二次启动回跳（`retMode=2`），`crash_log_exists=False`；六核心独立冷启动烟测全部 `exited=True retMode=2`（343–388 ms）；构造合法 16-bit PCM `menu.wav` 实测识别 `44100 Hz, 1 ch`。
   - 脚本工具实测 `make_covers.py --organize-rom-dir --dds` 输出 FATX 短名 ROM、256x256 PNG 与 `DDS ` DXT1 纹理；`sync_games_index.ps1` 正确处理含方括号 `[...]` 的中文 ROM 名提取标题并过滤 PS1 `.bin`/`.m3u` 分盘。
   - Xenia Canary 集成实测设置 v1.5、`core_nes.xex` 启动回跳写入 `game:\liangjh360.cfg`（`recent_count=1`）、`最近游玩`（第 7 分类）二次启动 `core_nes.xex`，全程 `Unhandled_OR_FATAL=0`。
   - **硬件说明**：当前验证环境无实体 RGH/JTAG Xbox 360 真机连接，规划文档 §6.1 中的实体主机 `Hdd1:` / `Usb0:` 光盘只读实机热插拔与十分钟长烤仍需真机验收阶段补跑确认。
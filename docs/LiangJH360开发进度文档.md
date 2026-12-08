# LiangJH360 开发进度文档

- 文档版本：v0.8
- 更新日期：2026-12-08
- 对应设计文档：`doc/LiangJH360设计文档v1.2.md`
- 当前阶段：阶段八（UTF-8 资产强校验 / 汉字右 bearing 修复）完成，Xenia/真机视觉复测待执行

---

## 一、项目概况

LiangJH360 是基于 Salvia 源码基线的 Xbox 360 复古游戏模拟器前端，目标是运行在 RGH/JTAG 自制系统主机上，同时保留 Windows 开发调试能力。

核心架构：

- **独立前端 + 多核心执行器**：`LiangJH360.xex/.exe` 负责海报墙与调度，各机种独立核心执行器 `cores\*.xex/.exe` 负责实际模拟。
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

## 三、当前项目结构

```text
F:\ljh\projects\LiangJH360\
├── doc\
│   ├── LiangJH360设计文档v1.2.md
│   └── LiangJH360开发进度文档.md
├── src\                         # Salvia 源码树
│   ├── salvia.cpp               # 主入口、LaunchContext、回跳
│   ├── menus\quickoverlay.cpp   # 5 按钮悬浮菜单 / 3 槽存档界面
│   ├── menus\quickoverlay.h
│   ├── io\hotkeys.cpp           # Back(SELECT) 单键呼出
│   └── io\inputsmenu.h          # 悬浮菜单路由
├── liangjh\
│   ├── LiangJH360.sln
│   ├── common\
│   │   ├── include\launch_context.h
│   │   ├── include\platform_launcher.h
│   │   ├── include\locale_manager.h
│   │   ├── include\d3d9_canvas.h
│   │   └── src\...
│   ├── frontend\
│   │   ├── LiangJH360.vcxproj
│   │   └── src\main.cpp
│   │       └── src\poster_wall.cpp
│   └── corerunner\              # 核心执行器骨架模板
├── DistroWin\                   # Windows 测试/部署目录
├── Distro360\                   # Xbox 360 部署目录
│   └── cores\
└── libs\                        # SDL、D3DX、curl、wolfssl 等依赖
```

---

## 四、构建方式

### 构建 LiangJH 前端

```bat
"D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" ^
  liangjh\LiangJH360.sln /t:Rebuild /p:Configuration=Release /p:Platform=Win32

"D:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" ^
  liangjh\LiangJH360.sln /t:Rebuild /p:Configuration=Release "/p:Platform=Xbox 360" /p:DeployOnBuild=false
```

### 构建 Salvia 核心执行器

```bat
REM NES
MSBuild.exe Salvia.vcxproj /t:Build /p:Configuration=Release_Nestopia /p:Platform=Win32 /p:DeployOnBuild=false

REM GBA
MSBuild.exe Salvia.vcxproj /t:Build /p:Configuration=Release_Gambatte /p:Platform=Win32 /p:DeployOnBuild=false

REM 世嘉
MSBuild.exe Salvia.vcxproj /t:Build /p:Configuration=Release /p:Platform=Win32 /p:DeployOnBuild=false

REM 街机
MSBuild.exe Salvia.vcxproj /t:Build /p:Configuration=Release_finalburn /p:Platform=Win32 /p:DeployOnBuild=false
```

Xbox 360 构建将 `/p:Platform=Win32` 替换为 `/p:Platform="Xbox 360"`，并保留 `/p:DeployOnBuild=false`。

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
# LiangJH360 后续开发规划与多平台扩展文档

> [!NOTE]
> **历史文档，已归档。** 本文档编写于 `2026-12-14`（`v1.0` 基线），所述多平台扩展规划已陆续完成。当前 `v2.0.0` 最终版收口计划请以 [liangjh360_v2_0_0.md](liangjh360_v2_0_0.md) 为准。

- **文档版本**：v1.0
- **编写日期**：2026-12-14
- **代码基线**：分支 `test`（提交 `92b6852a`）
- **关联文档**：
  - [LiangJH360设计文档v1.2.md](LiangJH360设计文档v1.2.md)
  - [LiangJH360开发进度文档.md](LiangJH360开发进度文档.md)
  - [使用说明.md](使用说明.md)

---

## 一、 当前基线与总体路线

### 1.1 当前已达成状态

- **三平台收口跑通**：FC（`core_nes` / Nestopia）、世嘉 MD（`core_sega` / Genesis-Plus-GX）、GBA（`core_gba` / mGBA）已完成 Win32 与 Xbox 360 双端构建；前端与各核心同置运行根目录（`build/bin/*/Release/`），保证 Xbox `game:\` 挂载一致。
- **游戏库与视觉闭环**：128 款 ROM（NES 50 / MD 28 / GBA 50）、128 张 `256×256` 封面与 `assets/db/games_index.dat` 中文索引全量对齐（ASCII 短名化，FATX 42 字符检查 0 超限，UTF-8 资产校验 0 失败）。
- **核心交互链路完成**：海报墙 → `LaunchContext` 512 字节传参 → 核心静默加载 → 游戏内 `Select` / `Esc` 呼出圆角悬浮菜单（含再次呼出修复、3 槽存档覆盖确认、画面比例/扫描线/金手指子面板）→ 换个游戏保存 SRAM 并回跳恢复焦点。
- **Xenia Canary 实测**：三个平台游戏均可正常进入并运行。

### 1.2 后续版本演进路线

| 版本目标 | 核心内容 | 技术风险 | 预计优先级 |
|---|---|---|---|
| **v1.0（发行收口）** | 三核心存档/滤镜全功能回归、发行脚本补齐、文档清理、真机/群体测试口径确认 | 低 | **P0** |
| **v1.1（接入 SFC）** | 编译 `snes9x.lib`、接入 `core_snes`、侧栏扩至 4 分类、补齐 SFC 索引与封面 | 低 | **P0** |
| **v1.2（接入街机）** | 复用现有 `FBNeo` 静态库恢复 `core_arcade`、悬浮窗增设快捷【投币】、补齐街机资产 | 低~中 | **P1** |
| **v1.5（接入 PS1）** | 编译 `pcsxr.lib`、接入 `core_psx`、`.chd`/`.m3u` 光盘扫描、悬浮窗【换盘】、BIOS 与记忆卡适配 | 中~高 | **P1** |
| **v1.x+（真机与体验打磨）** | RGH/JTAG 实体机压测、只读 `game:\` 写回退、硬件字体/英文截断优化、轻量化音效与代码清理 | 中 | **P2** |

---

## 二、 阶段一：v1.0 发布前收口（P0）

在扩展新模拟器前，建议先把 v1.0 三平台发行包彻底收口，避免后续迭代把基础问题带入多核心分支。

### 2.1 三核心全功能回归验证（Win32 + Xenia）

当前 `build/bin/Win32/Release/data/states/` 下暂无 `.state` / `.png` 实测产物，`E:\xenia_canary\xenia.log` 也尚未完整覆盖 `core_nes`、`core_sega` 在 `92b6852a` 修复后的悬浮菜单回归与扫描线切换。需完成以下回归项：

1. **三核心各抽测 ≥ 2 款游戏**（Win32 端全测 + Xenia 端复测）：
   - 进入游戏 → 手柄/键盘操作 → 确认音频/帧率正常；
   - 连续呼出/关闭悬浮菜单（`Select` / `Esc`）≥ 3 次，确认不会出现秒关或按键穿透；
   - 切换【经典 4:3 / 铺满全屏】与【怀旧扫描线（`04-scanlines`）】观察实时生效；
   - 测试 3 槽即时保存（生成 `.state*` 与 `.state*.png`）、覆盖二次确认弹窗、读取进度；
   - 点击【换个游戏】，确认海报墙光标恢复正确、已存档游戏右上角显示绿色 `存档` 徽标，并用 **Y 键存档预览面板**选中槽位直达读档（`auto_load_slot`）。
2. **Xenia 写权限验证**：
   - 测试在 Xenia 配置临时允许写入 `game:\` 时（或后期实现可写目录回退后）存档与 `liangjh360.cfg` 落盘表现，排除真机与模拟器的写入行为差异。

### 2.2 完善一键打包与发行脚本（`tools/package_distro.bat`）

当前 `tools/package_distro.bat` 的第 3 步仅同步 `assets\db` 和 `assets\i18n`，若在干净目录构建发布包，会遗漏运行必需资产与 Win32 DLL。需补齐：

1. **必需资产自动同步**：
   - 同步 `assets\shaders\` 到双端部署目录（保证 `04-scanlines` 等全部着色器不缺失）；
   - 确保 `NotoSansSC-Regular.ttf`（`assets\fonts\`）与 `gbk_map.dat`（`assets\db\`，可调用 `scripts/gen_gbk_map.ps1` 自动生成或随工程资产归档）写入打包链路；
   - Win32 端自动从 `third_party/libs/` 收集运行时 DLL（`SDL.dll`、`SDL_image.dll`、`SDL_ttf.dll`、`libfreetype-6.dll`、`libpng15-15.dll`、`libjpeg-8.dll`、`libtiff-5.dll`、`libwebp-2.dll`、`zlib1.dll`）。
2. **发行包净化（剥离调试残留）**：
   - 新增发布归档步骤（或 `tools/package_release.bat`），在生成最终分发目录/压缩包时剔除：`*.pdb`、`*.ilk`、`*.exp`、`*.lib`、`regress_*.png`、`core_out.txt`、`log/`、`logs/`、`data/saves/`、`data/states/`、`liangjh360.cfg`；
   - 按版权合规边界，提供“纯净程序包（不含 ROM 与受版权封面）”导出模式，并附带 `README / 存放说明`。

### 2.3 文档与硬编码收口

- 更新 `docs/LiangJH360开发进度文档.md` 顶部元信息与构建命令（移除早期已废弃的 `DistroWin\` / `Distro360\` / `Gambatte` 说明）。
- 为玩家补齐 `data/cheats/`（`.cht` 金手指导入说明，RetroArch 格式 `cheatN_desc` / `cheatN_code`）与 `system/gba_bios.bin` 可选安装说明。
- 清理 `src/frontend/poster_wall.cpp` 中历史遗留的硬编码标题特判（`IsMarioRom` / `IsDonkeyKongRom` / `ResolveRomTitle`），统一完全由 `assets/db/games_index.dat` 驱动。

---

## 三、 阶段二：v1.1 扩展 SFC / 超任（`core_snes`）— 首选下一平台

SFC 与现有 FC / MD / GBA 同属单文件卡带机，接入风险最低、性价比最高，建议优先完成。

### 3.1 核心工程与静态库状态

- **推荐核心**：`third_party/libretro/snes9x`（相比 `snes9x2010` 兼容度更高，且 [Salvia.vcxproj](../src/salvia/Salvia.vcxproj) 中 `Release_Snes9x_latest` 的目录路径已修正为 `third_party\libretro\snes9x\Release\...`，Win32/Xbox 360 均采用 `/MT` `MultiThreaded` 与静态库匹配）。
- **当前缺口**：`third_party/libretro/snes9x/` 尚未生成 Win32 与 Xbox 360 的 `snes9x.lib`。

### 3.2 改造清单

1. **构建 `snes9x.lib`（Win32 + Xbox 360）**：
   - 使用 VS2022 + RXDK-360 编译 `third_party/libretro/snes9x/snes9x.sln`（工程 `snes9x.vcxproj`）的 `Release|Win32` 与 `Release|Xbox 360`；
   - 如遇旧版头文件/无 BOM UTF-8 字符集或宏定义冲突（参考 `mgba` 阶段五经验），仅作局部最小化兼容修复，保持上游逻辑不动。
2. **接入 Salvia 核心命名规范（[Salvia.vcxproj](../src/salvia/Salvia.vcxproj)）**：
   - 在 `UserMacros` 新增 `<EMU_OUT_SNES>core_snes</EMU_OUT_SNES>`；
   - 将 `Release_Snes9x_latest|Win32` 与 `Release_Snes9x_latest|Xbox 360` 的 `TargetName`、`ImageXexOutput`、预处理器 `EMU_LIB_NAME` 切换为 `$(EMU_OUT_SNES)`；
   - 检查输出路径均落盘至对应的 `Release_Snes9x_latest/`，供打包脚本拷贝至运行根目录。
3. **注册核心身份（[core_identity.h](../include/liangjh/core_identity.h) / [core_identity.cpp](../src/common/core_identity.cpp)）**：
   - `ResolveCoreKey()` 增加 `"core_snes"` / `"snes9x"` / `"snes9x2010"` / `"snes"` → `"core_snes"`；
   - `IsCoreKey()` 增加 `name == "core_snes"`。
4. **扩展 ROM 扫描器（[rom_scanner.h](../include/liangjh/rom_scanner.h) / [rom_scanner.cpp](../src/common/rom_scanner.cpp)）**：
   - `SystemKey` 枚举重整（建议明确列号并保持顺序稳定）：增加 `SYS_SNES`；
   - `SystemDirName()` 映射为 `"snes"`（对应目录 `Roms\snes\`）；
   - `IsAcceptedExtension()` 白名单支持 `.sfc`、`.smc`、`.fig`、`.swc`、`.zip`。
5. **扩展前端海报墙（[poster_wall.h](../src/frontend/poster_wall.h) / [poster_wall.cpp](../src/frontend/poster_wall.cpp)）**：
   - **架构清理（建议顺手重构为配置表）**：把当前分散的 `kCategories[3]`、`category > 2`、`sidebar_sel_ < 3`、`CoreKeyForCategory`、`CoverPath`、`RenderHeader` 收敛为统一的 `SystemPlatformSpec` 描述表（含 `sys_key`、`dir_name`、`core_key`、`zh_name`、`en_name`、`header_zh`、`header_en`），彻底消除新增机种时漏改越界限制的风险；
   - **侧栏布局适配**：当分类数 ≥ 4（含底部 Xbox 设置按钮共 5+ 项）时，`RenderSidebar` 需同步核对 Y 坐标。当前布局 `item_y = 40 + i * 104`、底部 Xbox 按钮在 `y = 640`：
     - **4 分类（FC / SFC / MD / GBA）**：第 4 项底部为 `40 + 3*104 + 84 = 436`，与 `y = 640` 间距充裕，无需改动尺寸；
     - **5 分类（+ 街机/PS1）**：第 5 项底部为 `540`，仍不与 `y = 640` 冲突；
     - **6 分类及以上**：建议将侧栏胶囊高度与步距由 `84/104` 微调为 `70/82`（或为侧栏增加视口滚动）。
   - 为 SFC 绘制 `DrawCategoryIcon` 经典手柄/主机简笔画，并补 `DrawPixelAdventureCover` 配色分支。
6. **打包与资产同步**：
   - 在 `tools/package_distro.bat` 增加 `Release_Snes9x_latest` 双端构建与 `core_snes.exe/.xex` 拷贝；
   - 使用 `tools/make_covers.py` 与 `tools/sync_games_index.ps1` 补齐 SFC 测试 ROM、256×256 封面与中文索引。

### 3.3 验收标准

- 双端构建 EXIT 0，`core_snes.exe` / `core_snes.xex` 位于运行根目录；
- `--dump-roms` 扫描 `Roms\snes\` 全命中中文索引且 FATX ≤ 42 字符；
- Win32 与 Xenia 下实测典型 SFC 游戏（含特殊芯片游戏如《耀西岛 Super FX》《星之卡比》等）满帧运行、声音正常、`X/Y/L/R` 键位齐备、3 槽即时存档与电池存档 `.srm`、回跳焦点恢复正常。

---

## 四、 阶段三：v1.2 恢复街机支持（`core_arcade` / FBNeo）

本机 `third_party/libretro/FBNeo/` 下**已存在**编译好的 `fba_vs2010_libretro_360.lib`（Win32）与 `libretro.lib`（Xbox 360），`Salvia.vcxproj` 中的 `Release_finalburn` 也已绑定 `$(EMU_OUT_ARCADE)`（`core_arcade`）与 `NO_SRAM;HAVE_CHD`。

### 4.1 相比主机平台需额外处理的问题

1. **核心体积与内存控制**：
   - Xbox 360 版本链接 `FBNeo` 的 `.xex` 体积与静态数据较大（已预设 `<HeapSize>0x18000000</HeapSize>`，即 384MB 堆），需实测在 Xenia 与真机上的冷启动速度及常见 NeoGeo / CPS1 / CPS2 / PGM 游戏兼容度。
2. **“投币 / 开始”长辈友好化交互**：
   - 街机通常用 `Select` 投币、`Start` 开始，但本前端将 `Select (Back)` 单键用于呼出游戏悬浮菜单（在 `hotkeys.cpp` 中拦截了 `Select` 按下事件）。
   - **冲突规避方案（二选一，建议同时兼容）**：
     - 在 [quickoverlay.cpp](../src/salvia/menus/quickoverlay.cpp) 针对 `core_arcade`（可通过核心键或参数识别）在悬浮菜单中增加 **【投币 (+1 Coin)】** 按钮，点击后向核心注入短暂 `JOYPAD_SELECT` 脉冲并立即回到游戏；
     - 或保留快捷组合（如 `LB + Back` / 右摇杆按下 `R3` 投币）并在街机分类首次进入时通过 Toast 提示，不破坏短按 `Back` 呼出暂停菜单的一致体验。
3. **ROM 文件名与索引强依赖**：
   - FBNeo 强制要求 **MAME/FBNeo 规范短英文 `.zip` 驱动名**（如 `mslug.zip`、`kof97.zip`、`kov.zip`），这天然符合 Xbox FATX ≤ 42 字符约定，但也意味着**必须靠 `assets/db/games_index.dat` 翻译中文标题**，否则长辈面对 `sfa3.zip` / `dino.zip` 完全无法辨认。
   - **BIOS 依赖**：NeoGeo 游戏需要 `neogeo.zip`（与游戏同放 `Roms\arcade\` 或 `system\`），PGM 游戏需要 `pgm.zip`，需在说明文档与打包引导中明确写出，或随核心内置清晰缺失提示。
4. **驱动裁剪与无用后台探测**：
   - 检查街机启动前是否触发 `Scrapper` / BIOS 扫描阻塞，确保 2 秒内进游戏。

---

## 五、 阶段四：v1.5 扩展 PS1（`core_psx` / `pcsxr-360`）

PS1 是光盘主机 + 3D 渲染 + 多碟 + 虚拟记忆卡架构，工程复杂度明显高于 2D 卡带机，需作为独立里程碑推进。

### 5.1 核心工程与基础状态

- **核心工程**：`third_party/libretro/pcsxr-360/360/Xdk/pcsxr/pcsxr.sln`（包含 `core`、`video`、`audio`、`input`、`cdrom`、`pcsxr` 等子工程），[Salvia.vcxproj](../src/salvia/Salvia.vcxproj) 已有 `Release_pcsxr_360|Win32` 与 `Release_pcsxr_360|Xbox 360`。
- **底层已具备条件**：`salvia.cpp` 已接通 `HAVE_CHD`、`disk_control`（`dischelper.h`）、`RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY`（`system\`）、双摇杆/`L2`/`R2` 手柄输入，且 `Release_pcsxr_360` 已配置 `NO_SRAM`（PS1 不走统一的 `.srm`，走核心自管记忆卡）。

### 5.2 必改改造点与避坑清单

1. **构建 `pcsxr.lib` 与 `core_psx` 规范化**：
   - 先用 VS2022 + RXDK-360 分别编译 `pcsxr.sln` 的 `Release|Win32` 与 `Release|Xbox 360`，验证其内部子库路径与 CRT 配置一致；
   - 在 `Salvia.vcxproj` 新增 `<EMU_OUT_PSX>core_psx</EMU_OUT_PSX>` 并绑定 `Release_pcsxr_360`；在 `CoreIdentity` 注册 `core_psx` / `pcsxr-360`。
2. **光盘镜像格式规范与防重扫描（关键）**：
   - 传统 PS1 镜像常为 1 个 `.cue` + 多个 `.bin` 音轨，若 `RomScanner` 把 `.bin` 加入白名单，海报墙会出现大量重复/错误卡片；且多层子目录与长中文音轨名极易突破 Xbox FATX 42 字符限制。
   - **强制推荐策略**：
     - `RomScanner` 针对 `SYS_PSX` **仅扫描 `.chd`、`.m3u`、`.pbp`、`.cue`（严禁直接把 `.bin` 当作独立入口卡片）**；
     - 配套在 `tools/` 中提供镜像转换说明或脚本（调用 `chdman` 批量把 `.cue/.bin` 压成单文件 `.chd`，体积可缩减 40%~60%，且 100% 满足短名规范）。
3. **多光盘游戏支持与悬浮菜单【更换光盘】**：
   - 2CD/3CD/4CD 大作推荐在 `Roms\psx\` 采用 `.m3u` 列表指向拆分的 `.chd` 文件（同时隐藏被 `.m3u` 引用的单碟 `.chd` 卡片，避免“最终幻想 7 CD1/CD2/CD3”同时占满海报墙）；
   - 在 [quickoverlay.cpp](../src/salvia/menus/quickoverlay.cpp) 悬浮菜单中检测 `g_hasDiskControl && disk_control.get_num_images && disk_control.get_num_images() > 1`，动态显示 **【更换光盘（Disc X/N）】** 操作，封装 `dischelper.h` 的开仓 → 切换镜像 → 关仓流程，让长辈只靠方向键 + A 键就能换碟。
4. **BIOS 与记忆卡（Memory Card）管理**：
   - 虽部分模拟核心带 HLE BIOS，但《寄生前夜》《勇者斗恶龙7》等大量 PS1 作品强烈依赖正版 BIOS；前端启动 `core_psx` 前若检测到 `system\scph*.bin` 均缺失，应给出醒目但不阻断的中文 Toast 提示。
   - 明确记忆卡路径规则（`data/saves/core_psx/` 或 `pcsxr` 系统保存目录），验证多碟共用同一套记忆卡存档。
5. **PC 键盘调试键位补全 & Xenia Dynarec 验证**：
   - 在 [salvia.cpp](../src/salvia/salvia.cpp#L1957-L1982) 的 `keyboardPadBtn()` 中补齐 `L2` / `R2`（及可选 `L3` / `R3`）映射，方便无手柄时调试 PS1 游戏；
   - 重点在 Xenia Canary 与 Xbox 360 实体机分别测试 `pcsxr-360` 的 CPU 动态重编译（PPC dynarec）：若 Xenia 对 JIT 可执行代码页兼容性不佳，需确认 `core_psx` 是否支持通过 `.opt` 或核心选项回退解释器或调整页映射。
6. **即时存档与内存水位测试**：
   - PS1 单次即时存档（含 2MB RAM + GPU/SPU 状态）体积比 8/16 位机大得多，需在 Xbox 360（512MB 统一内存）下验证 `StateSram::saveState()` 的 zlib 分块压缩耗时、`PNG` 缩略图生成以及连续保存不 OOM。

---

## 六、 阶段五：真机深度验收与客厅体验打磨（P2）

### 6.1 Xbox 360 实体机（RGH/JTAG）必测清单

在获取到真实 Xbox 360 主机后，按以下清单逐项签收：

1. **U 盘即插即用**：将发行包放入 FAT32 U 盘 `Usb0:\LiangJH360\`，在 Aurora / XexMenu / Freestyle Dash 直接启动 `LiangJH360.xex`，核查能优先扫描 `Usb0:\Roms\*` 并正常落盘日志。
2. **跨核心长稳压测**：连续执行 ≥ 20 次跨核心启动（NES ↔ SFC ↔ MD ↔ GBA ↔ PS1）与反复翻页 50 页，监测封面 LRU（24 槽上限）与文字纹理 LRU（128 槽上限）释放计数，确认无显存泄漏、无黑屏、无音频卡死。
3. **显示与半像素校准**：在真机 720p/1080p HDMI 电视上肉眼确认 `ShapePipeline` 圆角描边与字形纹理无 `0.5px` 错位/毛刺（验证是否需要开启 `D3DRS_HALFPIXELOFFSET` 补偿）。
4. **真机物理手柄手感**：验证十字键/左摇杆斜向死区（8000）、连发节流（350ms / 120ms）、游戏内 `Back` 单键呼出悬浮窗及 `Select+Start` / 快捷组合。

### 6.2 只读介质下的存档可写目录回退（提升 Xenia 与光盘兼容）

- **现状**：目前 Salvia 固定将存档/状态写到 `game:\data\{saves,states}\`（`dir.getDirActual()`）。在 Xenia 默认 `allow_game_relative_writes = false` 或真机把程序装进只读区而 ROM 放在 U 盘的场景下，写入会被拒绝。
- **改进方向**：在 `cfgloader.cpp` / `gamemenu.cpp` 初始化 `libretro_save` 与 `libretro_state` 时增加可写探测：依次探测 `game:\data\` → `Usb0:\LiangJH360\data\` → `Hdd1:\LiangJH360\data\`，以第一个通过实际 `fopen(..., "wb")` 创建测试的目录作为读写根目录；同步让前端 `PosterWall::ResolveStateBase` 按同顺序探测缩略图。

### 6.3 工程瘦身与细节优化

1. **核心冷启动提速与体积裁剪**：
   - 在 `LiangJH` 静默启动模式（`g_liangjhHasLaunchContext == true`）下，跳过已不使用的旧版 Salvia 联网 `Scrapper`、`CurlClient` 弹窗探测、全套旧版 XMB 图标加载及非 MIDI 机种的多余背景扫描，预计可缩短每次游戏切换冷启动耗时 0.5~1 秒并节省内存。
2. **中英混合标题宽度感知截断**：
   - 优化 `PosterWall::RenderCards` 中的 `TextLength` / `TextTruncate`：目前中文界面按固定 9 字符截断，导致未命中的英文文件名（如 `altered_beast`）在中文模式下被过早截断为 `altered_b…`；改为按显示宽度权重计数（ASCII 字符算 `0.55` 宽、汉字算 `1.0` 宽）。
3. **客厅视听氛围与快捷分类**：
   - 为海报墙接入低占用流式背景音乐（如 `assets/music/menu.mp3`，支持设置页静音开关）与轻量按键导航/确认音效；
   - 可选增加 **“最近游玩”** 快捷入口（在 `liangjh360.cfg` 记录最近启动的 8 款游戏），降低长辈翻多页找常玩游戏的操作成本。
4. **游戏整理自动化脚本升级**：
   - 打通 `tools/make_covers.py` + `tools/sync_games_index.ps1`：支持从散装中文命名资源目录一键生成“42 字符内 ASCII 短名 ROM + 256×256 PNG/DXT1 DDS 封面 + `games_index.dat` 增量索引”。

---

## 七、 附录：新增任意机种的标准接入检查单（SOP）

后续如需继续接入 GB/GBC（`gambatte`）、PCE（`beetle-pce-fast`）、N64（`xbox64`）等核心，严格按以下 6 步走完即可：

- [ ] **Step 1**：编译 `third_party/libretro/<core>` 生成双端 `.lib`（核对运行库 `/MT` 与 C++03 / RXDK 兼容性）
- [ ] **Step 2**：在 `src/salvia/Salvia.vcxproj` 定义 `<EMU_OUT_XXX>core_xxx</EMU_OUT_XXX>` 并绑定对应 Release 配置的输出名与库目录
- [ ] **Step 3**：在 `src/common/core_identity.cpp` 注册规范键映射与旧存档兼容名
- [ ] **Step 4**：在 `src/common/rom_scanner.cpp` 注册机种枚举、目录名 `Roms\<sys>\` 与安全扩展名白名单
- [ ] **Step 5**：在 `src/frontend/poster_wall.cpp` 的分类配置表添加中英文名称、图标绘制、占位配色、核心键与封面子目录，确认侧栏高度不越界
- [ ] **Step 6**：更新 `tools/package_distro.bat`、补齐 `assets/db/games_index.dat` 与封面资产，并在 Win32 与 Xenia（及可用真机）跑通“进游戏 → 悬浮窗 → 3 槽存档 → 回跳 → Y 键读档”全闭环

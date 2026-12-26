# LiangJH360 复古游戏模拟器系统设计文档（V1.2）

> [!NOTE]
> **历史文档，已归档。** 本文档记录早期 v1.2 设计基线（部分平台数与部署细节已过时）。当前最新功能、架构与操作说明请以根目录 [README.md](../README.md)、[使用说明.md](使用说明.md) 与 [liangjh360_v2_0_0.md](liangjh360_v2_0_0.md) 为准。

## 1. 项目概述与产品定位

### 1.1 项目背景与目标

**LiangJH360** 是一款基于开源项目 **Salvia**（遵循 GNU AGPL v3.0 协议）进行深度前端重构与交互定制的跨平台 libretro 复古游戏模拟器。项目以 **Xbox 360（RGH/JTAG 自制系统）** 为首要运行平台，同时原生支持 **Windows 桌面端** 编译与运行。

本项目致力于解决原版前端菜单层级深、英文缩写难辨认、组合键复杂等痛点，为 **40 岁以上怀旧玩家及家庭客厅用户**提供“开机即玩、大字清晰、零学习成本、防误触”的现代化游戏体验。

### 1.2 核心设计原则

* **极简三步直达交互**：开机自动扫描存储设备并直达中文海报墙，玩家仅需“选主机分类 → 选游戏卡片 → 按 A 开玩”，彻底隐藏底层模拟器核心选择、BIOS 路径配置及复杂着色器参数。
* **10 英尺客厅适老化视觉规范**：采用高对比度浅色现代界面，15% 极窄左侧主机导航栏搭配 85% 宽幅 4×2 纯白圆角游戏卡片网格，所有核心交互文字放大至大屏远距离清晰可辨的字号标准。
* **默认简体中文 + 双语无缝切换**：系统首次启动默认以简体中文运行，内置离线中文游戏名与封面映射库，无需联网刮削即可呈现全中文界面，同时完整保留英文（English）切换支持。
* **多可执行文件无缝跳转架构（方案 A）**：针对 Xbox 360 的 512MB 统一内存限制与 libretro 静态链接规范，采用“独立前端主程序（`LiangJH360.xex`）+ 各机种独立核心执行器（`cores\core_*.xex`）”的进程接力架构，通过 XDK 底层内存传参实现无感冷启动跳转，兼顾全机种兼容与极致内存安全。

---

## 2. 系统总体架构设计（方案 A：多 xex 无缝跳转架构）

### 2.1 架构选型依据

由于所有 libretro 核心均向前端导出同名的标准 C ABI 全局符号（如 `retro_init`、`retro_run`、`retro_load_game`），且大型模拟核心（如 `FBNeo`、`MAME 2003 Plus`、`PCSXR-360`、`DOSBox-Pure`）各自声明了庞大的全局静态数组，强行将全套核心静态链接进单个 `.xex` 会导致链接器符号重定义冲突（`LNK2005`）及静态内存段挤占 512MB 统一内存。

因此，`LiangJH360` 采用与原版 Salvia 一致的**多 `.xex` 分离调度架构**，并在两级进程之间建立二进制上下文通信通道：

```text
+---------------------------------------------------------------------------------+
|                         前端主程序进程 (LiangJH360.xex / .exe)                  |
|  [15% 窄侧边主机分类栏]   [85% 4×2 圆角卡片海报墙]   [双语引擎 & 三屏 LRU 缓存]  |
+---------------------------------------------------------------------------------+
               |                                                    ^
               | 1. 写入 LaunchContext (ROM路径/语言/滤镜/光标状态)    | 4. 回写光标状态并跳回
               |    调用 XLaunchNewImage("game:\cores\core_*.xex")  |    主海报墙恢复焦点
               v                                                    |
+---------------------------------------------------------------------------------+
|                       子核心运行进程 (cores\core_<system>.xex)                  |
|  [读取 LaunchContext 静默加载游戏]  [Direct3D 9 / XAudio2 硬件加速]              |
|  [游戏内按 Back 呼出 5 按钮极简悬浮快控菜单 (继续 / 缩略图存档读档 / 换个游戏)]   |
+---------------------------------------------------------------------------------+
```

### 2.2 双端（Xbox 360 & Windows）进程调度抽象层

为保证同一套业务逻辑代码在 Xbox 360 与 Windows 桌面端无缝编译运行，系统在硬件抽象层封装统一的进程跳转接口 `PlatformLauncher`：

* **Xbox 360 端实现**：
  * 启动游戏：前端调用 XDK 原生 API `XSetLaunchData(&ctx, sizeof(LaunchContext))` 将启动上下文写入系统内核保留内存区，随后调用 `XLaunchNewImage("game:\\cores\\core_nes.xex", 0)` 释放当前前端进程并冷启动目标核心（黑屏切换耗时仅约 `1~2 秒`）。
  * 退出游戏：子核心在保存电池记忆（`.srm`）后，同样通过 `XSetLaunchData` 回传返回标志与上次光标索引，调用 `XLaunchNewImage("game:\\LiangJH360.xex", 0)` 回到主界面并自动定位至刚才游玩的卡片。
* **Windows 端实现**：
  * 在 Windows 开发与运行环境下，既支持直接通过命令行参数调起对应的 `cores\core_<system>.exe`（隐藏主窗口待子进程退出后自动恢复），也支持在开发调试期挂载动态 `.dll` 核心以便单步调试。

### 2.3 跨进程启动上下文结构（`LaunchContext`）

定义严格对齐的 512 字节二进制结构体，用于在前端主程序与子核心执行器之间无损传递状态：

```cpp
// launch_context.h
#pragma once
#include <stdint.h>

#define LJ_LAUNCH_MAGIC 0x4C4A3336 // "LJ36"

enum LaunchMode {
    MODE_LAUNCH_GAME   = 1, // 从主海报墙启动指定游戏
    MODE_RETURN_MENU   = 2  // 从子核心退出并返回主海报墙
};

#pragma pack(push, 1)
struct LaunchContext {
    uint32_t magic;               // 校验魔数 LJ_LAUNCH_MAGIC
    uint32_t mode;                // LaunchMode
    char     rom_path[260];       // 目标 ROM 绝对路径（如 "usb:\\Roms\\nes\\contra.zip"）
    char     lang_code[8];        // 当前界面语言（默认 "zh_CN" 或 "en_US"）
    uint8_t  aspect_ratio;        // 0 = 经典 4:3, 1 = 铺满全屏
    uint8_t  scanlines_enabled;   // 0 = 关闭扫描线, 1 = 开启怀旧扫描线
    uint8_t  auto_load_slot;      // 0xFF = 正常开机启动; 0~2 = 从主界面直接读取对应存档槽
    uint8_t  reserved;
    int32_t  last_category_idx;   // 返回主界面时恢复的左侧分类索引
    int32_t  last_game_page;      // 返回主界面时恢复的页码
    int32_t  last_game_slot;      // 返回主界面时恢复的卡片位置（0~7）
    uint8_t  padding[216];        // 补齐至 512 字节固定长度
};
#pragma pack(pop)
```

---

## 3. 界面视觉与交互详细设计

### 3.1 浅色高对比度视觉规范（基准分辨率 1280×720）

考虑到 Xbox 360 的显卡填充率与客厅电视观看距离，UI 引擎以 **720p（1280×720）** 作为基准逻辑坐标系进行渲染（1080p 输出时由硬件自动缩放）：

| 视觉元素 | 色值 / 尺寸规范 | 设计说明 |
| :--- | :--- | :--- |
| **主画布背景** | `#F7F6F2`（暖柔白） | 柔和不刺眼，避免纯白在暗光客厅环境下的眩光感 |
| **左侧导航栏** | `#EFECE6`（浅米灰），宽度 `192px`（占屏宽 15%） | 纵向排列“图标在上、大字在下”，当前选中主机以纯白胶囊高亮 |
| **右侧游戏网格** | 宽度 `1088px`（占屏宽 85%），4 列 × 2 行（单屏 8 卡） | 每张卡片尺寸 `236px × 276px`，圆角 `16px`，带轻微投影 |
| **卡片焦点状态** | 边框 `4px` 实线 `#107C10` + 外发光 `#22C55E`，卡片整体放大 `1.05x` | 高辨识度 Xbox 荧光绿描边，一眼锁定当前光标位置 |
| **文字字号层级** | 卡片游戏名 `34px` 粗体 `#1A1A1A`；侧边栏主机名 `26px` 粗体；底部按键提示 `24px` 粗体 | 杜绝任何小于 `20px` 的主交互文字，完全隐藏 `.zip`/`.nes` 等英文文件名 |

### 3.2 主界面空间布局与手柄按键映射

主界面取消所有二级折叠菜单与技术术语，操作逻辑严格遵循单层网格直觉：

* **方向键 / 左摇杆**：在右侧 4×2 游戏卡片间移动绿色焦点框；当焦点位于最左列继续向左推时，焦点平滑移入左侧主机分类栏。
* **LB / RB 肩键**：在任意位置一键向上/向下切换左侧主机分类（如从“红白机”直接切至“世嘉”或“GBA”），右侧海报墙即时刷新。
* **A 键（绿色确定键）**：封装 `LaunchContext`（`auto_load_slot = 0xFF`）并无缝跳转至对应子核心 `.xex` 直接开玩。
* **Y 键（黄色功能键）**：直接打开当前选中游戏的“可视化存档列表”，选中任意存档槽后通过 `auto_load_slot` 参数跳转子核心并直达该关卡进度。
* **B 键（红色返回键）**：在右侧游戏区按下时将焦点快速归位至左侧分类栏；在分类栏按下时弹出“退出 LiangJH360”确认框。
* **Back + Start 组合长按 3 秒**：解锁并进入隐藏的“管理员高级设置”（用于切换中英文、扫描路径、调节全局音量），平时完全隐藏以防长辈误触。

### 3.3 子核心内“极简悬浮快控菜单”（共用轻量 UI 库）

所有 `cores\core_*.xex` 均链接同一套精简版 `InGameQuickOverlay` 模块（不含庞大的海报墙资源，内存占用不足 `4MB`），替代原版 Salvia 复杂的 `SELECT + Y` 文字菜单：

* **呼出方式**：游戏中短按 **`Back` 键**（或按下右摇杆 `RS`；避开会被 Xbox 360 系统内核拦截的西瓜键 Guide；Windows 端同时支持 `Esc` 键）。
* **菜单结构**：游戏画面冻结并叠加低开销半透明浅色遮罩（将当前帧缩小采样后叠加 `88%` 不透明度 `#F7F6F2` 矩形，保护 Xenos GPU 的 10MB eDRAM），屏幕中央横向排列 **5 个超大圆角功能按钮**：
  1. **【继续游戏】**：绿色主按钮，按 `A` 或 `B` 键立即恢复游戏（街机核心下旁边增设快捷 **【投币】** 按钮）。
  2. **【保存进度】**：展示 3 个存档槽位卡片（显示当前游戏画面缩略图 + 保存时间），选中空槽直接保存，覆盖已有存档时弹出大字二次确认。
  3. **【读取进度】**：直观展示 3 个槽位的实机画面截图，长辈无需记槽位编号即可一眼认出“打到第几关的存档”。
  4. **【画面与辅助】**：仅保留 3 个开关级选项——`画面比例（经典 4:3 / 铺满全屏）`、`怀旧扫描线（开 / 关）`、`金手指（一键开启无敌/无限命等常用作弊码）`。
  5. **【换个游戏】**：保存核心 SRAM 电池记忆数据，写入 `MODE_RETURN_MENU` 上下文并调用 `XLaunchNewImage` 返回 `LiangJH360.xex` 主海报墙。

---

## 4. 智能核心路由与子执行器映射表

为实现“选游戏即开玩”，主程序内部维护静态路由表，将左侧分类目录自动映射至 `cores\` 目录下对应的独立核心执行器：

| 左侧分类显示名（中 / 英） | 扫描 ROM 子目录 | 跳转目标核心执行器 | 底层 libretro 核心与默认优化 |
| :--- | :--- | :--- | :--- |
| **红白机 / NES** | `Roms\nes\` | `cores\core_nes.xex` | `nestopia`（默认 4:3 整数倍缩放、自动识别 FDS BIOS） |
| **世嘉 / SEGA** | `Roms\md\`、`Roms\Genesis\` | `cores\core_sega.xex` | `genesis-plus-gx`（统管 MD/CD/MS/GG；支持 6 键映射） |
| **GBA 掌机 / GBA** | `Roms\gba\` | `cores\core_gba.xex` | `mgba`（启用 Xbox 360 Direct3D 硬件加速与 LCD3x 滤镜） |
| **街机 / Arcade** | `Roms\fbneo\`、`Roms\arcade\` | `cores\core_arcade.xex` | `FBNeo`（备选 `core_mame.xex` / `mame-2003-plus`） |
| **超任 / SNES** | `Roms\snes\` | `cores\core_snes.xex` | `snes9x`（高兼容性满帧运行） |
| **经典 PS1 / PSX** | `Roms\psx\` | `cores\core_psx.xex` | `pcsxr-360`（自动加载 `.sbi` 补丁、DualShock 兼容） |
| **更多怀旧 / More** | `Roms\gb\`、`Roms\pce\` 等 | `cores\core_gb.xex` 等 | 当检测到对应目录存在游戏时，左侧栏自动动态显现该分类 |

---

## 5. 默认中文与双语本地化架构

### 5.1 默认简体中文启动策略

* **零配置中文初始化**：前端主程序启动时检测配置文件 `liangjh360.cfg`。若文件不存在（首次运行），系统自动生成默认配置并将 `ui_language = zh_CN` 写入首位，跳过语言向导直接进入简体中文主界面；跳转子核心时通过 `LaunchContext.lang_code` 同步语言设置，确保游戏内悬浮菜单语言完全一致。
* **完整双语字典热切换**：所有界面文案全部抽离至独立字典文件 `assets\lang\zh_CN.json` 与 `assets\lang\en_US.json`。管理员在高级设置中切换语言后，UI 引擎在 1 帧内完成文本重载与界面重绘，无需重启。

### 5.2 离线中文游戏库与 FATX 文件名规范

* **规避 FATX 42 字符限制**：Xbox 360 硬盘与专用 U 盘采用的 FATX 文件系统严格限制单个文件名最长 **42 个字符**。因此要求 U 盘中的物理 ROM 文件保持简短的英文或拼音命名（如 `contra.zip`、`kof97.zip`、`smb3.nes`）。
* **离线双语索引映射（`assets\db\games_index.dat`）**：扫描 ROM 时，按 `CRC32 校验值 → 标准化短文件名` 优先级匹配内置索引库。中文模式下自动展示标准中文大标题（如《魂斗罗》《拳皇97》《超级玛丽3》），英文模式下展示标准英文标题，未收录游戏自动去除扩展名后展示原文件名。

### 5.3 中文字体图集（Font Atlas）显存优化

构建期使用字库裁剪工具生成预烘焙纹理图集 `assets\fonts\font_ui_cn_36.dds`（`1024×1024` DXT5 压缩纹理，仅占 `1MB` 显存），包含 GB2312 一级常用汉字（3,755 字）+ 复古游戏常见生僻译名用字 + 英文/数字/手柄图标字形，前端与子核心共用同一份字体纹理，缩放不发虚。

---

## 6. Xbox 360 硬件极限与跨平台底层适配

### 6.1 512MB 统一内存（UMA）与三屏 LRU 纹理缓存池

得益于方案 A 的进程隔离机制，前端主程序独享完整 512MB 物理内存；为保证快速翻页流畅不掉帧，前端 UI 仍实施严格的显存预算管理：

* **封面纹理规范**：所有游戏封面统一规范为 `256×320` 像素的 **DXT1 压缩纹理**（无透明通道，单张固定仅占 `40KB`）。
* **三屏滑动窗口 LRU 缓存**：显存池中始终仅维护 **最多 24 张卡片纹理**（当前页 8 张 + 上一页 8 张 + 下一页 8 张，总显存占用不足 `1MB`）。翻页时通过后台 I/O 线程异步读取新页纹理，并将超出窗口的旧纹理立即 `Release()` 释放。
* **音频内存保护**：默认关闭高内存占用的大型 MIDI SoundFont（`.sf2`），主界面背景音乐采用流式解码播放低码率 MP3，内存占用恒定低于 `2MB`。

### 6.2 大小端字节序（Endianness）跨平台数据规范

Xbox 360（PowerPC Xenon CPU）为 **大端序（Big-Endian）**，而 Windows PC（x86/x64）为 **小端序（Little-Endian）**。所有自定义二进制文件（`games_index.dat` 索引库、`.ljsave` 可视化存档元数据头）统一采用 **小端序存储**，并在代码层封装跨平台读写宏：

```cpp
// cross_platform_endian.h
#pragma once
#include <stdint.h>

#if defined(_XBOX) // Xbox 360 PowerPC (Big-Endian)
    inline uint32_t ReadLE32(const uint8_t* p) {
        return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }
    inline uint16_t ReadLE16(const uint8_t* p) {
        return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
    }
#else // Windows x86/x64 (Little-Endian)
    inline uint32_t ReadLE32(const uint8_t* p) { return *(const uint32_t*)p; }
    inline uint16_t ReadLE16(const uint8_t* p) { return *(const uint16_t*)p; }
#endif
```

### 6.3 存储设备动态挂载与目录结构规范

遵循 Salvia 的动态设备检测机制，优先扫描外接 U 盘（`usb:\Roms`，自动匹配 `Usb0:`、`Usb1:` 等端口），其次回退至程序同级目录（`game:\Roms`）：

```text
Usb0:\LiangJH360\
├── LiangJH360.xex              # 前端主程序（仅含海报墙 UI 与启动调度器，体积轻巧）
├── liangjh360.cfg              # 主配置文件（首次运行自动生成，默认 zh_CN）
├── cores\                      # 各机种独立子核心执行器（共用极简悬浮快控菜单）
│   ├── core_nes.xex            # 红白机核心 (nestopia)
│   ├── core_sega.xex           # 世嘉全系核心 (genesis-plus-gx)
│   ├── core_gba.xex            # GBA 核心 (mgba D3D)
│   ├── core_arcade.xex         # 街机核心 (FBNeo)
│   ├── core_snes.xex           # 超任核心 (snes9x)
│   └── core_psx.xex            # PS1 核心 (pcsxr-360)
├── assets\
│   ├── db\
│   │   └── games_index.dat     # 内置中英文游戏名、CRC32 与分类索引库
│   ├── fonts\
│   │   └── font_ui_cn_36.dds   # 预烘焙 SDF 中英文字体纹理
│   ├── lang\
│   │   ├── zh_CN.json          # 简体中文语言包（默认）
│   │   └── en_US.json          # 英文语言包
│   ├── covers\                 # 按机种存放的游戏封面（支持 .dds 与 .png）
│   │   ├── nes\
│   │   ├── md\
│   │   ├── gba\
│   │   └── arcade\
│   └── music\
│       └── menu.mp3            # 轻柔客厅背景音乐（默认音量 30%，可关闭）
├── system\                     # 预置各机种必要 BIOS 文件
├── saves\                      # 电池记忆存档（.srm）与带截图即时存档（.state + .jpg）
└── Roms\                       # 玩家游戏存放目录（物理文件名保持短英文，支持 .zip）
    ├── nes\
    ├── md\
    ├── gba\
    ├── arcade\
    └── snes\
```

---

## 7. 开发环境配置与双端构建工作流（VS2022 + RXDK-360）

### 7.1 已就绪的本地工具链规格
本项目采用 **Visual Studio 2022 + RXDK-360** 现代便携交叉编译方案（无需安装旧版 VS2010）：
* **主机 IDE**：Visual Studio 2022（使用现代 MSBuild 引擎统筹 Windows 与 Xbox 360 双配置工程）。
* **Xbox 360 工具链**：`RXDK-360 v1.0.0`（已部署于 `D:\Program Files\RXDK-360`），提供隔离式 PowerPC（Xenon）交叉编译器、XDK 头文件/库以及 `.xex` 镜像签名封装管线。
* **语言标准与语法约束**：尽管使用 VS2022 编辑代码，但 Xbox 360 后台编译器仍为 XDK 时代的 MSVC 编译器内核。所有双端共享代码（`LiangJH_Common` 与 `ui_liangjh`）**必须严格遵循 C++03 语法标准**，多线程与文件遍历直接调用 Win32/XDK 原生 API（`CreateThread`、`CRITICAL_SECTION`、`FindFirstFileA`）。
* **VS2022 工程配置要点**：
  * 打开 `Salvia.sln` 时若弹出“重定向项目（Retarget Projects）”对话框，**必须点击取消**，保留原有的工具集定义。
  * 在项目属性页的 `Xbox 360` 配置下，确认 `Platform Toolset` 指向 `RXDK-360` 提供的 Xbox 360 工具集，且预处理器包含 `_XBOX` 宏；`Windows` 配置下若提示缺少 `d3dx9.h`，可指向本机 DirectX SDK (June 2010) 或复用 `RXDK-360` 附带的兼容头文件目录。

### 7.2 基于 Salvia 源码树的模块化工程拆分

在克隆 `danibiker/Salvia` 仓库后，将工程拆分为以下静态库与执行目标：

1. **`LiangJH_Common.lib`（双端共享基础库）**：
   * 包含 `D3D9Canvas`（圆角矩形、九宫格投影、荧光绿外发光描边渲染器）、`LocaleManager`（默认中文/英文双语管理器）、`PlatformLauncher`（`XLaunchNewImage` / Win32 进程跳转封装）与 `InGameQuickOverlay`（游戏内 5 按钮悬浮快控菜单）。
2. **`LiangJH360`（前端主工程 → 输出 `LiangJH360.xex` / `.exe`）**：
   * 链接 `LiangJH_Common.lib`，不包含任何 libretro 模拟核心，仅负责存储扫描、离线中文库匹配、`TextureLRUCache` 三屏纹理池与 15%+85% 主海报墙交互。
3. **`CoreRunner_<System>`（子核心工程模板 → 批量输出 `cores\core_*.xex` / `.exe`）**：
   * 复用 Salvia 原有的 `libretro/` 核心桥接、XAudio2 音频驱动与 HLSL 着色器管线，每个工程仅静态链接 **1 个对应的核心 `.lib`**（如 `nestopia.lib`、`mgba.lib`、`genesis_plus_gx.lib`、`fbneo.lib`）以及 `LiangJH_Common.lib`，启动时读取 `LaunchContext` 静默运行游戏。

### 7.3 四阶段开发与验证路线图

1. **阶段一（基线验证）**：在 VS2022 中打开 `Salvia.sln`，配置 `RXDK-360` 工具集后分别编译 Windows 版（`.exe`）与 Xbox 360 版（`.xex`），验证双端基线均能正常构建并启动。
2. **阶段二（前端海报墙原型）**：编写 `LiangJH_Common.lib` 与 `LiangJH360` 主程序，在 Windows 端调试完成 15% 窄侧边栏 + 85% 4×2 圆角卡片海报墙、中文字体渲染与双语热切换。
3. **阶段三（子核心模板与悬浮菜单联调）**：改造 Salvia 核心运行器模板生成 `core_nes`、`core_gba`、`core_sega`、`core_arcade`，验证按 `Back` 键呼出 5 按钮悬浮菜单、缩略图即时存档及无缝回跳主界面闭环。
4. **阶段四（Xbox 360 真机压力测试）**：通过自制系统（Aurora / FSD）的 FTP 服务或 U 盘将编译好的 `.xex` 与资源目录部署至 Xbox 360 实机，测试连续翻页 50 页及反复跨机种切换 20 次的稳定性与内存水位线。

---

## 8. 配套 PC 端《LiangJH360 懒人游戏整理工具》（衍生规划）

为方便家庭成员在电脑上为长辈准备游戏 U 盘，建议同步使用 Python（`PyQt6` + `Pillow` + `texconv`）编写 Windows 配套工具：

* **自动短名重命名（适配 FATX）**：将网上下载的长文件名 ROM 自动重命名为不超过 32 字符的安全短文件名（如 `nes_001.zip`），同时把原始中文名与 CRC32 映射关系写入 `games_index.dat`，彻底避免 Xbox 360 FATX 文件系统读取报错。
* **封面批量转码 DXT1**：自动匹配游戏封面，裁剪缩放为 `256×320` 并转换为 Xbox 360 硬件原生支持的 **DXT1 `.dds` 格式**，保障真机极速翻页体验。
* **一键生成完整 U 盘**：自动在 U 盘根目录生成完整的 `LiangJH360\` 目录树（含 `cores\`、开源 BIOS 与中文索引库），拔下 U 盘插上 Xbox 360 即可直接开机游玩。
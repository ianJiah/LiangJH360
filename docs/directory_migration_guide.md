# LiangJH360 项目目录结构重构迁移文档

> [!NOTE]
> **历史文档，已归档。** 目录结构迁移已完成，本文档仅保留用于追溯历史重构决策。当前构建与目录规范请以根目录 [README.md](../README.md) 与 [使用说明.md](使用说明.md) 为准。

## 1. 重构背景与目标

当前 `LiangJH360` 根目录存在以下工程规范问题：
1. **编译产物污染根目录**：`LiangJH360.vcxproj` 的中间目录未隔离，导致 `CL.*.tlog`、`link.*.tlog` 等编译日志直接散落在根目录及 `liangjh/common/` 中。
2. **源码层级重复**：基于开源项目 `Salvia` 的原生 `src/` 与二次开发新增的 `liangjh/` 目录并存，缺乏统一的 `include`、`src`、`third_party`、`test` 划分。
3. **脚本与临时文件平铺**：`.bat` 构建脚本、多个 `.md` 技术文档以及 `github_clone.txt` 混杂在顶层目录。

本次重构旨在将项目调整为**标准跨平台 C++ 工程结构**，同时严格保留对 **Windows (x86/x64)** 与 **Xbox 360 (PowerPC / RXDK-360)** 双端编译、Git 子模块以及 `Salvia` 上游代码隔离的完整支持。

---

## 2. 重构后的标准目录结构

```text
LiangJH360/
├── .git/
├── .gitignore                     # 忽略 build/、log/、.vs/、*.tlog、*.user 等
├── .gitmodules                    # 更新指向 third_party/ 下的子模块路径
├── LiangJH360.sln                 # 统一主解决方案入口
├── LICENSE                        # AGPL-3.0 / GPL-3.0 开源协议
├── README.md                      # 项目总览与快速开始
├── assets/                        # 运行时静态资源（字体、语言包、封面、背景音乐）
│   ├── covers/
│   ├── db/
│   ├── fonts/
│   ├── lang/
│   └── music/
├── build/                         # [Git 忽略] 统一编译产物与中间文件目录
│   ├── bin/
│   │   ├── Win32/Release/         # 替代原 DistroWin/
│   │   └── Xbox360/Release/       # 替代原 Distro360/
│   └── obj/                       # 存放所有项目的 .obj、.tlog、.pdb 中间文件
├── docs/                          # 集中存放所有设计、开发与编译文档
│   ├── 使用说明.md
│   ├── LiangJH360设计文档v1.2.md
│   ├── LiangJH360开发进度文档.md
│   ├── directory_migration_guide.md
│   ├── COMPILING.md
│   └── SHADERS.md
├── include/                       # 全局公共头文件（双端共享协议与基础接口）
│   └── liangjh/
│       ├── LiangJHCommon.h        # 含 #pragma execution_character_set("utf-8")
│       ├── LaunchContext.h        # 512 字节跨进程传参结构
│       └── cross_platform_endian.h
├── scripts/                       # 自动化构建与环境清理脚本
│   ├── rebuildAllWin.bat
│   ├── rebuildAllXbox.bat
│   └── cleanIntellisense.bat
├── src/                           # 所有源代码主目录（按职责分模块隔离）
│   ├── common/                    # 公共基础库源码 (LiangJH_Common.vcxproj)
│   ├── frontend/                  # 40+ 适老化主海报墙前端 (LiangJH_Frontend.vcxproj)
│   ├── corerunner/                # 多 .xex 核心跳转与悬浮窗桥接
│   └── salvia/                    # 原版 Salvia 底层引擎与胶水代码（原根目录 src/）
├── test/                          # 测试资源与单元测试工程
│   ├── roms/                      # 原 test_rom/ 目录（遵循 FATX <=42 字符短命名）
│   └── unit/                      # 字节序转换、UTF-8 校验、索引解析单元测试
└── third_party/                   # 所有第三方依赖库与模拟核心
    ├── libs/                      # 原根目录 libs/（SDL2、SDL_ttf360 等）
    ├── libretro/                  # 原根目录 libretro/（静态核心库与接口）
    ├── plugins/                   # 原根目录 plugins/（如 hidmouse.xex）
    └── tools/                     # 原根目录 tools/ 与 utils/（脚本工具与打包工具）
```

---

## 3. 文件与目录映射清单

在执行文件移动前，请对照下表核对每一项的去向：

| 原路径 | 目标路径 | 处理方式 / 备注 |
| :--- | :--- | :--- |
| `liangjh/common/include/*` | `include/liangjh/` | 迁移公共头文件，保持命名空间目录层级 |
| `liangjh/common/src/*` | `src/common/` | 迁移公共库 `.cpp` 源文件及 `LiangJH_Common.vcxproj` |
| `liangjh/frontend/*` | `src/frontend/` | 迁移海报墙 UI 源码及前端 `.vcxproj` |
| `liangjh/corerunner/*` | `src/corerunner/` | 迁移核心运行桥接代码 |
| `src/*` (原版 Salvia 源码) | `src/salvia/` | 整目录移入子目录，与自研模块清晰隔离 |
| `libs/` | `third_party/libs/` | 需同步修改 `.gitmodules` 与工程库目录 |
| `libretro/` | `third_party/libretro/` | 需同步修改 `.gitmodules` 与核心引用路径 |
| `plugins/` | `third_party/plugins/` | 移入第三方插件目录 |
| `tools/`、`utils/` | `third_party/tools/` | 合并辅助工具与脚本 |
| `test_rom/` | `test/roms/` | 统一纳入 `test/` 测试体系 |
| `doc/*`、`COMPILING.md`、`SHADERS.md` | `docs/` | 集中管理所有 Markdown 文档与界面图 |
| `*.bat` (3 个批处理脚本) | `scripts/` | 移入脚本目录并修正内部相对路径 |
| `DistroWin/`、`Distro360/`、`liangjh/bin/`、`liangjh/obj/` | `build/bin/` 与 `build/obj/` | 合并输出目录，旧产物可直接清空后重新编译 |
| `*.tlog`、`github_clone.txt` | **直接删除** | 属于编译残留与临时笔记，不应保留在仓库中 |

---

## 4. 分步迁移执行手册

### 阶段一：备份与清理（预计 5 分钟）

1. **创建迁移专用 Git 分支**（防止路径改错导致回退困难）：
   ```bash
   git checkout -b refactor/standard-directory-structure
   git status
   ```
2. **清理根目录与子目录的编译残留**：
   * 删除根目录下的 `CL.*.tlog`、`link.*.tlog`、`github_clone.txt`。
   * 删除 `liangjh/common/` 下的 `*.tlog` 和 `Release/` 文件夹。
   * 删除 `liangjh/bin/` 和 `liangjh/obj/`。

### 阶段二：物理目录重构（预计 10 分钟）

建议在命令行中创建标准目录并优先使用 `git mv` 移动受版本控制的文件（可完整保留 Git 历史记录）：

```bash
# 1. 创建目标一级与二级目录
mkdir -p include/liangjh
mkdir -p src/common src/frontend src/corerunner src/salvia
mkdir -p third_party test/roms test/unit docs scripts build/bin build/obj

# 2. 迁移原版 Salvia 源码至 src/salvia
git mv src/* src/salvia/

# 3. 迁移 liangjh 业务模块
git mv liangjh/common/include/* include/liangjh/
git mv liangjh/common/src/* src/common/
git mv liangjh/common/LiangJH_Common.vcxproj src/common/
git mv liangjh/frontend/* src/frontend/
git mv liangjh/corerunner/* src/corerunner/

# 4. 迁移第三方库与测试资源
git mv libs third_party/libs
git mv libretro third_party/libretro
git mv plugins third_party/plugins
git mv tools third_party/tools
git mv utils third_party/utils
git mv test_rom/* test/roms/

# 5. 迁移文档与脚本
git mv doc/* docs/
git mv COMPILING.md SHADERS.md docs/
git mv rebuildAllWin.bat rebuildAllXbox.bat cleanIntellisense.bat scripts/
```
*(注：若部分文件夹未纳入 Git 跟踪，直接使用 Windows 资源管理器拖入对应目标文件夹即可；迁移完成后删除空的 `liangjh/`、`doc/`、`test_rom/` 目录。)*

### 阶段三：修正 Git 子模块路径（预计 5 分钟）

如果 `libs` 或 `libretro` 是通过 `.gitmodules` 挂载的 Git 子模块，移动后需更新根目录下 `.gitmodules` 的 `path` 字段：

```ini
[submodule "third_party/libs"]
	path = third_party/libs
	url = <保持原仓库URL不变>

[submodule "third_party/libretro"]
	path = third_party/libretro
	url = <保持原仓库URL不变>
```
修改后执行以下命令同步子模块索引：
```bash
git submodule sync
```

### 阶段四：更新 Visual Studio 解决方案与 `.vcxproj` 配置（预计 15 分钟）

1. **修正 `.sln` 解决方案路径**：
   * 使用文本编辑器打开根目录的 `LiangJH360.sln`，检查所有 `Project(...) = ...` 条目中的 `.vcxproj` 相对路径，将其更新为 `src\common\LiangJH_Common.vcxproj`、`src\frontend\...` 等新位置（也可在 VS 中移除失效项目后重新“添加现有项目”）。
2. **统一所有项目的输出与中间目录**（根治根目录生成 `.tlog` 问题）：
   * 在 VS2022 中选中所有项目，右键 **属性 -> 配置属性 -> 常规**（确保顶部“配置”选为**所有配置**，“平台”选为**所有平台**）：
     * **输出目录 (Output Directory)**：`$(SolutionDir)build\bin\$(Platform)\$(Configuration)\`
     * **中间目录 (Intermediate Directory)**：`$(SolutionDir)build\obj\$(ProjectName)\$(Platform)\$(Configuration)\`
3. **更新包含目录与库目录**：
   * **C/C++ -> 常规 -> 附加包含目录**：
     将原有的 `liangjh\common\include`、`libs\...` 替换为：
     `$(SolutionDir)include;$(SolutionDir)include\liangjh;$(SolutionDir)third_party\libs\...;%(AdditionalIncludeDirectories)`
   * **链接器 -> 常规 -> 附加库目录**：
     将依赖 `.lib` 路径更新为 `$(SolutionDir)build\bin\$(Platform)\$(Configuration)\` 以及 `$(SolutionDir)third_party\...`。
   * **源文件引用路径**：
     检查各 `.vcxproj` 与 `.vcxproj.filters` 中的 `<ClCompile Include="..." />` 和 `<ClInclude Include="..." />`，确保均已指向新的 `src\...` 与 `include\...` 路径。

### 阶段五：更新构建脚本与 `.gitignore`（预计 5 分钟）

1. **修改 `scripts/` 下的批处理脚本**：
   * 由于脚本从根目录移入了 `scripts/` 子目录，脚本开头需先切换工作目录至上一级（项目根目录），以确保相对路径全部生效。在 `rebuildAllWin.bat`、`rebuildAllXbox.bat`、`cleanIntellisense.bat` 顶部添加：
     ```bat
     @echo off
     cd /d "%~dp0.."
     ```
   * 若脚本内部硬编码了 `DistroWin` 或 `Distro360`，将其批量替换为 `build\bin\Win32\Release` 或 `build\bin\Xbox360\Release`。
2. **更新根目录 `.gitignore`**：
   ```gitignore
   # 编译输出与中间日志（彻底隔离在 build/ 下）
   build/
   *.tlog
   *.obj
   *.pdb
   *.ilk
   *.exp
   *.lib
   *.exe
   *.xex

   # Visual Studio / IDE 缓存
   .vs/
   *.user
   *.suo
   *.sdf
   *.opensdf
   .arts/
   .codeartsdoer/
   .security/

   # 运行时日志与临时存档
   log/
   saves/
   ```

---

## 5. 迁移后完整验收清单

完成上述调整后，请依次执行以下 4 项验证，确保迁移未引入任何回归问题：

- [ ] **目录洁净度检查**：根目录下不再存在任何 `*.tlog`、`*.bat`、零散 `.md`（除 `README.md`）以及旧的 `liangjh/`、`test_rom/` 目录。
- [ ] **Windows 端编译验证**：运行 `scripts\rebuildAllWin.bat`（或在 VS2022 中选择 `Win32 / Release` 重新生成），确认零报错，且可执行文件与依赖资源正确生成在 `build\bin\Win32\Release\` 下。
- [ ] **Xbox 360 端编译与 Xenia 仿真验证**：运行 `scripts\rebuildAllXbox.bat`（选择 `Xbox 360 / Release`），确认生成 `LiangJH360.xex`；将 `assets/` 与 `test/roms/` 拷贝至 `build\bin\Xbox360\Release\` 同级目录后拖入 `xenia_canary.exe`，验证中文界面与游戏加载正常。
- [ ] **Git 状态检查**：执行 `git status`，确认所有文件均识别为 `renamed`（重命名）而非大量 `deleted + untracked`，且编译一遍后工作区无任何未跟踪的临时产物。
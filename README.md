<img src="resources/app.png" width="84" align="right" alt="FileDeduper 图标">

# FileDeduper 文件查重工具

本地文件查重整理工具（v2.0.0 · Windows x64）：递归扫描目录，按「大小 → 快速指纹 → 高速哈希 → 逐字节确认」找出内容完全相同的文件并分组；提供 **图形界面** 与 **命令行**，支持多线程、取消、进度显示与安全移动副本（默认只读预览，不误删）。

- 语言：C++17
- 构建：CMake >= 3.20 + MSVC（`/W4` + `/utf-8`）
- 核心库：只用标准库，零第三方依赖（哈希为自研 `FastHash64`）
- 图形界面：Qt6 Widgets（仅使用 LGPLv3 开源模块 Core/Gui/Widgets，动态链接，不使用任何商业模块）

## 下载与直接使用（GitHub Releases）

**本仓库只存放源码，可执行软件放在 GitHub 的 Releases 中**：打开项目页面看到的是源码；点击右侧 **Releases → v2.0.0** 下载：

```text
FileDeduper-2.0.0-win64.zip          # 解压即用的 Windows 64 位软件（约 22 MB）
FileDeduper-2.0.0-win64.zip.sha256   # SHA256 校验值
```

Windows 10/11 x64 用户无需安装 Qt 或 Visual Studio，解压后即可运行：

- 双击 `FileDeduperGui.exe` → 打开图形界面
- 命令行用户运行 `FileDeduper.exe --help`（需在终端中执行）

发布包内包含：`FileDeduperGui.exe`、`FileDeduper.exe`、Qt6 开源运行库（`Qt6Core/Gui/Widgets/...dll`）、平台插件与中文翻译、`README.md`、`LICENSES/Qt-LICENSE.txt`。

### FAQ：为什么双击 `FileDeduperGui.exe` 能打开软件，双击 `FileDeduper.exe` 好像没反应？

`FileDeduper.exe` 是**命令行版本**，不是双击运行的 GUI 程序：

1. 双击它时，Windows 会在控制台里不带任何参数启动程序；它打印“参数错误：缺少必需参数 --dir”与帮助文本后立即退出，控制台窗口一闪而过，所以看起来“没反应”。
2. 它仍然有必要存在：
   - 它是**不依赖 Qt 的零三方依赖版本**，适合在终端、批处理脚本、自动化任务里做定时查重；
   - 提供完整的命令行能力（`--dir` / `--threads` / `--dir`+`--save` / `--load` / `--move` 预览与移动 / `--version`）；
   - GUI 与 CLI 共用同一个 `FileDeduperCore` 核心库，CLI 也是核心功能的“无界面入口”和排错工具。
3. 正确用法是在 PowerShell、Windows Terminal 或 cmd 中运行，例如：

```powershell
.\FileDeduper.exe --dir D:\Downloads
.\FileDeduper.exe --dir D:\Downloads --threads 8
.\FileDeduper.exe --dir D:\Downloads --move E:\DuplicatesBackup --dry-run
.\FileDeduper.exe --help
```

如果只是普通使用，直接双击 `FileDeduperGui.exe` 即可，不需要管 `FileDeduper.exe`。

## 为什么本地目录里有很多文件，而且有些是空的？

公开仓库只保留纯净源码；你在本地工作区看到的许多文件是构建/开发过程自动生成的，已全部写入 `.gitignore`，不会上传到 GitHub：

| 目录 / 文件 | 是什么 | 是否上传 GitHub |
|---|---|---|
| `src/`、`include/`、`gui/`、`resources/`、`scripts/`、`LICENSES/`、`CMakeLists.txt`、`CMakePresets.json`、`README.md`、`.gitignore` | 项目纯净源码、图标、打包脚本与许可 | **是（源码）** |
| `build/`（约 600 个文件） | CMake + MSBuild 生成的工程/中间文件（`.obj`、`.pdb`、`.tlog`、`.vcxproj`…）、编译出的 `.exe`，以及 `windeployqt` 复制的 Qt 运行库 | 否，可随时删除重建 |
| `out/`、`.vs/` | 历史 CMakePresets 输出与 Visual Studio 缓存 | 否，可删除 |
| `.workbuddy/` | 本地 AI 助手工作区记忆数据，与程序无关 | 否（已忽略） |
| `dist/` | 打包生成的发布目录、zip 与 sha256，用于上传 GitHub Releases | 否（已忽略） |
| `tests/`、`docs/`、`data/`、`CHANGELOG.md` | 本地开发与测试辅助文件（单元测试、设计文档、样例文件、更新日志）；按“公开仓库只保留纯净源码”的约定不纳入 Git | 否（已忽略） |

关于“空文件/空目录”：

- 源码与文档中**没有任何空文件**；`build/`、`out/`、`.vs/` 里的空文件（如 0 字节 `.tlog` 或中间状态文件）是 Visual Studio/MSBuild 的构建痕迹，可忽略。
- 本地 `data/sample/empty/` 是故意保留的空目录，用于验证空目录边界；它不随仓库上传。

## 项目结构（公开仓库源码）

```text
FileDeduper/
├── .gitignore                  # 忽略构建产物、本地开发辅助文件与发布包
├── CMakeLists.txt              # 核心静态库 FileDeduperCore + CLI + 可选 Qt6 GUI（+ 本地 tests 自动接入）
├── CMakePresets.json           # VS 预设（依赖 VSINSTALLDIR；普通终端请用 README 的显式命令）
├── README.md                   # 项目说明（本文件）
│
├── include/dedicated/          # 核心模块头文件（全部无 Qt 依赖）
│   ├── command_line.h          #   命令行参数结构与解析器
│   ├── dedup_options.h         #   DedupOptions / CancelToken / ProgressInfo / 进度回调
│   ├── dedup_result.h          #   一次完整扫描+查重结果 DedupResult
│   ├── duplicate_finder.h      #   DuplicateGroup 数据结构与查重器接口
│   ├── fast_hash64.h           #   自研 64 位高速哈希（短输入路径 + SSE2 4 路长输入）
│   ├── file_entry.h            #   文件条目（路径 + 大小）
│   ├── file_mover.h            #   安全移动副本与 dry-run 移动计划
│   ├── file_scanner.h          #   递归扫描目录（跳过符号链接/无权限项）
│   ├── hash_calculator.h       #   文件全量哈希 compute 与首尾采样 computeQuick
│   ├── reporter.h              #   命令行表格/汇总报告输出
│   ├── result_repository.h     #   结果文件保存与加载（自定义文本格式、容错）
│   ├── thread_pool.h           #   固定线程池与线程数解析
│   └── version.h               #   版本号（FILEDEDUPER_VERSION = 2.0.0）
│
├── src/                        # 核心模块实现
│   ├── main.cpp                #   CLI 入口：参数 → 扫描 → 查重 → 报告/保存/移动；Ctrl+C 取消
│   ├── command_line.cpp        #   参数解析、缺值/重复/组合校验、帮助与版本文本
│   ├── duplicate_finder.cpp    #   查重流水线：大小分组→快速指纹→并行哈希→并行逐字节确认
│   ├── fast_hash64.cpp         #   FastHash64 实现（短输入快速路径、流式缓冲、SSE2 累加）
│   ├── file_mover.cpp          #   移动计划、重名加序号、不覆盖已有文件、失败继续
│   ├── file_scanner.cpp        #   递归目录遍历与读取失败警告
│   ├── hash_calculator.cpp     #   256KB 分块读取、取消检查、快速指纹
│   ├── reporter.cpp            #   命令行报告格式化
│   ├── result_repository.cpp   #   保存/加载、坏行计数、重算汇总字段
│   └── thread_pool.cpp         #   线程池任务分发与异常传播
│
├── gui/                        # Qt6 Widgets 图形界面（仅链接开源模块 Qt6::Widgets）
│   ├── main.cpp                #   QApplication 启动、中文翻译加载、字体与 Fusion 风格
│   ├── main_window.h/.cpp      #   主窗口：输入卡片、统计卡片、结果树、筛选、移动预览对话框
│   ├── scan_thread.h/.cpp      #   后台扫描线程（进度节流回传、取消、结果交付）
│   └── move_thread.h/.cpp      #   后台移动线程
│
├── resources/                  # Windows 资源与图标
│   ├── app.ico / app.png       #   应用图标（多尺寸 ICO 与 README 图标）
│   ├── app.manifest            #   PerMonitorV2 DPI、长路径、Common Controls 清单
│   ├── app.rc                  #   GUI 版本信息、图标、清单资源
│   └── cli.rc                  #   CLI 版本信息、图标、清单资源
│
├── scripts/
│   ├── deploy_gui.ps1          #   调用 windeployqt 部署 GUI 运行库与 LICENSES
│   └── package_release.py      #   构建 Release + 部署 Qt + README/LICENSES + zip/sha256 一键打包
│
└── LICENSES/Qt-LICENSE.txt     # Qt LGPLv3 / GPLv3 许可全文（随 GUI 发布）
```

> 本地开发辅助文件（`tests/`、`docs/`、`data/`、`CHANGELOG.md`）不纳入公开仓库，已被 `.gitignore` 忽略；若本地存在 `tests/`，CMake 会自动接入 CTest，否则只构建核心库、CLI 与 GUI。

## 构建与运行

环境要求：

- Visual Studio 2022 或 2026（勾选「使用 C++ 的桌面开发」）、CMake >= 3.20
- 如需图形界面：Qt 6（示例路径 `C:/Qt/6.11.1/msvc2022_64`）；只用开源版 Widgets/Core/Gui 模块

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/msvc2022_64"
cmake --build build --config Release

# 图形界面
.\build\Release\FileDeduperGui.exe

# 命令行（需在终端中执行）
.\build\Release\FileDeduper.exe --help
```

> 生成器版本按本机 Visual Studio 选择：VS 2026 用 `"Visual Studio 18 2026"`，VS 2022 用 `"Visual Studio 17 2022"`。
> 没有安装 Qt 或只需要命令行时，可加 `-DFILEDEDUPER_BUILD_GUI=OFF`，核心库与 CLI 完全不依赖 Qt。
> `CMakePresets.json` 中的预设依赖 Visual Studio 注入的 `VSINSTALLDIR`，建议在 VS 或开发者命令行中使用。

### 生成发布包（GitHub Releases 附件）

```powershell
cmake --build build --config Release
python scripts/package_release.py --qt-bin "C:/Qt/6.11.1/msvc2022_64/bin"
```

脚本会调用 `windeployqt --translations zh_CN` 把 Qt 开源运行库、平台插件与中文翻译一并放入 `dist/FileDeduper-2.0.0-win64/`，并生成 `dist/FileDeduper-2.0.0-win64.zip` 与 `.sha256`。

## 图形界面使用

1. **扫描目录**：点击「选择文件夹」选择目录，或把文件夹直接拖进窗口
2. **备份目录**（可选）：移动副本时存放副本的目标目录
3. **并行线程**：`自动`（硬件线程数，最多 8）或手动 1~64
4. 点击「开始查重」：状态文字与进度条显示当前阶段（扫描目录 → 快速指纹 → 全量哈希 → 逐字节确认），可点击「取消」（不会改动任何文件）
5. 查看结果：
   - 顶部三张卡片：扫描文件数 / 重复组数 / 可释放空间
   - 分组树：每组保留的第一个文件标记「保留」，其余标记「副本」；可展开、按路径筛选
   - 双击文件行打开所在文件夹；如有读取失败的文件，点击「查看警告 (N)」查看明细
6. 点击「预览并移动副本...」：先弹出完整移动计划（源路径 → 目标路径），确认后才真正移动；移动在后台线程执行，完成后给出成功/失败数量与失败明细

界面为 Windows Fluent 浅色简洁风（Fusion 风格 + QSS，固定配色、圆角卡片、蓝色主按钮，带应用图标与版本信息）。

## 命令行使用示例

```powershell
# 扫描并预览重复文件
.\FileDeduper.exe --dir D:\Downloads

# 指定 4 个线程
.\FileDeduper.exe --dir D:\Downloads --threads 4

# 查看版本
.\FileDeduper.exe --version

# 保存结果，之后离线查看
.\FileDeduper.exe --dir D:\Downloads --save result.txt
.\FileDeduper.exe --load result.txt

# 预览将移动哪些副本（不修改磁盘）
.\FileDeduper.exe --dir D:\Downloads --move E:\DuplicatesBackup --dry-run

# 真正移动副本：每组保留第一个文件
.\FileDeduper.exe --dir D:\Downloads --move E:\DuplicatesBackup
```

### 选项

| 选项 | 说明 |
|---|---|
| `--dir <目录>` | 要扫描的目录（`--load` 时不需要） |
| `--dry-run` | 只预览、不改动磁盘（默认行为）；与 `--move` 同用时只打印移动计划 |
| `--threads <N>` | 并行工作线程数（1~64）；`0` 或省略 = 自动（硬件线程数，上限 8） |
| `--move <备份目录>` | 把每组除第一个以外的副本移动到备份目录；保留相对路径，重名自动加序号，不覆盖已有文件 |
| `--save <结果文件>` | 保存本次扫描结果 |
| `--load <结果文件>` | 加载之前保存的结果并显示报告（不重新扫描） |
| `--version` | 显示版本号并退出 |
| `--help`, `-h` | 显示帮助；`--help` 优先于 `--version` 与其他参数 |

参数规则：`--dir` / `--move` / `--save` / `--load` / `--threads` 不能重复指定；参数值不能为空；下一个参数以 `-` 开头时按缺值报错；`--load` 不能与 `--dir` / `--save` / `--move` / `--threads` 混用。

### 退出码

| 退出码 | 含义 |
|---|---|
| 0 | 成功 |
| 1 | 运行错误（目录不存在、文件读取/移动失败等） |
| 2 | 命令行参数错误 |
| 130 | 操作被取消（Ctrl+C） |

## 性能与算法

- **FastHash64**（`include/dedicated/fast_hash64.h`、`src/fast_hash64.cpp`）：自研零依赖 64 位高速非加密哈希；128 字节内走短输入快速路径，长输入走 64 字节 SSE2 4 路累加器；实测 4KB~16MB 区间吞吐与 xxHash `XXH3` 单头文件持平或略快（约 35~46 GB/s），明显快于 `XXH64`
- **快速指纹**：>64KB 文件先取首尾各 4KB 计算指纹，仅相同指纹进入全量哈希；重复文件内容相同，首尾必然一致，不会漏判
- **线程池**：把快速指纹 / 全量哈希 / 逐字节确认按任务并行分发（默认自动最多 8 线程，可手动 1~64），异常/取消安全，结果顺序与线程数无关
- 最终仍保留逐字节确认兜底，哈希碰撞不会导致误判

## 许可与 Qt 合规

- `FileDeduperCore`、CLI、GUI 业务代码随仓库开源，核心库不依赖任何第三方库
- GUI 仅链接 **Qt 6 开源模块 `Qt6::Widgets`**（自动带入 `Qt6::Core`、`Qt6::Gui`），采用 **LGPLv3 动态链接**；未使用任何 Qt 商业模块或商业授权
- Qt 版权与 LGPLv3/GPLv3 全文见 `LICENSES/Qt-LICENSE.txt`，并随软件发布包一起分发
- 由于是动态链接，用户可用兼容的 Qt 6 运行库替换发布目录中的 `Qt6*.dll`；Qt 源码可从 Qt 官方渠道获取，本仓库未修改 Qt 源码
- 如未来需要闭源分发或使用仅商业授权的 Qt 模块，需单独评估授权；当前版本明确按开源方式发布

## 设计要点与安全规则

- 模块单一职责：`FileScanner` / `FastHash64` / `HashCalculator` / `ThreadPool` / `DuplicateFinder` / `ResultRepository` / `CommandLine` / `Reporter` / `FileMover`，GUI 只负责展示与调度
- 安全的默认值：默认只预览；`--move` 只移动不删除；目标重名不覆盖；单文件失败不中断；取消时不写半成品结果；实际操作移动期间禁止关闭窗口
- 已知限制：FastHash64 为进程内哈希，不持久化哈希值；移动不跨磁盘卷（失败项会记录并继续）；结果文件格式未对制表符/换行转义（Windows 文件名不允许）；哈希为非加密哈希，仅用于分桶

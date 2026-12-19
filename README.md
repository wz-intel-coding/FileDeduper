<img src="resources/app.png" width="84" align="right" alt="FileDeduper 图标">

# FileDeduper

FileDeduper 是一个本地文件查重与整理工具，使用 C++17 编写，构建系统为 CMake，图形界面基于 Qt6 Widgets。程序递归扫描指定目录，按文件内容找出重复项并分组展示，支持在预览确认后把每组多余的副本移动到备份目录。

项目同时提供图形界面 `FileDeduperGui.exe` 和命令行程序 `FileDeduper.exe`，两者共用核心静态库 `FileDeduperCore`。

- 版本：v2.0.0
- 平台：Windows 10/11 x64
- 仓库内容：仅源代码。编译好的软件通过 GitHub Releases 发布，`FileDeduper-2.0.0-win64.zip` 内已包含 Qt 运行库，解压即可使用，无需安装 Qt。

## 项目结构

```text
FileDeduper/
├── .gitignore                     # 忽略构建产物、本地开发文件与发布包
├── CMakeLists.txt                 # 核心库 FileDeduperCore、CLI、可选 Qt6 GUI
├── CMakePresets.json              # Visual Studio 预设（依赖 VSINSTALLDIR）
├── README.md
├── include/dedicated/             # 核心库头文件，无 Qt 依赖
│   ├── command_line.h             # 命令行参数与解析接口
│   ├── dedup_options.h            # 查重选项、取消令牌、进度信息与回调
│   ├── dedup_result.h             # 一次扫描查重的完整结果
│   ├── duplicate_finder.h         # 重复组结构与查重器接口
│   ├── fast_hash64.h              # 自研 64 位高速哈希
│   ├── file_entry.h               # 文件路径与大小
│   ├── file_mover.h               # 安全移动副本与移动计划
│   ├── file_scanner.h             # 目录递归扫描
│   ├── hash_calculator.h          # 全量哈希与首尾采样快速指纹
│   ├── reporter.h                 # 命令行报告输出
│   ├── result_repository.h        # 结果文件保存与加载
│   ├── thread_pool.h              # 固定线程池与线程数解析
│   └── version.h                  # 版本号
├── src/                           # 核心库与 CLI 实现
│   ├── main.cpp                   # 命令行入口
│   ├── command_line.cpp
│   ├── duplicate_finder.cpp       # 查重流水线
│   ├── fast_hash64.cpp
│   ├── file_mover.cpp
│   ├── file_scanner.cpp
│   ├── hash_calculator.cpp
│   ├── reporter.cpp
│   ├── result_repository.cpp
│   └── thread_pool.cpp
├── gui/                           # Qt6 Widgets 图形界面
│   ├── main.cpp                   # 应用启动、翻译加载、字体与 Fusion 风格
│   ├── main_window.h/.cpp         # 主窗口与交互逻辑
│   ├── scan_thread.h/.cpp         # 后台扫描线程
│   └── move_thread.h/.cpp         # 后台移动线程
├── resources/                     # 图标、Windows 清单与版本资源
│   ├── app.ico / app.png
│   ├── app.manifest
│   ├── app.rc
│   └── cli.rc
├── scripts/
│   ├── deploy_gui.ps1             # windeployqt 部署脚本
│   └── package_release.py         # 发布包打包脚本
└── LICENSES/Qt-LICENSE.txt        # Qt LGPLv3 / GPLv3 许可全文
```

仓库不包含 `build/`、`out/`、`dist/` 等生成目录，也不包含 `tests/`、`docs/`、`data/` 等本地开发文件，忽略规则见 `.gitignore`。

## 核心功能与代码结构

### 查重流程

`DuplicateFinder::findDuplicates` 按以下顺序筛选重复文件：

1. **按大小分组**：大小不同的文件内容不可能相同，先筛出文件数不少于 2 的大小组。
2. **快速指纹**：对大于 64 KB 的文件，读取头部和尾部各 4 KB 计算指纹，只有指纹相同的文件进入下一步。内容相同的文件首尾必然相同，因此不会漏判。
3. **全量哈希**：对候选文件计算 64 位 `FastHash64`，按哈希值分桶。哈希计算由 `ThreadPool` 并行执行。
4. **逐字节确认**：对同一哈希桶内的文件与代表文件进行逐字节比较，排除哈希碰撞的可能。比较按桶并行执行，最终结果按原文件顺序整理，输出与线程数无关。

### 关键模块

| 模块 | 文件 | 职责 |
|---|---|---|
| `FastHash64` | `fast_hash64.h/.cpp` | 自研 64 位非加密哈希。128 字节以内走短输入路径，更长输入按 64 字节一组使用 SSE2 4 路累加器；支持流式更新，尾部混入总长度与种子 |
| `HashCalculator` | `hash_calculator.h/.cpp` | 按 256 KB 分块计算文件全量哈希；`computeQuick` 读取首尾采样计算快速指纹；读取过程响应取消 |
| `ThreadPool` | `thread_pool.h/.cpp` | 固定线程池，`parallelFor` 分发索引任务并收集异常；`threadCount = 0` 时自动取硬件线程数，最多 8，手动范围 1~64 |
| `DuplicateFinder` | `duplicate_finder.h/.cpp` | 上述四层查重流水线；单文件读取失败记录警告并跳过，不中断整体 |
| `FileScanner` | `file_scanner.h/.cpp` | 递归遍历目录，跳过符号链接与无权限子目录，记录读取警告 |
| `FileMover` | `file_mover.h/.cpp` | 每组保留第一个文件，其余按相对扫描目录的路径移入备份目录；目录自动创建，重名追加序号（如 `copy.1.txt`），不覆盖已有文件；支持只生成计划的 dry-run |
| `ResultRepository` | `result_repository.h/.cpp` | 自定义制表符文本格式的保存与加载；跳过坏行并计数，重复组号或文件数不符的组整组丢弃，汇总字段按实际文件重算 |
| `CommandLine` / `Reporter` | `command_line.h/.cpp`、`reporter.h/.cpp` | 参数校验与帮助/版本文本；命令行表格与汇总输出 |
| `DedupOptions` | `dedup_options.h` | `DedupOptions`、`CancelToken`、`ProgressInfo`、`ProgressCallback`，统一核心库的线程数、取消与进度接口 |

`FastHash64` 仅用于分桶，最终判定以逐字节确认结果为准。在 4 KB~16 MB 的输入上，本机实测吞吐约为 35~46 GB/s，与 xxHash 的 `XXH3` 单头文件处于同一水平，高于 `XXH64`。

### 图形界面

`gui/` 下的界面使用 Qt Widgets 实现，采用 Fusion 风格加 QSS 的浅色样式：

- `ScanThread` 在工作线程中调用 `FileScanner` 与 `DuplicateFinder`，通过队列信号把进度传回主线程，回调在界面侧按 50 ms 节流；取消通过 `CancelToken` 传递给哈希与比较循环。
- `MoveThread` 在工作线程中调用 `FileMover` 执行实际移动；移动前 `MainWindow` 先用 dry-run 生成计划，弹出包含源路径和目标路径的确认对话框，用户确认后才执行。
- 主窗口包含扫描目录与备份目录选择、线程数设置（自动或 1~64）、进度与取消、统计卡片、结果分组树、路径筛选，以及双击文件打开所在文件夹。读取失败的文件可通过“查看警告”查看明细。
- 移动期间禁用关闭窗口；取消扫描不会修改任何文件，也不会保存不完整结果。

### 命令行

`FileDeduper.exe` 是控制台程序，需在 PowerShell、Windows Terminal 或 cmd 中运行。直接双击时因缺少参数会打印帮助后立即退出。

```powershell
FileDeduper.exe --dir D:\Downloads
FileDeduper.exe --dir D:\Downloads --threads 8
FileDeduper.exe --dir D:\Downloads --save result.txt
FileDeduper.exe --load result.txt
FileDeduper.exe --dir D:\Downloads --move E:\DuplicatesBackup --dry-run
FileDeduper.exe --dir D:\Downloads --move E:\DuplicatesBackup
```

| 选项 | 说明 |
|---|---|
| `--dir <目录>` | 要扫描的目录（`--load` 时不需要） |
| `--dry-run` | 只预览，不改动磁盘（默认行为） |
| `--threads <N>` | 并行线程数 1~64；0 或省略为自动（上限 8） |
| `--move <备份目录>` | 将每组除第一个以外的副本移动到备份目录；与 `--dry-run` 同用时只打印计划 |
| `--save <结果文件>` | 保存本次扫描结果 |
| `--load <结果文件>` | 加载之前保存的结果并显示报告 |
| `--version` | 显示版本号 |
| `--help`, `-h` | 显示帮助，优先于其他参数 |

退出码：`0` 成功，`1` 运行错误，`2` 命令行参数错误，`130` 操作被取消（Ctrl+C）。

## 许可与合规

- `FileDeduperCore`、命令行与图形界面业务代码以开源方式发布，核心库不依赖任何第三方库，哈希算法 `FastHash64` 为项目自行实现。
- 图形界面仅链接 Qt 6 的开源模块 `Qt6::Widgets`（间接使用 `Qt6::Core`、`Qt6::Gui`），采用 LGPLv3 动态链接，未使用 Qt 商业模块或商业授权组件。
- Qt 的版权声明与 LGPLv3 / GPLv3 许可全文见 `LICENSES/Qt-LICENSE.txt`，并随软件发布包一并分发。
- 由于采用动态链接，用户可使用兼容的 Qt 6 运行库替换发布目录中的 `Qt6*.dll`。Qt 源码可从 Qt 官方渠道获取，本仓库未修改 Qt 源码。
- 如后续需要闭源分发或使用仅商业版提供的 Qt 模块，需要单独评估并取得相应授权。

## 构建与运行

### 环境要求

- Windows 10/11 x64
- Visual Studio 2022 或 2026，安装“使用 C++ 的桌面开发”工作负载
- CMake 3.20 及以上
- 构建图形界面需要 Qt 6（示例路径 `C:/Qt/6.11.1/msvc2022_64`），仅使用开源版 Widgets/Core/Gui 模块；不构建界面时加 `-DFILEDEDUPER_BUILD_GUI=OFF`

### 编译

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/msvc2022_64"
cmake --build build --config Release
```

VS 2026 使用 `"Visual Studio 18 2026"`，VS 2022 使用 `"Visual Studio 17 2022"`。`CMakePresets.json` 中的预设依赖 Visual Studio 注入的 `VSINSTALLDIR`，在 VS 或开发者命令行中使用。

编译产物位于 `build/Release/`：

- `FileDeduperGui.exe`：图形界面，双击运行
- `FileDeduper.exe`：命令行程序

本机开发时也可直接运行 Debug 版本：`cmake --build build --config Debug`。

### 生成发布包

```powershell
cmake --build build --config Release
python scripts/package_release.py --qt-bin "C:/Qt/6.11.1/msvc2022_64/bin"
```

脚本会调用 `windeployqt --release --translations zh_CN` 复制 Qt 开源运行库、平台插件与中文翻译，复制 README 与 LICENSES，并生成 `dist/FileDeduper-2.0.0-win64.zip` 和对应的 `.sha256` 校验文件。发布包内的程序无需本机安装 Qt 即可运行。

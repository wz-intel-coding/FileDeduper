<img src="resources/app.png" width="84" align="right" alt="FileDeduper 图标">

# FileDeduper 文件查重工具

本地文件查重整理工具（v2.0.0 · Windows x64）：递归扫描目录，按「大小 → 快速指纹 → 高速哈希 → 逐字节确认」找出内容完全相同的文件并分组；提供 **图形界面** 与 **命令行**，支持多线程、取消、进度显示与安全移动副本（默认只读预览，不误删）。

- 语言：C++17
- 构建：CMake >= 3.20 + MSVC（`/W4` + `/utf-8`）
- 核心库：只用标准库，零第三方依赖（哈希为自研 `FastHash64`）
- 图形界面：Qt6 Widgets（仅使用 LGPLv3 开源模块 Core/Gui/Widgets，动态链接，不使用任何商业模块；详见 `docs/第三方许可说明.md`）

## 下载与直接使用（GitHub Releases）

发布包是一个解压即用的 Windows 64 位目录，包含 GUI、CLI、Qt 开源运行库、文档与许可证：

```text
dist/FileDeduper-2.0.0-win64.zip          # 上传到 GitHub Releases 的压缩包（约 22 MB）
dist/FileDeduper-2.0.0-win64.zip.sha256   # 压缩包 SHA256 校验文件
```

解压后：

- 双击 `FileDeduperGui.exe` 使用图形界面（无需安装 Qt）
- 或在命令行运行 `FileDeduper.exe --help` 使用 CLI

重新生成发布包（开发者）：

```powershell
cmake --build build --config Release
python scripts/package_release.py --qt-bin "C:/Qt/6.11.1/msvc2022_64/bin"
```

脚本会构建 Release、调用 `windeployqt` 部署 Qt 开源运行库与中文翻译、复制 README/CHANGELOG/docs/LICENSES，并生成 `dist/FileDeduper-<版本>-win64.zip` 与 `.sha256`。

上传到 GitHub Releases 的示例（在生成 zip 后）：

```powershell
gh release create v2.0.0 dist/FileDeduper-2.0.0-win64.zip dist/FileDeduper-2.0.0-win64.zip.sha256 `
  --title "v2.0.0" --notes-file CHANGELOG.md
```

## 为什么目录里有很多文件，而且有些是空的？

先不用慌：**源码区是干净的**。项目根目录里的大部分文件是构建/部署过程中自动生成的，已经被 `.gitignore` 忽略，不会进入 Git 仓库，也不会被提交：

| 目录 / 文件 | 是什么 | 是否需要保留 |
|---|---|---|
| `src/`、`include/`、`gui/`、`tests/`、`docs/`、`resources/`、`scripts/`、`LICENSES/`、`data/` | 项目源码、测试、文档、图标资源、打包脚本、许可与示例数据（Git 跟踪） | 需要，属于项目本体 |
| `build/`（约 600 个文件） | CMake + MSBuild 生成的工程文件、中间产物（`.obj` / `.pdb` / `.tlog` / `.vcxproj` 等）、编译出的 `.exe`，以及 `windeployqt` 复制的 Qt 运行库 | **可随时删除**，重新执行 CMake 构建会再生；不提交到 Git |
| `out/` | 早期 `CMakePresets.json` 预设构建留下的输出目录 | **可删除**；不提交到 Git |
| `.vs/` | Visual Studio 打开的缓存/配置目录 | **可删除**；不提交到 Git |
| `.workbuddy/` | 本地 AI 助手的工作区记忆文件，与本程序无关 | **可删除**；不提交到 Git |
| `dist/` | `package_release.py` 生成的发布目录、zip 与 sha256 | 上传 GitHub Releases 用，不提交到 Git |
| `.git/` | Git 版本历史数据库 | 不要删除 |

关于“空文件”和“空目录”：

- 项目**源码与文档中没有空文件**；在 `build/` / `out/` / `.vs/` 中偶尔看到的空文件（例如 0 字节的中间状态文件或 `.tlog`）是 Visual Studio/MSBuild 生成的构建痕迹，可忽略。
- `data/sample/empty/` 是**故意保留的空目录**，用于验证“空目录/无文件目录”这一边界情况；Git 不跟踪空目录，所以它只存在于本地工作区。

## 项目结构（Git 跟踪的文件）

```text
FileDeduper/
├── CMakeLists.txt              # 核心静态库 FileDeduperCore + CLI + 可选 Qt6 GUI + CTest
├── CMakePresets.json           # VS 预设（依赖 VSINSTALLDIR；普通终端请用 README 的显式命令）
├── README.md                   # 本文档
├── CHANGELOG.md                # 版本更新日志
├── .gitignore                  # 忽略 build/ out/ .vs/ .workbuddy/ dist/ 等生成目录
│
├── include/dedicated/          # 核心模块头文件（全部无 Qt 依赖）
│   ├── command_line.h          #   命令行参数结构与解析器接口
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
│   ├── thread_pool.h           #   固定线程池 parallelFor 与线程数解析
│   └── version.h               #   版本号（FILEDEDUPER_VERSION = 2.0.0）
│
├── src/                        # 核心模块实现
│   ├── main.cpp                #   CLI 入口：参数 → 扫描 → 查重 → 报告/保存/移动；Ctrl+C 取消
│   ├── command_line.cpp        #   参数解析、缺值/重复/组合校验、帮助与版本文本
│   ├── duplicate_finder.cpp    #   查重流水线：大小分组→快速指纹→并行哈希→并行逐字节确认
│   ├── fast_hash64.cpp         #   FastHash64 实现（含短输入快速路径、流式缓冲）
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
├── tests/                      # 8 个 CTest 测试程序
│   ├── CMakeLists.txt          #   注册测试目标；有 GUI 时追加 test_gui_smoke（离屏）
│   ├── test_common.h           #   断言宏 CHECK、临时目录/写文件辅助
│   ├── test_hash_calculator.cpp     # FastHash64 向量/流式/边界/快速指纹/取消/分布
│   ├── test_duplicate_finder.cpp    # 大小分组、重复判定、缺失文件降级
│   ├── test_parallel_pipeline.cpp   # 单/多线程结果一致、进度单调、取消、线程池
│   ├── test_file_scanner.cpp        # 目录扫描、中文/空格路径、空目录、非法参数
│   ├── test_result_repository.cpp   # 保存加载往返、坏行、重复组号、超大 fileCount
│   ├── test_command_line.cpp        # 参数解析、--threads、--version、--help 优先级
│   ├── test_file_mover.cpp          # dry-run、保留首文件、重名、失败继续
│   └── test_gui_smoke.cpp           # Qt 离屏真实扫描、统计/树/筛选
│
├── resources/                  # Windows 资源与图标
│   ├── app.ico / app.png       #   应用图标（多尺寸 ICO 与 README 用 PNG）
│   ├── app.manifest            #   PerMonitorV2 DPI、长路径、Common Controls 清单
│   ├── app.rc                  #   GUI 版本信息、图标、清单资源
│   └── cli.rc                  #   CLI 版本信息、图标、清单资源
│
├── scripts/
│   ├── deploy_gui.ps1          #   调用 windeployqt 部署 GUI 运行库与 LICENSES
│   └── package_release.py      #   构建 Release + 部署 + 文档 + zip/sha256 一键打包
│
├── docs/
│   ├── 文件查重整理工具-开发方案与实现步骤.md  # 原始学习/开发方案
│   ├── 性能基准.md             # FastHash64 与 xxHash 基准、流水线与线程模型
│   ├── 第三方许可说明.md       # Qt LGPLv3 合规说明（仅开源模块、动态链接）
│   └── 复盘.md                 # v1.0 / v2.0 复盘记录
│
├── LICENSES/Qt-LICENSE.txt     # Qt LGPLv3 / GPLv3 许可全文（随 GUI 发布）
│
└── data/sample/                # 手动验证样本
    ├── a.txt                   #   "hello"，重复组基准
    ├── b.txt                   #   "world"，与 a 大小相同但内容不同
    ├── c_copy.txt              #   与 a.txt 内容相同（副本）
    ├── sub/d.txt               #   与 a.txt 内容相同（嵌套目录副本）
    ├── sub/nested/e.txt        #   唯一内容，验证不同大小不入组
    ├── notes.txt               #   较长唯一文件
    ├── 中文 文件.txt           #   与 a.txt 内容相同，验证中文+空格路径
    └── empty/                  #   故意为空的目录，验证空目录边界
```

## 构建与运行

环境要求：

- Visual Studio 2022 或 2026（勾选「使用 C++ 的桌面开发」）、CMake >= 3.20
- 如需图形界面：Qt 6（本机示例路径 `C:/Qt/6.11.1/msvc2022_64`）；只用开源版 Widgets/Core/Gui 模块

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/msvc2022_64"
cmake --build build --config Release

# 图形界面
.\build\Release\FileDeduperGui.exe

# 命令行（与 GUI 共用核心）
.\build\Release\FileDeduper.exe --help
```

> 生成器版本按本机 Visual Studio 选择：VS 2026 用 `"Visual Studio 18 2026"`，VS 2022 用 `"Visual Studio 17 2022"`。
> 没有安装 Qt 或只需要命令行时，可加 `-DFILEDEDUPER_BUILD_GUI=OFF`，核心库与 CLI 仍完全不依赖 Qt。
> `CMakePresets.json` 中的预设依赖 Visual Studio 注入的 `VSINSTALLDIR`，建议在 VS 或开发者命令行中使用。

### 部署 GUI 到其他目录 / 机器

```powershell
powershell -ExecutionPolicy Bypass -File scripts\deploy_gui.ps1
# 或使用打包脚本一次完成构建 + 部署 + zip：
python scripts\package_release.py --qt-bin "C:/Qt/6.11.1/msvc2022_64/bin"
```

`windeployqt` 会自动复制所需 Qt 运行库、平台插件与中文翻译并附带 `LICENSES/`。如果只是在本机开发，把 Qt 的 `bin` 目录加入 PATH 后直接运行 `build\Release\FileDeduperGui.exe` 即可。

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
.\build\Release\FileDeduper.exe --dir data\sample

# 指定 4 个线程
.\build\Release\FileDeduper.exe --dir data\sample --threads 4

# 查看版本
.\build\Release\FileDeduper.exe --version

# 保存结果，之后离线查看
.\build\Release\FileDeduper.exe --dir data\sample --save result.txt
.\build\Release\FileDeduper.exe --load result.txt

# 预览将移动哪些副本（不修改磁盘）
.\build\Release\FileDeduper.exe --dir data\sample --move D:\backup --dry-run

# 真正移动副本：每组保留第一个文件
.\build\Release\FileDeduper.exe --dir data\sample --move D:\backup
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

- **FastHash64**（`include/dedicated/fast_hash64.h`、`src/fast_hash64.cpp`）：自研零依赖 64 位高速非加密哈希；128 字节内走短输入快速路径，长输入走 64 字节 SSE2 4 路累加器；在 4KB~16MB 区间吞吐与 xxHash 官方 `XXH3` 单头文件持平或更快，明显快于 `XXH64`（基准数据见 `docs/性能基准.md`）
- **快速指纹**：>64KB 文件先取首尾各 4KB 计算指纹，仅相同指纹进入全量哈希；重复文件内容相同，首尾必然一致，不会漏判
- **线程池**：`ThreadPool` 把快速指纹 / 全量哈希 / 逐字节确认按任务并行分发，异常/取消安全；结果顺序与线程数无关
- 最终仍保留逐字节确认兜底，哈希碰撞不会导致误判

## 测试

```powershell
# 在包含 Qt bin 目录的命令行中执行（否则 GUI 测试找不到 Qt DLL）
ctest --test-dir build -C Release --output-on-failure
```

共 8 个测试程序（Debug / Release 均通过，MSVC `/W4` 零编译警告）：哈希、查重、并行流水线、扫描、持久化、命令行、安全移动、GUI 离屏真实扫描与筛选。

## 设计要点与安全规则

- 模块单一职责：`FileScanner` / `FastHash64` / `HashCalculator` / `ThreadPool` / `DuplicateFinder` / `ResultRepository` / `CommandLine` / `Reporter` / `FileMover`，GUI 只负责展示与调度
- 安全的默认值：默认只预览；`--move` 只移动不删除；目标重名不覆盖；单文件失败不中断；取消时不写半成品结果；实际操作移动期间禁止关闭窗口
- 已知限制：FastHash64 为进程内哈希，不持久化哈希值；移动不跨磁盘卷（失败项会记录并继续）；结果文件格式未对制表符/换行转义（Windows 文件名不允许）；哈希为非加密哈希，仅用于分桶
- Qt 许可：仅使用开源模块 `Qt6::Widgets`（带入 Core/Gui），动态链接，未使用任何商业模块；详见 `docs/第三方许可说明.md`

# FileDeduper

本地文件查重整理工具：递归扫描目录，按「大小 → 快速指纹 → 高速哈希 → 逐字节确认」找出内容完全相同的文件并分组；提供命令行与 Qt6 图形界面，支持多线程、可取消、进度显示与安全移动副本（默认只读预览，不误删）。

- 语言：C++17
- 构建：CMake >= 3.20 + MSVC（`/W4` + `/utf-8`）
- 核心库：只用标准库，无第三方依赖（哈希算法为自研 `FastHash64`）
- 图形界面：Qt6 Widgets（仅使用 LGPLv3 开源模块 Core/Gui/Widgets 动态链接，不使用任何商业模块；详见 `docs/第三方许可说明.md`）

## 功能

- **命令行（FileDeduper）与图形界面（FileDeduperGui）共用核心库**
- 递归扫描目录（跳过符号链接，无权限的子目录自动跳过）
- 四层判定流水线：
  1. 按大小粗筛
  2. 大文件首尾 4KB 快速指纹粗筛（减少全量读取）
  3. 自研 FastHash64（SSE2 4 路并行）全量哈希分桶
  4. 同哈希桶内逐字节确认（防止哈希碰撞误判）
- 多线程：线程池并行计算快速指纹 / 全量哈希 / 逐字节确认；线程数自动（最多 8）或手动 1~64；结果与单线程完全一致
- 进度与取消：各阶段进度回调（单调递增）、取消令牌、CLI 支持 Ctrl+C
- 重复报告与结果持久化：组号、大小、路径、扫描文件数、重复组数、可释放空间；自定义文本格式保存/加载
- 安全移动副本：每组保留第一个文件，其余按相对路径移动到备份目录；目录自动创建、重名自动追加序号、不覆盖已有文件；支持 dry-run 预览
- 单个文件读取失败降级为警告并继续，不中断整体
- GUI：目录选择与拖拽、线程设置、进度/取消、统计卡片、分组树、路径筛选、双击打开所在文件夹、移动预览与确认、QSettings 记忆选项
- 单元测试：CTest 接入 8 个测试程序（含 GUI 离屏冒烟测试）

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
> 没有安装 Qt 或只需要命令行时，可加 `-DFILEDEDUPER_BUILD_GUI=OFF`，此时核心库与 CLI 仍完全不依赖 Qt。
> `CMakePresets.json` 中的预设依赖 Visual Studio 注入的 `VSINSTALLDIR`，建议在 VS 或开发者命令行中使用。

### 部署 GUI 到其他目录 / 机器

```powershell
cmake --build build --config Release
powershell -ExecutionPolicy Bypass -File scripts\deploy_gui.ps1
```

脚本调用 `windeployqt`（自动从 PATH 中的 `qmake` 定位 Qt 的 bin 目录，也可 `-QtBin` 指定）复制所需 Qt 运行库并附带 `LICENSES/`。如果只是在本机开发，把 Qt 的 `bin` 目录加入 PATH 后直接运行 `build\Release\FileDeduperGui.exe` 即可。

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

界面为 Windows Fluent 浅色简洁风（Fusion 风格 + QSS，固定配色、圆角卡片、蓝色主按钮）。

## 命令行使用示例

```powershell
# 扫描并预览重复文件
.\build\Release\FileDeduper.exe --dir data\sample

# 指定 4 个线程
.\build\Release\FileDeduper.exe --dir data\sample --threads 4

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
| `--help`, `-h` | 显示帮助；出现即优先处理 |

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

## 目录结构

```
FileDeduper/
├── CMakeLists.txt          # 核心静态库 + CLI + 可选 Qt6 GUI + CTest
├── CMakePresets.json
├── README.md
├── CHANGELOG.md
├── gui/                    # Qt6 Widgets 图形界面（仅开源模块）
├── include/dedicated/      # 模块接口头文件
├── src/                    # 核心模块实现
├── tests/                  # 8 个测试程序 + CTest 配置（含 GUI 冒烟测试）
├── scripts/deploy_gui.ps1  # windeployqt 部署脚本
├── docs/                   # 开发方案、性能基准、复盘、第三方许可说明
├── LICENSES/Qt-LICENSE.txt # Qt LGPLv3 / GPLv3 许可全文
└── data/sample/            # 手动验证样本
```

## 测试

```powershell
# 在包含 Qt bin 目录的命令行中执行（否则 GUI 测试找不到 Qt DLL）
ctest --test-dir build -C Release --output-on-failure
```

覆盖：FastHash64 向量/流式一致性/短长边界/快速指纹/取消/分布粗检、大小分组与重复判定、多线程与单线程结果一致、进度单调与阶段、扫描、结果保存/加载与容错、命令行（含 `--threads`）、安全移动、GUI 离屏真实扫描与筛选。

## 设计要点与安全规则

- 模块单一职责：`FileScanner` / `FastHash64` / `HashCalculator` / `ThreadPool` / `DuplicateFinder` / `ResultRepository` / `CommandLine` / `Reporter` / `FileMover`，GUI 只负责展示与调度
- 安全的默认值：默认只预览；`--move` 只移动不删除；目标重名不覆盖；单文件失败不中断；取消时不写半成品结果；实际操作移动期间禁止关闭窗口
- 已知限制：FNV→FastHash64 为进程内哈希，不持久化哈希值；移动不跨磁盘卷（失败项会记录并继续）；结果文件格式未对制表符/换行转义（Windows 文件名不允许）；哈希为非加密哈希，仅用于分桶
- Qt 许可：仅使用开源模块 `Qt6::Widgets`（带入 Core/Gui），动态链接，未使用任何商业模块；详见 `docs/第三方许可说明.md`

# FileDeduper

本地文件查重整理工具：递归扫描目录，按「大小 → 哈希 → 逐字节确认」三层判定找出内容完全相同的文件并分组，输出可读报告；支持结果持久化与安全移动副本（默认只预览，不直接改动磁盘）。

- 语言：C++17
- 构建：CMake >= 3.20 + MSVC（`/W4` + `/utf-8`）
- 依赖：只用标准库，无第三方依赖
- 方案文档：`docs/文件查重整理工具-开发方案与实现步骤.md`

## 功能

- 递归扫描目录（跳过符号链接，无权限的子目录自动跳过）
- 按大小粗筛 → FNV-1a 64 位哈希分桶 → 逐字节确认，避免哈希碰撞误判
- 重复报告：组号、大小、路径、扫描文件数、重复组数、可释放空间
- 结果保存/加载：自定义制表符文本格式，带魔数与版本号
- 安全移动副本：每组保留第一个文件，其余移动到备份目录（保留相对路径、重名自动加序号、不覆盖已有文件）
- 默认 dry-run 预览；`--move` 才真正移动；`--move --dry-run` 只打印移动计划
- 单个文件读取失败降级为警告并继续，不中断整体
- 单元测试：CTest 接入 6 个测试程序

## 构建与运行

需要 Visual Studio（勾选「使用 C++ 的桌面开发」）与 CMake >= 3.20。

```powershell
# 生成器版本按本机安装的 Visual Studio 选择：VS 2026 用 "Visual Studio 18 2026"，VS 2022 用 "Visual Studio 17 2022"
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
.\build\Debug\FileDeduper.exe --help
```

Release：

```powershell
cmake --build build --config Release
.\build\Release\FileDeduper.exe --dir data\sample
```

> `CMakePresets.json` 里的预设依赖 Visual Studio 注入的 `VSINSTALLDIR` 环境变量，请在 VS 或开发者命令行中使用；普通终端直接执行上面的命令即可。

## 使用示例

```powershell
# 扫描并预览重复文件
.\build\Debug\FileDeduper.exe --dir data\sample

# 保存结果，之后离线查看
.\build\Debug\FileDeduper.exe --dir data\sample --save result.txt
.\build\Debug\FileDeduper.exe --load result.txt

# 预览将移动哪些副本（不修改磁盘）
.\build\Debug\FileDeduper.exe --dir data\sample --move D:\backup --dry-run

# 真正移动副本：每组保留第一个文件
.\build\Debug\FileDeduper.exe --dir data\sample --move D:\backup
```

### 选项

| 选项 | 说明 |
|---|---|
| `--dir <目录>` | 要扫描的目录（`--load` 时不需要） |
| `--dry-run` | 只预览、不改动磁盘（默认行为）；与 `--move` 同用时只打印移动计划 |
| `--move <备份目录>` | 把每组除第一个以外的副本移动到备份目录；保留相对扫描目录的路径，重名自动加序号（如 `copy.1.txt`），不覆盖已有文件 |
| `--save <结果文件>` | 保存本次扫描结果 |
| `--load <结果文件>` | 加载之前保存的结果并显示报告（不重新扫描） |
| `--help`, `-h` | 显示帮助；出现即优先处理 |

参数规则：`--dir` / `--move` / `--save` / `--load` 不能重复指定；参数值不能为空；下一个参数以 `-` 开头时按缺值报错；`--load` 不能与 `--dir` / `--save` / `--move` 混用。

### 退出码

| 退出码 | 含义 |
|---|---|
| 0 | 成功 |
| 1 | 运行错误（目录不存在、文件读取失败、移动失败等） |
| 2 | 命令行参数错误 |

## 结果文件格式

每行一条记录，制表符分隔，UTF-8 编码：

```
FILEDEDUPER	1	2026-12-18 15:30:00
SCAN_DIR	data/sample
SCANNED_FILES	7
GROUP	1	5	20	15	4
FILE	1	data/sample\a.txt
FILE	1	data/sample\c_copy.txt
...
```

- 文件头：魔数 `FILEDEDUPER`、格式版本号、生成时间
- `GROUP`：组号、单文件大小、总大小、可释放空间、文件数
- 加载时坏行计数跳过；重复组号、文件数不符的组整组丢弃；汇总字段按实际文件重新计算
- 限制：路径中的制表符/换行未做转义（Windows 文件名不允许这两个字符）；不支持跨磁盘卷移动（会记录失败并继续）

## 目录结构

```
FileDeduper/
├── CMakeLists.txt          # 核心静态库 + 可执行文件 + CTest 入口
├── CMakePresets.json
├── README.md
├── CHANGELOG.md
├── docs/                   # 开发方案与复盘文档
├── include/dedicated/      # 模块接口头文件
├── src/                    # 模块实现
├── tests/                  # 6 个单元测试 + CTest 配置
└── data/sample/            # 手动验证样本（同内容、同大小不同内容、嵌套目录、中文空格名、空目录）
```

## 测试

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

覆盖：FNV-1a 哈希（含 64KB 边界与缺失文件）、大小分组与重复判定、目录扫描、结果保存/加载与坏数据容错、命令行解析、文件移动（预览 / 保留首文件 / 重名 / 失败继续）。

## 设计要点

- 三段式判定：大小粗筛过滤绝大多数文件，哈希分桶，逐字节确认兜底，理论碰撞不会误判
- 模块单一职责：`FileScanner` / `HashCalculator` / `DuplicateFinder` / `ResultRepository` / `CommandLine` / `Reporter` / `FileMover`
- 安全的默认值：默认只预览；`--move` 只移动不删除；目标重名不覆盖；单文件失败不中断
- 已知限制：哈希为单线程（P1 多线程未实现）；FNV-1a 非加密哈希，仅用于分桶；不跟随符号链接；移动不跨磁盘卷

@'
# FileDeduper

本地文件查重整理工具：递归扫描目录，找出内容完全相同的文件并分组，支持预览与安全移动副本。

- 语言：C++17
- 构建：CMake >= 3.20 + MSVC
- 方案文档：见 docs/

## 构建与运行

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
.\build\Debug\FileDeduper.exe

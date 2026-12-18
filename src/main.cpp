#include <exception>
#include <filesystem>
#include <iostream>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "file_scanner.h"

int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    // 阶段 1 临时写死的测试目录，阶段 4 会换成命令行的 --dir 参数
    const std::filesystem::path scanDir =
        R"(D:\Document\VSProject\VisualStudio2026\FileDeduper\data\sample)";

    try
    {
        const FileScanner scanner;
        const std::vector<FileEntry> files = scanner.scan(scanDir);

        std::cout << "扫描目录: " << scanDir.u8string() << '\n';
        std::cout << "共扫描到 " << files.size() << " 个普通文件:\n";
        for (const FileEntry& file : files)
        {
            std::cout << "  " << file.size << " 字节  " << file.path.u8string() << '\n';
        }
    }
    catch (const std::exception& ex)
    {
        std::cerr << "错误: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}

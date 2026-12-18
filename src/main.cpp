#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "duplicate_finder.h"
#include "file_scanner.h"

int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    // 阶段 2 仍临时写死测试目录，阶段 4 换成 --dir 参数
    const std::filesystem::path scanDir =
        R"(D:\Document\VSProject\VisualStudio2026\FileDeduper\data\sample)";

    try
    {
        const FileScanner scanner;
        const std::vector<FileEntry> files = scanner.scan(scanDir);
        std::cout << "共扫描到 " << files.size() << " 个普通文件\n";

        const DuplicateFinder finder;
        const std::vector<FileGroup> groups = finder.groupBySize(files);

        std::cout << "按大小粗筛，得到 " << groups.size() << " 个候选组:\n";
        std::size_t groupNo = 1;
        for (const FileGroup& group : groups)
        {
            std::cout << "候选组 " << groupNo++ << "（" << group.front().size << " 字节，"
                << group.size() << " 个文件）:\n";
            for (const FileEntry& file : group)
            {
                std::cout << "  " << file.path.u8string() << '\n';
            }
        }
    }
    catch (const std::exception& ex)
    {
        std::cerr << "错误: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}

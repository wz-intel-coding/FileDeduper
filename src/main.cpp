#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "command_line.h"
#include "duplicate_finder.h"
#include "file_scanner.h"
#include "reporter.h"

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    const CommandLine commandLine;
    CommandLineOptions options;

    try
    {
        options = commandLine.parse(argc, argv);
    }
    catch (const std::invalid_argument& ex)
    {
        std::cerr << "参数错误: " << ex.what() << "\n\n" << CommandLine::helpText();
        return 2;
    }

    if (options.showHelp)
    {
        std::cout << CommandLine::helpText();
        return 0;
    }

    try
    {
        const FileScanner scanner;
        const std::vector<FileEntry> files = scanner.scan(options.scanDir);

        const DuplicateFinder finder;
        const std::vector<DuplicateGroup> groups = finder.findDuplicates(files);

        std::cout << "扫描目录: " << options.scanDir.u8string() << '\n';

        const Reporter reporter;
        reporter.print(groups, files.size(), std::cout);

        if (options.moveDir.has_value() && !options.dryRun)
        {
            std::cerr << "提示: --move 的移动逻辑将在阶段 6 实现，本次仅输出报告。\n";
        }
    }
    catch (const std::exception& ex)
    {
        std::cerr << "错误: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}

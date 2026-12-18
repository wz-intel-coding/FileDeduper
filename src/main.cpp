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
#include "dedup_result.h"
#include "duplicate_finder.h"
#include "file_scanner.h"
#include "reporter.h"
#include "result_repository.h"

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
        const Reporter reporter;
        const ResultRepository repository;

        if (options.loadPath.has_value())
        {
            // 加载模式：不重新扫描，直接显示保存过的结果
            const LoadOutcome outcome = repository.load(*options.loadPath);
            if (outcome.skippedLineCount > 0)
            {
                std::cerr << "警告: 结果文件中有 " << outcome.skippedLineCount
                    << " 行格式有误，已跳过。\n";
            }
            std::cout << "从结果文件加载: " << options.loadPath->u8string() << '\n';
            std::cout << "原扫描目录: " << outcome.data.scanDir.u8string() << '\n';
            reporter.print(outcome.data, std::cout);
            return 0;
        }

        // 扫描模式
        const FileScanner scanner;
        const std::vector<FileEntry> files = scanner.scan(options.scanDir);

        const DuplicateFinder finder;
        DedupResult result;
        result.scanDir = options.scanDir;
        result.scannedFileCount = files.size();
        result.groups = finder.findDuplicates(files);

        std::cout << "扫描目录: " << result.scanDir.u8string() << '\n';
        reporter.print(result, std::cout);

        if (options.savePath.has_value())
        {
            repository.save(result, *options.savePath);
            std::cout << "结果已保存到: " << options.savePath->u8string() << '\n';
        }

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

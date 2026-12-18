#include <atomic>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "command_line.h"
#include "dedup_options.h"
#include "dedup_result.h"
#include "duplicate_finder.h"
#include "file_mover.h"
#include "file_scanner.h"
#include "reporter.h"
#include "result_repository.h"
#include "version.h"

namespace
{
#ifdef _WIN32
    std::atomic<CancelToken*> g_activeCancel{ nullptr };

    BOOL WINAPI onConsoleCtrl(DWORD ctrlType)
    {
        if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_BREAK_EVENT)
        {
            CancelToken* token = g_activeCancel.load();
            if (token != nullptr)
            {
                token->cancel();
            }
            return TRUE;
        }
        return FALSE;
    }
#endif

    // 扫描期间把取消令牌注册给 Ctrl+C 处理器，离开作用域自动注销
    class ActiveCancelScope
    {
    public:
        explicit ActiveCancelScope(CancelToken& token) : token_(&token)
        {
#ifdef _WIN32
            g_activeCancel.store(token_);
#else
            (void)token_;
#endif
        }

        ~ActiveCancelScope()
        {
#ifdef _WIN32
            g_activeCancel.store(nullptr);
#endif
        }

        ActiveCancelScope(const ActiveCancelScope&) = delete;
        ActiveCancelScope& operator=(const ActiveCancelScope&) = delete;

    private:
        CancelToken* token_ = nullptr;
    };

    void printWarnings(const std::vector<std::string>& warnings)
    {
        for (const std::string& warning : warnings)
        {
            std::cerr << "警告: " << warning << '\n';
        }
    }

    void printMoveOutcome(const MoveOutcome& outcome,
                          const std::filesystem::path& backupDir,
                          bool dryRun)
    {
        if (outcome.items.empty())
        {
            std::cout << "\n没有需要移动的重复副本。\n";
            return;
        }

        if (dryRun)
        {
            std::cout << "\n预览：以下副本将被移动到 " << backupDir.u8string()
                      << "（--dry-run，未修改磁盘）\n";
            for (const MoveItem& item : outcome.items)
            {
                std::cout << "  " << item.source.u8string() << " -> " << item.target.u8string() << '\n';
            }
            std::cout << "将移动 " << outcome.items.size() << " 个文件，每组保留 " << outcome.keptCount
                      << " 个文件。\n";
            return;
        }

        std::cout << "\n移动副本到 " << backupDir.u8string() << ":\n";
        for (const MoveItem& item : outcome.items)
        {
            if (item.moved)
            {
                std::cout << "  已移动: " << item.source.u8string() << " -> " << item.target.u8string() << '\n';
            }
            else
            {
                std::cout << "  失败: " << item.source.u8string() << " (" << item.error << ")\n";
            }
        }
        std::cout << "已移动 " << outcome.movedCount << " 个，失败 " << outcome.failedCount
                  << " 个，每组保留 " << outcome.keptCount << " 个文件。\n";
    }
} // namespace

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCtrlHandler(onConsoleCtrl, TRUE);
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

    if (options.showVersion)
    {
        std::cout << "FileDeduper " << kFileDeduperVersion << '\n';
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
        std::vector<std::string> scanWarnings;
        const std::vector<FileEntry> files = scanner.scan(options.scanDir, &scanWarnings);
        printWarnings(scanWarnings);

        const DuplicateFinder finder;
        std::vector<std::string> findWarnings;
        DedupOptions dedupOptions;
        dedupOptions.threadCount = options.threadCount;
        DedupResult result;
        result.scanDir = options.scanDir;
        result.scannedFileCount = files.size();
        CancelToken cancelToken;
        ActiveCancelScope cancelScope(cancelToken);
        result.groups = finder.findDuplicates(files, &findWarnings, dedupOptions, &cancelToken);
        printWarnings(findWarnings);

        std::cout << "扫描目录: " << result.scanDir.u8string() << '\n';
        reporter.print(result, std::cout);

        if (options.savePath.has_value())
        {
            repository.save(result, *options.savePath);
            std::cout << "结果已保存到: " << options.savePath->u8string() << '\n';
        }

        if (options.moveDir.has_value())
        {
            const FileMover mover;
            const MoveOutcome outcome = mover.move(result.groups, result.scanDir, *options.moveDir, options.dryRun);
            printMoveOutcome(outcome, *options.moveDir, options.dryRun);
            if (!options.dryRun && outcome.failedCount > 0)
            {
                return 1;
            }
        }
    }
    catch (const OperationCancelled&)
    {
        std::cerr << "已取消。\n";
        return 130;
    }
    catch (const std::exception& ex)
    {
        std::cerr << "错误: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}

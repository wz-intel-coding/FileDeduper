#include "scan_thread.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <utility>

#include <QMetaObject>

#include "duplicate_finder.h"
#include "file_scanner.h"

ScanThread::ScanThread(QString scanDir, std::size_t threadCount, QObject* parent)
    : QThread(parent), scanDir_(std::move(scanDir)), threadCount_(threadCount)
{
}

void ScanThread::cancel()
{
    cancelToken_.cancel();
}

ScanOutcome ScanThread::takeOutcome()
{
    std::lock_guard<std::mutex> lock(outcomeMutex_);
    return std::move(outcome_);
}

void ScanThread::run()
{
    ScanOutcome outcome;
    outcome.scanDir = scanDir_;

    auto postProgress = [this](int phase, std::size_t completed, std::size_t total)
    {
        QMetaObject::invokeMethod(this, [this, phase, completed, total]() {
            emit progressChanged(phase, static_cast<qulonglong>(completed), static_cast<qulonglong>(total));
        }, Qt::QueuedConnection);
    };

    postProgress(-1, 0, 0);

    try
    {
        const std::filesystem::path scanPath = std::filesystem::u8path(scanDir_.toUtf8().toStdString());

        std::vector<std::string> scanWarnings;
        const FileScanner scanner;
        const std::vector<FileEntry> files = scanner.scan(scanPath, &scanWarnings);
        if (cancelToken_.isCancelled())
        {
            throw OperationCancelled();
        }
        for (const std::string& warning : scanWarnings)
        {
            outcome.warnings.append(QString::fromStdString(warning));
        }

        DedupOptions options;
        options.threadCount = threadCount_;

        auto lastEmit = std::chrono::steady_clock::now();
        ProgressCallback callback = [&](const ProgressInfo& info)
        {
            const auto now = std::chrono::steady_clock::now();
            const bool boundary = info.completed == 0 || info.completed == info.total;
            if (!boundary && now - lastEmit < std::chrono::milliseconds(50))
            {
                return;
            }
            lastEmit = now;
            postProgress(static_cast<int>(info.phase), info.completed, info.total);
        };

        const DuplicateFinder finder;
        std::vector<std::string> findWarnings;
        const std::vector<DuplicateGroup> groups =
            finder.findDuplicates(files, &findWarnings, options, &cancelToken_, callback);
        for (const std::string& warning : findWarnings)
        {
            outcome.warnings.append(QString::fromStdString(warning));
        }

        outcome.ok = true;
        outcome.scannedFileCount = files.size();
        outcome.groups = groups;
    }
    catch (const OperationCancelled&)
    {
        outcome.cancelled = true;
    }
    catch (const std::exception& ex)
    {
        outcome.errorMessage = QString::fromUtf8(ex.what());
    }

    {
        std::lock_guard<std::mutex> lock(outcomeMutex_);
        outcome_ = std::move(outcome);
    }
}

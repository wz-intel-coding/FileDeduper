#include "move_thread.h"

#include <exception>
#include <filesystem>
#include <utility>

MoveThread::MoveThread(std::vector<DuplicateGroup> groups, QString scanDir, QString backupDir, QObject* parent)
    : QThread(parent), groups_(std::move(groups)), scanDir_(std::move(scanDir)), backupDir_(std::move(backupDir))
{
}

MoveOutcomeData MoveThread::takeOutcome()
{
    std::lock_guard<std::mutex> lock(outcomeMutex_);
    return data_;
}

void MoveThread::run()
{
    MoveOutcomeData data;
    try
    {
        const std::filesystem::path scanPath = std::filesystem::u8path(scanDir_.toUtf8().toStdString());
        const std::filesystem::path backupPath = std::filesystem::u8path(backupDir_.toUtf8().toStdString());
        const FileMover mover;
        data.outcome = mover.move(groups_, scanPath, backupPath, false);
        data.ok = true;
    }
    catch (const std::exception& ex)
    {
        data.errorMessage = QString::fromUtf8(ex.what());
    }

    std::lock_guard<std::mutex> lock(outcomeMutex_);
    data_ = std::move(data);
}

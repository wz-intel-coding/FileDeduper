#pragma once

#include <QString>
#include <QThread>
#include <mutex>
#include <vector>

#include "dedup_result.h"
#include "file_mover.h"

struct MoveOutcomeData
{
    bool ok = false;
    QString errorMessage;
    MoveOutcome outcome;
};

// 在后台线程执行实际文件移动（每组保留第一个文件，其余移到备份目录）
class MoveThread : public QThread
{
    Q_OBJECT

public:
    MoveThread(std::vector<DuplicateGroup> groups, QString scanDir, QString backupDir, QObject* parent = nullptr);
    MoveOutcomeData takeOutcome();

protected:
    void run() override;

private:
    std::vector<DuplicateGroup> groups_;
    QString scanDir_;
    QString backupDir_;
    std::mutex outcomeMutex_;
    MoveOutcomeData data_;
};

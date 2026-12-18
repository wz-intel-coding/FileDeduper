#pragma once

#include <QString>
#include <QStringList>
#include <QThread>
#include <cstddef>
#include <mutex>
#include <vector>

#include "dedup_options.h"
#include "dedup_result.h"

struct ScanOutcome
{
    bool ok = false;
    bool cancelled = false;
    QString errorMessage;
    QString scanDir;
    std::size_t scannedFileCount = 0;
    std::vector<DuplicateGroup> groups;
    QStringList warnings;
};

// 在后台线程执行扫描与查重；进度通过 queued 信号回到主线程，可随时取消
class ScanThread : public QThread
{
    Q_OBJECT

public:
    ScanThread(QString scanDir, std::size_t threadCount, QObject* parent = nullptr);

    void cancel();
    ScanOutcome takeOutcome();

signals:
    // phase: -1 扫描目录, 0 快速指纹, 1 全量哈希, 2 字节确认, 3 完成
    void progressChanged(int phase, qulonglong completed, qulonglong total);

protected:
    void run() override;

private:
    QString scanDir_;
    std::size_t threadCount_ = 0;
    CancelToken cancelToken_;
    std::mutex outcomeMutex_;
    ScanOutcome outcome_;
};

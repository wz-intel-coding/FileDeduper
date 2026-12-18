#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "dedup_result.h"

class QCloseEvent;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class MoveThread;
class ScanThread;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

signals:
    void scanFinished(bool ok, bool cancelled);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private slots:
    void chooseScanDir();
    void chooseBackupDir();
    void startScan();
    void cancelScan();
    void onScanProgress(int phase, qulonglong completed, qulonglong total);
    void onScanThreadFinished();
    void previewAndMove();
    void onMoveFinished();
    void filterResults(const QString& text);
    void showWarnings();

private:
    void buildUi();
    void applyStyle();
    void setBusy(bool busy, bool cancellable);
    void clearResults();
    void populateResults(const std::vector<DuplicateGroup>& groups);
    void updateSummary(std::size_t scannedFiles, const std::vector<DuplicateGroup>& groups);
    void saveSettings() const;

    static QString formatBytes(std::uintmax_t bytes);
    static QString toQString(const std::filesystem::path& path);

    QLineEdit* dirEdit_ = nullptr;
    QLineEdit* backupEdit_ = nullptr;
    QSpinBox* threadsSpin_ = nullptr;
    QPushButton* browseDirButton_ = nullptr;
    QPushButton* browseBackupButton_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;
    QPushButton* moveButton_ = nullptr;
    QPushButton* warningsButton_ = nullptr;
    QProgressBar* progressBar_ = nullptr;
    QLabel* stageLabel_ = nullptr;
    QLabel* filesValueLabel_ = nullptr;
    QLabel* groupsValueLabel_ = nullptr;
    QLabel* reclaimValueLabel_ = nullptr;
    QLabel* resultCountLabel_ = nullptr;
    QLineEdit* filterEdit_ = nullptr;
    QTreeWidget* tree_ = nullptr;

    ScanThread* scanThread_ = nullptr;
    MoveThread* moveThread_ = nullptr;
    QString scanDirForResult_;
    std::vector<DuplicateGroup> groups_;
    QStringList warnings_;
    bool closeAfterScan_ = false;
};

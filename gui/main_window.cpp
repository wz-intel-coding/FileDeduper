#include "main_window.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QBrush>
#include <QCloseEvent>
#include <QColor>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <limits>
#include <utility>

#include "file_mover.h"
#include "move_thread.h"
#include "scan_thread.h"
#include "version.h"

namespace
{
    std::filesystem::path toFsPath(const QString& text)
    {
        return std::filesystem::u8path(text.toUtf8().toStdString());
    }

    bool isInsideDirectory(const QString& child, const QString& parent)
    {
        const QString childPath = QDir::cleanPath(QFileInfo(child).absoluteFilePath());
        const QString parentPath = QDir::cleanPath(QFileInfo(parent).absoluteFilePath());
        if (childPath.isEmpty() || parentPath.isEmpty())
        {
            return false;
        }
#if defined(Q_OS_WIN)
        const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
        const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
        if (childPath.compare(parentPath, cs) == 0)
        {
            return true;
        }
        const QString prefix = parentPath.endsWith('/') ? parentPath : parentPath + '/';
        return childPath.startsWith(prefix, cs);
    }
} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    buildUi();
    applyStyle();

    QSettings settings;
    dirEdit_->setText(settings.value("scanDir").toString());
    backupEdit_->setText(settings.value("backupDir").toString());
    threadsSpin_->setValue(settings.value("threads", 0).toInt());

    clearResults();
}

MainWindow::~MainWindow()
{
    if (scanThread_ != nullptr)
    {
        scanThread_->cancel();
        scanThread_->wait();
    }
    if (moveThread_ != nullptr)
    {
        moveThread_->wait();
    }
}

QString MainWindow::formatBytes(std::uintmax_t bytes)
{
    if (bytes < 1024)
    {
        return QString("%1 B").arg(static_cast<qulonglong>(bytes));
    }

    static const char* const kUnits[] = { "KB", "MB", "GB", "TB", "PB" };
    double value = static_cast<double>(bytes);
    int unit = -1;
    while (value >= 1024.0 && unit < 4)
    {
        value /= 1024.0;
        ++unit;
    }
    const int precision = value >= 100.0 ? 0 : (value >= 10.0 ? 1 : 2);
    return QString("%1 %2").arg(QString::number(value, 'f', precision), QString::fromLatin1(kUnits[unit]));
}

QString MainWindow::toQString(const std::filesystem::path& path)
{
    return QString::fromStdString(path.u8string());
}

void MainWindow::buildUi()
{
    setWindowTitle(QString("FileDeduper 文件查重 v%1").arg(QString::fromLatin1(kFileDeduperVersion)));
    setMinimumSize(980, 700);
    resize(1080, 780);
    setAcceptDrops(true);

    auto* central = new QWidget(this);
    central->setObjectName("central");
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(20, 16, 20, 16);
    rootLayout->setSpacing(12);

    auto* titleLabel = new QLabel("FileDeduper 文件查重", central);
    titleLabel->setObjectName("titleLabel");
    auto* subtitleLabel = new QLabel("找到内容完全相同的文件，预览后再安全移动副本；默认只读，不改动磁盘。", central);
    subtitleLabel->setObjectName("subtitleLabel");
    rootLayout->addWidget(titleLabel);
    rootLayout->addWidget(subtitleLabel);

    // ---------------- 输入卡片 ----------------
    auto* inputCard = new QFrame(central);
    inputCard->setObjectName("card");
    auto* inputLayout = new QGridLayout(inputCard);
    inputLayout->setContentsMargins(16, 14, 16, 14);
    inputLayout->setHorizontalSpacing(10);
    inputLayout->setVerticalSpacing(10);
    inputLayout->setColumnStretch(1, 1);

    auto* dirLabel = new QLabel("扫描目录", inputCard);
    dirLabel->setProperty("field", true);
    dirEdit_ = new QLineEdit(inputCard);
    dirEdit_->setObjectName("dirEdit");
    dirEdit_->setPlaceholderText("选择或拖入要扫描的文件夹...");
    dirEdit_->setClearButtonEnabled(true);
    browseDirButton_ = new QPushButton("选择文件夹", inputCard);
    browseDirButton_->setObjectName("browseDirButton");

    auto* backupLabel = new QLabel("备份目录", inputCard);
    backupLabel->setProperty("field", true);
    backupEdit_ = new QLineEdit(inputCard);
    backupEdit_->setObjectName("backupEdit");
    backupEdit_->setPlaceholderText("移动副本时的存放目录（可稍后选择）");
    backupEdit_->setClearButtonEnabled(true);
    browseBackupButton_ = new QPushButton("选择文件夹", inputCard);
    browseBackupButton_->setObjectName("browseBackupButton");

    auto* threadsLabel = new QLabel("并行线程", inputCard);
    threadsLabel->setProperty("field", true);
    threadsSpin_ = new QSpinBox(inputCard);
    threadsSpin_->setObjectName("threadsSpin");
    threadsSpin_->setRange(0, 64);
    threadsSpin_->setValue(0);
    threadsSpin_->setSpecialValueText("自动");
    threadsSpin_->setFixedWidth(96);
    threadsSpin_->setToolTip("自动 = 使用硬件线程数（最多 8）；也可手动指定 1~64");
    auto* threadsHint = new QLabel("自动 = 硬件线程数（最多 8）；也可手动指定 1~64 个线程", inputCard);
    threadsHint->setProperty("hint", true);

    inputLayout->addWidget(dirLabel, 0, 0);
    inputLayout->addWidget(dirEdit_, 0, 1);
    inputLayout->addWidget(browseDirButton_, 0, 2);
    inputLayout->addWidget(backupLabel, 1, 0);
    inputLayout->addWidget(backupEdit_, 1, 1);
    inputLayout->addWidget(browseBackupButton_, 1, 2);
    inputLayout->addWidget(threadsLabel, 2, 0);
    auto* threadsRow = new QHBoxLayout();
    threadsRow->setContentsMargins(0, 0, 0, 0);
    threadsRow->setSpacing(10);
    threadsRow->addWidget(threadsSpin_);
    threadsRow->addWidget(threadsHint);
    threadsRow->addStretch();
    inputLayout->addLayout(threadsRow, 2, 1, 1, 2);
    rootLayout->addWidget(inputCard);

    // ---------------- 操作与进度 ----------------
    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(10);
    startButton_ = new QPushButton("开始查重", central);
    startButton_->setObjectName("startButton");
    startButton_->setProperty("primary", true);
    startButton_->setMinimumWidth(108);
    cancelButton_ = new QPushButton("取消", central);
    cancelButton_->setObjectName("cancelButton");
    cancelButton_->setEnabled(false);
    cancelButton_->setMinimumWidth(72);
    stageLabel_ = new QLabel("请选择文件夹后开始查重", central);
    stageLabel_->setObjectName("stageLabel");
    progressBar_ = new QProgressBar(central);
    progressBar_->setObjectName("progressBar");
    progressBar_->setTextVisible(false);
    progressBar_->setFixedHeight(8);
    progressBar_->setMinimumWidth(220);
    progressBar_->setRange(0, 1);
    progressBar_->setValue(0);

    actionRow->addWidget(startButton_);
    actionRow->addWidget(cancelButton_);
    actionRow->addWidget(stageLabel_, 1);
    actionRow->addWidget(progressBar_);
    rootLayout->addLayout(actionRow);

    // ---------------- 汇总卡片 ----------------
    auto makeMetricCard = [&](const QString& caption, const QString& objectName, QLabel*& valueLabel) -> QFrame*
    {
        auto* card = new QFrame(central);
        card->setObjectName("metricCard");
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(16, 10, 16, 10);
        layout->setSpacing(2);
        valueLabel = new QLabel("0", card);
        valueLabel->setObjectName(objectName);
        valueLabel->setProperty("metric", true);
        auto* captionLabel = new QLabel(caption, card);
        captionLabel->setProperty("caption", true);
        layout->addWidget(valueLabel);
        layout->addWidget(captionLabel);
        return card;
    };

    auto* metricsRow = new QHBoxLayout();
    metricsRow->setSpacing(12);
    metricsRow->addWidget(makeMetricCard("扫描文件数", "filesValue", filesValueLabel_), 1);
    metricsRow->addWidget(makeMetricCard("重复组数", "groupsValue", groupsValueLabel_), 1);
    metricsRow->addWidget(makeMetricCard("可释放空间", "reclaimValue", reclaimValueLabel_), 1);
    rootLayout->addLayout(metricsRow);

    // ---------------- 结果卡片 ----------------
    auto* resultCard = new QFrame(central);
    resultCard->setObjectName("card");
    auto* resultLayout = new QVBoxLayout(resultCard);
    resultLayout->setContentsMargins(16, 12, 16, 12);
    resultLayout->setSpacing(10);

    auto* resultHeader = new QHBoxLayout();
    resultHeader->setSpacing(10);
    auto* resultTitle = new QLabel("重复文件分组", resultCard);
    resultTitle->setProperty("sectionTitle", true);
    resultCountLabel_ = new QLabel("尚未扫描", resultCard);
    resultCountLabel_->setObjectName("resultCount");
    resultCountLabel_->setProperty("hint", true);
    filterEdit_ = new QLineEdit(resultCard);
    filterEdit_->setObjectName("filterEdit");
    filterEdit_->setPlaceholderText("按文件路径筛选...");
    filterEdit_->setClearButtonEnabled(true);
    filterEdit_->setFixedWidth(220);
    filterEdit_->setEnabled(false);
    resultHeader->addWidget(resultTitle);
    resultHeader->addWidget(resultCountLabel_);
    resultHeader->addStretch();
    resultHeader->addWidget(filterEdit_);
    resultLayout->addLayout(resultHeader);

    tree_ = new QTreeWidget(resultCard);
    tree_->setObjectName("tree");
    tree_->setColumnCount(4);
    tree_->setHeaderLabels({ "组别", "大小", "角色", "文件路径 / 说明" });
    tree_->setRootIsDecorated(true);
    tree_->setUniformRowHeights(true);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setAlternatingRowColors(false);
    tree_->setIndentation(18);
    tree_->setMinimumHeight(240);
    tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    resultLayout->addWidget(tree_, 1);

    auto* resultFooter = new QHBoxLayout();
    resultFooter->setSpacing(10);
    auto* treeHint = new QLabel("双击文件行可打开所在文件夹；每组第一个文件保留，其余视为副本。", resultCard);
    treeHint->setProperty("hint", true);
    warningsButton_ = new QPushButton(resultCard);
    warningsButton_->setObjectName("warningsButton");
    warningsButton_->setProperty("link", true);
    warningsButton_->setVisible(false);
    warningsButton_->setEnabled(false);
    moveButton_ = new QPushButton("预览并移动副本...", resultCard);
    moveButton_->setObjectName("moveButton");
    moveButton_->setProperty("primary", true);
    moveButton_->setEnabled(false);
    moveButton_->setMinimumWidth(152);
    resultFooter->addWidget(treeHint);
    resultFooter->addStretch();
    resultFooter->addWidget(warningsButton_);
    resultFooter->addWidget(moveButton_);
    resultLayout->addLayout(resultFooter);

    rootLayout->addWidget(resultCard, 1);
    setCentralWidget(central);

    connect(browseDirButton_, &QPushButton::clicked, this, &MainWindow::chooseScanDir);
    connect(browseBackupButton_, &QPushButton::clicked, this, &MainWindow::chooseBackupDir);
    connect(startButton_, &QPushButton::clicked, this, &MainWindow::startScan);
    connect(cancelButton_, &QPushButton::clicked, this, &MainWindow::cancelScan);
    connect(moveButton_, &QPushButton::clicked, this, &MainWindow::previewAndMove);
    connect(warningsButton_, &QPushButton::clicked, this, &MainWindow::showWarnings);
    connect(filterEdit_, &QLineEdit::textChanged, this, &MainWindow::filterResults);
    connect(dirEdit_, &QLineEdit::returnPressed, this, &MainWindow::startScan);
    connect(tree_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int)
    {
        if (item == nullptr)
        {
            return;
        }
        const QString path = item->data(3, Qt::UserRole).toString();
        if (!path.isEmpty())
        {
            QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
        }
    });
}

void MainWindow::applyStyle()
{
    setStyleSheet(R"(
        QWidget#central {
            background-color: #F3F3F3;
        }
        QLabel#titleLabel {
            font-size: 22px;
            font-weight: 600;
            color: #1F1F1F;
        }
        QLabel#subtitleLabel {
            font-size: 12px;
            color: #616161;
        }
        QFrame#card, QFrame#metricCard {
            background-color: #FFFFFF;
            border: 1px solid #E5E5E5;
            border-radius: 8px;
        }
        QLabel[field="true"] {
            color: #424242;
            min-width: 64px;
        }
        QLabel[hint="true"] {
            color: #757575;
            font-size: 12px;
        }
        QLabel[sectionTitle="true"] {
            font-size: 14px;
            font-weight: 600;
            color: #1F1F1F;
        }
        QLabel[metric="true"] {
            font-size: 21px;
            font-weight: 600;
            color: #1F1F1F;
        }
        QLabel[caption="true"] {
            font-size: 12px;
            color: #616161;
        }
        QLabel#stageLabel {
            color: #424242;
        }
        QLineEdit, QSpinBox {
            background-color: #FFFFFF;
            border: 1px solid #D1D1D1;
            border-radius: 4px;
            padding: 5px 8px;
            min-height: 20px;
            color: #1F1F1F;
            selection-background-color: #0067C0;
            selection-color: #FFFFFF;
        }
        QLineEdit:focus, QSpinBox:focus {
            border: 1px solid #0067C0;
        }
        QLineEdit:disabled, QSpinBox:disabled {
            background-color: #F5F5F5;
            color: #A0A0A0;
        }
        QPushButton {
            background-color: #FFFFFF;
            border: 1px solid #D1D1D1;
            border-radius: 4px;
            padding: 6px 14px;
            min-height: 20px;
            color: #1F1F1F;
        }
        QPushButton:hover {
            background-color: #F5F5F5;
        }
        QPushButton:pressed {
            background-color: #EBEBEB;
        }
        QPushButton:disabled {
            background-color: #F5F5F5;
            color: #A0A0A0;
            border-color: #E5E5E5;
        }
        QPushButton[primary="true"], QPushButton#primaryButton {
            background-color: #0067C0;
            border: 1px solid #0067C0;
            color: #FFFFFF;
            font-weight: 600;
        }
        QPushButton[primary="true"]:hover, QPushButton#primaryButton:hover {
            background-color: #005A9E;
            border-color: #005A9E;
        }
        QPushButton[primary="true"]:pressed, QPushButton#primaryButton:pressed {
            background-color: #004C85;
        }
        QPushButton[primary="true"]:disabled, QPushButton#primaryButton:disabled {
            background-color: #CCE4F7;
            border-color: #CCE4F7;
            color: #FFFFFF;
        }
        QPushButton[link="true"] {
            background-color: transparent;
            border: none;
            color: #0067C0;
            padding: 4px;
        }
        QPushButton[link="true"]:hover {
            text-decoration: underline;
        }
        QProgressBar {
            background-color: #E6E6E6;
            border: none;
            border-radius: 4px;
        }
        QProgressBar::chunk {
            background-color: #0067C0;
            border-radius: 4px;
        }
        QTreeView {
            background-color: #FFFFFF;
            border: 1px solid #E5E5E5;
            border-radius: 6px;
            outline: 0;
            color: #1F1F1F;
        }
        QTreeView::item {
            padding: 5px 4px;
        }
        QTreeView::item:hover {
            background-color: #F5F9FD;
        }
        QTreeView::item:selected {
            background-color: #CCE4F7;
            color: #1F1F1F;
        }
        QHeaderView::section {
            background-color: #FAFAFA;
            border: none;
            border-bottom: 1px solid #E5E5E5;
            padding: 6px 8px;
            color: #5C5C5C;
            font-weight: 600;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 10px;
            margin: 2px;
        }
        QScrollBar::handle:vertical {
            background: #C8C8C8;
            border-radius: 4px;
            min-height: 24px;
        }
        QScrollBar::handle:vertical:hover {
            background: #A8A8A8;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
        }
        QDialog {
            background-color: #F9F9F9;
        }
        QPlainTextEdit {
            background-color: #FFFFFF;
            border: 1px solid #E5E5E5;
            border-radius: 6px;
            color: #1F1F1F;
        }
    )");
}

void MainWindow::saveSettings() const
{
    QSettings settings;
    settings.setValue("scanDir", dirEdit_->text().trimmed());
    settings.setValue("backupDir", backupEdit_->text().trimmed());
    settings.setValue("threads", threadsSpin_->value());
}

void MainWindow::setBusy(bool busy, bool cancellable)
{
    dirEdit_->setEnabled(!busy);
    browseDirButton_->setEnabled(!busy);
    backupEdit_->setEnabled(!busy);
    browseBackupButton_->setEnabled(!busy);
    threadsSpin_->setEnabled(!busy);
    startButton_->setEnabled(!busy);
    cancelButton_->setEnabled(busy && cancellable);
    moveButton_->setEnabled(!busy && !groups_.empty());
    filterEdit_->setEnabled(!busy && !groups_.empty());
    warningsButton_->setEnabled(!busy && !warnings_.isEmpty());
}

void MainWindow::clearResults()
{
    groups_.clear();
    warnings_.clear();
    tree_->clear();
    filesValueLabel_->setText("0");
    groupsValueLabel_->setText("0");
    reclaimValueLabel_->setText("0 B");
    resultCountLabel_->setText("尚未扫描");
    filterEdit_->clear();
    filterEdit_->setEnabled(false);
    warningsButton_->setText(QString());
    warningsButton_->setVisible(false);
    warningsButton_->setEnabled(false);
    moveButton_->setEnabled(false);
}

void MainWindow::updateSummary(std::size_t scannedFiles, const std::vector<DuplicateGroup>& groups)
{
    std::uintmax_t reclaimable = 0;
    std::size_t fileCount = 0;
    for (const DuplicateGroup& group : groups)
    {
        reclaimable += group.reclaimable;
        fileCount += group.files.size();
    }

    filesValueLabel_->setText(QLocale().toString(static_cast<qlonglong>(scannedFiles)));
    groupsValueLabel_->setText(QLocale().toString(static_cast<qlonglong>(groups.size())));
    reclaimValueLabel_->setText(formatBytes(reclaimable));
    resultCountLabel_->setText(groups.empty()
        ? QString("未发现重复文件")
        : QString("共 %1 组 · %2 个文件").arg(static_cast<qulonglong>(groups.size())).arg(static_cast<qulonglong>(fileCount)));
}

void MainWindow::populateResults(const std::vector<DuplicateGroup>& groups)
{
    tree_->setUpdatesEnabled(false);
    tree_->clear();

    for (const DuplicateGroup& group : groups)
    {
        auto* top = new QTreeWidgetItem(tree_);
        top->setText(0, QString("组 %1").arg(static_cast<qulonglong>(group.groupNo)));
        top->setText(1, formatBytes(group.singleSize));
        top->setText(2, QString("%1 个文件").arg(static_cast<qulonglong>(group.files.size())));
        top->setText(3, QString("可释放 %1").arg(formatBytes(group.reclaimable)));
        for (int column = 0; column < 4; ++column)
        {
            top->setBackground(column, QBrush(QColor("#F5F7FA")));
            top->setForeground(column, QBrush(QColor("#1F1F1F")));
            QFont font = top->font(column);
            font.setBold(true);
            top->setFont(column, font);
        }

        for (std::size_t i = 0; i < group.files.size(); ++i)
        {
            const FileEntry& file = group.files[i];
            const bool isKept = (i == 0);
            auto* child = new QTreeWidgetItem(top);
            child->setText(0, QString());
            child->setText(1, formatBytes(file.size));
            child->setText(2, isKept ? "保留" : "副本");
            const QString pathText = toQString(file.path);
            child->setText(3, pathText);
            child->setData(3, Qt::UserRole, pathText);
            child->setToolTip(3, pathText);
            child->setForeground(2, QBrush(isKept ? QColor("#107C10") : QColor("#0067C0")));
        }
        top->setExpanded(true);
    }

    tree_->setUpdatesEnabled(true);
}

void MainWindow::chooseScanDir()
{
    const QString start = dirEdit_->text().trimmed().isEmpty() ? QDir::homePath() : dirEdit_->text().trimmed();
    const QString dir = QFileDialog::getExistingDirectory(this, "选择要扫描的文件夹", start);
    if (!dir.isEmpty())
    {
        dirEdit_->setText(QDir::toNativeSeparators(dir));
    }
}

void MainWindow::chooseBackupDir()
{
    QString start = backupEdit_->text().trimmed();
    if (start.isEmpty())
    {
        start = dirEdit_->text().trimmed().isEmpty() ? QDir::homePath() : dirEdit_->text().trimmed();
    }
    const QString dir = QFileDialog::getExistingDirectory(this, "选择备份目录（移动副本的目标）", start);
    if (!dir.isEmpty())
    {
        backupEdit_->setText(QDir::toNativeSeparators(dir));
    }
}

void MainWindow::startScan()
{
    if (scanThread_ != nullptr || moveThread_ != nullptr)
    {
        return;
    }

    const QString dir = QDir::toNativeSeparators(dirEdit_->text().trimmed());
    if (dir.isEmpty())
    {
        QMessageBox::information(this, "选择扫描目录", "请先选择一个要扫描的文件夹。");
        return;
    }
    const QFileInfo info(dir);
    if (!info.exists() || !info.isDir())
    {
        QMessageBox::warning(this, "目录无效", QString("目录不存在或不是文件夹：\n%1").arg(dir));
        return;
    }

    dirEdit_->setText(dir);
    saveSettings();
    clearResults();
    setBusy(true, true);
    progressBar_->setRange(0, 0);
    stageLabel_->setText("正在扫描目录...");
    scanDirForResult_ = dir;

    const int threads = threadsSpin_->value();
    scanThread_ = new ScanThread(dir, static_cast<std::size_t>(threads), this);
    connect(scanThread_, &ScanThread::progressChanged, this, &MainWindow::onScanProgress, Qt::QueuedConnection);
    connect(scanThread_, &QThread::finished, this, &MainWindow::onScanThreadFinished, Qt::QueuedConnection);
    scanThread_->start();
}

void MainWindow::cancelScan()
{
    if (scanThread_ == nullptr)
    {
        return;
    }
    scanThread_->cancel();
    cancelButton_->setEnabled(false);
    stageLabel_->setText("正在取消...");
}

void MainWindow::onScanProgress(int phase, qulonglong completed, qulonglong total)
{
    if (scanThread_ == nullptr)
    {
        return;
    }

    const int maxInt = std::numeric_limits<int>::max();
    const int barTotal = total > static_cast<qulonglong>(maxInt) ? maxInt : static_cast<int>(total);
    const int barValue = completed > total ? barTotal : static_cast<int>(completed);

    switch (phase)
    {
    case -1:
        stageLabel_->setText("正在扫描目录...");
        progressBar_->setRange(0, 0);
        break;
    case 0:
        stageLabel_->setText(QString("正在计算快速指纹  %1 / %2").arg(completed).arg(total));
        progressBar_->setRange(0, barTotal > 0 ? barTotal : 1);
        progressBar_->setValue(barValue);
        break;
    case 1:
        stageLabel_->setText(QString("正在计算文件哈希  %1 / %2").arg(completed).arg(total));
        progressBar_->setRange(0, barTotal > 0 ? barTotal : 1);
        progressBar_->setValue(barValue);
        break;
    case 2:
        stageLabel_->setText(QString("正在逐字节确认  %1 / %2").arg(completed).arg(total));
        progressBar_->setRange(0, barTotal > 0 ? barTotal : 1);
        progressBar_->setValue(barValue);
        break;
    default:
        break;
    }
}

void MainWindow::onScanThreadFinished()
{
    if (scanThread_ == nullptr)
    {
        return;
    }

    ScanThread* thread = scanThread_;
    scanThread_ = nullptr;
    const ScanOutcome outcome = thread->takeOutcome();
    thread->deleteLater();
    setBusy(false, false);

    if (outcome.cancelled)
    {
        progressBar_->setRange(0, 1);
        progressBar_->setValue(0);
        stageLabel_->setText("已取消（未改动任何文件）");
        emit scanFinished(false, true);
    }
    else if (!outcome.ok)
    {
        progressBar_->setRange(0, 1);
        progressBar_->setValue(0);
        stageLabel_->setText("查重失败");
        QMessageBox::critical(this, "查重失败", outcome.errorMessage.isEmpty()
            ? QString("扫描或查重过程中发生未知错误。")
            : outcome.errorMessage);
        emit scanFinished(false, false);
    }
    else
    {
        groups_ = outcome.groups;
        warnings_ = outcome.warnings;
        scanDirForResult_ = outcome.scanDir;
        populateResults(groups_);
        updateSummary(outcome.scannedFileCount, groups_);
        progressBar_->setRange(0, 1);
        progressBar_->setValue(1);
        warningsButton_->setText(QString("查看警告 (%1)").arg(warnings_.size()));
        warningsButton_->setVisible(!warnings_.isEmpty());
        warningsButton_->setEnabled(!warnings_.isEmpty());
        filterEdit_->setEnabled(!groups_.empty());
        moveButton_->setEnabled(!groups_.empty());
        stageLabel_->setText(groups_.empty()
            ? QString("扫描完成：未发现重复文件")
            : QString("扫描完成：发现 %1 组重复文件").arg(static_cast<qulonglong>(groups_.size())));
        emit scanFinished(true, false);
    }

    if (closeAfterScan_)
    {
        closeAfterScan_ = false;
        QTimer::singleShot(0, this, [this]() { close(); });
    }
}

void MainWindow::filterResults(const QString& text)
{
    const QString filter = text.trimmed();
    for (int i = 0; i < tree_->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem* top = tree_->topLevelItem(i);
        const bool topMatches = filter.isEmpty() ||
            top->text(0).contains(filter, Qt::CaseInsensitive) ||
            top->text(3).contains(filter, Qt::CaseInsensitive);
        bool anyChild = false;
        for (int j = 0; j < top->childCount(); ++j)
        {
            QTreeWidgetItem* child = top->child(j);
            const bool childMatches = filter.isEmpty() || topMatches ||
                child->text(2).contains(filter, Qt::CaseInsensitive) ||
                child->text(3).contains(filter, Qt::CaseInsensitive);
            child->setHidden(!childMatches);
            anyChild = anyChild || childMatches;
        }
        top->setHidden(!(topMatches || anyChild));
        if (!filter.isEmpty() && (topMatches || anyChild))
        {
            top->setExpanded(true);
        }
    }
}

void MainWindow::showWarnings()
{
    if (warnings_.isEmpty())
    {
        return;
    }
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle("读取警告");
    box.setText(QString("有 %1 个文件无法读取或处理，已跳过：").arg(static_cast<qulonglong>(warnings_.size())));
    box.setDetailedText(warnings_.join('\n'));
    box.setStandardButtons(QMessageBox::Ok);
    box.exec();
}

void MainWindow::previewAndMove()
{
    if (groups_.empty() || scanThread_ != nullptr || moveThread_ != nullptr)
    {
        return;
    }

    const QString backupInput = backupEdit_->text().trimmed();
    if (backupInput.isEmpty())
    {
        QMessageBox::information(this, "选择备份目录", "请先选择用于存放副本的备份目录。");
        backupEdit_->setFocus();
        return;
    }
    const QString backupDir = QDir::toNativeSeparators(backupInput);
    backupEdit_->setText(backupDir);
    saveSettings();

    MoveOutcome plan;
    try
    {
        const FileMover mover;
        plan = mover.move(groups_, toFsPath(scanDirForResult_), toFsPath(backupDir), true);
    }
    catch (const std::exception& ex)
    {
        QMessageBox::critical(this, "无法生成移动计划", QString::fromUtf8(ex.what()));
        return;
    }

    if (plan.items.empty())
    {
        QMessageBox::information(this, "没有可移动文件", "当前没有需要移动的重复副本。");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("确认移动副本");
    dialog.setMinimumWidth(640);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(10);

    auto* headline = new QLabel(QString("将移动 %1 个副本到：").arg(static_cast<qulonglong>(plan.items.size())), &dialog);
    headline->setStyleSheet("font-size: 14px; font-weight: 600; color: #1F1F1F;");
    auto* destLabel = new QLabel(backupDir, &dialog);
    destLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    destLabel->setWordWrap(true);
    destLabel->setStyleSheet("color: #0067C0; font-weight: 600;");
    auto* note = new QLabel("每组保留第一个文件；按相对路径存放，重名自动加序号，不覆盖已有文件。", &dialog);
    note->setWordWrap(true);
    note->setStyleSheet("color: #616161;");
    layout->addWidget(headline);
    layout->addWidget(destLabel);
    layout->addWidget(note);

    if (isInsideDirectory(backupDir, scanDirForResult_))
    {
        auto* insideWarning = new QLabel("提示：备份目录位于扫描目录内部，重新扫描时备份文件可能再次被识别为重复文件。", &dialog);
        insideWarning->setWordWrap(true);
        insideWarning->setStyleSheet("color: #9D5D00; background-color: #FFF4CE; border: 1px solid #F2D98D; border-radius: 4px; padding: 6px 8px;");
        layout->addWidget(insideWarning);
    }

    QStringList lines;
    lines.reserve(static_cast<int>(plan.items.size()));
    for (const MoveItem& item : plan.items)
    {
        lines << QString("%1\n    -> %2").arg(toQString(item.source), toQString(item.target));
    }
    auto* preview = new QPlainTextEdit(&dialog);
    preview->setReadOnly(true);
    preview->setMinimumHeight(200);
    preview->setMaximumHeight(300);
    preview->setPlainText(lines.join("\n\n"));
    layout->addWidget(preview);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Ok, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("确认移动");
    buttons->button(QDialogButtonBox::Ok)->setObjectName("primaryButton");
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }

    std::vector<DuplicateGroup> groupsCopy = groups_;
    setBusy(true, false);
    progressBar_->setRange(0, 0);
    stageLabel_->setText("正在移动副本...");
    moveThread_ = new MoveThread(std::move(groupsCopy), scanDirForResult_, backupDir, this);
    connect(moveThread_, &QThread::finished, this, &MainWindow::onMoveFinished, Qt::QueuedConnection);
    moveThread_->start();
}

void MainWindow::onMoveFinished()
{
    if (moveThread_ == nullptr)
    {
        return;
    }

    MoveThread* thread = moveThread_;
    moveThread_ = nullptr;
    const MoveOutcomeData moveData = thread->takeOutcome();
    thread->deleteLater();

    if (!moveData.ok)
    {
        setBusy(false, false);
        progressBar_->setRange(0, 1);
        progressBar_->setValue(0);
        stageLabel_->setText("移动失败");
        QMessageBox::critical(this, "移动失败", moveData.errorMessage);
        return;
    }

    std::size_t moved = 0;
    std::size_t failed = 0;
    QStringList failureLines;
    for (const MoveItem& item : moveData.outcome.items)
    {
        if (item.moved)
        {
            ++moved;
        }
        else
        {
            ++failed;
            failureLines << QString("%1\n    %2").arg(toQString(item.source), QString::fromUtf8(item.error.c_str()));
        }
    }

    clearResults();
    setBusy(false, false);
    progressBar_->setRange(0, 1);
    progressBar_->setValue(0);
    resultCountLabel_->setText("移动完成，请重新开始查重查看最新状态");
    stageLabel_->setText(QString("移动完成：成功 %1 个，失败 %2 个").arg(static_cast<qulonglong>(moved)).arg(static_cast<qulonglong>(failed)));

    if (failed == 0)
    {
        QMessageBox::information(this, "移动完成",
            QString("已安全移动 %1 个副本到：\n%2\n\n每组保留的第一个文件未改动。")
                .arg(static_cast<qulonglong>(moved))
                .arg(backupEdit_->text().trimmed()));
    }
    else
    {
        QMessageBox box(QMessageBox::Warning, "部分文件移动失败",
            QString("已移动 %1 个副本，%2 个失败。").arg(static_cast<qulonglong>(moved)).arg(static_cast<qulonglong>(failed)),
            QMessageBox::Ok, this);
        box.setDetailedText(failureLines.join("\n\n"));
        box.exec();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (!dirEdit_->isEnabled() || !event->mimeData()->hasUrls())
    {
        return;
    }
    for (const QUrl& url : event->mimeData()->urls())
    {
        if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isDir())
        {
            event->acceptProposedAction();
            return;
        }
    }
}

void MainWindow::dropEvent(QDropEvent* event)
{
    if (!dirEdit_->isEnabled())
    {
        return;
    }
    for (const QUrl& url : event->mimeData()->urls())
    {
        if (!url.isLocalFile())
        {
            continue;
        }
        const QFileInfo info(url.toLocalFile());
        if (info.isDir())
        {
            dirEdit_->setText(QDir::toNativeSeparators(info.absoluteFilePath()));
            event->acceptProposedAction();
            return;
        }
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (moveThread_ != nullptr && moveThread_->isRunning())
    {
        QMessageBox::information(this, "正在移动文件", "请等待文件移动完成后再关闭窗口。");
        event->ignore();
        return;
    }

    if (scanThread_ != nullptr && scanThread_->isRunning())
    {
        closeAfterScan_ = true;
        cancelScan();
        stageLabel_->setText("正在取消，随后关闭...");
        event->ignore();
        return;
    }

    saveSettings();
    event->accept();
}

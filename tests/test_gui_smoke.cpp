#include "test_common.h"

#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <string>

#include "main_window.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("FileDeduperTest");
    QApplication::setApplicationName("FileDeduperGuiTest");

    test::TempDir dir;
    const auto root = dir.path() / "sample";
    test::writeFile(root / "a.txt", "same");
    test::writeFile(root / "b.txt", "same");
    test::writeFile(root / "c.txt", "diff");
    const auto chineseCopy = root / std::filesystem::u8path(u8"中文 目录") / std::filesystem::u8path(u8"副本.txt");
    test::writeFile(chineseCopy, "same");

    MainWindow window;
    window.resize(1080, 780);
    window.show();
    QApplication::processEvents();

    auto* dirEdit = window.findChild<QLineEdit*>("dirEdit");
    auto* startButton = window.findChild<QPushButton*>("startButton");
    auto* tree = window.findChild<QTreeWidget*>("tree");
    auto* filesValue = window.findChild<QLabel*>("filesValue");
    auto* groupsValue = window.findChild<QLabel*>("groupsValue");
    auto* reclaimValue = window.findChild<QLabel*>("reclaimValue");
    auto* moveButton = window.findChild<QPushButton*>("moveButton");
    auto* threadsSpin = window.findChild<QSpinBox*>("threadsSpin");
    CHECK(dirEdit != nullptr);
    CHECK(startButton != nullptr);
    CHECK(tree != nullptr);
    CHECK(filesValue != nullptr);
    CHECK(groupsValue != nullptr);
    CHECK(reclaimValue != nullptr);
    CHECK(moveButton != nullptr);
    CHECK(threadsSpin != nullptr);
    if (!dirEdit || !startButton || !tree || !filesValue || !groupsValue || !reclaimValue || !moveButton || !threadsSpin)
    {
        return test::finish("test_gui_smoke");
    }

    dirEdit->setText(QDir::toNativeSeparators(QString::fromStdString(root.u8string())));
    threadsSpin->setValue(2);

    bool finished = false;
    bool ok = false;
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    timeout.setInterval(15000);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(&window, &MainWindow::scanFinished, &loop, [&](bool success, bool cancelled) {
        finished = true;
        ok = success && !cancelled;
        loop.quit();
    });
    timeout.start();
    startButton->click();
    loop.exec();

    CHECK(finished);
    CHECK(ok);
    CHECK(tree->topLevelItemCount() == 1);
    if (tree->topLevelItemCount() == 1)
    {
        CHECK(tree->topLevelItem(0)->childCount() == 3);
    }
    CHECK(filesValue->text().toInt() == 4);
    CHECK(groupsValue->text().toInt() == 1);
    CHECK(reclaimValue->text() == QString("8 B"));
    CHECK(moveButton->isEnabled());

    // 可选：保存界面截图供人工检查（由环境变量指定输出路径）
    const QByteArray screenshotPath = qgetenv("FILEDEDUPER_GUI_SCREENSHOT");
    if (!screenshotPath.isEmpty())
    {
        QApplication::processEvents();
        window.grab().save(QString::fromLocal8Bit(screenshotPath));
    }

    // 筛选功能：只保留路径包含筛选词的分组
    auto* filterEdit = window.findChild<QLineEdit*>("filterEdit");
    CHECK(filterEdit != nullptr);
    if (filterEdit != nullptr && tree->topLevelItemCount() == 1)
    {
        filterEdit->setText("中文");
        QApplication::processEvents();
        int visibleChildren = 0;
        QTreeWidgetItem* top = tree->topLevelItem(0);
        for (int i = 0; i < top->childCount(); ++i)
        {
            if (!top->child(i)->isHidden())
            {
                ++visibleChildren;
            }
        }
        CHECK(visibleChildren == 1);
        CHECK(!top->isHidden());
    }

    return test::finish("test_gui_smoke");
}

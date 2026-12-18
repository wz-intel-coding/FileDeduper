#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFont>
#include <QLibraryInfo>
#include <QLocale>
#include <QStyle>
#include <QStyleFactory>
#include <QTranslator>

#include "main_window.h"
#include "version.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("FileDeduper");
    QApplication::setApplicationVersion(QString::fromLatin1(kFileDeduperVersion));
    QApplication::setOrganizationName("FileDeduper");
    QApplication::setApplicationDisplayName("FileDeduper 文件查重");

    // 加载 Qt 自带的中文翻译（若部署目录或 Qt 安装目录中存在 translations/qtbase_zh_CN.qm）
    QTranslator qtTranslator;
    const QLocale chineseLocale(QLocale::Chinese, QLocale::China);
    const QStringList translationDirs = {
        QCoreApplication::applicationDirPath() + QStringLiteral("/translations"),
        QLibraryInfo::path(QLibraryInfo::TranslationsPath),
    };
    for (const QString& dir : translationDirs)
    {
        if (qtTranslator.load(chineseLocale, QStringLiteral("qt"), QStringLiteral("_"), dir) ||
            qtTranslator.load(chineseLocale, QStringLiteral("qtbase"), QStringLiteral("_"), dir))
        {
            QApplication::installTranslator(&qtTranslator);
            break;
        }
    }

    if (QStyle* style = QStyleFactory::create("Fusion"))
    {
        QApplication::setStyle(style);
    }

    QFont font("Segoe UI");
    font.setPointSize(10);
    QApplication::setFont(font);

    MainWindow window;
    window.show();
    return app.exec();
}

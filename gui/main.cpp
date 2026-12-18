#include <QApplication>
#include <QFont>
#include <QStyle>
#include <QStyleFactory>

#include "main_window.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("FileDeduper");
    QApplication::setOrganizationName("FileDeduper");
    QApplication::setApplicationDisplayName("FileDeduper 文件查重");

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

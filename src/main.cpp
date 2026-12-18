#include "MainWindow.h"

#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("MdLite"));
    QApplication::setApplicationDisplayName(QStringLiteral("MdLite"));
    QApplication::setOrganizationName(QStringLiteral("io.github.seuusuario"));
    QApplication::setOrganizationDomain(QStringLiteral("github.com/seuusuario/MdLite"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/io.github.seuusuario.MdLite.svg")));
    QApplication::setDesktopFileName(QStringLiteral("io.github.seuusuario.MdLite"));

    MainWindow window;
    if (argc > 1)
        window.openFile(QString::fromLocal8Bit(argv[1]));
    window.show();

    return QApplication::exec();
}

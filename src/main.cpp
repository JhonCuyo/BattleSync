#include "MainWindow.h"
#include <QApplication>
#include <QFile>
#include <QSettings>

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("UNSA"));
    QCoreApplication::setApplicationName(QStringLiteral("BattleSync"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    QFile style(QStringLiteral(":/styles/dark.qss"));
    if (style.open(QIODevice::ReadOnly | QIODevice::Text)) {
        application.setStyleSheet(QString::fromUtf8(style.readAll()));
    }

    QSettings settings(QStringLiteral("UNSA"), QStringLiteral("BattleSync"));
    const QSize size = settings.value(QStringLiteral("resolution"), QSize(1366, 768)).toSize();
    const bool fullScreen = settings.value(QStringLiteral("fullScreen"), false).toBool();

    bs::MainWindow window;
    window.resize(size);
    if (fullScreen) window.showFullScreen();
    else window.show();
    return application.exec();
}

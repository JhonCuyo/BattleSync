#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QPushButton>
#include <QStackedWidget>
#include <QThread>
#include <QWidget>

namespace {
void settle(int ms = 180) {
    QElapsedTimer timer;
    timer.start();
    while (!timer.hasExpired(ms)) {
        QApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
}

void saveWindow(QWidget* window, const QString& path) {
    QFileInfo(path).dir().mkpath(".");
    if (!window->grab().save(path)) {
        qWarning() << "No se pudo guardar" << path;
    }
}

void saveWidget(QWidget* widget, const QString& path) {
    if (!widget) return;
    if (!widget->grab().save(path)) {
        qWarning() << "No se pudo guardar" << path;
    }
}

bool clickByText(QWidget* root, const QString& needle) {
    const auto buttons = root->findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        if (button->text().contains(needle, Qt::CaseInsensitive)) {
            button->click();
            settle(220);
            return true;
        }
    }
    return false;
}
} // namespace

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    bs::theme::apply(&application);

    QString output = QStringLiteral("docs/screenshots/before");
    int width = 1280;
    int height = 720;
    for (int i = 1; i < argc; ++i) {
        const QString argument = QString::fromLocal8Bit(argv[i]);
        if (argument == QLatin1String("--out") && i + 1 < argc) {
            output = QString::fromLocal8Bit(argv[++i]);
        } else if (argument == QLatin1String("--width") && i + 1 < argc) {
            width = QString::fromLocal8Bit(argv[++i]).toInt();
        } else if (argument == QLatin1String("--height") && i + 1 < argc) {
            height = QString::fromLocal8Bit(argv[++i]).toInt();
        }
    }
    QDir().mkpath(output);

    bs::MainWindow window;
    window.resize(width, height);
    window.show();
    settle(400);
    saveWindow(&window, output + QStringLiteral("/00_main_window.png"));

    const auto stacks = window.findChildren<QStackedWidget*>();
    for (int s = 0; s < stacks.size(); ++s) {
        QStackedWidget* stack = stacks.at(s);
        for (int i = 0; i < stack->count(); ++i) {
            stack->setCurrentIndex(i);
            settle();
            QWidget* page = stack->widget(i);
            const QString base = output + QStringLiteral("/stack%1_page%2")
                                     .arg(s, 2, 10, QLatin1Char('0'))
                                     .arg(i, 2, 10, QLatin1Char('0'));
            saveWindow(&window, base + QStringLiteral("_window.png"));
            saveWidget(page, base + QStringLiteral("_widget.png"));
        }
    }

    // Recorrido interactivo básico: cualquier pantalla que se abra mediante
    // botones con texto reconocible también queda documentada.
    if (clickByText(&window, QStringLiteral("Jugar"))) {
        settle(600);
        saveWindow(&window, output + QStringLiteral("/90_after_play.png"));
    }
    if (clickByText(&window, QStringLiteral("Laboratorio"))) {
        settle(600);
        saveWindow(&window, output + QStringLiteral("/91_after_lab.png"));
    }

    qInfo() << "Capturas guardadas en" << output;
    return 0;
}

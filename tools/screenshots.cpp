#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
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
    QFileInfo(path).dir().mkpath(QStringLiteral("."));
    if (!window->grab().save(path)) qWarning() << "No se pudo guardar" << path;
}

void saveWidget(QWidget* widget, const QString& path) {
    if (!widget) return;
    if (!widget->grab().save(path)) qWarning() << "No se pudo guardar" << path;
}

bool clickByText(QWidget* root, const QString& needle) {
    const auto buttons = root->findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        if (!button->isVisible() || !button->isEnabled()) continue;
        if (button->text().contains(needle, Qt::CaseInsensitive)) {
            button->click();
            settle(220);
            return true;
        }
    }
    return false;
}

bool waitForPage(QStackedWidget* stack, const QString& objectName, int maxMs) {
    if (!stack) return false;
    QElapsedTimer timer;
    timer.start();
    while (!timer.hasExpired(maxMs)) {
        settle(100);
        if (stack->currentWidget()
            && stack->currentWidget()->objectName() == objectName) return true;
    }
    return false;
}

void waitForProgress(QWidget* root, int target, int maxMs) {
    QElapsedTimer timer;
    timer.start();
    while (!timer.hasExpired(maxMs)) {
        settle(80);
        const auto bars = root->findChildren<QProgressBar*>();
        for (QProgressBar* bar : bars) {
            if (bar->objectName() == QLatin1String("labProgress") && bar->value() >= target) return;
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
    bs::theme::apply(&application);

    QString output = QStringLiteral("docs/screenshots/after");
    int width = 1280;
    int height = 720;
    bool fullScreen = false;
    for (int i = 1; i < argc; ++i) {
        const QString argument = QString::fromLocal8Bit(argv[i]);
        if (argument == QLatin1String("--out") && i + 1 < argc) {
            output = QString::fromLocal8Bit(argv[++i]);
        } else if (argument == QLatin1String("--width") && i + 1 < argc) {
            width = QString::fromLocal8Bit(argv[++i]).toInt();
        } else if (argument == QLatin1String("--height") && i + 1 < argc) {
            height = QString::fromLocal8Bit(argv[++i]).toInt();
        } else if (argument == QLatin1String("--fullscreen")) {
            fullScreen = true;
        }
    }
    QDir().mkpath(output);

    bs::MainWindow window;
    window.resize(width, height);
    if (fullScreen) window.showFullScreen();
    else window.show();
    settle(500);
    saveWindow(&window, output + QStringLiteral("/00_main_window.png"));

    // Capturas estables de las ocho páginas, independientemente del orden del stack.
    const auto stacks = window.findChildren<QStackedWidget*>();
    QStackedWidget* mainStack = stacks.isEmpty() ? nullptr : stacks.first();
    if (mainStack) {
        QStackedWidget* stack = mainStack;
        for (int i = 0; i < stack->count(); ++i) {
            QWidget* page = stack->widget(i);
            if (!page) continue;
            const QString name = page->objectName().isEmpty()
                                     ? QStringLiteral("page%1").arg(i, 2, 10, QLatin1Char('0'))
                                     : page->objectName();
            stack->setCurrentIndex(i);
            settle(160);
            saveWidget(page, output + QStringLiteral("/%1.png").arg(name));
            saveWindow(&window, output + QStringLiteral("/%1_window.png").arg(name));
        }
        stack->setCurrentIndex(0);
        settle(160);
    }

    // Recorrido real 1: menú -> configuración -> batalla -> pausa -> menú.
    if (clickByText(&window, QStringLiteral("JUGAR"))) {
        saveWindow(&window, output + QStringLiteral("/10_setup_opened.png"));
        if (clickByText(&window, QStringLiteral("INICIAR BATALLA"))) {
            settle(1600);
            saveWindow(&window, output + QStringLiteral("/11_battle_running.png"));
            if (clickByText(&window, QStringLiteral("Pausa"))) {
                settle(300);
                saveWindow(&window, output + QStringLiteral("/12_battle_paused.png"));
            }
            clickByText(&window, QStringLiteral("Salir"));
            settle(300);
        }
    }

    // Recorrido real 2: batalla completa a ×4 para capturar resultados reales.
    if (clickByText(&window, QStringLiteral("JUGAR"))) {
        const auto sliders = window.findChildren<QSlider*>();
        for (QSlider* slider : sliders) {
            if (slider->objectName() == QLatin1String("speedSlider")) slider->setValue(400);
        }
        if (clickByText(&window, QStringLiteral("INICIAR BATALLA"))) {
            const bool finished = waitForPage(mainStack, QStringLiteral("pageResults"), 60000);
            settle(400);
            saveWindow(&window, output + QStringLiteral("/15_results_real.png"));
            qInfo() << "Resultado real capturado:" << finished;
            if (mainStack) mainStack->setCurrentIndex(0);
            settle(250);
        }
    }

    // Laboratorio real: se ejecuta el primer experimento y se documenta su resultado.
    if (clickByText(&window, QStringLiteral("LABORATORIO"))) {
        settle(300);
        saveWindow(&window, output + QStringLiteral("/13_laboratory_opened.png"));
        if (clickByText(&window, QStringLiteral("EJECUTAR EXPERIMENTO"))) {
            waitForProgress(&window, 100, 15000);
            settle(400);
            saveWindow(&window, output + QStringLiteral("/14_laboratory_result.png"));
        }
        clickByText(&window, QStringLiteral("Volver al menú"));
        settle(250);
    }

    qInfo() << "Capturas guardadas en" << output;
    return 0;
}

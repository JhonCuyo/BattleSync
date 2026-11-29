#include "MenuWidget.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

namespace bs {

MenuWidget::MenuWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("panel"));
    background_ = new QLabel(this);
    background_->setScaledContents(true);
    background_->setPixmap(QPixmap(QStringLiteral(":/assets/backgrounds/menu.svg")));

    auto* overlay = new QFrame(this);
    overlay->setStyleSheet(QStringLiteral("background: rgba(8,5,9,150);"));
    auto* buttonsLayout = new QVBoxLayout(overlay);
    buttonsLayout->setAlignment(Qt::AlignCenter);
    buttonsLayout->setSpacing(12);

    logo_ = new QLabel(overlay);
    logo_->setAlignment(Qt::AlignCenter);
    logo_->setPixmap(QPixmap(QStringLiteral(":/assets/icons/logo.svg"))
                         .scaled(520, 148, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    tagline_ = new QLabel(QStringLiteral("SINCRONIZACIÓN · HILOS · RECURSOS COMPARTIDOS"), overlay);
    tagline_->setObjectName(QStringLiteral("subtitle"));
    tagline_->setAlignment(Qt::AlignCenter);

    auto addButton = [&](const QString& text, auto slot, bool primary = false) {
        auto* button = new QPushButton(text, overlay);
        button->setFixedWidth(280);
        if (primary) {
            button->setObjectName(QStringLiteral("primary"));
        }
        connect(button, &QPushButton::clicked, this, slot);
        buttonsLayout->addWidget(button);
        return button;
    };

    addButton(QStringLiteral("JUGAR"), &MenuWidget::playRequested, true);
    addButton(QStringLiteral("LABORATORIO DE CONCURRENCIA"), &MenuWidget::laboratoryRequested);
    addButton(QStringLiteral("HISTORIAL"), &MenuWidget::historyRequested);
    addButton(QStringLiteral("CONFIGURACIÓN"), &MenuWidget::settingsRequested);
    addButton(QStringLiteral("CRÉDITOS"), &MenuWidget::creditsRequested);
    addButton(QStringLiteral("SALIR"), &MenuWidget::quitRequested);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(overlay);
    setLayout(root);

    ambient_ = new QTimer(this);
    connect(ambient_, &QTimer::timeout, this, &MenuWidget::ambientTick);
    ambient_->start(60);
}

void MenuWidget::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    background_->setGeometry(rect());
}

void MenuWidget::ambientTick() {
    phase_ += 0.05;
    const int glow = static_cast<int>(148 + 24 * qSin(phase_));
    tagline_->setStyleSheet(QStringLiteral("color: rgb(%1, 174, 184);").arg(glow + 40));
}

} // namespace bs

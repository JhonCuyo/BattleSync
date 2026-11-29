#include "MenuWidget.h"

#include "Theme.h"
#include "components/GameWidgets.h"

#include <QColor>
#include <QFrame>
#include <QHideEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>
#include <cmath>

namespace bs {

MenuWidget::MenuWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("pageMenu"));
    setAttribute(Qt::WA_StyledBackground, false);
    background_ = QPixmap(QStringLiteral(":/assets/backgrounds/menu.svg"));

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(0);

    auto* nav = new QFrame(this);
    nav->setObjectName(QStringLiteral("panelSub"));
    nav->setMaximumWidth(430);
    nav->setMinimumWidth(300);
    auto* layout = new QVBoxLayout(nav);
    layout->setContentsMargins(26, 24, 26, 24);
    layout->setSpacing(8);

    auto* emblem = new QLabel(nav);
    QPixmap logo(QStringLiteral(":/assets/icons/logo.svg"));
    emblem->setPixmap(logo.scaled(104, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    emblem->setAlignment(Qt::AlignLeft);

    auto* title = new QLabel(QStringLiteral("BATTLESYNC"), nav);
    title->setObjectName(QStringLiteral("title"));
    title->setFont(theme::displayFont(34));
    auto* subtitle = new QLabel(QStringLiteral("CONCURRENT BOSS BATTLE"), nav);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    tagline_ = new QLabel(QStringLiteral("Sincronización · hilos · recursos compartidos"), nav);
    tagline_->setObjectName(QStringLiteral("hint"));
    tagline_->setWordWrap(true);

    layout->addWidget(emblem);
    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addWidget(tagline_);

    auto* accent = new QFrame(nav);
    accent->setObjectName(QStringLiteral("accentBlood"));
    accent->setFixedHeight(2);
    layout->addWidget(accent);

    auto addNav = [&](const QString& text, const QString& icon, auto signal,
                      ui::GameButton::Role role) {
        auto* button = new ui::GameButton(text, role,
                                          QStringLiteral(":/assets/icons/%1.svg").arg(icon), nav);
        connect(button, &QPushButton::clicked, this, signal);
        layout->addWidget(button);
        return button;
    };

    addNav(QStringLiteral("JUGAR"), QStringLiteral("nav_play"),
           &MenuWidget::playRequested, ui::GameButton::Role::Primary);
    addNav(QStringLiteral("LABORATORIO DE CONCURRENCIA"), QStringLiteral("nav_lab"),
           &MenuWidget::laboratoryRequested, ui::GameButton::Role::Navigation);
    addNav(QStringLiteral("HISTORIAL"), QStringLiteral("nav_history"),
           &MenuWidget::historyRequested, ui::GameButton::Role::Navigation);
    addNav(QStringLiteral("CONFIGURACIÓN"), QStringLiteral("nav_settings"),
           &MenuWidget::settingsRequested, ui::GameButton::Role::Navigation);
    addNav(QStringLiteral("CRÉDITOS"), QStringLiteral("nav_credits"),
           &MenuWidget::creditsRequested, ui::GameButton::Role::Navigation);
    addNav(QStringLiteral("SALIR"), QStringLiteral("nav_exit"),
           &MenuWidget::quitRequested, ui::GameButton::Role::Destructive);

    layout->addStretch(1);
    root->addWidget(nav);
    root->addStretch(1);

    for (int i = 0; i < 24; ++i) {
        embers_.push_back(QPointF((i * 137) % 1000 / 1000.0, (i * 73) % 1000 / 1000.0));
    }
    ambient_ = new QTimer(this);
    connect(ambient_, &QTimer::timeout, this, &MenuWidget::ambientTick);
}

void MenuWidget::showEvent(QShowEvent* event) {
    QFrame::showEvent(event);
    if (ambient_ && !ambient_->isActive()) ambient_->start(50);
}

void MenuWidget::hideEvent(QHideEvent* event) {
    if (ambient_) ambient_->stop();
    QFrame::hideEvent(event);
}

void MenuWidget::ambientTick() {
    if (!isVisible()) return;
    phase_ += 0.02;
    update();
}

void MenuWidget::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    rebuildBackground();
}

void MenuWidget::rebuildBackground() {
    if (background_.isNull() || size() == cachedSize_) return;
    cachedSize_ = size();
    scaledBackground_ = background_.scaled(size(), Qt::KeepAspectRatioByExpanding,
                                           Qt::SmoothTransformation);
}

void MenuWidget::paintEvent(QPaintEvent* event) {
    QFrame::paintEvent(event);
    rebuildBackground();
    QPainter painter(this);
    if (!scaledBackground_.isNull()) {
        painter.drawPixmap((width() - scaledBackground_.width()) / 2,
                           (height() - scaledBackground_.height()) / 2, scaledBackground_);
    }

    // Viñeta lateral: mantiene legible la navegación sin aplanar el fondo.
    QLinearGradient shade(0, 0, width(), 0);
    shade.setColorAt(0.0, QColor(8, 8, 10, 225));
    shade.setColorAt(0.48, QColor(8, 8, 10, 150));
    shade.setColorAt(1.0, QColor(8, 8, 10, 35));
    painter.fillRect(rect(), shade);

    // Brasas deterministas: no dependen de rand() en cada frame.
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < embers_.size(); ++i) {
        const QPointF p = embers_[i];
        const float speed = 0.018f + (i % 5) * 0.004f;
        const float travel = std::fmod(static_cast<float>(phase_) * speed + p.y(), 1.0f);
        const float x = p.x() * width() + qSin(phase_ + i) * 9.0f;
        const float y = height() * (1.0f - travel);
        const int alpha = static_cast<int>(70 + 70 * (0.5 + 0.5 * qSin(phase_ * 2.0 + i)));
        painter.setBrush(QColor(i % 3 == 0 ? QColor(198, 161, 91, alpha)
                                           : QColor(140, 35, 50, alpha)));
        painter.drawEllipse(QRectF(x, y, 2.5, 2.5));
    }
}

} // namespace bs

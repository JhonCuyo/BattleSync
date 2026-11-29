#include "GameWidgets.h"
#include "Theme.h"

#include <QBoxLayout>
#include <QColor>
#include <QFontMetrics>
#include <QIcon>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>
#include <QStyle>

namespace bs {
namespace ui {

namespace {
QPixmap scaledPixmap(const QString& path, int width, int height) {
    if (path.isEmpty()) return {};
    QPixmap pixmap(path);
    if (pixmap.isNull()) return {};
    return pixmap.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

const char* roleName(GameButton::Role role) {
    switch (role) {
    case GameButton::Role::Primary: return "primary";
    case GameButton::Role::Navigation: return "navigation";
    case GameButton::Role::Destructive: return "destructive";
    case GameButton::Role::Ghost: return "ghost";
    case GameButton::Role::Secondary: break;
    }
    return "secondary";
}

QColor stateColor(StatusIndicator::State state) {
    switch (state) {
    case StatusIndicator::State::Active: return QColor(QStringLiteral("#4F9870"));
    case StatusIndicator::State::Waiting: return QColor(QStringLiteral("#C6A15B"));
    case StatusIndicator::State::Blocked: return QColor(QStringLiteral("#7954A3"));
    case StatusIndicator::State::Success: return QColor(QStringLiteral("#7FC49B"));
    case StatusIndicator::State::Danger: return QColor(QStringLiteral("#C94B5A"));
    case StatusIndicator::State::Disabled: return QColor(QStringLiteral("#6A6470"));
    case StatusIndicator::State::Idle: break;
    }
    return QColor(QStringLiteral("#9A9182"));
}

const char* stateGlyph(StatusIndicator::State state) {
    switch (state) {
    case StatusIndicator::State::Active: return "▸";
    case StatusIndicator::State::Waiting: return "◷";
    case StatusIndicator::State::Blocked: return "◆";
    case StatusIndicator::State::Success: return "✓";
    case StatusIndicator::State::Danger: return "!";
    case StatusIndicator::State::Disabled: return "–";
    case StatusIndicator::State::Idle: break;
    }
    return "·";
}
} // namespace

GameButton::GameButton(const QString& text, Role role, const QString& iconPath, QWidget* parent)
    : QPushButton(text, parent), role_(role) {
    setObjectName(QStringLiteral("gameButton"));
    setRole(role);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    if (!iconPath.isEmpty()) {
        const QPixmap pixmap = scaledPixmap(iconPath, 22, 22);
        if (!pixmap.isNull()) {
            setIcon(QIcon(pixmap));
            setIconSize(QSize(22, 22));
        }
    }
}

void GameButton::setRole(Role role) {
    role_ = role;
    setProperty("role", QString::fromLatin1(roleName(role)));
    style()->unpolish(this);
    style()->polish(this);
    update();
}

SectionHeader::SectionHeader(const QString& title, const QString& subtitle, QWidget* parent)
    : QWidget(parent) {
    setObjectName(QStringLiteral("sectionHeader"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    title_ = new QLabel(title, this);
    title_->setObjectName(QStringLiteral("sectionTitle"));
    title_->setFont(theme::displayFont(15));
    subtitle_ = new QLabel(subtitle, this);
    subtitle_->setObjectName(QStringLiteral("sectionSubtitle"));
    subtitle_->setWordWrap(true);
    layout->addWidget(title_);
    layout->addWidget(subtitle_);
    if (subtitle.isEmpty()) subtitle_->hide();
}

void SectionHeader::setTitle(const QString& title) { title_->setText(title); }

void SectionHeader::setSubtitle(const QString& subtitle) {
    subtitle_->setText(subtitle);
    subtitle_->setVisible(!subtitle.isEmpty());
}

HealthBar::HealthBar(Role role, QWidget* parent) : QWidget(parent), role_(role) {
    setObjectName(QStringLiteral("healthBar"));
    setRole(role);
    setMinimumHeight(18);
}

void HealthBar::setValues(int current, int maximum) {
    current_ = qMax(0, current);
    maximum_ = qMax(1, maximum);
    update();
}

void HealthBar::setRole(Role role) {
    role_ = role;
    setProperty("barRole", role == Role::Boss ? QStringLiteral("boss")
                        : role == Role::Resource ? QStringLiteral("resource")
                                                 : QStringLiteral("hero"));
    update();
}

void HealthBar::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRectF bounds = QRectF(rect()).adjusted(1, 1, -1, -1);
    painter.setPen(QPen(QColor(QStringLiteral("#3A3340")), 1));
    painter.setBrush(QColor(QStringLiteral("#24222A")));
    painter.drawRoundedRect(bounds, 4, 4);

    const double ratio = qBound(0.0, static_cast<double>(current_) / maximum_, 1.0);
    if (ratio > 0.0) {
        QLinearGradient gradient(bounds.topLeft(), bounds.topRight());
        if (role_ == Role::Boss) {
            gradient.setColorAt(0.0, QColor(QStringLiteral("#8C2332")));
            gradient.setColorAt(1.0, QColor(QStringLiteral("#C6A15B")));
        } else if (role_ == Role::Resource) {
            gradient.setColorAt(0.0, QColor(QStringLiteral("#7954A3")));
            gradient.setColorAt(1.0, QColor(QStringLiteral("#C6A15B")));
        } else {
            gradient.setColorAt(0.0, QColor(QStringLiteral("#4F9870")));
            gradient.setColorAt(1.0, QColor(QStringLiteral("#C6A15B")));
        }
        QRectF filled = bounds;
        filled.setWidth(bounds.width() * ratio);
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawRoundedRect(filled, 4, 4);
    }

    painter.setPen(QColor(QStringLiteral("#E8DFC9")));
    QFont font = theme::textFont(9);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(bounds, Qt::AlignCenter,
                     QStringLiteral("%1 / %2").arg(current_).arg(maximum_));
}

StatusIndicator::StatusIndicator(const QString& text, State state, QWidget* parent)
    : QWidget(parent), text_(text), state_(state) {
    setObjectName(QStringLiteral("statusIndicator"));
}

void StatusIndicator::setText(const QString& text) {
    if (text_ != text) {
        text_ = text;
        update();
        updateGeometry();
    }
}

void StatusIndicator::setState(State state) {
    if (state_ != state) {
        state_ = state;
        update();
    }
}

QSize StatusIndicator::sizeHint() const {
    const QFontMetrics metrics(theme::textFont(9));
    return QSize(metrics.horizontalAdvance(text_) + 34, metrics.height() + 8);
}

void StatusIndicator::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QColor color = stateColor(state_);
    const QRectF dot(4, (height() - 10) / 2.0, 10, 10);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(dot);
    painter.setPen(QColor(QStringLiteral("#E8DFC9")));
    painter.setFont(theme::textFont(9));
    painter.drawText(20, 0, width() - 20, height(), Qt::AlignVCenter,
                     QStringLiteral("%1 %2").arg(QString::fromLatin1(stateGlyph(state_)), text_));
}

StatCard::StatCard(const QString& label, const QString& value, const QString& accent, QWidget* parent)
    : QFrame(parent) {
    setObjectName(QStringLiteral("statCard"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(4);
    auto* caption = new QLabel(label.toUpper(), this);
    caption->setObjectName(QStringLiteral("statCaption"));
    value_ = new QLabel(value, this);
    value_->setObjectName(QStringLiteral("statValue"));
    value_->setFont(theme::displayFont(16));
    value_->setStyleSheet(QStringLiteral("color: %1;").arg(accent));
    layout->addWidget(caption);
    layout->addWidget(value_);
}

void StatCard::setValue(const QString& value) { value_->setText(value); }

HeroCard::HeroCard(const QString& name, const QString& heroClass, const QString& portraitPath,
                   QWidget* parent)
    : QPushButton(parent) {
    setObjectName(QStringLiteral("heroCard"));
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(4);
    portrait_ = new QLabel(this);
    portrait_->setObjectName(QStringLiteral("heroPortrait"));
    portrait_->setAlignment(Qt::AlignCenter);
    const QPixmap pixmap = scaledPixmap(portraitPath, 128, 128);
    if (!pixmap.isNull()) portrait_->setPixmap(pixmap);
    auto* title = new QLabel(name, this);
    title->setObjectName(QStringLiteral("heroName"));
    title->setFont(theme::displayFont(13));
    auto* className = new QLabel(heroClass, this);
    className->setObjectName(QStringLiteral("heroClass"));
    stats_ = new QLabel(this);
    stats_->setObjectName(QStringLiteral("heroStats"));
    stats_->setWordWrap(true);
    description_ = new QLabel(this);
    description_->setObjectName(QStringLiteral("heroDescription"));
    description_->setWordWrap(true);
    layout->addWidget(portrait_);
    layout->addWidget(title);
    layout->addWidget(className);
    layout->addWidget(stats_);
    layout->addWidget(description_);
}

void HeroCard::setStats(const QString& line) { stats_->setText(line); }

void HeroCard::setDescription(const QString& description) { description_->setText(description); }

} // namespace ui
} // namespace bs

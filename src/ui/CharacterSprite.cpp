#include "CharacterSprite.h"

#include <QObject>
#include <QTimer>
#include <QtMath>

namespace bs {
namespace {

QString sheetPath(HeroClass heroClass) {
    const char* name = "warrior";
    switch (heroClass) {
    case HeroClass::Warrior: name = "warrior"; break;
    case HeroClass::Mage: name = "mage"; break;
    case HeroClass::Archer: name = "archer"; break;
    case HeroClass::Assassin: name = "assassin"; break;
    case HeroClass::Healer: name = "healer"; break;
    }
    return QStringLiteral(":/assets/spritesheets/%1.png").arg(QString::fromLatin1(name));
}

// Orden de frames acordado con scripts/generate_assets.py.
enum FrameIndex : int {
    Idle0 = 0, Idle1 = 1,
    Move0 = 2, Move1 = 3,
    Attack0 = 4, Attack1 = 5, Attack2 = 6,
    Damage = 7, Defend = 8,
    Heal0 = 9, Heal1 = 10,
    Waiting = 11, UsingResource = 12, Defeated = 13
};
constexpr int kFrameWidth = 96;
constexpr int kFrameHeight = 112;

} // namespace

CharacterSprite::CharacterSprite(HeroClass heroClass, QGraphicsItem* parent)
    : QGraphicsPixmapItem(parent) {
    QPixmap sheet(sheetPath(heroClass));
    if (!sheet.isNull() && sheet.width() >= (Defeated + 1) * kFrameWidth) {
        for (int i = 0; i <= Defeated; ++i) {
            frames_.push_back(sheet.copy(i * kFrameWidth, 0, kFrameWidth, kFrameHeight));
        }
    } else {
        QPixmap fallback(iconForClass(heroClass));
        frames_.push_back(fallback.scaled(kFrameWidth, kFrameHeight, Qt::KeepAspectRatio,
                                          Qt::SmoothTransformation));
    }
    setPixmap(frames_.first());
    setTransformationMode(Qt::FastTransformation);
    setZValue(10);

    clock_.start();
    renderTimer_ = new QTimer();
    renderTimer_->setInterval(33);
    QObject::connect(renderTimer_, &QTimer::timeout, [this] { animate(); });
    renderTimer_->start();
}

CharacterSprite::~CharacterSprite() {
    if (renderTimer_) {
        renderTimer_->stop();
        delete renderTimer_;
    }
}

int CharacterSprite::frameIndex() const {
    const int age = static_cast<int>(clock_.elapsed() - stateStartMs_);
    switch (state_) {
    case HeroState::Idle: return (age / 420) % 2 == 0 ? Idle0 : Idle1;
    case HeroState::Moving: return (age / 170) % 2 == 0 ? Move0 : Move1;
    case HeroState::Attacking:
        return qBound(static_cast<int>(Attack0), Attack0 + age / 85,
                      static_cast<int>(Attack2));
    case HeroState::ReceivingDamage: return Damage;
    case HeroState::Defending: return Defend;
    case HeroState::Healing: return (age / 260) % 2 == 0 ? Heal0 : Heal1;
    case HeroState::WaitingResource: return Waiting;
    case HeroState::UsingResource: return UsingResource;
    case HeroState::Eliminated: return Defeated;
    }
    return Idle0;
}

void CharacterSprite::updateVisual(const HeroSnapshot& hero, int elapsedMs) {
    Q_UNUSED(elapsedMs)
    if (hero.id >= 0) {
        if (hero.x < lastLogicX_ - 0.5) facing_ = -1.0;
        else if (hero.x > lastLogicX_ + 0.5) facing_ = 1.0;
        lastLogicX_ = hero.x;
    }
    if (state_ != hero.state) {
        state_ = hero.state;
        stateStartMs_ = clock_.elapsed();
    }
    targetX_ = hero.x;
    targetY_ = hero.y - pixmap().height() + 14.0;
    if (visualX_ == 0.0 && visualY_ == 0.0) {
        visualX_ = targetX_;
        visualY_ = targetY_;
    }
}

void CharacterSprite::animate() {
    const int index = qBound(0, frameIndex(), frames_.size() - 1);
    if (index != currentFrame_) {
        currentFrame_ = index;
        setPixmap(frames_[index]);
    }

    // Interpolación visual: el motor publica snapshots, el render interpola.
    const double smoothing = state_ == HeroState::Moving ? 0.34 : 0.24;
    visualX_ += (targetX_ - visualX_) * smoothing;
    visualY_ += (targetY_ - visualY_) * smoothing;

    const double t = clock_.elapsed() / 220.0;
    double rotation = 0.0;
    double verticalOffset = qSin(t) * 1.4;
    double opacity = 1.0;
    switch (state_) {
    case HeroState::Idle: rotation = qSin(t * 0.6) * 1.2; break;
    case HeroState::Moving: rotation = qSin(t * 2.0) * 3.0; verticalOffset -= 2.0; break;
    case HeroState::Attacking: rotation = -10.0 * facing_; break;
    case HeroState::ReceivingDamage:
        opacity = ((clock_.elapsed() / 70) % 2 == 0) ? 0.55 : 1.0;
        rotation = qSin(t * 5.0) * 5.0;
        break;
    case HeroState::Defending: rotation = qSin(t * 0.5) * 0.8; break;
    case HeroState::Healing: verticalOffset -= 2.0 + qAbs(qSin(t)) * 2.0; break;
    case HeroState::WaitingResource: opacity = 0.80; break;
    case HeroState::UsingResource: rotation = qSin(t * 1.4) * 2.0; break;
    case HeroState::Eliminated: rotation = 72.0 * facing_; opacity = 0.62; break;
    }

    QTransform transform;
    transform.translate(0.0, verticalOffset);
    transform.translate(pixmap().width() / 2.0, pixmap().height() / 2.0);
    transform.rotate(rotation);
    transform.scale(facing_, 1.0);
    transform.translate(-pixmap().width() / 2.0, -pixmap().height() / 2.0);
    setTransform(transform);
    setOpacity(opacity);
    setPos(visualX_ - pixmap().width() / 2.0, visualY_ + verticalOffset);
}

} // namespace bs

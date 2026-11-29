#include "CharacterSprite.h"
#include <QTransform>
#include <QtMath>

namespace bs {

CharacterSprite::CharacterSprite(HeroClass heroClass, QGraphicsItem* parent)
    : QGraphicsPixmapItem(parent),
      basePixmap_(iconForClass(heroClass)) {
    basePixmap_ = basePixmap_.scaled(58, 74, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    setPixmap(basePixmap_);
    setTransformationMode(Qt::SmoothTransformation);
    setZValue(10);
}

void CharacterSprite::updateVisual(const HeroSnapshot& hero, int elapsedMs) {
    if (hero.id >= 0) {
        if (hero.x < lastX_ - 0.5) facing_ = -1.0;
        else if (hero.x > lastX_ + 0.5) facing_ = 1.0;
        lastX_ = hero.x;
    }
    state_ = hero.state;
    if (state_ == HeroState::ReceivingDamage) lastHitMs_ = elapsedMs;
    if (state_ == HeroState::Attacking) lastAttackMs_ = elapsedMs;
    setPos(hero.x - pixmap().width() / 2.0, hero.y - pixmap().height() + 14.0);
    animate(elapsedMs);
}

void CharacterSprite::animate(int elapsedMs) {
    const double t = elapsedMs / 220.0;
    double rotation = 0.0;
    double verticalOffset = qSin(t) * 1.8;
    double opacity = 1.0;

    switch (state_) {
    case HeroState::Idle:
        rotation = qSin(t * 0.6) * 1.5;
        break;
    case HeroState::Moving:
        rotation = qSin(t * 2.0) * 4.0;
        verticalOffset = qAbs(qSin(t * 2.0)) * -4.0;
        break;
    case HeroState::Attacking: {
        const int age = elapsedMs - lastAttackMs_;
        rotation = (age < 180) ? -18.0 * (1.0 - age / 180.0) : 0.0;
        break;
    }
    case HeroState::ReceivingDamage:
        opacity = ((elapsedMs / 70) % 2 == 0) ? 0.45 : 1.0;
        rotation = qSin(t * 5.0) * 6.0;
        break;
    case HeroState::Defending:
        rotation = qSin(t * 0.5) * 0.8;
        opacity = 0.85;
        break;
    case HeroState::Healing:
        verticalOffset = -3.0 - qAbs(qSin(t)) * 3.0;
        opacity = 0.80 + 0.20 * qAbs(qSin(t));
        break;
    case HeroState::WaitingResource:
        opacity = 0.55 + 0.35 * qAbs(qSin(t * 0.8));
        break;
    case HeroState::UsingResource:
        rotation = qSin(t * 1.4) * 3.0;
        break;
    case HeroState::Eliminated:
        rotation = 82.0 * facing_;
        opacity = 0.32;
        break;
    }

    QTransform transform;
    transform.translate(0.0, verticalOffset);
    transform.translate(pixmap().width() / 2.0, pixmap().height() / 2.0);
    transform.rotate(rotation);
    transform.scale(facing_, 1.0);
    transform.translate(-pixmap().width() / 2.0, -pixmap().height() / 2.0);
    setTransform(transform);
    setOpacity(opacity);
}

} // namespace bs

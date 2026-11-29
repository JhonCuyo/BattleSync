#pragma once
#include "Types.h"
#include <QGraphicsPixmapItem>
#include <QPixmap>

namespace bs {

// Sprite con animaciones programáticas: respiración (idle), inclinación al
// atacar, parpadeo al recibir daño, pulso al curar y desvanecimiento al caer.
class CharacterSprite : public QGraphicsPixmapItem {
public:
    explicit CharacterSprite(HeroClass heroClass, QGraphicsItem* parent = nullptr);

    void updateVisual(const HeroSnapshot& hero, int elapsedMs);
    void animate(int elapsedMs);

private:
    QPixmap basePixmap_;
    HeroState state_ = HeroState::Idle;
    int lastHitMs_ = -1;
    int lastAttackMs_ = -1;
    double facing_ = 1.0;
    double lastX_ = 0.0;
};

} // namespace bs

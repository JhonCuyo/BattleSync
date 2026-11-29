#pragma once
#include "Types.h"
#include <QElapsedTimer>
#include <QGraphicsPixmapItem>
#include <QPixmap>
#include <QVector>

class QTimer;

namespace bs {

// Sprite con spritesheet por estados y reloj de renderizado independiente
// del reloj de simulación. La posición lógica del motor sigue siendo la fuente
// de verdad; aquí solo se interpola la posición visual.
class CharacterSprite : public QGraphicsPixmapItem {
public:
    explicit CharacterSprite(HeroClass heroClass, QGraphicsItem* parent = nullptr);
    ~CharacterSprite() override;

    void updateVisual(const HeroSnapshot& hero, int elapsedMs);
    void animate();

private:
    int frameIndex() const;

    QVector<QPixmap> frames_;
    int currentFrame_ = -1;
    HeroState state_ = HeroState::Idle;
    double facing_ = 1.0;
    double lastLogicX_ = 0.0;
    double targetX_ = 0.0;
    double targetY_ = 0.0;
    double visualX_ = 0.0;
    double visualY_ = 0.0;
    qint64 stateStartMs_ = 0;
    QElapsedTimer clock_;
    QTimer* renderTimer_ = nullptr;
};

} // namespace bs

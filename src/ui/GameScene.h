#pragma once
#include "GameEvent.h"
#include "Types.h"
#include "CharacterSprite.h"
#include <QGraphicsScene>
#include <QHash>
#include <QVector>

class QGraphicsPixmapItem;
class QGraphicsTextItem;

namespace bs {

// Escenario QGraphicsScene: fondo, jefe, héroes, recursos compartidos,
// proyectiles, indicadores de daño y efectos de habilidades.
class GameScene : public QGraphicsScene {
    Q_OBJECT
public:
    explicit GameScene(QObject* parent = nullptr);

    void updateSnapshot(const GameSnapshot& snapshot);
    void applyEvents(const QVector<GameEvent>& events, const GameSnapshot& snapshot);
    void setVisualEffects(bool enabled) { visualEffects_ = enabled; }

private:
    void ensureHeroes(const GameSnapshot& snapshot);
    void showFloatingText(double x, double y, const QString& text, const QColor& color);
    void showEffect(double x, double y, const QString& resource, double scale = 1.0);

    QHash<int, CharacterSprite*> heroSprites_;
    QGraphicsPixmapItem* bossSprite_ = nullptr;
    QGraphicsPixmapItem* potionItem_ = nullptr;
    QGraphicsPixmapItem* stationItem_ = nullptr;
    QGraphicsPixmapItem* chestItem_ = nullptr;
    QGraphicsTextItem* potionLabel_ = nullptr;
    QGraphicsTextItem* stationLabel_ = nullptr;
    int lastEffectMs_ = 0;
    bool visualEffects_ = true;
};

} // namespace bs

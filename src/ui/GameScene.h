#pragma once
#include "GameEvent.h"
#include "Types.h"
#include "CharacterSprite.h"
#include <QGraphicsScene>
#include <QHash>
#include <QPixmap>
#include <QVector>

class QGraphicsEllipseItem;
class QGraphicsPixmapItem;
class QGraphicsTextItem;

namespace bs {

class GameScene : public QGraphicsScene {
    Q_OBJECT
public:
    explicit GameScene(QObject* parent = nullptr);

    void updateSnapshot(const GameSnapshot& snapshot);
    void applyEvents(const QVector<GameEvent>& events, const GameSnapshot& snapshot);
    void setVisualEffects(bool enabled) { visualEffects_ = enabled; }

private:
    void ensureHeroes(const GameSnapshot& snapshot);
    void updateBossPhase(BossPhase phase, int elapsedMs);
    void showFloatingText(double x, double y, const QString& text, const QColor& color);
    void showEffect(double x, double y, const QString& resource, double scale = 1.0);
    QPixmap cachedPixmap(const QString& resource, int width, int height);

    QHash<int, CharacterSprite*> heroSprites_;
    QHash<QString, QPixmap> pixmapCache_;
    QGraphicsPixmapItem* bossSprite_ = nullptr;
    QGraphicsEllipseItem* bossAura_ = nullptr;
    QGraphicsPixmapItem* potionItem_ = nullptr;
    QGraphicsPixmapItem* stationItem_ = nullptr;
    QGraphicsPixmapItem* chestItem_ = nullptr;
    QGraphicsTextItem* potionLabel_ = nullptr;
    QGraphicsTextItem* stationLabel_ = nullptr;
    BossPhase currentBossPhase_ = BossPhase::Guardian;
    int activeEffects_ = 0;
    bool visualEffects_ = true;
};

} // namespace bs

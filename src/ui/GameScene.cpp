#include "GameScene.h"
#include <QGraphicsPixmapItem>
#include <QGraphicsTextItem>
#include <QPixmap>
#include <QTimer>
#include <QFont>
#include <QtMath>

namespace bs {

GameScene::GameScene(QObject* parent) : QGraphicsScene(0, 0, 960, 540, parent) {
    setBackgroundBrush(QColor(QStringLiteral("#080509")));
    auto* background = new QGraphicsPixmapItem(QPixmap(QStringLiteral(":/assets/backgrounds/arena.svg"))
                                                   .scaled(960, 540, Qt::IgnoreAspectRatio,
                                                           Qt::SmoothTransformation));
    background->setZValue(-100);
    addItem(background);

    QPixmap boss = QPixmap(QStringLiteral(":/assets/bosses/guardian.svg"))
                       .scaled(190, 210, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    bossSprite_ = addPixmap(boss);
    bossSprite_->setPos(480 - bossSprite_->pixmap().width() / 2.0, 20);
    bossSprite_->setZValue(5);

    stationItem_ = addPixmap(QPixmap(QStringLiteral(":/assets/icons/healing_station.svg"))
                                 .scaled(74, 74, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    stationItem_->setPos(52, 370);
    stationItem_->setZValue(3);

    potionItem_ = addPixmap(QPixmap(QStringLiteral(":/assets/icons/potion.svg"))
                                .scaled(52, 52, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    potionItem_->setPos(848, 350);
    potionItem_->setZValue(3);

    chestItem_ = addPixmap(QPixmap(QStringLiteral(":/assets/icons/chest.svg"))
                               .scaled(74, 74, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    chestItem_->setPos(842, 425);
    chestItem_->setZValue(3);
    chestItem_->setVisible(false);

    QFont font(QStringLiteral("Consolas"), 12, QFont::Bold);
    potionLabel_ = addText(QStringLiteral("×5"), font);
    potionLabel_->setDefaultTextColor(QColor(QStringLiteral("#e6c675")));
    potionLabel_->setPos(890, 400);
    potionLabel_->setZValue(6);

    stationLabel_ = addText(QStringLiteral("0/2"), font);
    stationLabel_->setDefaultTextColor(QColor(QStringLiteral("#9ad6a2")));
    stationLabel_->setPos(66, 444);
    stationLabel_->setZValue(6);
}

void GameScene::ensureHeroes(const GameSnapshot& snapshot) {
    for (const auto& hero : snapshot.heroes) {
        if (!heroSprites_.contains(hero.id)) {
            auto* sprite = new CharacterSprite(hero.heroClass);
            heroSprites_.insert(hero.id, sprite);
            addItem(sprite);
        }
    }
}

void GameScene::updateSnapshot(const GameSnapshot& snapshot) {
    ensureHeroes(snapshot);
    for (const auto& hero : snapshot.heroes) {
        if (auto* sprite = heroSprites_.value(hero.id, nullptr)) {
            sprite->updateVisual(hero, snapshot.elapsedMs);
        }
    }
    if (bossSprite_) {
        const double scale = snapshot.boss.phase == BossPhase::Guardian ? 1.0
                           : snapshot.boss.phase == BossPhase::Fury ? 1.06 : 1.12;
        const double pulse = (snapshot.boss.phase == BossPhase::Abyss)
                           ? 1.0 + 0.02 * qSin(snapshot.elapsedMs / 90.0) : 1.0;
        bossSprite_->setScale(scale * pulse);
        bossSprite_->setOpacity(snapshot.boss.phase == BossPhase::Defeated ? 0.25 : 1.0);
    }
    potionLabel_->setPlainText(QStringLiteral("×%1").arg(snapshot.resources.potionsAvailable));
    stationLabel_->setPlainText(QStringLiteral("%1/%2 (+%3 esperando)")
                                    .arg(snapshot.resources.stationOccupied)
                                    .arg(snapshot.resources.stationCapacity)
                                    .arg(snapshot.resources.stationWaiting));
    chestItem_->setVisible(snapshot.resources.chestOpen);
}

void GameScene::showFloatingText(double x, double y, const QString& text, const QColor& color) {
    if (!visualEffects_) return;
    QFont font(QStringLiteral("Consolas"), 15, QFont::Bold);
    auto* item = addText(text, font);
    item->setDefaultTextColor(color);
    item->setPos(x, y);
    item->setZValue(100);
    QTimer::singleShot(750, this, [this, item] { delete item; });
}

void GameScene::showEffect(double x, double y, const QString& resource, double scale) {
    if (!visualEffects_) return;
    QPixmap pixmap(resource);
    auto* item = addPixmap(pixmap.scaled(static_cast<int>(52 * scale),
                                         static_cast<int>(52 * scale),
                                         Qt::KeepAspectRatio, Qt::SmoothTransformation));
    item->setPos(x, y);
    item->setZValue(90);
    item->setOpacity(0.85);
    QTimer::singleShot(420, this, [this, item] { delete item; });
}

void GameScene::applyEvents(const QVector<GameEvent>& events, const GameSnapshot& snapshot) {
    for (const auto& event : events) {
        const bool fromBoss = event.actorId == 5;
        double x = fromBoss ? 440.0 : 480.0;
        double y = fromBoss ? 180.0 : 220.0;

        if (!fromBoss && event.actorId >= 0
            && static_cast<std::size_t>(event.actorId) < snapshot.heroes.size()) {
            x = snapshot.heroes[static_cast<std::size_t>(event.actorId)].x;
            y = snapshot.heroes[static_cast<std::size_t>(event.actorId)].y - 60.0;
        }
        if (event.targetId >= 0
            && static_cast<std::size_t>(event.targetId) < snapshot.heroes.size()) {
            x = snapshot.heroes[static_cast<std::size_t>(event.targetId)].x;
            y = snapshot.heroes[static_cast<std::size_t>(event.targetId)].y - 60.0;
        }

        switch (event.type) {
        case EventType::Attack:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/slash.svg"));
            if (fromBoss && event.value > 0)
                showFloatingText(x, y - 16, QStringLiteral("−%1").arg(event.value),
                                 QColor(QStringLiteral("#ff6a6a")));
            break;
        case EventType::Critical:
        case EventType::Special:
            showEffect(x - 40, y - 40, QStringLiteral(":/assets/effects/magic.svg"), 1.6);
            showFloatingText(x, y - 18, QStringLiteral("−%1").arg(event.value),
                             QColor(QStringLiteral("#e6c675")));
            break;
        case EventType::Damage:
            showEffect(410, 70, QStringLiteral(":/assets/effects/ember.svg"), 1.2);
            showFloatingText(x + 170, y - 140, QStringLiteral("−%1").arg(event.value),
                             QColor(QStringLiteral("#ff9b7a")));
            break;
        case EventType::Projectile:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/projectile.svg"), 1.4);
            break;
        case EventType::Heal:
        case EventType::Potion:
        case EventType::Station:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/heal.svg"), 1.3);
            showFloatingText(x, y - 16, QStringLiteral("+%1").arg(event.value),
                             QColor(QStringLiteral("#9ad6a2")));
            break;
        case EventType::Reward:
            showEffect(842, 425, QStringLiteral(":/assets/icons/chest.svg"), 1.4);
            showFloatingText(760, 400, QStringLiteral("RECOMPENSA"),
                             QColor(QStringLiteral("#e6c675")));
            break;
        case EventType::Phase:
            showEffect(400, 60, QStringLiteral(":/assets/effects/ring.svg"), 2.2);
            showFloatingText(355, 110, snapshot.boss.phase == BossPhase::Fury
                                 ? QStringLiteral("FASE II · FURY") : QStringLiteral("FASE III · ABYSS"),
                             QColor(QStringLiteral("#ff5b63")));
            break;
        case EventType::HeroDown:
            showFloatingText(x, y - 26, QStringLiteral("CAÍDO"),
                             QColor(QStringLiteral("#b9868b")));
            break;
        case EventType::Telegraph:
            showEffect(400, 90, QStringLiteral(":/assets/effects/ring.svg"), 2.4);
            showFloatingText(340, 120, event.text, QColor(QStringLiteral("#ff5b63")));
            break;
        case EventType::Hint:
            showFloatingText(x, y - 30, event.text, QColor(QStringLiteral("#e6c675")));
            break;
        case EventType::Victory:
            showFloatingText(320, 250, QStringLiteral("¡VICTORIA!"),
                             QColor(QStringLiteral("#e6c675")));
            break;
        default:
            break;
        }
    }
}

} // namespace bs

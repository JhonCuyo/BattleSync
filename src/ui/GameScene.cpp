#include "GameScene.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QGraphicsEllipseItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsTextItem>
#include <QPen>
#include <QTimer>
#include <QtMath>

namespace bs {
namespace {

QString bossAsset(BossPhase phase) {
    switch (phase) {
    case BossPhase::Fury: return QStringLiteral(":/assets/bosses/guardian_phase2.svg");
    case BossPhase::Abyss: return QStringLiteral(":/assets/bosses/guardian_phase3.svg");
    case BossPhase::Guardian:
    case BossPhase::Defeated: break;
    }
    return QStringLiteral(":/assets/bosses/guardian.svg");
}

QString effectForClass(HeroClass heroClass, EventType type) {
    const bool special = type == EventType::Special || type == EventType::Critical;
    switch (heroClass) {
    case HeroClass::Mage: return special ? QStringLiteral("critical.svg")
                                         : QStringLiteral("magic.svg");
    case HeroClass::Archer: return QStringLiteral("arrow.svg");
    case HeroClass::Assassin: return QStringLiteral("slash.svg");
    case HeroClass::Healer: return QStringLiteral("heal.svg");
    case HeroClass::Warrior: break;
    }
    return special ? QStringLiteral("slash.svg") : QStringLiteral("slash.svg");
}

} // namespace

GameScene::GameScene(QObject* parent) : QGraphicsScene(0, 0, 960, 540, parent) {
    setBackgroundBrush(QColor(QStringLiteral("#08080A")));

    auto* background = new QGraphicsPixmapItem(
        cachedPixmap(QStringLiteral(":/assets/backgrounds/arena.svg"), 960, 540));
    background->setZValue(-100);
    addItem(background);

    bossAura_ = addEllipse(QRectF(350, 20, 260, 260),
                           QPen(QColor(QStringLiteral("#8C2332")), 3, Qt::DashLine),
                           QBrush(QColor(140, 35, 50, 26)));
    bossAura_->setZValue(4);
    bossAura_->hide();

    bossSprite_ = addPixmap(cachedPixmap(bossAsset(BossPhase::Guardian), 210, 232));
    bossSprite_->setPos(480 - bossSprite_->pixmap().width() / 2.0, 16);
    bossSprite_->setZValue(5);

    stationItem_ = addPixmap(cachedPixmap(QStringLiteral(":/assets/icons/healing_station.svg"), 74, 74));
    stationItem_->setPos(52, 370);
    stationItem_->setZValue(3);

    potionItem_ = addPixmap(cachedPixmap(QStringLiteral(":/assets/icons/potion.svg"), 52, 52));
    potionItem_->setPos(848, 350);
    potionItem_->setZValue(3);

    chestItem_ = addPixmap(cachedPixmap(QStringLiteral(":/assets/icons/chest.svg"), 74, 74));
    chestItem_->setPos(842, 425);
    chestItem_->setZValue(3);
    chestItem_->hide();

    QFont font(QStringLiteral("Consolas"), 12, QFont::Bold);
    potionLabel_ = addText(QStringLiteral("×5"), font);
    potionLabel_->setDefaultTextColor(QColor(QStringLiteral("#C6A15B")));
    potionLabel_->setPos(890, 400);
    potionLabel_->setZValue(6);

    stationLabel_ = addText(QStringLiteral("0/2"), font);
    stationLabel_->setDefaultTextColor(QColor(QStringLiteral("#7FC49B")));
    stationLabel_->setPos(66, 444);
    stationLabel_->setZValue(6);
}

QPixmap GameScene::cachedPixmap(const QString& resource, int width, int height) {
    const QString key = QStringLiteral("%1|%2x%3").arg(resource).arg(width).arg(height);
    auto it = pixmapCache_.constFind(key);
    if (it != pixmapCache_.constEnd()) return it.value();
    QPixmap pixmap(resource);
    if (!pixmap.isNull()) {
        pixmap = pixmap.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    pixmapCache_.insert(key, pixmap);
    return pixmap;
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

void GameScene::updateBossPhase(BossPhase phase, int elapsedMs) {
    if (phase != currentBossPhase_) {
        currentBossPhase_ = phase;
        const QString asset = bossAsset(phase);
        if (bossSprite_) bossSprite_->setPixmap(cachedPixmap(asset, 210, 232));
        if (!bossAura_) return;
        switch (phase) {
        case BossPhase::Fury:
            bossAura_->setPen(QPen(QColor(QStringLiteral("#C23346")), 3, Qt::DashLine));
            bossAura_->setBrush(QBrush(QColor(194, 51, 70, 30)));
            bossAura_->show();
            break;
        case BossPhase::Abyss:
            bossAura_->setPen(QPen(QColor(QStringLiteral("#7954A3")), 4, Qt::SolidLine));
            bossAura_->setBrush(QBrush(QColor(121, 84, 163, 42)));
            bossAura_->show();
            break;
        default:
            bossAura_->hide();
            break;
        }
    }
    if (!bossSprite_) return;
    const double scale = phase == BossPhase::Fury ? 1.05 : phase == BossPhase::Abyss ? 1.10 : 1.0;
    const double pulse = phase == BossPhase::Abyss ? 1.0 + 0.02 * qSin(elapsedMs / 90.0) : 1.0;
    bossSprite_->setScale(scale * pulse);
    bossSprite_->setOpacity(phase == BossPhase::Defeated ? 0.22 : 1.0);
    if (bossAura_ && bossAura_->isVisible()) {
        const double auraPulse = 1.0 + 0.03 * qSin(elapsedMs / 120.0);
        bossAura_->setScale(auraPulse);
    }
}

void GameScene::updateSnapshot(const GameSnapshot& snapshot) {
    ensureHeroes(snapshot);
    for (const auto& hero : snapshot.heroes) {
        if (auto* sprite = heroSprites_.value(hero.id, nullptr)) {
            sprite->updateVisual(hero, snapshot.elapsedMs);
        }
    }
    updateBossPhase(snapshot.boss.phase, snapshot.elapsedMs);

    potionLabel_->setPlainText(QStringLiteral("×%1").arg(snapshot.resources.potionsAvailable));
    stationLabel_->setPlainText(QStringLiteral("%1/%2 · +%3")
                                    .arg(snapshot.resources.stationOccupied)
                                    .arg(snapshot.resources.stationCapacity)
                                    .arg(snapshot.resources.stationWaiting));
    const bool chestOpen = snapshot.resources.chestOpen;
    if (chestOpen && !chestItem_->isVisible() && visualEffects_ && activeEffects_ < 24) {
        showEffect(842, 425, QStringLiteral(":/assets/effects/resource.svg"), 1.6);
    }
    chestItem_->setVisible(chestOpen);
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
    if (!visualEffects_ || activeEffects_ >= 24) return;
    ++activeEffects_;
    auto* item = addPixmap(cachedPixmap(resource, 64, 64)
                               .scaled(static_cast<int>(52 * scale), static_cast<int>(52 * scale),
                                       Qt::KeepAspectRatio, Qt::SmoothTransformation));
    item->setPos(x, y);
    item->setZValue(90);
    item->setOpacity(0.88);
    QTimer::singleShot(420, this, [this, item] {
        delete item;
        --activeEffects_;
    });
}

void GameScene::applyEvents(const QVector<GameEvent>& events, const GameSnapshot& snapshot) {
    for (const auto& event : events) {
        const bool fromBoss = event.actorId == 5;
        double x = fromBoss ? 440.0 : 480.0;
        double y = fromBoss ? 180.0 : 220.0;
        HeroClass actorClass = HeroClass::Warrior;

        if (!fromBoss && event.actorId >= 0
            && static_cast<std::size_t>(event.actorId) < snapshot.heroes.size()) {
            const auto& hero = snapshot.heroes[static_cast<std::size_t>(event.actorId)];
            actorClass = hero.heroClass;
            x = hero.x;
            y = hero.y - 60.0;
        }
        if (event.targetId >= 0
            && static_cast<std::size_t>(event.targetId) < snapshot.heroes.size()) {
            x = snapshot.heroes[static_cast<std::size_t>(event.targetId)].x;
            y = snapshot.heroes[static_cast<std::size_t>(event.targetId)].y - 60.0;
        }

        switch (event.type) {
        case EventType::Attack:
            showEffect(x - 26, y - 26,
                       QStringLiteral(":/assets/effects/%1").arg(effectForClass(actorClass, event.type)));
            if (fromBoss && event.value > 0)
                showFloatingText(x, y - 16, QStringLiteral("−%1").arg(event.value),
                                 QColor(QStringLiteral("#D96270")));
            break;
        case EventType::Critical:
        case EventType::Special:
            showEffect(x - 40, y - 40,
                       QStringLiteral(":/assets/effects/%1").arg(effectForClass(actorClass, event.type)),
                       1.6);
            if (event.value > 0)
                showFloatingText(x, y - 18, QStringLiteral("−%1").arg(event.value),
                                 QColor(QStringLiteral("#C6A15B")));
            break;
        case EventType::Damage:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/critical.svg"), 1.3);
            if (event.value > 0)
                showFloatingText(x, y - 16, QStringLiteral("−%1").arg(event.value),
                                 QColor(QStringLiteral("#D96270")));
            break;
        case EventType::Projectile:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/projectile.svg"), 1.4);
            break;
        case EventType::Heal:
        case EventType::Potion:
        case EventType::Station:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/heal.svg"), 1.3);
            if (event.value > 0)
                showFloatingText(x, y - 16, QStringLiteral("+%1").arg(event.value),
                                 QColor(QStringLiteral("#7FC49B")));
            break;
        case EventType::Reward:
            showEffect(842, 425, QStringLiteral(":/assets/effects/resource.svg"), 1.4);
            showFloatingText(760, 400, QStringLiteral("RECOMPENSA"),
                             QColor(QStringLiteral("#C6A15B")));
            break;
        case EventType::Phase:
            showEffect(400, 60, QStringLiteral(":/assets/effects/phase.svg"), 2.2);
            showFloatingText(355, 110, bossPhaseName(snapshot.boss.phase).toUpper(),
                             QColor(QStringLiteral("#C6A15B")));
            break;
        case EventType::HeroDown:
            showEffect(x - 26, y - 26, QStringLiteral(":/assets/effects/danger.svg"), 1.2);
            showFloatingText(x, y - 26, QStringLiteral("CAÍDO"),
                             QColor(QStringLiteral("#D96270")));
            break;
        case EventType::Telegraph:
            showEffect(400, 90, QStringLiteral(":/assets/effects/danger.svg"), 2.4);
            showFloatingText(340, 120, event.text, QColor(QStringLiteral("#D96270")));
            break;
        case EventType::Hint:
            showFloatingText(x, y - 30, event.text, QColor(QStringLiteral("#C6A15B")));
            break;
        case EventType::Victory:
            showFloatingText(320, 250, QStringLiteral("¡VICTORIA!"),
                             QColor(QStringLiteral("#C6A15B")));
            break;
        default:
            break;
        }
    }
}

} // namespace bs

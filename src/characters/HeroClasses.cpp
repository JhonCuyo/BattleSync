#include "HeroClasses.h"
#include "BattleContext.h"
#include "EventDispatcher.h"
#include "GameEvent.h"
#include <algorithm>
#include <cmath>

namespace bs {

namespace {
constexpr double kArenaCenterX = 480.0;
constexpr double kArenaCenterY = 150.0;

void stepTowards(Character& hero, BattleContext& ctx, double maxRange) {
    const double dx = kArenaCenterX - hero.x();
    const double dy = kArenaCenterY + 60.0 - hero.y();
    const double distance = std::hypot(dx, dy);
    if (distance > maxRange) {
        const double scale = 18.0 / std::max(1.0, distance);
        hero.moveBy(dx * scale, dy * scale);
        ctx.setOperation(hero.id(), QStringLiteral("Acercándose al jefe"));
    }
}

void publishSimple(Character& hero, BattleContext& ctx, EventType type, const QString& text) {
    GameEvent event;
    event.type = type;
    event.actorId = hero.id();
    event.elapsedMs = ctx.elapsedMs();
    event.text = text;
    event.mechanism = QStringLiteral("Operación atómica");
    ctx.events().publish(std::move(event));
}
} // namespace

Warrior::Warrior(int id, double x, double y)
    : Character(id, HeroClass::Warrior, QStringLiteral("Guerrero"), 180, 25, 900, x, y, 1) {}

void Warrior::think(BattleContext& ctx) {
    if (!isAlive()) return;
    if (recoverWithPotion(ctx) || useHealingStation(ctx)) return;

    if (hp() < maxHp() * 0.5 && ctx.random01() < 0.25) {
        setDefending(true);
        setState(HeroState::Defending);
        ctx.setOperation(id(), QStringLiteral("Defensa con escudo"));
        publishSimple(*this, ctx, EventType::Synchronization,
                      QStringLiteral("%1 se defiende (-53 % daño)").arg(name()));
        ctx.waitTick(std::chrono::milliseconds(700));
        setDefending(false);
        return;
    }

    stepTowards(*this, ctx, 145.0);
    attackBoss(ctx, true);
    ctx.waitTick(std::chrono::milliseconds(attackIntervalMs()));
}

Mage::Mage(int id, double x, double y)
    : Character(id, HeroClass::Mage, QStringLiteral("Mago"), 100, 40, 1250, x, y, 1) {}

void Mage::think(BattleContext& ctx) {
    if (!isAlive()) return;
    if (recoverWithPotion(ctx) || useHealingStation(ctx)) return;
    stepTowards(*this, ctx, 520.0);
    ctx.setOperation(id(), QStringLiteral("Canalizando magia arcana"));
    if (!attackBoss(ctx, true)) ctx.waitTick(std::chrono::milliseconds(240));
    else ctx.waitTick(std::chrono::milliseconds(attackIntervalMs()));
}

Archer::Archer(int id, double x, double y)
    : Character(id, HeroClass::Archer, QStringLiteral("Arquero"), 120, 30, 850, x, y, 1) {}

void Archer::think(BattleContext& ctx) {
    if (!isAlive()) return;
    if (recoverWithPotion(ctx) || useHealingStation(ctx)) return;
    stepTowards(*this, ctx, 620.0);
    ctx.setOperation(id(), QStringLiteral("Apuntando con el arco"));
    const bool special = specialReady(ctx) && ctx.random01() < 0.30;
    if (special) {
        publishSimple(*this, ctx, EventType::Special,
                      QStringLiteral("%1: disparo múltiple (3 flechas)").arg(name()));
    }
    if (!attackBoss(ctx, special)) ctx.waitTick(std::chrono::milliseconds(200));
    else ctx.waitTick(std::chrono::milliseconds(attackIntervalMs()));
}

Assassin::Assassin(int id, double x, double y)
    : Character(id, HeroClass::Assassin, QStringLiteral("Asesino"), 110, 20, 480, x, y, 1) {}

void Assassin::think(BattleContext& ctx) {
    if (!isAlive()) return;
    if (recoverWithPotion(ctx) || useHealingStation(ctx)) return;
    stepTowards(*this, ctx, 135.0);
    ctx.setOperation(id(), QStringLiteral("Moviéndose en sigilo"));
    if (specialReady(ctx) && ctx.random01() < 0.24) {
        publishSimple(*this, ctx, EventType::Special,
                      QStringLiteral("%1: ataque doble (esquiva pasiva 30 %)").arg(name()));
    }
    if (!attackBoss(ctx, true)) ctx.waitTick(std::chrono::milliseconds(160));
    else ctx.waitTick(std::chrono::milliseconds(attackIntervalMs()));
}

Healer::Healer(int id, double x, double y)
    : Character(id, HeroClass::Healer, QStringLiteral("Sanador"), 130, 15, 1100, x, y, 1) {}

void Healer::think(BattleContext& ctx) {
    if (!isAlive()) return;
    if (hp() < maxHp() * 0.35 && recoverWithPotion(ctx)) return;

    const int weak = ctx.weakestAlly(id());
    if (weak >= 0 && specialReady(ctx) && ctx.random01() < 0.55) {
        setState(HeroState::Healing);
        ctx.setOperation(id(), QStringLiteral("Curación grupal"));
        for (int i = 0; i < 5; ++i) {
            const int before = ctx.heroHp(i);
            if (ctx.healAlly(id(), i, 28)) noteHealing(ctx.heroHp(i) - before);
        }
        armSpecial(ctx);
        publishSimple(*this, ctx, EventType::Heal,
                      QStringLiteral("%1: curación grupal (+28 HP a cada aliado)").arg(name()));
        ctx.waitTick(std::chrono::milliseconds(500));
        return;
    }

    if (weak >= 0 && ctx.random01() < 0.70) {
        setState(HeroState::Healing);
        ctx.setOperation(id(), QStringLiteral("Asistiendo a aliado"));
        const int before = ctx.heroHp(weak);
        if (ctx.healAlly(id(), weak, 20)) {
            noteHealing(ctx.heroHp(weak) - before);
            publishSimple(*this, ctx, EventType::Heal,
                          QStringLiteral("%1 cura a un aliado (+20 HP)").arg(name()));
        }
        ctx.waitTick(std::chrono::milliseconds(420));
        return;
    }

    if (useHealingStation(ctx)) return;
    stepTowards(*this, ctx, 480.0);
    if (!attackBoss(ctx, false)) ctx.waitTick(std::chrono::milliseconds(220));
    else ctx.waitTick(std::chrono::milliseconds(attackIntervalMs()));
}

std::vector<std::shared_ptr<Character>> createHeroes(int potionsPerHero) {
    std::vector<std::shared_ptr<Character>> heroes;
    heroes.reserve(5);
    heroes.push_back(std::make_shared<Warrior>(0, 285.0, 400.0));
    heroes.push_back(std::make_shared<Mage>(1, 385.0, 455.0));
    heroes.push_back(std::make_shared<Archer>(2, 480.0, 470.0));
    heroes.push_back(std::make_shared<Assassin>(3, 575.0, 455.0));
    heroes.push_back(std::make_shared<Healer>(4, 675.0, 400.0));
    for (auto& hero : heroes) {
        for (int i = 0; i < potionsPerHero; ++i) hero->addPotion();
    }
    return heroes;
}

} // namespace bs

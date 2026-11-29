#include "Character.h"
#include "BattleContext.h"
#include "DamageCalculator.h"
#include "EventDispatcher.h"
#include "GameEvent.h"
#include <algorithm>
#include <cmath>

namespace bs {

Character::Character(int id, HeroClass heroClass, QString name, int maxHp, int damage,
                     int attackIntervalMs, double x, double y, int potions)
    : id_(id), heroClass_(heroClass), name_(std::move(name)), maxHp_(maxHp),
      damage_(damage), attackIntervalMs_(attackIntervalMs), hp_(maxHp),
      x_(x), y_(y), potions_(potions) {}

int Character::hp() const {
    std::lock_guard lock(stateMutex_);
    return hp_;
}

HeroState Character::state() const {
    std::lock_guard lock(stateMutex_);
    return state_;
}

double Character::x() const {
    std::lock_guard lock(stateMutex_);
    return x_;
}

double Character::y() const {
    std::lock_guard lock(stateMutex_);
    return y_;
}

HeroSnapshot Character::snapshot(int elapsedMs, bool manual) const {
    HeroSnapshot s;
    std::lock_guard lock(stateMutex_);
    s.id = id_;
    s.heroClass = heroClass_;
    s.name = name_;
    s.hp = hp_;
    s.maxHp = maxHp_;
    s.damage = damage_;
    s.state = state_;
    s.x = x_;
    s.y = y_;
    s.potions = potions_.load(std::memory_order_relaxed);
    s.cooldownMs = static_cast<int>(std::max<long long>(
        0, specialReadyAtMs_.load(std::memory_order_relaxed) - elapsedMs));
    s.damageDealt = damageDealt_.load(std::memory_order_relaxed);
    s.damageTaken = damageTaken_.load(std::memory_order_relaxed);
    s.healingDone = healingDone_.load(std::memory_order_relaxed);
    s.attacks = attacks_.load(std::memory_order_relaxed);
    s.specials = specials_.load(std::memory_order_relaxed);
    s.potionsUsed = potionsUsed_.load(std::memory_order_relaxed);
    s.rewards = rewards_.load(std::memory_order_relaxed);
    s.manualControlled = manual;
    for (auto id : inventory_.items()) s.inventory.push_back(static_cast<int>(id));
    return s;
}

bool Character::takeDamage(int amount) {
    std::lock_guard lock(stateMutex_);
    if (hp_ <= 0 || amount <= 0) return false;
    const int applied = std::min(hp_, amount);
    hp_ -= applied;
    damageTaken_.fetch_add(applied, std::memory_order_relaxed);
    state_ = hp_ == 0 ? HeroState::Eliminated : HeroState::ReceivingDamage;
    return true;
}

bool Character::heal(int amount) { return healDetailed(amount).accepted; }

HealResult Character::healDetailed(int amount) {
    HealResult result;
    result.requested = std::max(0, amount);
    std::lock_guard lock(stateMutex_);
    if (hp_ <= 0 || result.requested <= 0 || hp_ >= maxHp_) {
        result.rejected = true;
        return result;
    }
    const int missing = maxHp_ - hp_;
    result.applied = std::min(result.requested, missing);
    hp_ += result.applied;
    healingDone_.fetch_add(result.applied, std::memory_order_relaxed);
    state_ = HeroState::Healing;
    result.accepted = result.applied == result.requested;
    return result;
}

void Character::setState(HeroState newState) {
    std::lock_guard lock(stateMutex_);
    if (hp_ > 0) state_ = newState;
}

void Character::moveBy(double dx, double dy) {
    std::lock_guard lock(stateMutex_);
    if (hp_ <= 0) return;
    x_ = std::clamp(x_ + dx, 40.0, 920.0);
    y_ = std::clamp(y_ + dy, 250.0, 510.0);
    state_ = HeroState::Moving;
}

bool Character::consumePotion() {
    int expected = potions_.load(std::memory_order_relaxed);
    while (expected > 0) {
        if (potions_.compare_exchange_weak(expected, expected - 1,
                                           std::memory_order_relaxed)) {
            potionsUsed_.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

void Character::publish(BattleContext& ctx, EventType type, int value,
                        const QString& text, const QString& mechanism) const {
    GameEvent event;
    event.type = type;
    event.actorId = id_;
    event.targetId = -1;
    event.value = value;
    event.elapsedMs = ctx.elapsedMs();
    event.text = text;
    event.mechanism = mechanism;
    ctx.events().publish(std::move(event));
}

bool Character::specialReady(const BattleContext& ctx) const {
    return ctx.elapsedMs() >= specialReadyAtMs_.load(std::memory_order_relaxed);
}

void Character::armSpecial(const BattleContext& ctx) {
    specialReadyAtMs_.store(ctx.elapsedMs() + DamageCalculator::specialCooldown(heroClass_),
                            std::memory_order_relaxed);
}

bool Character::recoverWithPotion(BattleContext& ctx) {
    if (hp() <= 0 || potions_.load(std::memory_order_relaxed) <= 0) return false;
    if (static_cast<double>(hp()) / maxHp_ > 0.42) return false;

    setState(HeroState::WaitingResource);
    ctx.setResource(id_, QStringLiteral("Poción (mútex)"));
    const int applied = ctx.requestPotion(id_);
    ctx.setResource(id_, QString());
    if (applied <= 0) {
        ctx.setOperation(id_, QStringLiteral("Poción no disponible"));
        return false;
    }

    setState(HeroState::UsingResource);
    publish(ctx, EventType::Potion, applied,
            QStringLiteral("%1 consume una poción (+%2 HP)").arg(name_).arg(applied),
            QStringLiteral("Mútex · PotionPool::request"));
    ctx.waitTick(std::chrono::milliseconds(180));
    return true;
}

bool Character::useHealingStation(BattleContext& ctx) {
    if (hp() <= 0 || static_cast<double>(hp()) / maxHp_ > 0.68) return false;
    if (ctx.random01() > 0.45) return false;

    setState(HeroState::WaitingResource);
    ctx.setResource(id_, QStringLiteral("Estación de curación (semáforo)"));
    ctx.beginWait(id_);
    const bool admitted = ctx.requestStation(id_);
    ctx.endWait(id_);
    if (!admitted) return false;

    setState(HeroState::UsingResource);
    publish(ctx, EventType::Station, 0,
            QStringLiteral("%1 entra a la estación de curación").arg(name_),
            QStringLiteral("Semáforo · HealingStation::acquire"));
    for (int i = 0; i < 5 && !ctx.isStopping(); ++i) {
        ctx.waitTick(std::chrono::milliseconds(220));
        const int applied = ctx.healAlly(id_, id_, 12);
        if (applied > 0) {
            publish(ctx, EventType::Heal, applied,
                    QStringLiteral("%1 recupera %2 HP en la estación").arg(name_).arg(applied),
                    QStringLiteral("Semáforo + monitor · curación efectiva"));
        }
    }
    ctx.releaseStation(id_);
    ctx.setResource(id_, QString());
    return true;
}

bool Character::attackBoss(BattleContext& ctx, bool allowSpecial, bool forceSpecial) {
    if (!isAlive()) return false;
    if (ctx.outcome() != Outcome::Ongoing) return false;
    if (ctx.elapsedMs() < nextAttackAtMs_.load(std::memory_order_relaxed)) return false;
    if (!ctx.inAttackRange(id_)) return false;

    // La IA elige la habilidad con probabilidad; la orden manual Q la fuerza
    // siempre que el cooldown esté disponible.
    const bool special = allowSpecial && specialReady(ctx)
                         && (forceSpecial || ctx.random01() < 0.38);
    const auto result = DamageCalculator::heroAttack(
        *this, special, ctx.random01(), ctx.random01(), ctx.difficultyLevel());

    setState(HeroState::Attacking);
    const int effective = ctx.attackBoss(id_, result.damage, special);
    noteAttack(special);
    if (effective > 0) noteDamageDealt(effective);
    if (special) armSpecial(ctx);
    nextAttackAtMs_.store(ctx.elapsedMs() + attackIntervalMs_, std::memory_order_relaxed);
    ctx.completeOperation(id_);

    if (effective <= 0) return false;
    const EventType type = result.critical ? EventType::Critical
                                           : (special ? EventType::Special : EventType::Attack);
    publish(ctx, type, effective,
            QStringLiteral("%1 → Guardian: %2%3")
                .arg(name_).arg(effective)
                .arg(result.critical ? QStringLiteral(" ¡CRÍTICO!") : QString()),
            special ? QStringLiteral("Atómico · contador de habilidades")
                    : QStringLiteral("Mútex · SharedBossHealth"));
    return true;
}

void Character::wander(BattleContext& ctx, double dx, double dy) {
    if (!isAlive()) return;
    moveBy(dx, dy);
    ctx.setOperation(id_, QStringLiteral("Reposicionándose"));
    ctx.waitTick(std::chrono::milliseconds(140));
}

} // namespace bs

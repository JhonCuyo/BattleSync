#pragma once
#include "Inventory.h"
#include "Types.h"
#include <atomic>
#include <mutex>
#include <QString>

namespace bs {

class BattleContext;
class GameEvent;

// Base polimórfica de los cinco héroes. Cada instancia contiene su propia
// vida, estado, posición, cooldowns, inventario y estadísticas.
class Character {
public:
    Character(int id, HeroClass heroClass, QString name, int maxHp, int damage,
              int attackIntervalMs, double x, double y, int potions);
    virtual ~Character() = default;
    Character(const Character&) = delete;
    Character& operator=(const Character&) = delete;

    virtual void think(BattleContext& ctx) = 0;

    int id() const { return id_; }
    HeroClass heroClass() const { return heroClass_; }
    QString name() const { return name_; }
    int damage() const { return damage_; }
    int maxHp() const { return maxHp_; }
    int attackIntervalMs() const { return attackIntervalMs_; }

    int hp() const;
    bool isAlive() const { return hp() > 0; }
    bool isDefending() const { return defending_.load(std::memory_order_relaxed); }
    HeroState state() const;

    HeroSnapshot snapshot(int elapsedMs, bool manual) const;

    bool takeDamage(int amount);
    // Devuelve true solo si la petición cupo íntegramente (compatibilidad V1).
    bool heal(int amount);
    // Operación atómica V2: informa de la curación realmente aplicada.
    HealResult healDetailed(int amount);
    void setState(HeroState state);
    void moveBy(double dx, double dy);
    double x() const;
    double y() const;

    int potions() const { return potions_.load(std::memory_order_relaxed); }
    bool consumePotion();
    void addPotion() { potions_.fetch_add(1, std::memory_order_relaxed); }

    void noteDamageDealt(int n) { damageDealt_.fetch_add(n, std::memory_order_relaxed); }
    void noteDamageTaken(int n) { damageTaken_.fetch_add(n, std::memory_order_relaxed); }
    void noteHealing(int n) { healingDone_.fetch_add(n, std::memory_order_relaxed); }
    void noteAttack(bool special) {
        attacks_.fetch_add(1, std::memory_order_relaxed);
        if (special) specials_.fetch_add(1, std::memory_order_relaxed);
    }
    void notePotion() { potionsUsed_.fetch_add(1, std::memory_order_relaxed); }
    void noteReward() { rewards_.fetch_add(1, std::memory_order_relaxed); }

    long long healingDone() const { return healingDone_.load(std::memory_order_relaxed); }
    long long damageDealt() const { return damageDealt_.load(std::memory_order_relaxed); }
    long long damageTaken() const { return damageTaken_.load(std::memory_order_relaxed); }
    long long attacks() const { return attacks_.load(std::memory_order_relaxed); }

    Inventory& inventory() { return inventory_; }
    const Inventory& inventory() const { return inventory_; }

    void setDefending(bool value) { defending_.store(value, std::memory_order_relaxed); }

    // Permite que las órdenes del teclado usen exactamente el mismo cálculo
    // de daño y el mismo mecanismo que la IA automática. forceSpecial evita
    // la probabilidad aleatoria: si Q está disponible, se ejecuta siempre.
    bool performAttack(BattleContext& ctx, bool special, bool forceSpecial = false) {
        return attackBoss(ctx, special, forceSpecial);
    }
    bool canUseSpecial(const BattleContext& ctx) const { return specialReady(ctx); }
    void triggerSpecialCooldown(const BattleContext& ctx) { armSpecial(ctx); }

protected:
    // Comportamiento compartido de la IA automática.
    bool recoverWithPotion(BattleContext& ctx);
    bool useHealingStation(BattleContext& ctx);
    bool attackBoss(BattleContext& ctx, bool allowSpecial, bool forceSpecial = false);
    void wander(BattleContext& ctx, double dx, double dy);
    bool specialReady(const BattleContext& ctx) const;
    void armSpecial(const BattleContext& ctx);
    void publish(BattleContext& ctx, EventType type, int value, const QString& text,
                 const QString& mechanism) const;

private:
    const int id_;
    const HeroClass heroClass_;
    const QString name_;
    const int maxHp_;
    const int damage_;
    const int attackIntervalMs_;

    mutable std::mutex stateMutex_;
    int hp_;
    HeroState state_ = HeroState::Idle;
    double x_;
    double y_;

    std::atomic<int> potions_;
    std::atomic<bool> defending_{false};
    std::atomic<long long> nextAttackAtMs_{0};
    std::atomic<long long> specialReadyAtMs_{0};
    std::atomic<long long> damageDealt_{0};
    std::atomic<long long> damageTaken_{0};
    std::atomic<long long> healingDone_{0};
    std::atomic<long long> attacks_{0};
    std::atomic<long long> specials_{0};
    std::atomic<long long> potionsUsed_{0};
    std::atomic<long long> rewards_{0};
    Inventory inventory_;
};

} // namespace bs

#include "Boss.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace bs {

Boss::Boss(int maxHp, bool synchronized, SynchronizationManager& sync)
    : maxHp_(maxHp), synchronized_(synchronized), sync_(sync), hp_(maxHp), unsafeHp_(maxHp) {}

int Boss::hp() const {
    if (synchronized_) {
        std::lock_guard lock(hpMutex_);
        return hp_;
    }
    return unsafeHp_.load(std::memory_order_relaxed);
}

int Boss::applyDamage(int amount) {
    return applyDamageDetailed(amount).currentHp;
}

BossDamageResult Boss::applyDamageDetailed(int amount) {
    BossDamageResult result;
    result.requested = std::max(0, amount);

    if (synchronized_) {
        std::lock_guard lock(hpMutex_);
        sync_.noteLockAcquired();
        sync_.noteCriticalSection();
        result.previousHp = hp_;
        result.effective = std::min(result.previousHp, result.requested);
        hp_ = result.previousHp - result.effective;
        result.currentHp = hp_;
        result.defeated = (hp_ == 0 && result.previousHp > 0);
        sync_.noteLockReleased();
        return result;
    }

    // Demo controlada: lectura y escritura atómicas separadas. El exceso de
    // daño en el golpe final NO se considera una actualización perdida.
    const int active = inFlight_.fetch_add(1, std::memory_order_relaxed) + 1;
    const int observed = std::max(0, unsafeHp_.load(std::memory_order_relaxed));
    std::this_thread::sleep_for(std::chrono::microseconds(500));
    const int after = std::max(0, observed - result.requested);
    unsafeHp_.store(after, std::memory_order_relaxed);
    inFlight_.fetch_sub(1, std::memory_order_relaxed);

    result.previousHp = observed;
    result.currentHp = after;
    result.effective = observed - after;
    result.defeated = (after == 0 && observed > 0);
    // Conflicto observable solo si hubo solapamiento y la lectura no era
    // ya un golpe final. Evita falsos conflictos por daño excedente.
    result.conflict = active > 1 && observed > result.requested;
    if (result.conflict) sync_.noteConflict();
    return result;
}

BossPhase Boss::targetPhase() const {
    const int current = hp();
    if (current <= 0) return BossPhase::Defeated;
    const double ratio = static_cast<double>(current) / maxHp_;
    if (ratio > 0.50) return BossPhase::Guardian;
    if (ratio > 0.20) return BossPhase::Fury;
    return BossPhase::Abyss;
}

bool Boss::advancePhase() {
    const BossPhase target = targetPhase();
    BossPhase expected = phase_.load(std::memory_order_relaxed);
    while (static_cast<int>(target) > static_cast<int>(expected)) {
        if (phase_.compare_exchange_weak(expected, target,
                                         std::memory_order_relaxed,
                                         std::memory_order_relaxed)) {
            return true; // cada transición ocurre una sola vez (CAS)
        }
    }
    return false;
}

void Boss::markDefeated() {
    phase_.store(BossPhase::Defeated, std::memory_order_relaxed);
}

void Boss::chooseAttack(double rng) {
    int kind = 0;
    QString name;
    switch (phase()) {
    case BossPhase::Guardian:
        if (rng < 0.35) { kind = 1; name = QStringLiteral("Dardo de Trinidad"); }
        else { kind = 0; name = QStringLiteral("Garra del Guardián"); }
        break;
    case BossPhase::Fury:
        if (rng < 0.38) { kind = 2; name = QStringLiteral("Aura de Furia"); }
        else if (rng < 0.68) { kind = 1; name = QStringLiteral("Lluvia de Ceniza"); }
        else { kind = 0; name = QStringLiteral("Golpe furioso"); }
        break;
    case BossPhase::Abyss:
        if (rng < 0.48) { kind = 2; name = QStringLiteral("Colapso del Abismo"); }
        else if (rng < 0.78) { kind = 1; name = QStringLiteral("Rayo abisal"); }
        else { kind = 0; name = QStringLiteral("Devorar"); }
        break;
    case BossPhase::Defeated:
        name = QStringLiteral("Derrotado");
        break;
    }
    std::lock_guard lock(attackMutex_);
    attackKind_ = kind;
    attackName_ = std::move(name);
}

int Boss::lastAttackKind() const {
    std::lock_guard lock(attackMutex_);
    return attackKind_;
}

QString Boss::attackName() const {
    std::lock_guard lock(attackMutex_);
    return attackName_;
}

} // namespace bs

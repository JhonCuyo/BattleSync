#pragma once
#include "SynchronizationManager.h"
#include "Types.h"
#include <atomic>
#include <mutex>

namespace bs {

// Resultado coherente de un ataque. Todas las cantidades se calculan dentro
// de la misma sección crítica cuando la sincronización está activada.
struct BossDamageResult {
    int previousHp = 0;
    int currentHp = 0;
    int requested = 0;
    int effective = 0;
    bool defeated = false;
    bool conflict = false;   // intercalado detectado en la demo sin protección
};

// The Abyss Guardian. Su vida es el recurso compartido principal: con
// sincronización se protege con mútex; sin ella se usa lectura/escritura
// atómica separada para reproducir pérdida de actualizaciones sin UB.
class Boss {
public:
    Boss(int maxHp, bool synchronized, SynchronizationManager& sync);

    int hp() const;
    int maxHp() const { return maxHp_; }
    BossPhase phase() const { return phase_.load(std::memory_order_relaxed); }
    bool isDefeated() const { return phase() == BossPhase::Defeated; }

    int applyDamage(int amount);
    BossDamageResult applyDamageDetailed(int amount);
    bool advancePhase();
    void markDefeated();

    void chooseAttack(double rng);
    int lastAttackKind() const;
    QString attackName() const;

private:
    BossPhase targetPhase() const;

    const int maxHp_;
    const bool synchronized_;
    SynchronizationManager& sync_;
    mutable std::mutex hpMutex_;
    int hp_;
    std::atomic<int> unsafeHp_;
    std::atomic<int> inFlight_{0};
    std::atomic<BossPhase> phase_{BossPhase::Guardian};

    mutable std::mutex attackMutex_;
    int attackKind_ = 0;
    QString attackName_ = QStringLiteral("Garra del Guardián");
};

} // namespace bs

#pragma once
#include "Types.h"
#include <chrono>

namespace bs {

class Character;
class Boss;

struct DamageResult {
    int damage = 0;
    bool critical = false;
    bool dodged = false;
};

// Cálculo puro de daño: todas las decisiones se toman con valores reales
// del motor (vida, clase, fase, critical/dodge) y RNG reproducible.
class DamageCalculator {
public:
    static DamageResult heroAttack(const Character& hero, bool special, double rngCrit,
                                   double rngDodge, int difficulty);
    static int bossAttack(const Boss& boss, int attackKind, double rngDamage, int difficulty);
    static bool rollDodge(const Character& hero, double rng);
    static double mitigation(const Character& hero);
    static int specialCooldown(HeroClass c);
    static double specialMultiplier(HeroClass c);
    static double critChance(HeroClass c);
    static double dodgeChance(HeroClass c);
    // Alcance lógico de ataque por clase (unidades de la arena).
    static int attackRange(HeroClass c);
};

} // namespace bs

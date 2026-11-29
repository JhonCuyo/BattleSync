#include "DamageCalculator.h"
#include "Character.h"
#include "Boss.h"
#include <algorithm>
#include <cmath>

namespace bs {

double DamageCalculator::critChance(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return 0.05;
    case HeroClass::Mage: return 0.08;
    case HeroClass::Archer: return 0.25;
    case HeroClass::Assassin: return 0.18;
    case HeroClass::Healer: return 0.05;
    }
    return 0.0;
}

double DamageCalculator::dodgeChance(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return 0.02;
    case HeroClass::Mage: return 0.05;
    case HeroClass::Archer: return 0.08;
    case HeroClass::Assassin: return 0.30;
    case HeroClass::Healer: return 0.05;
    }
    return 0.0;
}

int DamageCalculator::specialCooldown(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return 4500;
    case HeroClass::Mage: return 6000;
    case HeroClass::Archer: return 5000;
    case HeroClass::Assassin: return 3500;
    case HeroClass::Healer: return 5500;
    }
    return 5000;
}

double DamageCalculator::specialMultiplier(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return 2.6; // golpe devastador
    case HeroClass::Mage: return 2.4;    // explosión arcana
    case HeroClass::Archer: return 2.1;  // disparo múltiple
    case HeroClass::Assassin: return 2.8;// ataque doble
    case HeroClass::Healer: return 1.0;  // curación grupal (no daño)
    }
    return 1.0;
}

double DamageCalculator::mitigation(const Character& hero) {
    double base = 0.0;
    switch (hero.heroClass()) {
    case HeroClass::Warrior: base = 0.18; break;
    case HeroClass::Mage: base = 0.04; break;
    case HeroClass::Archer: base = 0.08; break;
    case HeroClass::Assassin: base = 0.05; break;
    case HeroClass::Healer: base = 0.10; break;
    }
    if (hero.isDefending()) base += (hero.heroClass() == HeroClass::Warrior) ? 0.35 : 0.20;
    return std::clamp(base, 0.0, 0.75);
}

bool DamageCalculator::rollDodge(const Character& hero, double rng) {
    return rng < dodgeChance(hero.heroClass()) && !hero.isDefending();
}

DamageResult DamageCalculator::heroAttack(const Character& hero, bool special, double rngCrit,
                                          double rngDodge, int difficulty) {
    Q_UNUSED(rngDodge);
    DamageResult result;
    if (!hero.isAlive()) return result;

    const double critFactor = (rngCrit < critChance(hero.heroClass())) ? 1.6 : 1.0;
    const double difficultyFactor = (difficulty == 0) ? 1.10 : (difficulty == 2) ? 0.90 : 1.0;
    const double multiplier = special ? specialMultiplier(hero.heroClass()) : 1.0;
    const double raw = hero.damage() * multiplier * critFactor * difficultyFactor;
    result.damage = std::max(1, static_cast<int>(std::lround(raw)));
    result.critical = critFactor > 1.0;
    return result;
}

int DamageCalculator::attackRange(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return 90;
    case HeroClass::Assassin: return 80;
    case HeroClass::Healer: return 280;
    case HeroClass::Mage: return 300;
    case HeroClass::Archer: return 350;
    }
    return 90;
}

int DamageCalculator::bossAttack(const Boss& boss, int attackKind, double rngDamage, int difficulty) {
    const BossPhase phase = boss.phase();
    double phaseFactor = 1.0;
    if (phase == BossPhase::Fury) phaseFactor = 1.35;
    else if (phase == BossPhase::Abyss) phaseFactor = 1.75;

    double base = 22.0;
    if (attackKind == 1) base = 18.0;  // proyectil abisal
    else if (attackKind == 2) base = 14.0; // aura de área

    const double diffFactor = (difficulty == 0) ? 0.80 : (difficulty == 2) ? 1.25 : 1.0;
    const double variance = 0.9 + 0.2 * rngDamage;
    return std::max(1, static_cast<int>(std::lround(base * phaseFactor * diffFactor * variance)));
}

} // namespace bs

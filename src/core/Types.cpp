#include "Types.h"

namespace bs {

QString heroClassName(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return QStringLiteral("Guerrero");
    case HeroClass::Mage: return QStringLiteral("Mago");
    case HeroClass::Archer: return QStringLiteral("Arquero");
    case HeroClass::Assassin: return QStringLiteral("Asesino");
    case HeroClass::Healer: return QStringLiteral("Sanador");
    }
    return QStringLiteral("Desconocido");
}

QString heroStateName(HeroState s) {
    switch (s) {
    case HeroState::Idle: return QStringLiteral("Inactivo");
    case HeroState::Moving: return QStringLiteral("Moviéndose");
    case HeroState::Attacking: return QStringLiteral("Atacando");
    case HeroState::ReceivingDamage: return QStringLiteral("Recibiendo daño");
    case HeroState::Defending: return QStringLiteral("Defendiendo");
    case HeroState::Healing: return QStringLiteral("Curando");
    case HeroState::WaitingResource: return QStringLiteral("Esperando recurso");
    case HeroState::UsingResource: return QStringLiteral("Usando recurso");
    case HeroState::Eliminated: return QStringLiteral("Eliminado");
    }
    return QStringLiteral("Desconocido");
}

QString bossPhaseName(BossPhase p) {
    switch (p) {
    case BossPhase::Guardian: return QStringLiteral("Fase I · Guardian");
    case BossPhase::Fury: return QStringLiteral("Fase II · Fury");
    case BossPhase::Abyss: return QStringLiteral("Fase III · Abyss");
    case BossPhase::Defeated: return QStringLiteral("Derrotado");
    }
    return QStringLiteral("Desconocida");
}

QString eventTypeName(EventType t) {
    switch (t) {
    case EventType::Attack: return QStringLiteral("Ataque");
    case EventType::Special: return QStringLiteral("Habilidad");
    case EventType::Critical: return QStringLiteral("Crítico");
    case EventType::Damage: return QStringLiteral("Daño");
    case EventType::Heal: return QStringLiteral("Curación");
    case EventType::Potion: return QStringLiteral("Poción");
    case EventType::Station: return QStringLiteral("Estación");
    case EventType::Reward: return QStringLiteral("Recompensa");
    case EventType::Phase: return QStringLiteral("Fase");
    case EventType::HeroDown: return QStringLiteral("Caída");
    case EventType::BossDown: return QStringLiteral("Jefe derrotado");
    case EventType::Victory: return QStringLiteral("Victoria");
    case EventType::System: return QStringLiteral("Sistema");
    case EventType::Synchronization: return QStringLiteral("Sincronización");
    case EventType::Conflict: return QStringLiteral("Conflicto lógico");
    case EventType::Input: return QStringLiteral("Entrada");
    case EventType::Projectile: return QStringLiteral("Proyectil");
    }
    return QStringLiteral("Evento");
}

QString iconForClass(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return QStringLiteral(":/assets/characters/warrior.svg");
    case HeroClass::Mage: return QStringLiteral(":/assets/characters/mage.svg");
    case HeroClass::Archer: return QStringLiteral(":/assets/characters/archer.svg");
    case HeroClass::Assassin: return QStringLiteral(":/assets/characters/assassin.svg");
    case HeroClass::Healer: return QStringLiteral(":/assets/characters/healer.svg");
    }
    return {};
}

QString skillIconForClass(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return QStringLiteral(":/assets/icons/skill_warrior.svg");
    case HeroClass::Mage: return QStringLiteral(":/assets/icons/skill_mage.svg");
    case HeroClass::Archer: return QStringLiteral(":/assets/icons/skill_archer.svg");
    case HeroClass::Assassin: return QStringLiteral(":/assets/icons/skill_assassin.svg");
    case HeroClass::Healer: return QStringLiteral(":/assets/icons/skill_healer.svg");
    }
    return {};
}

} // namespace bs

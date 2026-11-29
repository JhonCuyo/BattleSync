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

QString battlePhaseName(BattlePhase phase) {
    switch (phase) {
    case BattlePhase::Preparing: return QStringLiteral("Preparando");
    case BattlePhase::Running: return QStringLiteral("En ejecución");
    case BattlePhase::Paused: return QStringLiteral("Pausado");
    case BattlePhase::Finalizing: return QStringLiteral("Finalizando");
    case BattlePhase::Victory: return QStringLiteral("Victoria");
    case BattlePhase::Defeat: return QStringLiteral("Derrota");
    case BattlePhase::Cancelled: return QStringLiteral("Cancelado");
    }
    return QStringLiteral("Desconocido");
}

QString outcomeName(Outcome outcome) {
    switch (outcome) {
    case Outcome::Ongoing: return QStringLiteral("En curso");
    case Outcome::Victory: return QStringLiteral("Victoria");
    case Outcome::Defeat: return QStringLiteral("Derrota");
    case Outcome::Cancelled: return QStringLiteral("Cancelado");
    }
    return QStringLiteral("Desconocido");
}

QString experimentStatusName(ExperimentStatus status) {
    switch (status) {
    case ExperimentStatus::Running: return QStringLiteral("En ejecución");
    case ExperimentStatus::Passed: return QStringLiteral("Correcto");
    case ExperimentStatus::ExpectedMismatch: return QStringLiteral("Inconsistencia esperada");
    case ExperimentStatus::NotReproduced: return QStringLiteral("Inconsistencia no reproducida");
    case ExperimentStatus::UnexpectedError: return QStringLiteral("Error inesperado");
    case ExperimentStatus::Cancelled: return QStringLiteral("Cancelado");
    }
    return QStringLiteral("Desconocido");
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
    case EventType::Telegraph: return QStringLiteral("Aviso de área");
    case EventType::Hint: return QStringLiteral("Aviso");
    case EventType::Replenish: return QStringLiteral("Reposición");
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

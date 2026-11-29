#pragma once
#include <QString>
#include <cstdint>
#include <vector>

namespace bs {

enum class HeroClass { Warrior, Mage, Archer, Assassin, Healer };
enum class HeroState { Idle, Moving, Attacking, ReceivingDamage, Defending, Healing, WaitingResource, UsingResource, Eliminated };
enum class BossPhase { Guardian, Fury, Abyss, Defeated };
enum class GameMode { Automatic, Manual };
enum class Outcome { Ongoing, Victory, Defeat, Cancelled };
// Ciclo de vida explícito de una partida (V2.0).
enum class BattlePhase { Preparing, Running, Paused, Finalizing, Victory, Defeat, Cancelled };
enum class ExperimentStatus { Running, Passed, ExpectedMismatch, NotReproduced, UnexpectedError, Cancelled };
enum class EventType { Attack, Special, Critical, Damage, Heal, Potion, Station, Reward, Phase,
                       HeroDown, BossDown, Victory, System, Synchronization, Conflict, Input,
                       Projectile, Telegraph, Hint, Replenish };

// Resultado coherente de una operación de curación (V2.0).
struct HealResult {
    int requested = 0;
    int applied = 0;
    bool accepted = false;   // la petición cupo íntegramente
    bool rejected = false;   // no se aplicó nada
};

QString battlePhaseName(BattlePhase phase);
QString outcomeName(Outcome outcome);
QString experimentStatusName(ExperimentStatus status);

QString heroClassName(HeroClass c);
QString heroStateName(HeroState s);
QString bossPhaseName(BossPhase p);
QString eventTypeName(EventType t);
QString iconForClass(HeroClass c);
QString skillIconForClass(HeroClass c);

struct HeroSnapshot {
    int id = 0;
    HeroClass heroClass = HeroClass::Warrior;
    QString name;
    int hp = 0;
    int maxHp = 1;
    int damage = 0;
    HeroState state = HeroState::Idle;
    double x = 0.0;
    double y = 0.0;
    int cooldownMs = 0;
    int potions = 0;
    long long damageDealt = 0;
    long long damageTaken = 0;
    long long healingDone = 0;
    long long attacks = 0;
    long long specials = 0;
    long long potionsUsed = 0;
    long long rewards = 0;
    std::vector<int> inventory;
    bool manualControlled = false;
};

struct BossSnapshot {
    int hp = 2000;
    int maxHp = 2000;
    BossPhase phase = BossPhase::Guardian;
    QString attack;
    double x = 480.0;
    double y = 150.0;
};

struct ResourceSnapshot {
    int potionsAvailable = 0;
    int potionsInitial = 0;
    int stationCapacity = 2;
    int stationOccupied = 0;
    int stationWaiting = 0;
    bool chestOpen = false;
    int chestRemaining = 0;
    int rewardsClaimed = 0;
    int potionsLocked = 0;
    int stationLocked = 0;
    int chestLocked = 0;
};

struct ThreadRecordSnapshot {
    int id = 0;
    QString name;
    QString state;
    QString operation;
    QString resource;
    int waitMs = 0;
    unsigned long long operations = 0;
    bool finished = false;
};

struct SyncSnapshot {
    unsigned long long lockAcquisitions = 0;
    unsigned long long lockReleases = 0;
    unsigned long long messagesProcessed = 0;
    unsigned long long messagesPublished = 0;
    unsigned long long conflicts = 0;
    unsigned long long criticalSections = 0;
    unsigned long long spinOperations = 0;
};

struct GlobalStatsSnapshot {
    long long totalDamage = 0;
    long long totalHealing = 0;
    long long totalAttacks = 0;
    long long totalPotionsUsed = 0;
    long long totalRewards = 0;
    int heroesAlive = 5;
    int threadsActive = 6;
    int threadsWaiting = 0;
    int threadsFinished = 0;
};

struct GameSnapshot {
    Outcome outcome = Outcome::Ongoing;
    BattlePhase lifecycle = BattlePhase::Preparing;
    GameMode mode = GameMode::Automatic;
    bool synchronization = true;
    bool paused = false;
    bool running = false;
    double speed = 1.0;
    int elapsedMs = 0;
    int seed = 0;
    BossSnapshot boss;
    std::vector<HeroSnapshot> heroes;
    ResourceSnapshot resources;
    SyncSnapshot sync;
    GlobalStatsSnapshot stats;
    std::vector<ThreadRecordSnapshot> threads;
    QString difficultyName;
};

} // namespace bs

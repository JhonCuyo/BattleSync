#pragma once
#include "Types.h"
#include <chrono>

namespace bs {

class EventDispatcher;

enum class PlayerAction { None, MoveUp, MoveDown, MoveLeft, MoveRight, BasicAttack, Special, Interact, Potion, Defend };

struct PlayerCommand {
    PlayerAction action = PlayerAction::None;
};

// Interfaz que separa la inteligencia de los personajes del motor de batalla.
// El motor implementa todas las operaciones sobre recursos compartidos.
class BattleContext {
public:
    virtual ~BattleContext() = default;

    // Devuelve el daño efectivo aplicado (0 si la acción no fue posible).
    virtual int attackBoss(int heroId, int damage, bool special) = 0;
    // Devuelve la curación efectiva aplicada por la poción (0 si se devuelve).
    virtual int requestPotion(int heroId) = 0;
    virtual bool requestStation(int heroId) = 0;
    virtual void releaseStation(int heroId) = 0;
    // Devuelve la curación efectiva aplicada al aliado.
    virtual int healAlly(int fromId, int targetId, int amount) = 0;
    virtual int heroHp(int heroId) const = 0;
    virtual int heroMaxHp(int heroId) const = 0;
    virtual int attackRange(int heroId) const = 0;
    virtual bool inAttackRange(int heroId) const = 0;
    virtual int weakestAlly(int fromId) const = 0;
    virtual void grantReward(int heroId) = 0;

    virtual double random01() = 0;
    virtual bool isStopping() const = 0;
    virtual bool isPaused() const = 0;
    virtual void waitTick(std::chrono::milliseconds duration) = 0;
    virtual int elapsedMs() const = 0;
    virtual Outcome outcome() const = 0;
    virtual bool isManualHero(int id) const = 0;
    virtual PlayerCommand nextCommand(int id) = 0;

    virtual void setHeroState(int id, HeroState state) = 0;
    virtual void setOperation(int id, const QString& operation) = 0;
    virtual void completeOperation(int id) = 0;
    virtual void beginWait(int id) = 0;
    virtual void endWait(int id) = 0;
    virtual void setResource(int id, const QString& resource) = 0;
    virtual int difficultyLevel() const = 0;
    virtual bool moveHero(int id, double dx, double dy) = 0;
    virtual double distanceToBoss(int id) const = 0;
    virtual void setDefending(int id, bool defending) = 0;
    virtual double bossHpRatio() const = 0;
    virtual EventDispatcher& events() = 0;
};

} // namespace bs

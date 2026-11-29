#pragma once
#include "BattleContext.h"
#include "Boss.h"
#include "EventDispatcher.h"
#include "GameConfiguration.h"
#include "SharedResources.h"
#include "StatisticsManager.h"
#include "ThreadMonitor.h"
#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <random>
#include <stop_token>
#include <thread>
#include <vector>

namespace bs {

class Character;

// Una partida completa. Cada héroe y el jefe ejecutan un std::jthread real.
// La UI solo consume instantáneas; nunca toca el estado interno directamente.
class GameSession final : public BattleContext {
public:
    explicit GameSession(GameConfiguration configuration);
    ~GameSession() override;

    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;

    void start();
    void pause(bool value);
    void togglePause();
    void stop();
    // Cierra la partida tras un resultado: une hilos, reparte recompensas,
    // drena eventos y publica la instantánea definitiva. Idempotente.
    void finalizeBattle();
    bool waitUntilFinished(int timeoutMs);

    GameSnapshot snapshot() const;
    std::vector<GameEvent> drainEvents(std::size_t limit = 200);
    bool submitCommand(PlayerCommand command);
    void setSpeed(double speed);

    QString sessionId() const { return sessionId_; }
    GameConfiguration configuration() const { return cfg_; }
    SynchronizationManager& synchronization() { return sync_; }

    // BattleContext -------------------------------------------------------
    int attackBoss(int heroId, int damage, bool special) override;
    int requestPotion(int heroId) override;
    bool requestStation(int heroId) override;
    void releaseStation(int heroId) override;
    int healAlly(int fromId, int targetId, int amount) override;
    int heroHp(int heroId) const override;
    int heroMaxHp(int heroId) const override;
    int attackRange(int heroId) const override;
    bool inAttackRange(int heroId) const override;
    int weakestAlly(int fromId) const override;
    void grantReward(int heroId) override;

    double random01() override;
    bool isStopping() const override;
    bool isPaused() const override;
    void waitTick(std::chrono::milliseconds duration) override;
    int elapsedMs() const override;
    Outcome outcome() const override;
    bool isManualHero(int id) const override;
    PlayerCommand nextCommand(int id) override;

    void setHeroState(int id, HeroState state) override;
    void setOperation(int id, const QString& operation) override;
    bool moveHero(int id, double dx, double dy) override;
    double distanceToBoss(int id) const override;
    void setDefending(int id, bool defending) override;
    double bossHpRatio() const override;
    EventDispatcher& events() override { return events_; }
    void completeOperation(int id) override;
    void beginWait(int id) override;
    void endWait(int id) override;
    void setResource(int id, const QString& resource) override;
    int difficultyLevel() const override { return cfg_.difficulty; }

    // Acciones manuales (ejecutadas por el hilo del héroe seleccionado).
    bool manualAttack(int heroId, bool special);
    bool manualPotion(int heroId);
    bool manualStation(int heroId);
    void manualDefend(int heroId, bool value);

private:
    void heroLoop(std::shared_ptr<Character> hero, std::stop_token stop);
    void bossLoop(std::stop_token stop);
    void handleCommand(Character& hero, PlayerCommand command);
    void applyBossDamage(int heroId, int damage, double distanceFactor = 1.0);
    void checkOutcome();
    void grantRewards();
    void shutdownThreads(Outcome finalOutcome, bool closeEvents = true);
    void publish(EventType type, int actorId, int targetId, int value,
                 const QString& text, const QString& mechanism);
    void advanceClockLocked();
    int currentElapsedMs() const;
    std::shared_ptr<Character> heroById(int id) const;

    GameConfiguration cfg_;
    QString sessionId_;
    SynchronizationManager sync_;
    EventDispatcher events_;
    ThreadMonitor threadMonitor_;
    StatisticsManager stats_;

    Boss boss_;
    PotionPool potions_;
    HealingStation station_;
    RewardChest chest_;
    std::vector<std::shared_ptr<Character>> heroes_;

    std::atomic<Outcome> outcome_{Outcome::Ongoing};
    std::atomic<BattlePhase> lifecycle_{BattlePhase::Preparing};
    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> finalized_{false};
    std::atomic<bool> rewardsGranted_{false};
    std::atomic<int> elapsedCacheMs_{0};
    std::atomic<int> heroesDown_{0};
    std::atomic<double> speed_{1.0};
    std::array<std::atomic_flag, 5> rewardClaimed_{};

    // Reloj de simulación: acumula tiempo con la velocidad vigente en cada
    // intervalo. Cambiar de velocidad nunca desplaza el reloj hacia atrás.
    mutable std::mutex clockMutex_;
    std::chrono::steady_clock::time_point lastWallTime_;
    long long accumulatedMs_ = 0;
    double lastSpeed_ = 1.0;

    mutable std::mutex pauseMutex_;
    std::condition_variable pauseChanged_;
    std::stop_source stopSource_;

    mutable std::mutex rngMutex_;
    std::mt19937 rng_;

    std::mutex commandMutex_;
    std::deque<PlayerCommand> commands_;

    std::barrier<> startBarrier_{6};
    std::vector<std::jthread> threads_;
};

} // namespace bs

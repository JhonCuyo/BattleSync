#include "GameSession.h"
#include "Character.h"
#include "DamageCalculator.h"
#include "GameEvent.h"
#include "HeroClasses.h"
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace bs {

namespace {
constexpr double kBossX = 480.0;
constexpr double kBossY = 150.0;
} // namespace

GameSession::GameSession(GameConfiguration configuration)
    : cfg_(configuration.sanitized()),
      sessionId_(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      events_(sync_),
      boss_(cfg_.bossHp, cfg_.synchronization, sync_),
      potions_(cfg_.initialPotions, cfg_.synchronization, sync_),
      station_(cfg_.stationCapacity, cfg_.synchronization, sync_),
      chest_(cfg_.synchronization, sync_),
      heroes_(createHeroes(1)),
      rng_(static_cast<unsigned>(cfg_.seed)) {
    speed_.store(cfg_.speed, std::memory_order_relaxed);
    for (auto& flag : rewardClaimed_) flag.clear(std::memory_order_relaxed);
    threadMonitor_.registerThread(5, QStringLiteral("The Abyss Guardian"));
    for (int i = 0; i < 5; ++i) {
        threadMonitor_.registerThread(i, heroById(i)->name());
    }
}

GameSession::~GameSession() {
    stop();
}

void GameSession::start() {
    if (running_.exchange(true)) return;
    outcome_.store(Outcome::Ongoing, std::memory_order_relaxed);
    stopRequested_.store(false, std::memory_order_relaxed);
    {
        std::lock_guard lock(clockMutex_);
        startTime_ = std::chrono::steady_clock::now();
        pausedTotal_ = std::chrono::milliseconds{0};
        pauseStarted_ = startTime_;
    }
    {
        std::lock_guard lock(commandMutex_);
        commands_.clear();
    }
    publish(EventType::System, -1, -1, 0,
            QStringLiteral("Batalla iniciada · semilla %1 · sincronización %2")
                .arg(cfg_.seed).arg(cfg_.synchronization ? QStringLiteral("ACTIVADA")
                                                         : QStringLiteral("DESACTIVADA")),
            QStringLiteral("std::jthread × 6 + std::barrier"));

    for (const auto& hero : heroes_) {
        threads_.emplace_back([this, hero](std::stop_token stop) {
            heroLoop(hero, stop);
        });
    }
    threads_.emplace_back([this](std::stop_token stop) { bossLoop(stop); });
}

void GameSession::pause(bool value) {
    {
        std::lock_guard lock(pauseMutex_);
        if (paused_.load(std::memory_order_relaxed) == value) return;
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard clockLock(clockMutex_);
        if (value) {
            pauseStarted_ = now;
        } else {
            pausedTotal_ += std::chrono::duration_cast<std::chrono::milliseconds>(now - pauseStarted_);
        }
        paused_.store(value, std::memory_order_relaxed);
    }
    pauseChanged_.notify_all();
}

void GameSession::togglePause() { pause(!isPaused()); }

void GameSession::stop() {
    if (stopRequested_.exchange(true)) {
        pauseChanged_.notify_all();
        return;
    }
    stopSource_.request_stop();
    for (auto& thread : threads_) thread.request_stop();
    pauseChanged_.notify_all();
    station_.shutdown();
    for (auto& thread : threads_) {
        if (thread.joinable()) thread.join();
    }
    running_.store(false, std::memory_order_relaxed);
    events_.close();
}

bool GameSession::waitUntilFinished(int timeoutMs) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (outcome() != Outcome::Ongoing || !running_.load(std::memory_order_relaxed)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return outcome() != Outcome::Ongoing;
}

void GameSession::setSpeed(double speed) {
    speed_.store(std::clamp(speed, 0.25, 4.0), std::memory_order_relaxed);
}

int GameSession::currentElapsedMs() const {
    std::lock_guard lock(clockMutex_);
    if (!running_.load(std::memory_order_relaxed)) return elapsedCacheMs_.load(std::memory_order_relaxed);
    const auto now = std::chrono::steady_clock::now();
    auto active = now - startTime_ - pausedTotal_;
    if (paused_.load(std::memory_order_relaxed)) active -= (now - pauseStarted_);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(active).count();
    const double speed = speed_.load(std::memory_order_relaxed);
    return static_cast<int>(static_cast<double>(std::max<long long>(0, ms)) * speed);
}

int GameSession::elapsedMs() const { return currentElapsedMs(); }

bool GameSession::isStopping() const {
    return stopRequested_.load(std::memory_order_relaxed) || stopSource_.stop_requested();
}

bool GameSession::isPaused() const { return paused_.load(std::memory_order_relaxed); }

void GameSession::waitTick(std::chrono::milliseconds duration) {
    const double speed = std::max(0.25, speed_.load(std::memory_order_relaxed));
    const int realMs = std::max(1, static_cast<int>(duration.count() / speed));
    int remaining = realMs;
    while (remaining > 0 && !isStopping()) {
        if (isPaused()) {
            std::unique_lock lock(pauseMutex_);
            pauseChanged_.wait(lock, [this] { return !isPaused() || isStopping(); });
            continue;
        }
        const int slice = std::min(10, remaining);
        std::this_thread::sleep_for(std::chrono::milliseconds(slice));
        remaining -= slice;
    }
    elapsedCacheMs_.store(currentElapsedMs(), std::memory_order_relaxed);
}

double GameSession::random01() {
    std::lock_guard lock(rngMutex_);
    static thread_local std::uniform_real_distribution<double> distribution(0.0, 1.0);
    return distribution(rng_);
}

std::shared_ptr<Character> GameSession::heroById(int id) const {
    if (id < 0 || id >= static_cast<int>(heroes_.size())) return {};
    return heroes_[static_cast<std::size_t>(id)];
}

void GameSession::publish(EventType type, int actorId, int targetId, int value,
                          const QString& text, const QString& mechanism) {
    GameEvent event;
    event.type = type;
    event.actorId = actorId;
    event.targetId = targetId;
    event.value = value;
    event.elapsedMs = currentElapsedMs();
    event.text = text;
    event.mechanism = mechanism;
    events_.publish(std::move(event));
}

void GameSession::setOperation(int id, const QString& operation) {
    threadMonitor_.setOperation(id, operation);
}
void GameSession::completeOperation(int id) { threadMonitor_.completeOperation(id); }
void GameSession::beginWait(int id) { threadMonitor_.beginWait(id); }
void GameSession::endWait(int id) { threadMonitor_.endWait(id); }
void GameSession::setResource(int id, const QString& resource) { threadMonitor_.setResource(id, resource); }

void GameSession::heroLoop(std::shared_ptr<Character> hero, std::stop_token stop) {
    (void)stop;
    const int id = hero->id();
    threadMonitor_.setState(id, QStringLiteral("Esperando barrera de inicio"));
    startBarrier_.arrive_and_wait();
    threadMonitor_.setState(id, QStringLiteral("Ejecutando"));

    while (!isStopping() && outcome() == Outcome::Ongoing) {
        if (cfg_.passiveHeroes) {
            threadMonitor_.setOperation(id, QStringLiteral("Inactivo (demo de derrota)"));
            waitTick(std::chrono::milliseconds(120));
            continue;
        }
        if (isManualHero(id)) {
            const PlayerCommand command = nextCommand(id);
            if (command.action == PlayerAction::None) {
                threadMonitor_.setOperation(id, QStringLiteral("Esperando entrada del jugador"));
                threadMonitor_.beginWait(id);
                waitTick(std::chrono::milliseconds(120));
                threadMonitor_.endWait(id);
            } else {
                handleCommand(*hero, command);
            }
        } else {
            hero->think(*this);
        }
    }
    threadMonitor_.finish(id);
}

void GameSession::bossLoop(std::stop_token stop) {
    (void)stop;
    threadMonitor_.setState(5, QStringLiteral("Esperando barrera de inicio"));
    startBarrier_.arrive_and_wait();
    threadMonitor_.setState(5, QStringLiteral("Ejecutando"));

    while (!isStopping() && outcome() == Outcome::Ongoing) {
        const BossPhase phase = boss_.phase();
        const int interval = phase == BossPhase::Guardian ? 1250
                           : phase == BossPhase::Fury ? 820 : 560;
        waitTick(std::chrono::milliseconds(interval));
        if (isStopping() || outcome() != Outcome::Ongoing) break;

        boss_.chooseAttack(random01());
        const int kind = boss_.lastAttackKind();
        threadMonitor_.setOperation(5, boss_.attackName());
        const int damage = DamageCalculator::bossAttack(boss_, kind, random01(), cfg_.difficulty);

        if (kind == 2) {
            publish(EventType::Special, 5, -1, damage,
                    QStringLiteral("Guardian: %1 (AoE a todos)").arg(boss_.attackName()),
                    QStringLiteral("Ataque de área · hilo del jefe"));
            for (const auto& hero : heroes_) applyBossDamage(hero->id(), damage);
        } else {
            std::vector<int> alive;
            for (const auto& hero : heroes_) if (hero->isAlive()) alive.push_back(hero->id());
            if (!alive.empty()) {
                const int target = alive[static_cast<std::size_t>(random01() * alive.size()) % alive.size()];
                publish(kind == 1 ? EventType::Projectile : EventType::Attack,
                        5, target, damage,
                        QStringLiteral("Guardian: %1 → %2")
                            .arg(boss_.attackName(), heroById(target)->name()),
                        QStringLiteral("Selección de objetivo · RNG protegido"));
                applyBossDamage(target, damage);
            }
        }

        if (boss_.advancePhase()) {
            publish(EventType::Phase, 5, -1, boss_.hp(),
                    QStringLiteral("El Guardián entra en %1").arg(bossPhaseName(boss_.phase())),
                    QStringLiteral("std::atomic::compare_exchange (transición única)"));
        }
        checkOutcome();
        completeOperation(5);
    }
    threadMonitor_.finish(5);
}

void GameSession::applyBossDamage(int heroId, int damage) {
    auto hero = heroById(heroId);
    if (!hero || !hero->isAlive()) return;
    if (DamageCalculator::rollDodge(*hero, random01())) {
        publish(EventType::Synchronization, 5, heroId, 0,
                QStringLiteral("%1 esquiva el ataque").arg(hero->name()),
                QStringLiteral("Operación atómica · probabilidad de esquiva"));
        return;
    }
    const int mitigated = std::max(1, static_cast<int>(
        std::lround(damage * (1.0 - DamageCalculator::mitigation(*hero)))));
    if (!hero->takeDamage(mitigated)) return;
    if (hero->hp() == 0) {
        heroesDown_.fetch_add(1, std::memory_order_relaxed);
        publish(EventType::HeroDown, 5, heroId, mitigated,
                QStringLiteral("%1 ha caído").arg(hero->name()),
                QStringLiteral("Mútex · Character::takeDamage"));
    }
}

bool GameSession::attackBoss(int heroId, int damage, bool special) {
    Q_UNUSED(special);
    if (outcome() != Outcome::Ongoing || damage <= 0) return false;
    const int before = boss_.hp();
    const int after = boss_.applyDamage(damage);
    const int effective = std::max(0, before - after);
    stats_.addDamage(effective);
    publish(EventType::Damage, heroId, 5, damage,
            QStringLiteral("Guardian: %1 / %2 HP%3")
                .arg(after).arg(boss_.maxHp())
                .arg(effective < damage ? QStringLiteral(" (actualización perdida)")
                                        : QString()),
            cfg_.synchronization ? QStringLiteral("Mútex · Boss::applyDamage")
                                 : QStringLiteral("Lectura/escritura atómica separada"));
    checkOutcome();
    return true;
}

bool GameSession::requestPotion(int heroId) {
    auto hero = heroById(heroId);
    if (!hero || !hero->isAlive()) return false;
    if (!potions_.request(heroId)) return false;
    hero->heal(40);
    hero->consumePotion();
    stats_.addPotion();
    return true;
}

bool GameSession::requestStation(int heroId) {
    return station_.acquire(stopSource_.get_token(), heroId);
}

void GameSession::releaseStation(int heroId) {
    station_.release(heroId);
    threadMonitor_.setResource(heroId, QString());
}

bool GameSession::healAlly(int fromId, int targetId, int amount) {
    auto target = heroById(targetId);
    if (!target || !target->isAlive()) return false;
    const int before = target->hp();
    target->heal(amount);
    const int effective = target->hp() - before;
    if (effective <= 0) return false;
    stats_.addHealing(effective);
    if (fromId != targetId) {
        if (auto healer = heroById(fromId)) healer->noteHealing(effective);
    }
    return true;
}

int GameSession::heroHp(int heroId) const {
    auto hero = heroById(heroId);
    return hero ? hero->hp() : 0;
}

int GameSession::weakestAlly(int fromId) const {
    int best = -1;
    double bestRatio = 0.85;
    for (const auto& hero : heroes_) {
        if (!hero->isAlive() || hero->id() == fromId) continue;
        const double ratio = static_cast<double>(hero->hp()) / hero->maxHp();
        if (ratio < bestRatio) { bestRatio = ratio; best = hero->id(); }
    }
    return best;
}

void GameSession::grantReward(int heroId) {
    if (heroId < 0 || heroId >= 5) return;
    if (rewardClaimed_[heroId].test_and_set(std::memory_order_relaxed)) return;
    const int itemId = chest_.claim();
    if (itemId < 0) return;
    auto hero = heroById(heroId);
    hero->inventory().add(static_cast<unsigned long long>(itemId));
    hero->noteReward();
    stats_.addReward();
    publish(EventType::Reward, heroId, -1, itemId,
            QStringLiteral("%1 obtiene «%2»").arg(hero->name(), chest_.itemName(itemId)),
            cfg_.synchronization ? QStringLiteral("Mútex · RewardChest::claim")
                                 : QStringLiteral("Índice atómico separado"));
}

void GameSession::checkOutcome() {
    Outcome expected = Outcome::Ongoing;
    if (boss_.hp() <= 0) {
        if (!outcome_.compare_exchange_strong(expected, Outcome::Victory,
                                              std::memory_order_relaxed)) return;
        boss_.markDefeated();
        chest_.open();
        threadMonitor_.setOperation(5, QStringLiteral("Derrotado"));
        publish(EventType::BossDown, 5, -1, 0,
                QStringLiteral("The Abyss Guardian ha caído"),
                QStringLiteral("CAS · victoria única"));
        publish(EventType::Victory, -1, -1, 0,
                QStringLiteral("¡VICTORIA! El cofre de recompensas se abre"),
                QStringLiteral("Mútex · RewardChest"));

        // Cinco hilos compiten por el cofre tras una barrera: en modo
        // sincronizado cada objeto se entrega una sola vez.
        std::barrier<> rewardBarrier(5);
        std::vector<std::jthread> claimers;
        claimers.reserve(5);
        for (int i = 0; i < 5; ++i) {
            claimers.emplace_back([this, i, &rewardBarrier] {
                rewardBarrier.arrive_and_wait();
                grantReward(i);
            });
        }
        claimers.clear(); // une todos los hilos antes de continuar
        elapsedCacheMs_.store(currentElapsedMs(), std::memory_order_relaxed);
        return;
    }
    bool anyAlive = false;
    for (const auto& hero : heroes_) if (hero->isAlive()) { anyAlive = true; break; }
    if (!anyAlive) {
        if (!outcome_.compare_exchange_strong(expected, Outcome::Defeat,
                                              std::memory_order_relaxed)) return;
        publish(EventType::System, -1, -1, 0,
                QStringLiteral("DERROTA · todos los héroes han caído"),
                QStringLiteral("CAS · derrota única"));
        elapsedCacheMs_.store(currentElapsedMs(), std::memory_order_relaxed);
    }
}

bool GameSession::isManualHero(int id) const {
    return cfg_.mode == GameMode::Manual && id == static_cast<int>(cfg_.manualClass);
}

PlayerCommand GameSession::nextCommand(int id) {
    if (!isManualHero(id)) return {};
    std::lock_guard lock(commandMutex_);
    if (commands_.empty()) return {};
    PlayerCommand command = commands_.front();
    commands_.pop_front();
    return command;
}

void GameSession::submitCommand(PlayerCommand command) {
    if (command.action == PlayerAction::None) return;
    std::lock_guard lock(commandMutex_);
    if (commands_.size() >= 16) commands_.pop_front();
    commands_.push_back(command);
}

void GameSession::setHeroState(int id, HeroState state) {
    if (auto hero = heroById(id)) hero->setState(state);
}

bool GameSession::moveHero(int id, double dx, double dy) {
    auto hero = heroById(id);
    if (!hero) return false;
    hero->moveBy(dx, dy);
    return true;
}

double GameSession::distanceToBoss(int id) const {
    auto hero = heroById(id);
    if (!hero) return 1e9;
    return std::hypot(hero->x() - kBossX, hero->y() - kBossY);
}

void GameSession::setDefending(int id, bool defending) {
    if (auto hero = heroById(id)) hero->setDefending(defending);
}

double GameSession::bossHpRatio() const {
    return static_cast<double>(boss_.hp()) / std::max(1, boss_.maxHp());
}

bool GameSession::manualAttack(int heroId, bool special) {
    auto hero = heroById(heroId);
    if (!hero || !hero->isAlive()) return false;
    if (distanceToBoss(heroId) > 700.0) return false;
    if (special && hero->heroClass() == HeroClass::Healer) {
        for (int i = 0; i < 5; ++i) healAlly(heroId, i, 28);
        publish(EventType::Heal, heroId, -1, 28,
                QStringLiteral("Sanador: curación grupal (+28 HP)"),
                QStringLiteral("Atómico · habilidad especial"));
        return true;
    }
    return hero->performAttack(*this, special);
}

bool GameSession::manualPotion(int heroId) { return requestPotion(heroId); }

bool GameSession::manualStation(int heroId) {
    threadMonitor_.setResource(heroId, QStringLiteral("Estación de curación (semáforo)"));
    threadMonitor_.beginWait(heroId);
    const bool admitted = station_.acquire(stopSource_.get_token(), heroId);
    threadMonitor_.endWait(heroId);
    if (!admitted) return false;
    setHeroState(heroId, HeroState::UsingResource);
    for (int i = 0; i < 5 && !isStopping(); ++i) {
        waitTick(std::chrono::milliseconds(200));
        healAlly(heroId, heroId, 14);
    }
    releaseStation(heroId);
    return true;
}

void GameSession::manualDefend(int heroId, bool value) {
    setDefending(heroId, value);
    setHeroState(heroId, value ? HeroState::Defending : HeroState::Idle);
}

void GameSession::handleCommand(Character& hero, PlayerCommand command) {
    const int id = hero.id();
    threadMonitor_.setOperation(id, QStringLiteral("Ejecutando orden del jugador"));
    switch (command.action) {
    case PlayerAction::MoveUp: moveHero(id, 0.0, -32.0); break;
    case PlayerAction::MoveDown: moveHero(id, 0.0, 32.0); break;
    case PlayerAction::MoveLeft: moveHero(id, -32.0, 0.0); break;
    case PlayerAction::MoveRight: moveHero(id, 32.0, 0.0); break;
    case PlayerAction::BasicAttack: manualAttack(id, false); break;
    case PlayerAction::Special: manualAttack(id, true); break;
    case PlayerAction::Interact: manualStation(id); break;
    case PlayerAction::Potion: manualPotion(id); break;
    case PlayerAction::Defend:
        manualDefend(id, true);
        waitTick(std::chrono::milliseconds(700));
        manualDefend(id, false);
        break;
    case PlayerAction::None: break;
    }
    publish(EventType::Input, id, -1, 0,
            QStringLiteral("Entrada manual: %1").arg(hero.name()),
            QStringLiteral("MessageQueue<PlayerCommand>"));
    completeOperation(id);
}

std::vector<GameEvent> GameSession::drainEvents(std::size_t limit) {
    return events_.drain(limit);
}

Outcome GameSession::outcome() const {
    return outcome_.load(std::memory_order_relaxed);
}

GameSnapshot GameSession::snapshot() const {
    GameSnapshot s;
    const int elapsed = currentElapsedMs();
    s.outcome = outcome();
    s.mode = cfg_.mode;
    s.synchronization = cfg_.synchronization;
    s.paused = isPaused();
    s.running = running_.load(std::memory_order_relaxed);
    s.speed = speed_.load(std::memory_order_relaxed);
    s.elapsedMs = elapsed;
    s.seed = cfg_.seed;
    s.difficultyName = cfg_.difficultyName();

    s.boss.hp = boss_.hp();
    s.boss.maxHp = boss_.maxHp();
    s.boss.phase = boss_.phase();
    s.boss.attack = boss_.attackName();
    s.boss.x = kBossX;
    s.boss.y = kBossY;

    for (const auto& hero : heroes_) {
        s.heroes.push_back(hero->snapshot(elapsed, isManualHero(hero->id())));
    }

    s.resources = potions_.snapshot(station_.capacity(), station_.occupied(),
                                    station_.waiting(), chest_.isOpen(),
                                    chest_.remaining(), chest_.claimed());
    s.resources.stationLocked = station_.lockHeld();
    s.resources.chestLocked = chest_.lockHeld();
    s.sync = sync_.snapshot();
    stats_.fill(s.stats);
    s.threads = threadMonitor_.snapshot();
    for (const auto& thread : s.threads) {
        if (!thread.finished) ++s.stats.threadsActive;
        else ++s.stats.threadsFinished;
        if (thread.state == QStringLiteral("Esperando")) ++s.stats.threadsWaiting;
    }
    s.stats.heroesAlive = static_cast<int>(std::count_if(heroes_.begin(), heroes_.end(),
        [](const auto& h) { return h->isAlive(); }));
    return s;
}

} // namespace bs

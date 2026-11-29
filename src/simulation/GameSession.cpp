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
      lastWallTime_(std::chrono::steady_clock::now()),
      lastSpeed_(cfg_.speed),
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
    lifecycle_.store(BattlePhase::Running, std::memory_order_relaxed);
    stopRequested_.store(false, std::memory_order_relaxed);
    finalized_.store(false, std::memory_order_relaxed);
    rewardsGranted_.store(false, std::memory_order_relaxed);
    heroesDown_.store(0, std::memory_order_relaxed);
    stopSource_ = std::stop_source{};
    stats_.reset();
    {
        std::lock_guard lock(clockMutex_);
        accumulatedMs_ = 0;
        lastWallTime_ = std::chrono::steady_clock::now();
        lastSpeed_ = speed_.load(std::memory_order_relaxed);
    }
    {
        std::lock_guard lock(commandMutex_);
        commands_.clear();
    }
    events_.reopen();
    elapsedCacheMs_.store(0, std::memory_order_relaxed);
    for (auto& flag : rewardClaimed_) flag.clear(std::memory_order_relaxed);
    for (int i = 0; i < 6; ++i) threadMonitor_.resetThread(i);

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
        // Cerramos el intervalo con la velocidad que estaba vigente.
        {
            std::lock_guard clockLock(clockMutex_);
            advanceClockLocked();
            lastWallTime_ = std::chrono::steady_clock::now();
        }
        paused_.store(value, std::memory_order_relaxed);
        if (!isStopping()) {
            lifecycle_.store(value ? BattlePhase::Paused : BattlePhase::Running,
                             std::memory_order_relaxed);
        }
    }
    pauseChanged_.notify_all();
}

void GameSession::togglePause() { pause(!isPaused()); }

void GameSession::shutdownThreads(Outcome finalOutcome, bool closeEvents) {
    stopRequested_.store(true, std::memory_order_relaxed);
    stopSource_.request_stop();
    for (auto& thread : threads_) thread.request_stop();
    pauseChanged_.notify_all();
    station_.shutdown();
    for (auto& thread : threads_) {
        if (thread.joinable()) thread.join();
    }
    threads_.clear();
    {
        std::lock_guard lock(clockMutex_);
        advanceClockLocked();
    }
    elapsedCacheMs_.store(accumulatedMs_, std::memory_order_relaxed);
    running_.store(false, std::memory_order_relaxed);
    if (closeEvents) events_.close();

    switch (finalOutcome) {
    case Outcome::Victory: lifecycle_.store(BattlePhase::Victory, std::memory_order_relaxed); break;
    case Outcome::Defeat:  lifecycle_.store(BattlePhase::Defeat, std::memory_order_relaxed); break;
    case Outcome::Cancelled: lifecycle_.store(BattlePhase::Cancelled, std::memory_order_relaxed); break;
    case Outcome::Ongoing: break;
    }
}

void GameSession::stop() {
    if (finalized_.exchange(true)) return;
    lifecycle_.store(BattlePhase::Finalizing, std::memory_order_relaxed);
    const Outcome current = outcome();
    const Outcome finalOutcome = current == Outcome::Ongoing ? Outcome::Cancelled : current;
    if (current == Outcome::Ongoing) {
        outcome_.store(Outcome::Cancelled, std::memory_order_relaxed);
        publish(EventType::System, -1, -1, 0,
                QStringLiteral("Partida cancelada por el usuario"),
                QStringLiteral("stop_source + condition_variable"));
    }
    shutdownThreads(finalOutcome);
}

void GameSession::finalizeBattle() {
    if (finalized_.exchange(true)) return;
    lifecycle_.store(BattlePhase::Finalizing, std::memory_order_relaxed);
    const Outcome finalOutcome = outcome();
    // Se unen los hilos primero, pero la cola sigue abierta para que los
    // eventos de recompensa puedan publicarse. Solo después se cierra.
    shutdownThreads(finalOutcome, false);
    if (finalOutcome == Outcome::Victory && !rewardsGranted_.exchange(true)) grantRewards();
    events_.close();
    // Los eventos de recompensa se publican después de unir los hilos; se
    // drenan en la siguiente llamada del controlador antes de guardar.
}

bool GameSession::waitUntilFinished(int timeoutMs) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (outcome() != Outcome::Ongoing || !running_.load(std::memory_order_relaxed)) {
            finalizeBattle();
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (outcome() != Outcome::Ongoing) finalizeBattle();
    return outcome() != Outcome::Ongoing;
}

void GameSession::setSpeed(double speed) {
    const double value = std::clamp(speed, 0.25, 4.0);
    std::lock_guard lock(clockMutex_);
    advanceClockLocked();
    lastWallTime_ = std::chrono::steady_clock::now();
    lastSpeed_ = value;
    speed_.store(value, std::memory_order_relaxed);
}

void GameSession::advanceClockLocked() {
    if (!running_.load(std::memory_order_relaxed) || paused_.load(std::memory_order_relaxed)) return;
    const auto now = std::chrono::steady_clock::now();
    const auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastWallTime_).count();
    if (delta > 0) accumulatedMs_ += static_cast<long long>(
        std::llround(static_cast<double>(delta) * lastSpeed_));
    lastWallTime_ = now;
}

int GameSession::currentElapsedMs() const {
    std::lock_guard lock(clockMutex_);
    const_cast<GameSession*>(this)->advanceClockLocked();
    return static_cast<int>(std::max<long long>(0, accumulatedMs_));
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
                threadMonitor_.beginWait(id, QStringLiteral("Esperando entrada del jugador"));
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
            // Aviso previo: el jugador tiene una ventana para reposicionarse.
            publish(EventType::Telegraph, 5, -1, 220,
                    QStringLiteral("⚠ %1: ¡sal del área!").arg(boss_.attackName()),
                    QStringLiteral("Aviso de área · 220 ms"));
            waitTick(std::chrono::milliseconds(220));
            if (isStopping() || outcome() != Outcome::Ongoing) break;
            publish(EventType::Special, 5, -1, damage,
                    QStringLiteral("Guardian: %1 (AoE)").arg(boss_.attackName()),
                    QStringLiteral("Ataque de área · posición del héroe"));
            for (const auto& hero : heroes_) {
                const double distance = std::hypot(hero->x() - kBossX, hero->y() - kBossY);
                const double factor = distance <= 260.0 ? 1.0 : 0.45;
                applyBossDamage(hero->id(), damage, factor);
            }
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

void GameSession::applyBossDamage(int heroId, int damage, double distanceFactor) {
    auto hero = heroById(heroId);
    if (!hero || !hero->isAlive()) return;
    if (DamageCalculator::rollDodge(*hero, random01())) {
        publish(EventType::Synchronization, 5, heroId, 0,
                QStringLiteral("%1 esquiva el ataque").arg(hero->name()),
                QStringLiteral("Operación atómica · probabilidad de esquiva"));
        return;
    }
    const int mitigated = std::max(1, static_cast<int>(std::lround(
        damage * std::clamp(distanceFactor, 0.1, 1.0)
              * (1.0 - DamageCalculator::mitigation(*hero)))));
    if (!hero->takeDamage(mitigated)) return;
    if (hero->hp() == 0) {
        heroesDown_.fetch_add(1, std::memory_order_relaxed);
        publish(EventType::HeroDown, 5, heroId, mitigated,
                QStringLiteral("%1 ha caído").arg(hero->name()),
                QStringLiteral("Mútex · Character::takeDamage"));
    }
}

int GameSession::attackBoss(int heroId, int damage, bool special) {
    Q_UNUSED(special);
    if (outcome() != Outcome::Ongoing || damage <= 0) return 0;

    // Una sola operación devuelve lectura, escritura, daño efectivo y estado.
    const BossDamageResult result = boss_.applyDamageDetailed(damage);
    if (result.effective > 0) stats_.addDamage(result.effective);

    QString note;
    if (result.conflict) note = QStringLiteral(" (conflicto lógico observado)");
    else if (result.effective < result.requested && !result.defeated)
        note = QStringLiteral(" (daño parcial)");

    publish(EventType::Damage, heroId, 5, result.effective,
            QStringLiteral("Guardian: %1 / %2 HP%3")
                .arg(result.currentHp).arg(boss_.maxHp()).arg(note),
            cfg_.synchronization ? QStringLiteral("Mútex · Boss::applyDamageDetailed")
                                 : QStringLiteral("Lectura/escritura atómica separada"));
    checkOutcome();
    return result.effective;
}

int GameSession::requestPotion(int heroId) {
    auto hero = heroById(heroId);
    if (!hero || !hero->isAlive() || hero->hp() >= hero->maxHp()) return 0;
    if (!potions_.request(heroId)) return 0;

    const HealResult heal = hero->healDetailed(40);
    if (heal.applied <= 0) {
        potions_.release(heroId);  // no se desperdicia en un héroe lleno/eliminado
        return 0;
    }
    hero->consumePotion();
    stats_.addPotion();
    stats_.addHealing(heal.applied);
    hero->noteHealing(heal.applied);
    publish(EventType::Heal, heroId, heroId, heal.applied,
            QStringLiteral("%1 recibe +%2 HP de la poción").arg(hero->name()).arg(heal.applied),
            QStringLiteral("Mútex · PotionPool::request"));
    return heal.applied;
}

bool GameSession::requestStation(int heroId) {
    return station_.acquire(stopSource_.get_token(), heroId);
}

void GameSession::releaseStation(int heroId) {
    station_.release(heroId);
    threadMonitor_.setResource(heroId, QString());
}

int GameSession::healAlly(int fromId, int targetId, int amount) {
    auto target = heroById(targetId);
    if (!target || !target->isAlive()) return 0;
    const HealResult result = target->healDetailed(amount);
    if (result.applied <= 0) return 0;
    stats_.addHealing(result.applied);
    // La curación proporcionada se atribuye a quien la realiza, no a quien la recibe.
    if (auto healer = heroById(fromId)) healer->noteHealing(result.applied);
    publish(EventType::Heal, fromId, targetId, result.applied,
            QStringLiteral("%1 cura a %2: +%3 HP")
                .arg(fromId >= 0 ? heroById(fromId)->name() : QStringLiteral("Sistema"),
                     target->name()).arg(result.applied),
            QStringLiteral("Mútex · healDetailed (curación efectiva)"));
    return result.applied;
}

int GameSession::heroHp(int heroId) const {
    auto hero = heroById(heroId);
    return hero ? hero->hp() : 0;
}

int GameSession::heroMaxHp(int heroId) const {
    auto hero = heroById(heroId);
    return hero ? hero->maxHp() : 0;
}

int GameSession::attackRange(int heroId) const {
    auto hero = heroById(heroId);
    return hero ? DamageCalculator::attackRange(hero->heroClass()) : 0;
}

bool GameSession::inAttackRange(int heroId) const {
    return distanceToBoss(heroId) <= static_cast<double>(attackRange(heroId));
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

void GameSession::grantRewards() {
    chest_.open();
    publish(EventType::Reward, -1, -1, chest_.remaining(),
            QStringLiteral("Cofre abierto: %1 objetos disponibles").arg(chest_.remaining()),
            cfg_.synchronization ? QStringLiteral("Mútex · RewardChest::open")
                                 : QStringLiteral("Índice atómico separado"));

    // Barrera real: los cinco héroes compiten por el cofre solo después de
    // que el resto de hilos del combate ya han terminado.
    std::barrier<> rewardBarrier(5);
    std::vector<std::jthread> claimers;
    claimers.reserve(5);
    for (int i = 0; i < 5; ++i) {
        claimers.emplace_back([this, i, &rewardBarrier] {
            rewardBarrier.arrive_and_wait();
            grantReward(i);
        });
    }
    claimers.clear();
    elapsedCacheMs_.store(currentElapsedMs(), std::memory_order_relaxed);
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
        threadMonitor_.setOperation(5, QStringLiteral("Derrotado"));
        publish(EventType::BossDown, 5, -1, 0,
                QStringLiteral("The Abyss Guardian ha caído"),
                QStringLiteral("CAS · victoria única"));
        publish(EventType::Victory, -1, -1, 0,
                QStringLiteral("¡VICTORIA! Repartiendo recompensas…"),
                QStringLiteral("CAS · desenlace único"));
        // El cofre se abre y se reparte SOLO en finalizeBattle(), después de
        // unir los hilos de juego. Así ningún hilo sigue compitiendo cuando se
        // publica la instantánea definitiva.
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

bool GameSession::submitCommand(PlayerCommand command) {
    if (command.action == PlayerAction::None) return false;
    // Las órdenes en pausa se descartan: no se acumulan acciones para
    // ejecutar en cuanto se reanude la simulación.
    if (isPaused() || isStopping() || outcome() != Outcome::Ongoing) return false;

    const bool movement = command.action == PlayerAction::MoveUp
                          || command.action == PlayerAction::MoveDown
                          || command.action == PlayerAction::MoveLeft
                          || command.action == PlayerAction::MoveRight;
    const std::size_t limit = movement ? 4 : 8;
    std::lock_guard lock(commandMutex_);
    if (commands_.size() >= limit) {
        // Nunca se descarta una acción importante para dejar sitio a un movimiento.
        if (movement) return false;
        commands_.pop_front();
    }
    commands_.push_back(command);
    return true;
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
    if (!hero || !hero->isAlive() || outcome() != Outcome::Ongoing) return false;
    if (!inAttackRange(heroId)) {
        publish(EventType::Hint, heroId, -1, attackRange(heroId),
                QStringLiteral("%1 está fuera de alcance (%2 u.) · usa WASD")
                    .arg(hero->name()).arg(attackRange(heroId)),
                QStringLiteral("Control manual · alcance por clase"));
        return false;
    }
    if (special && hero->heroClass() == HeroClass::Healer) {
        if (!hero->canUseSpecial(*this)) {
            publish(EventType::Hint, heroId, -1, 0,
                    QStringLiteral("Curación grupal en enfriamiento"),
                    QStringLiteral("Atómico · cooldown"));
            return false;
        }
        int totalApplied = 0;
        for (int i = 0; i < 5; ++i) totalApplied += healAlly(heroId, i, 28);
        hero->triggerSpecialCooldown(*this);
        publish(EventType::Heal, heroId, -1, totalApplied,
                QStringLiteral("Sanador: curación grupal (+%1 HP efectivos)").arg(totalApplied),
                QStringLiteral("Atómico · habilidad especial"));
        return totalApplied > 0;
    }
    if (special && !hero->canUseSpecial(*this)) {
        publish(EventType::Hint, heroId, -1, 0,
                QStringLiteral("%1: habilidad en enfriamiento").arg(hero->name()),
                QStringLiteral("Atómico · cooldown"));
        return false;
    }
    // forceSpecial=true: la Q siempre dispara la habilidad si está lista,
    // sin depender del RNG que usa la IA automática.
    return hero->performAttack(*this, special, special);
}

bool GameSession::manualPotion(int heroId) { return requestPotion(heroId) > 0; }

bool GameSession::manualStation(int heroId) {
    threadMonitor_.setResource(heroId, QStringLiteral("Estación de curación (semáforo)"));
    threadMonitor_.beginWait(heroId, QStringLiteral("Esperando permiso de estación"));
    const bool admitted = station_.acquire(stopSource_.get_token(), heroId);
    threadMonitor_.endWait(heroId);
    if (!admitted) {
        threadMonitor_.setResource(heroId, QString());
        return false;
    }
    setHeroState(heroId, HeroState::UsingResource);
    int totalApplied = 0;
    for (int i = 0; i < 5 && !isStopping(); ++i) {
        waitTick(std::chrono::milliseconds(200));
        totalApplied += healAlly(heroId, heroId, 14);
    }
    releaseStation(heroId);
    return totalApplied > 0;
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
    s.lifecycle = lifecycle_.load(std::memory_order_relaxed);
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

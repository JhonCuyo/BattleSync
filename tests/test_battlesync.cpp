#include "BattleContext.h"
#include "Boss.h"
#include "Character.h"
#include "CsvRepository.h"
#include "DamageCalculator.h"
#include "EventDispatcher.h"
#include "ExperimentRunner.h"
#include "GameSession.h"
#include "HeroClasses.h"
#include "Inventory.h"
#include "MessageQueue.h"
#include "SharedResources.h"
#include "SpinLock.h"
#include "SynchronizationManager.h"
#include "ThreadMonitor.h"
#include <QCoreApplication>
#include <QFile>
#include <QSet>
#include <QStandardPaths>
#include <QDebug>
#include <QTemporaryDir>
#include <atomic>
#include <chrono>
#include <functional>
#include <iostream>
#include <set>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using namespace bs;

namespace {
int failures = 0;
int executed = 0;

#define CHECK(condition, message)                                                    \
    do {                                                                             \
        ++checks;                                                                    \
        if (!(condition)) {                                                          \
            ++failures;                                                              \
            std::cerr << "  FAIL: " << (message) << " (linea " << __LINE__ << ")\n"; \
        }                                                                            \
    } while (false)

void runTest(const char* name, const std::function<void(int&)>& test) {
    std::cout << "[TEST] " << name << "\n" << std::flush;
    int checks = 0;
    test(checks);
    ++executed;
    if (checks == 0) {
        ++failures;
        std::cerr << "  FAIL: prueba sin verificaciones\n";
    }
}

GameConfiguration quickConfig(bool sync, int bossHp = 600) {
    GameConfiguration config;
    config.synchronization = sync;
    config.bossHp = bossHp;
    config.speed = 4.0;
    config.initialPotions = 5;
    config.stationCapacity = 2;
    config.seed = 4242;
    return config;
}
} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication application(argc, argv);

    runTest("01 Creación de personajes", [](int& checks) {
        auto heroes = createHeroes(1);
        CHECK(heroes.size() == 5, "deben crearse 5 heroes");
        CHECK(heroes[0]->heroClass() == HeroClass::Warrior, "el primero es Guerrero");
        CHECK(heroes[4]->heroClass() == HeroClass::Healer, "el ultimo es Sanador");
        CHECK(heroes[0]->maxHp() == 180 && heroes[1]->maxHp() == 100,
              "vidas maximas por clase");
        CHECK(heroes[0]->potions() == 2, "pocion inicial mas la creada por la fabrica");
    });

    runTest("02 Cálculo de daño", [](int& checks) {
        auto heroes = createHeroes(0);
        const auto normal = DamageCalculator::heroAttack(*heroes[0], false, 0.9, 0.9, 1);
        const auto special = DamageCalculator::heroAttack(*heroes[0], true, 0.9, 0.9, 1);
        CHECK(normal.damage == 25, "danio base del guerrero");
        CHECK(special.damage > normal.damage, "la habilidad aumenta el danio");
        const auto crit = DamageCalculator::heroAttack(*heroes[2], false, 0.01, 0.9, 1);
        CHECK(crit.critical, "critico del arquero con RNG bajo");
        CHECK(DamageCalculator::dodgeChance(HeroClass::Assassin) > 0.25,
              "el asesino esquiva mas");
    });

    runTest("03 Ataques simultáneos", [](int& checks) {
        SynchronizationManager sync;
        Boss boss(10000, true, sync);
        std::vector<std::jthread> threads;
        for (int t = 0; t < 8; ++t) {
            threads.emplace_back([&] {
                for (int i = 0; i < 100; ++i) boss.applyDamage(10);
            });
        }
        threads.clear();
        CHECK(boss.hp() == 2000, "8000 puntos de danio concurrentes contabilizados");
    });

    runTest("04 Protección de la vida del jefe", [](int& checks) {
        SynchronizationManager sync;
        Boss protectedBoss(100000, true, sync);
        Boss unsafeBoss(100000, false, sync);
        auto attack = [](Boss& target, int count) {
            std::vector<std::jthread> threads;
            for (int t = 0; t < 8; ++t)
                threads.emplace_back([&] {
                    for (int i = 0; i < count; ++i) target.applyDamage(20);
                });
            threads.clear();
        };
        attack(protectedBoss, 150);
        attack(unsafeBoss, 150);
        CHECK(protectedBoss.hp() == 76000, "sin perdida con mutex");
        CHECK(unsafeBoss.hp() >= protectedBoss.hp(),
              "la demo sin sincronizacion pierde actualizaciones (nunca gana)");
    });

    runTest("05 Cambios de fase", [](int& checks) {
        SynchronizationManager sync;
        Boss boss(1000, true, sync);
        boss.applyDamage(550);
        CHECK(boss.phase() == BossPhase::Guardian, "aun en fase 1 antes de verificar");
        CHECK(boss.advancePhase(), "transicion a Fury");
        CHECK(boss.phase() == BossPhase::Fury, "fase 2 al 45%");
        boss.applyDamage(300);
        CHECK(boss.advancePhase(), "transicion a Abyss");
        CHECK(boss.phase() == BossPhase::Abyss, "fase 3 al 15%");
        boss.applyDamage(150);
        CHECK(boss.advancePhase(), "transicion a derrotado");
        CHECK(boss.phase() == BossPhase::Defeated, "fase final");
        CHECK(!boss.advancePhase(), "la transicion no se repite");
    });

    runTest("06 Funcionamiento de habilidades", [](int& checks) {
        auto heroes = createHeroes(0);
        CHECK(DamageCalculator::specialMultiplier(HeroClass::Warrior) > 2.0,
              "golpe devastador");
        CHECK(DamageCalculator::specialMultiplier(HeroClass::Mage) > 2.0,
              "explosion arcana");
        CHECK(DamageCalculator::specialMultiplier(HeroClass::Assassin) > 2.0,
              "ataque doble");
        CHECK(DamageCalculator::specialCooldown(HeroClass::Assassin) <
                  DamageCalculator::specialCooldown(HeroClass::Mage),
              "cooldown del asesino menor");
    });

    runTest("07 Curación de aliados", [](int& checks) {
        auto heroes = createHeroes(0);
        heroes[2]->takeDamage(60);
        const int before = heroes[2]->hp();
        CHECK(heroes[2]->heal(25), "la curacion se aplica");
        CHECK(heroes[2]->hp() == before + 25, "vida restaurada exactamente");
        CHECK(heroes[2]->healingDone() == 25, "estadistica de curacion");
        CHECK(!heroes[2]->heal(1000), "no excede la vida maxima");
    });

    runTest("08 Consumo de pociones", [](int& checks) {
        SynchronizationManager sync;
        PotionPool pool(5, true, sync);
        for (int i = 0; i < 5; ++i) CHECK(pool.request(i), "pocion disponible");
        CHECK(!pool.request(6), "no hay pociones restantes");
        CHECK(pool.available() == 0, "existencias a cero");
    });

    runTest("09 Capacidad de la estación", [](int& checks) {
        SynchronizationManager sync;
        HealingStation station(2, true, sync);
        const std::stop_token never{};
        CHECK(station.acquire(never, 1), "primer permiso");
        CHECK(station.acquire(never, 2), "segundo permiso");
        CHECK(station.occupied() == 2, "capacidad maxima ocupada");
        CHECK(station.capacity() == 2, "capacidad configurada");
        station.release(1);
        CHECK(station.occupied() == 1, "liberacion correcta");
        station.release(2);
        station.shutdown();
    });

    runTest("10 Entrega única de recompensas", [](int& checks) {
        SynchronizationManager sync;
        RewardChest chest(true, sync);
        chest.open();
        QSet<int> ids;
        for (int i = 0; i < 6; ++i) {
            const int id = chest.claim();
            CHECK(id > 0, "objeto entregado");
            CHECK(!ids.contains(id), "identificador unico");
            ids.insert(id);
        }
        CHECK(chest.claim() == -1, "no hay mas objetos");
        CHECK(chest.remaining() == 0, "cofre vacio");
    });

    runTest("11 Contadores atómicos", [](int& checks) {
        SynchronizationManager sync;
        std::vector<std::jthread> threads;
        for (int t = 0; t < 8; ++t)
            threads.emplace_back([&] {
                for (int i = 0; i < 1000; ++i) sync.noteLockAcquired();
            });
        threads.clear();
        CHECK(sync.snapshot().lockAcquisitions == 8000, "8000 adquisiciones exactas");
    });

    runTest("12 Funcionamiento de monitores", [](int& checks) {
        ThreadMonitor monitor;
        monitor.registerThread(1, QStringLiteral("Guerrero"));
        monitor.setOperation(1, QStringLiteral("Atacando"));
        monitor.beginWait(1);
        std::this_thread::sleep_for(15ms);
        const auto snapshot = monitor.snapshot();
        CHECK(snapshot.size() == 1, "un hilo registrado");
        CHECK(snapshot[0].waitMs >= 0, "tiempo de espera medido");
        CHECK(snapshot[0].operation == QStringLiteral("Atacando"), "operacion real");
        monitor.endWait(1);
        monitor.completeOperation(1);
        monitor.finish(1);
        CHECK(monitor.snapshot()[0].finished, "hilo finalizado");
    });

    runTest("13 Funcionamiento de spinlocks", [](int& checks) {
        SpinLock spin;
        std::atomic<int> counter{0};
        std::barrier<> startBarrier(4);
        std::vector<std::jthread> threads;
        // Se alarga ligeramente la sección crítica para que la contención
        // sea observable de forma determinista en cualquier máquina.
        for (int t = 0; t < 4; ++t)
            threads.emplace_back([&] {
                startBarrier.arrive_and_wait();
                for (int i = 0; i < 500; ++i) {
                    SpinGuard guard(spin);
                    counter.fetch_add(1, std::memory_order_relaxed);
                    std::this_thread::sleep_for(std::chrono::microseconds(10));
                }
            });
        threads.clear();
        CHECK(counter.load() == 2000, "incrementos protegidos exactos");
        CHECK(spin.spins() > 0, "se registro contencion");
    });

    runTest("14 Paso de mensajes", [](int& checks) {
        MessageQueue<int> queue(128);
        for (int i = 0; i < 100; ++i) CHECK(queue.push(i), "mensaje encolado");
        std::vector<int> received;
        const auto n = queue.drain(100, received);
        CHECK(n == 100, "100 mensajes drenados");
        CHECK(received.front() == 0 && received.back() == 99, "orden FIFO");
        CHECK(queue.size() == 0, "cola vacia");
        queue.close();
        int value = -1;
        CHECK(!queue.pop(value, std::stop_token{}), "cierre ordenado");
    });

    runTest("15 Experimentos de concurrencia", [](int& checks) {
        for (int i = 0; i < 6; ++i) {
            ExperimentRequest request;
            request.index = i;
            request.synchronized = true;
            request.workers = 4;
            request.capacity = 2;
            request.iterations = 500;
            request.repetitions = 1;
            const auto result = ExperimentRunner::run(request);
            CHECK(result.passed, qPrintable(QStringLiteral("experimento %1 correcto").arg(i + 1)));
            CHECK(!result.log.isEmpty(), "registro de eventos generado");
        }
    });

    runTest("16 Inicio de partida", [](int& checks) {
        GameSession session(quickConfig(true));
        session.start();
        const auto snapshot = session.snapshot();
        CHECK(snapshot.running, "partida en ejecucion");
        CHECK(snapshot.threads.size() == 6, "seis hilos registrados");
        CHECK(snapshot.heroes.size() == 5, "cinco heroes");
        session.stop();
    });

    runTest("17 Pausa y reanudación", [](int& checks) {
        GameSession session(quickConfig(true));
        session.start();
        session.pause(true);
        CHECK(session.snapshot().paused, "pausa activa");
        const int before = session.elapsedMs();
        std::this_thread::sleep_for(120ms);
        CHECK(std::abs(session.elapsedMs() - before) <= 2, "el reloj no avanza pausado");
        session.pause(false);
        CHECK(!session.snapshot().paused, "reanudacion");
        session.stop();
    });

    runTest("18 Reinicio", [](int& checks) {
        GameSession session(quickConfig(true));
        session.start();
        std::this_thread::sleep_for(80ms);
        session.stop();
        session.start();
        CHECK(session.snapshot().running, "segundo inicio");
        CHECK(session.snapshot().outcome == Outcome::Ongoing, "estado reiniciado");
        session.stop();
        CHECK(!session.snapshot().running, "detencion final");
    });

    runTest("19 Cancelación", [](int& checks) {
        SynchronizationManager sync;
        HealingStation station(1, true, sync);
        std::stop_source source;
        CHECK(station.acquire(source.get_token(), 1), "unico permiso adquirido");
        std::atomic<bool> finished{false};
        std::jthread waiter([&] {
            station.acquire(source.get_token(), 2);
            finished.store(true, std::memory_order_relaxed);
        });
        std::this_thread::sleep_for(40ms);
        CHECK(station.waiting() == 1, "segundo hilo esperando");
        source.request_stop();
        waiter.join();
        CHECK(finished.load(), "la espera se cancela correctamente");
        station.release(1);
        station.shutdown();
    });

    runTest("20 Victoria", [](int& checks) {
        GameSession session(quickConfig(true, 450));
        session.start();
        const bool finished = session.waitUntilFinished(25000);
        const auto snapshot = session.snapshot();
        CHECK(finished, "la batalla finaliza");
        CHECK(snapshot.outcome == Outcome::Victory, "victoria obtenida");
        CHECK(snapshot.boss.hp == 0, "vida del jefe a cero");
        session.stop();
    });

    runTest("21 Derrota", [](int& checks) {
        GameConfiguration config = quickConfig(true, 5000);
        config.difficulty = 2;
        config.passiveHeroes = true;
        GameSession session(config);
        session.start();
        const bool finished = session.waitUntilFinished(25000);
        const auto snapshot = session.snapshot();
        CHECK(finished, "la batalla finaliza");
        CHECK(snapshot.outcome == Outcome::Defeat, "derrota detectada");
        CHECK(snapshot.stats.heroesAlive == 0, "todos los heroes cayeron");
        session.stop();
    });

    runTest("22 Persistencia CSV", [](int& checks) {
        CsvRepository repository;
        const auto files = {repository.matchesPath(), repository.charactersPath(),
                            repository.statisticsPath(), repository.eventsPath(),
                            repository.experimentsPath()};
        for (const auto& file : files) CHECK(QFile::exists(file), "archivo CSV creado");
        GameSnapshot snapshot;
        snapshot.outcome = Outcome::Victory;
        snapshot.elapsedMs = 1234;
        std::vector<HeroSnapshot> heroes;
        auto created = createHeroes(0);
        for (const auto& hero : created) heroes.push_back(hero->snapshot(0, false));
        snapshot.heroes = heroes;
        QVector<GameEvent> events;
        GameEvent event;
        event.text = QStringLiteral("prueba, con comas y \"comillas\"");
        events.push_back(event);
        repository.saveMatch(QStringLiteral("test-partida-01"), snapshot, events);
        bool found = false;
        for (const auto& match : repository.loadMatches()) {
            if (match.id == QStringLiteral("test-partida-01")) {
                found = true;
                CHECK(match.characters.size() == 5, "cinco personajes persistidos");
            }
        }
        CHECK(found, "partida recuperada del CSV");
    });

    runTest("23 Recuperación del historial", [](int& checks) {
        CsvRepository repository;
        bool found = false;
        for (const auto& match : repository.loadMatches())
            if (match.id == QStringLiteral("test-partida-01")) found = true;
        CHECK(found, "una nueva instancia lee el historial");
        CHECK(repository.exportStatistics(QStandardPaths::writableLocation(
                  QStandardPaths::TempLocation) + QStringLiteral("/battlesync_test_export.csv")),
              "exportacion CSV");
    });

    runTest("24 Finalización segura de hilos", [](int& checks) {
        GameSession session(quickConfig(true));
        session.start();
        std::this_thread::sleep_for(100ms);
        session.stop();
        const auto threads = session.snapshot().threads;
        CHECK(threads.size() == 6, "seis hilos");
        for (const auto& thread : threads) CHECK(thread.finished, "hilo finalizado");
    });

    runTest("25 Cierre durante una batalla", [](int& checks) {
        GameSession session(quickConfig(false, 2000));
        session.start();
        std::this_thread::sleep_for(300ms);
        const auto start = std::chrono::steady_clock::now();
        session.stop();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        CHECK(elapsed < 1s, "la detencion no bloquea la interfaz");
        CHECK(!session.snapshot().running, "partida detenida");
    });

    runTest("26 Ejecución consecutiva de partidas", [](int& checks) {
        for (int i = 0; i < 3; ++i) {
            GameSession session(quickConfig(true, 1000));
            session.start();
            std::this_thread::sleep_for(120ms);
            session.stop();
            const auto threads = session.snapshot().threads;
            CHECK(threads.size() == 6, "seis hilos en la partida " + std::to_string(i));
        }
    });

    runTest("27 Recursos agotados", [](int& checks) {
        SynchronizationManager sync;
        PotionPool pool(1, true, sync);
        CHECK(pool.request(1), "ultima pocion");
        CHECK(!pool.request(2), "agotada");
        HealingStation station(1, true, sync);
        const std::stop_token never{};
        CHECK(station.acquire(never, 1), "ultima plaza");
        station.release(1);
        RewardChest chest(true, sync);
        CHECK(chest.claim() == -1, "cofre cerrado sin recompensas");
    });

    runTest("28 Prevención de duplicación de objetos", [](int& checks) {
        SynchronizationManager sync;
        RewardChest chest(true, sync);
        chest.open();
        std::set<int> ids;
        std::mutex mutex;
        std::vector<std::jthread> threads;
        for (int t = 0; t < 6; ++t) {
            threads.emplace_back([&] {
                const int id = chest.claim();
                if (id > 0) {
                    std::lock_guard lock(mutex);
                    ids.insert(id);
                }
            });
        }
        threads.clear();
        CHECK(ids.size() == 6, "seis objetos distintos");
        CHECK(sync.snapshot().conflicts == 0, "sin conflictos con sincronizacion");
    });

    runTest("29 Configuraciones inválidas", [](int& checks) {
        GameConfiguration config;
        config.speed = -5.0;
        config.initialPotions = 100;
        config.stationCapacity = 99;
        config.difficulty = 42;
        config.bossHp = -1;
        config.seed = 0;
        const auto safe = config.sanitized();
        CHECK(safe.speed >= 0.25 && safe.speed <= 4.0, "velocidad limitada");
        CHECK(safe.initialPotions <= 10, "pociones limitadas");
        CHECK(safe.stationCapacity <= 4, "capacidad limitada");
        CHECK(safe.difficulty <= 2, "dificultad limitada");
        CHECK(safe.bossHp >= 500, "vida minima del jefe");
        CHECK(safe.seed > 0, "semilla valida");
    });

    runTest("30 Pruebas de estrés concurrente", [](int& checks) {
        SynchronizationManager sync;
        Boss boss(1000000, true, sync);
        PotionPool potions(2000, true, sync);
        SpinLock spin;
        std::atomic<int> spinCounter{0};
        std::mutex queueMutex;
        MessageQueue<int> queue(8192);
        std::vector<std::jthread> threads;
        for (int t = 0; t < 8; ++t) {
            threads.emplace_back([&] {
                for (int i = 0; i < 500; ++i) {
                    boss.applyDamage(1);
                    potions.request(0);
                    queue.push(i);
                    SpinGuard guard(spin);
                    spinCounter.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        threads.clear();
        CHECK(boss.hp() == 996000, "danio exacto bajo estres");
        CHECK(spinCounter.load() == 4000, "spinlock exacto bajo estres");
        CHECK(queue.size() == 4000, "todos los mensajes entregados");
        CHECK(sync.snapshot().conflicts == 0, "sin conflictos logicos");
        Q_UNUSED(queueMutex);
    });

    // ---------------------------------------------------------------------
    // V2.0: verificaciones específicas de las correcciones auditadas.
    // ---------------------------------------------------------------------

    runTest("31 Reloj acumulativo con cambio de velocidad", [](int& checks) {
        GameConfiguration config = quickConfig(true, 2000);
        GameSession session(config);
        session.start();
        std::this_thread::sleep_for(80ms);
        const int before = session.elapsedMs();
        session.setSpeed(4.0);
        std::this_thread::sleep_for(80ms);
        const int after = session.elapsedMs();
        session.stop();
        CHECK(before > 0, "el reloj avanza desde el inicio");
        CHECK(after > before, "el reloj sigue avanzando tras cambiar velocidad");
        CHECK(after - before < 600, "el cambio de velocidad no desplaza el reloj");
        CHECK(after < 900, "no se multiplica todo el tiempo acumulado");
    });

    runTest("32 Resultado detallado de daño coherente", [](int& checks) {
        SynchronizationManager sync;
        Boss boss(100, true, sync);
        const auto first = boss.applyDamageDetailed(30);
        CHECK(first.previousHp == 100, "lectura correcta antes del golpe");
        CHECK(first.effective == 30, "daño efectivo informado");
        CHECK(first.currentHp == 70, "vida resultante coherente");
        CHECK(boss.hp() == 70, "la vida observable coincide con el resultado");
        CHECK(!first.conflict, "sin solapamiento no hay conflicto");
        const auto finalHit = boss.applyDamageDetailed(999);
        CHECK(finalHit.effective == 70, "el exceso de daño no se contabiliza");
        CHECK(finalHit.currentHp == 0 && finalHit.defeated, "golpe final detectado");
    });

    runTest("33 Cancelación y ciclo de vida explícito", [](int& checks) {
        GameConfiguration config = quickConfig(true, 2000);
        GameSession session(config);
        session.start();
        std::this_thread::sleep_for(30ms);
        session.stop();
        const auto snapshot = session.snapshot();
        CHECK(snapshot.outcome == Outcome::Cancelled, "la cancelación es un desenlace");
        CHECK(snapshot.lifecycle == BattlePhase::Cancelled, "fase de ciclo de vida cancelada");
        CHECK(!snapshot.running, "la partida ya no está en ejecución");
        CHECK(snapshot.stats.threadsFinished >= 6, "los seis hilos se unieron");
        CHECK(!session.submitCommand({PlayerAction::BasicAttack}),
              "no se aceptan órdenes tras cancelar");
    });

    runTest("34 Finalización idempotente con recompensas", [](int& checks) {
        GameConfiguration config = quickConfig(true, 30);
        GameSession session(config);
        session.start();
        CHECK(session.waitUntilFinished(5000), "la victoria se alcanza");
        const auto snapshot = session.snapshot();
        CHECK(snapshot.outcome == Outcome::Victory, "desenlace de victoria");
        CHECK(snapshot.lifecycle == BattlePhase::Victory, "fase final de victoria");
        CHECK(snapshot.resources.rewardsClaimed == 5, "cinco recompensas entregadas");
        int rewarded = 0;
        for (const auto& hero : snapshot.heroes) rewarded += hero.rewards;
        CHECK(rewarded == 5, "cada héroe recibe un objeto");
        session.finalizeBattle();
        session.finalizeBattle();
        CHECK(session.snapshot().resources.rewardsClaimed == 5,
              "finalizar dos veces no duplica recompensas");
    });

    runTest("35 Eventos finales posteriores al cierre", [](int& checks) {
        GameConfiguration config = quickConfig(true, 30);
        GameSession session(config);
        session.start();
        CHECK(session.waitUntilFinished(5000), "partida finalizada");
        const auto events = session.drainEvents(300);
        std::size_t victoryIndex = events.size();
        std::size_t rewardIndex = events.size();
        int rewardEvents = 0;
        for (std::size_t i = 0; i < events.size(); ++i) {
            if (events[i].type == EventType::Victory) victoryIndex = i;
            if (events[i].type == EventType::Reward) {
                rewardIndex = std::min(rewardIndex, i);
                ++rewardEvents;
            }
        }
        CHECK(victoryIndex < events.size(), "se publicó la victoria");
        CHECK(rewardEvents == 6, "apertura más cinco entregas");
        CHECK(rewardIndex > victoryIndex, "las recompensas se publican tras el desenlace");
        CHECK(session.drainEvents(300).empty(), "el drenaje final vacía la cola");
    });

    runTest("36 Poción rechazada devuelve el recurso", [](int& checks) {
        GameConfiguration config = quickConfig(true, 2000);
        GameSession session(config);
        session.start();
        const int before = session.snapshot().resources.potionsAvailable;
        CHECK(before > 0, "hay pociones disponibles");
        CHECK(session.requestPotion(0) == 0, "un héroe lleno no consume poción");
        CHECK(session.snapshot().resources.potionsAvailable == before,
              "la poción se devuelve al pool");
        session.stop();
    });

    runTest("37 Curación efectiva atómica", [](int& checks) {
        auto heroes = createHeroes(0);
        auto& hero = *heroes[1]; // Mago: 100 HP, sin equipo inicial
        hero.takeDamage(30);
        const auto result = hero.healDetailed(50);
        CHECK(result.requested == 50, "se registra lo solicitado");
        CHECK(result.applied == 30, "solo se aplica la vida faltante");
        CHECK(!result.accepted, "una petición parcial no se marca como completa");
        CHECK(hero.hp() == 100, "la vida no supera el máximo");
        const auto rejected = hero.healDetailed(10);
        CHECK(rejected.rejected && rejected.applied == 0, "curación rechazada con héroe lleno");
    });

    runTest("38 Estación cerrada rechaza nuevos hilos", [](int& checks) {
        SynchronizationManager sync;
        HealingStation station(2, true, sync);
        CHECK(station.acquire({}, 0), "primer permiso admitido");
        CHECK(station.acquire({}, 1), "segundo permiso admitido");
        CHECK(station.occupied() == 2, "ocupación máxima alcanzada");
        station.shutdown();
        std::stop_source source;
        source.request_stop();
        CHECK(!station.acquire(source.get_token(), 2), "tras el cierre no se admiten hilos");
        CHECK(station.waiting() == 0, "el hilo rechazado no queda esperando");
        CHECK(station.occupied() == 0, "shutdown libera todas las plazas");
        station.release(0);
        CHECK(station.occupied() == 0, "liberación idempotente tras el cierre");
    });

    runTest("39 Devolución de pociones al pool", [](int& checks) {
        SynchronizationManager sync;
        PotionPool pool(2, true, sync);
        CHECK(pool.request(0), "primera poción concedida");
        CHECK(pool.available() == 1, "queda una poción");
        pool.release(0);
        CHECK(pool.available() == 2, "la devolución restaura el recurso");
        CHECK(pool.request(1) && pool.request(2), "dos héroes pueden consumir");
        CHECK(!pool.request(3), "no hay pociones para un tercero");
    });

    runTest("40 Cola cancelable sin mensajes", [](int& checks) {
        MessageQueue<int> queue(16);
        std::atomic<bool> returned{true};
        std::jthread consumer([&](std::stop_token token) {
            int value = -1;
            returned.store(queue.pop(value, token));
        });
        std::this_thread::sleep_for(20ms);
        consumer.get_stop_source().request_stop();
        consumer.join();
        CHECK(!returned.load(), "pop despierta por stop_token y devuelve false");
    });

    runTest("41 Política de desbordamiento RejectNew", [](int& checks) {
        MessageQueue<int> queue(2, QueueOverflowPolicy::RejectNew);
        CHECK(queue.push(1), "primer mensaje aceptado");
        CHECK(queue.push(2), "segundo mensaje aceptado");
        CHECK(!queue.push(3), "tercer mensaje rechazado");
        CHECK(queue.dropped() == 1, "se contabiliza el descarte");
        CHECK(queue.size() == 2, "la capacidad nunca se supera");
    });

    runTest("42 Eventos críticos nunca se descartan", [](int& checks) {
        MessageQueue<GameEvent> queue(1);
        GameEvent critical;
        critical.type = EventType::Victory;
        CHECK(critical.isCritical(), "la victoria es crítica");
        GameEvent ordinary;
        ordinary.type = EventType::Attack;
        CHECK(!ordinary.isCritical(), "un ataque es prescindible");
        CHECK(queue.push(ordinary), "mensaje ordinario aceptado");
        for (int i = 0; i < 5; ++i) CHECK(queue.pushCritical(critical), "evento crítico conservado");
        CHECK(queue.size() == 6, "la cola crece para eventos críticos");
        CHECK(queue.dropped() == 0, "no se descarta ningún crítico");
    });

    runTest("43 Laboratorio: mútex determinista", [](int& checks) {
        ExperimentRequest request;
        request.index = 0;
        request.synchronized = true;
        const auto synchronized = ExperimentRunner::run(request);
        CHECK(synchronized.passed, "30 HP con exclusión mutua");
        CHECK(synchronized.status == ExperimentStatus::Passed, "estado de éxito");
        CHECK(synchronized.threadStates.size() == 2, "dos hilos informados");
        request.synchronized = false;
        const auto unsynchronized = ExperimentRunner::run(request);
        CHECK(!unsynchronized.passed, "sin mútex se reproduce la pérdida");
        CHECK(unsynchronized.status == ExperimentStatus::ExpectedMismatch,
              "la inconsistencia era esperada");
    });

    runTest("44 Laboratorio: semáforo y estados de hilo", [](int& checks) {
        ExperimentRequest request;
        request.index = 1;
        request.workers = 5;
        request.capacity = 2;
        request.synchronized = true;
        const auto result = ExperimentRunner::run(request);
        CHECK(result.passed, "la ocupación respeta la capacidad");
        CHECK(result.status == ExperimentStatus::Passed, "estado de éxito");
        CHECK(result.threadStates.size() == 5, "cinco hilos informados");
        CHECK(result.obtained.contains(QStringLiteral("Máximo 2")), "capacidad observada");
    });

    runTest("45 Laboratorio: monitor con reposición", [](int& checks) {
        const auto result = ExperimentRunner::monitorExperiment(5, 3, true);
        CHECK(result.passed, "todos los hilos consumen tras notify_all");
        CHECK(result.obtained.contains(QStringLiteral("Consumidas 5/5")), "cinco consumiciones");
        CHECK(result.log.contains(QStringLiteral("Reposición: +3 pociones → notify_all")),
              "se registró la reposición real");
    });

    runTest("46 Laboratorio: spinlock y métricas reales", [](int& checks) {
        ExperimentRequest request;
        request.index = 3;
        request.synchronized = true;
        request.workers = 4;
        request.iterations = 500;
        request.repetitions = 2;
        const auto result = ExperimentRunner::run(request);
        CHECK(result.passed, "contador exacto");
        CHECK(result.status == ExperimentStatus::Passed, "estado de éxito");
        CHECK(result.mechanism.contains(QStringLiteral("atomic_flag")), "mecanismo real");
        bool withSpins = false;
        for (const auto& line : result.log) {
            if (line.contains(QStringLiteral("giros del spinlock"))) withSpins = true;
        }
        CHECK(withSpins, "se informa la contención medida");
    });

    runTest("47 Laboratorio: cola de mensajes drenada", [](int& checks) {
        const auto result = ExperimentRunner::messageQueueExperiment(3, 20);
        CHECK(result.passed, "los 60 mensajes se procesan");
        CHECK(result.obtained.contains(QStringLiteral("procesados 60")), "procesados reales");
        CHECK(result.threadStates.size() == 4, "tres productores y un consumidor");
    });

    runTest("48 Laboratorio: operaciones atómicas", [](int& checks) {
        ExperimentRequest request;
        request.index = 5;
        request.synchronized = true;
        request.workers = 4;
        request.iterations = 500;
        const auto result = ExperimentRunner::run(request);
        CHECK(result.passed, "fetch_add conserva todos los incrementos");
        CHECK(result.obtained == QStringLiteral("2000"), "valor final exacto");
        CHECK(experimentStatusName(result.status) == QStringLiteral("Correcto"),
              "nombre legible del estado");
    });

    runTest("49 Persistencia CSV aislada y atómica", [](int& checks) {
        QTemporaryDir directory;
        CHECK(directory.isValid(), "directorio temporal válido");
        CsvRepository repository(directory.path());
        CHECK(repository.dataDirectory() == directory.path(), "repositorio aislado");
        GameSnapshot snapshot;
        snapshot.outcome = Outcome::Victory;
        snapshot.boss.hp = 0;
        snapshot.boss.maxHp = 100;
        HeroSnapshot hero;
        hero.id = 0;
        hero.name = QStringLiteral("Guerrero");
        hero.hp = 80;
        hero.maxHp = 180;
        snapshot.heroes.push_back(hero);
        QVector<GameEvent> events;
        GameEvent event;
        event.type = EventType::Victory;
        events.push_back(event);
        CHECK(repository.saveMatch(QStringLiteral("v2-test"), snapshot, events),
              "partida finalizada guardada");
        const auto matches = repository.loadMatches();
        CHECK(matches.size() == 1, "una sola partida en el archivo aislado");
        CHECK(matches.first().outcome == QStringLiteral("Victoria"), "resultado legible");
        CHECK(matches.first().characters.size() == 1, "personaje persistido");
        GameSnapshot cancelled;
        cancelled.outcome = Outcome::Cancelled;
        CHECK(!repository.saveMatch(QStringLiteral("cancelada"), cancelled, events),
              "una cancelación no se persiste");
        CHECK(repository.lastError().contains(QStringLiteral("no finalizada")),
              "error explicativo disponible");
    });

    runTest("50 Persistencia de experimentos aislada", [](int& checks) {
        QTemporaryDir directory;
        CsvRepository repository(directory.path());
        ExperimentRecord record;
        record.id = QStringLiteral("exp-v2");
        record.experiment = QStringLiteral("Experimento 1 · Mútex");
        record.configuration = QStringLiteral("30/40/100");
        record.synchronized = QStringLiteral("Activada");
        record.expected = QStringLiteral("30 HP");
        record.obtained = QStringLiteral("30 HP");
        record.passed = QStringLiteral("Correcto");
        record.details = QStringLiteral("Exclusión mutua verificada");
        CHECK(repository.saveExperiment(record), "experimento guardado");
        const auto records = repository.loadExperiments();
        CHECK(records.size() == 1, "una sola fila en el CSV aislado");
        CHECK(records.first().id == record.id, "identificador recuperado");
        CHECK(records.first().passed == QStringLiteral("Correcto"), "estado recuperado");
        CHECK(repository.lastError().isEmpty(), "sin errores de escritura");
    });

    std::cout << "\n=== RESULTADO: " << (executed - failures) << "/" << executed
              << " pruebas, " << failures << " fallos ===\n";
    return failures == 0 ? 0 : 1;
}

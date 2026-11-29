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
    std::cout << "[TEST] " << name << "\n";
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
        std::vector<std::jthread> threads;
        for (int t = 0; t < 4; ++t)
            threads.emplace_back([&] {
                for (int i = 0; i < 2000; ++i) {
                    SpinGuard guard(spin);
                    counter.fetch_add(1, std::memory_order_relaxed);
                }
            });
        threads.clear();
        CHECK(counter.load() == 8000, "incrementos protegidos exactos");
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

    std::cout << "\n=== RESULTADO: " << (executed - failures) << "/" << executed
              << " pruebas, " << failures << " fallos ===\n";
    return failures == 0 ? 0 : 1;
}

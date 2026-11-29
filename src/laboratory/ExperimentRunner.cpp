#include "ExperimentRunner.h"
#include "MessageQueue.h"
#include "SpinLock.h"
#include <algorithm>
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <semaphore>
#include <mutex>
#include <thread>
#include <vector>

namespace bs {

namespace {
using Clock = std::chrono::steady_clock;

void logLine(std::mutex& mutex, QStringList& log, const QString& line) {
    std::lock_guard lock(mutex);
    if (log.size() < 220) log.push_back(line);
}

QString ms(double value) { return QString::number(value, 'f', 3) + QStringLiteral(" ms"); }
} // namespace

ExperimentResult ExperimentRunner::mutexExperiment(bool synchronized) {
    ExperimentResult result;
    result.index = 0;
    result.name = QStringLiteral("Experimento 1 Â· MÃºtex");
    result.configuration = QStringLiteral("A = 30 daÃ±o, B = 40 daÃ±o, HP inicial = 100");
    result.synchronized = synchronized;
    result.expected = QStringLiteral("100 âˆ’ 30 âˆ’ 40 = 30 HP");
    result.mechanism = QStringLiteral("std::mutex / std::lock_guard sobre vida compartida");
    result.sourceReference = QStringLiteral("ExperimentRunner::mutexExperiment; Boss::applyDamage");

    std::atomic<int> hp{100};
    std::mutex logMutex;
    QStringList log;
    std::barrier<> barrier(2);

    auto attack = [&](int id, int damage) {
        barrier.arrive_and_wait();
        if (synchronized) {
            static std::mutex hpMutex;
            std::lock_guard lock(hpMutex);
            logLine(logMutex, log, QStringLiteral("Hilo %1: adquiere mÃºtex").arg(id));
            hp.fetch_sub(damage, std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: âˆ’%2 â†’ %3 HP, libera mÃºtex")
                        .arg(id).arg(damage).arg(hp.load()));
        } else {
            const int observed = hp.load(std::memory_order_relaxed);
            std::this_thread::sleep_for(std::chrono::microseconds(700));
            hp.store(std::max(0, observed - damage), std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: lee %2, escribe %3 (sin mÃºtex)")
                        .arg(id).arg(observed).arg(hp.load()));
        }
    };

    std::jthread a([&] { attack(1, 30); });
    std::jthread b([&] { attack(2, 40); });
    a.join();
    b.join();

    const int obtained = hp.load();
    result.obtained = QString::number(obtained) + QStringLiteral(" HP");
    result.passed = obtained == 30;
    result.log = log;
    result.details = synchronized
        ? QStringLiteral("ExclusiÃ³n mutua: ninguna actualizaciÃ³n se pierde.")
        : QStringLiteral("Lectura y escritura separadas: una actualizaciÃ³n se pierde.");
    return result;
}

ExperimentResult ExperimentRunner::semaphoreExperiment(int workers, int capacity, bool synchronized) {
    workers = std::clamp(workers, 2, 8);
    capacity = std::clamp(capacity, 1, 4);

    ExperimentResult result;
    result.index = 1;
    result.name = QStringLiteral("Experimento 2 Â· SemÃ¡foros");
    result.configuration = QString::number(workers) + QStringLiteral(" hÃ©roes Â· capacidad ")
                         + QString::number(capacity);
    result.synchronized = synchronized;
    result.expected = QStringLiteral("OcupaciÃ³n mÃ¡xima â‰¤ ") + QString::number(capacity)
                    + QStringLiteral(" Â· todos admitidos");
    result.mechanism = QStringLiteral("std::counting_semaphore + monitor con condition_variable");
    result.sourceReference = QStringLiteral("ExperimentRunner::semaphoreExperiment; HealingStation::acquire");

    std::counting_semaphore<4> permits{capacity};
    std::atomic<int> unsafeOccupancy{0};
    std::atomic<int> occupancy{0};
    std::atomic<int> maxOccupancy{0};
    std::atomic<int> admitted{0};
    std::mutex logMutex;
    QStringList log;
    std::barrier<> barrier(workers);

    auto visitor = [&](int id) {
        barrier.arrive_and_wait();
        if (synchronized) {
            logLine(logMutex, log, QStringLiteral("Hilo %1: espera permiso").arg(id));
            permits.acquire();
        } else {
            const int observed = unsafeOccupancy.load(std::memory_order_relaxed);
            std::this_thread::sleep_for(std::chrono::microseconds(350));
            unsafeOccupancy.store(observed + 1, std::memory_order_relaxed);
            if (observed + 1 > capacity) {
                logLine(logMutex, log, QStringLiteral("Hilo %1: excede capacidad (sin semÃ¡foro)").arg(id));
            }
        }
        const int current = occupancy.fetch_add(1, std::memory_order_relaxed) + 1;
        int seen = maxOccupancy.load(std::memory_order_relaxed);
        while (current > seen && !maxOccupancy.compare_exchange_weak(seen, current)) {}
        admitted.fetch_add(1, std::memory_order_relaxed);
        logLine(logMutex, log, QStringLiteral("Hilo %1: admitido (ocupaciÃ³n %2/%3)")
                    .arg(id).arg(current).arg(capacity));
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        occupancy.fetch_sub(1, std::memory_order_relaxed);
        if (synchronized) {
            permits.release();
            logLine(logMutex, log, QStringLiteral("Hilo %1: libera permiso").arg(id));
        } else {
            unsafeOccupancy.fetch_sub(1, std::memory_order_relaxed);
        }
    };

    std::vector<std::jthread> threads;
    threads.reserve(workers);
    for (int i = 1; i <= workers; ++i) threads.emplace_back([&, i] { visitor(i); });
    threads.clear();

    result.obtained = QStringLiteral("MÃ¡ximo %1 Â· admitidos %2/%3")
                          .arg(maxOccupancy.load()).arg(admitted.load()).arg(workers);
    result.passed = maxOccupancy.load() <= capacity && admitted.load() == workers;
    result.log = log;
    result.details = QStringLiteral("Permisos disponibles al inicio: %1. acquire() bloquea a los hilos restantes.")
                         .arg(capacity);
    return result;
}

ExperimentResult ExperimentRunner::monitorExperiment(int workers, int potions, bool synchronized) {
    workers = std::clamp(workers, 2, 8);
    potions = std::clamp(potions, 1, 6);

    ExperimentResult result;
    result.index = 2;
    result.name = QStringLiteral("Experimento 3 Â· Monitores");
    result.configuration = QString::number(workers) + QStringLiteral(" peticiones Â· ")
                         + QString::number(potions) + QStringLiteral(" pociones iniciales Â· reposiciÃ³n +3");
    result.synchronized = synchronized;
    result.expected = QStringLiteral("Consumidas = ") + QString::number(workers)
                    + QStringLiteral(" (espera + notificaciÃ³n)");
    result.mechanism = QStringLiteral("mutex + condition_variable::wait(predicado) + notify_all");
    result.sourceReference = QStringLiteral("ExperimentRunner::monitorExperiment; HealingStation");

    std::mutex logMutex;
    QStringList log;
    std::atomic<int> consumed{0};
    std::atomic<int> conflicts{0};
    std::barrier<> barrier(workers);

    if (synchronized) {
        std::mutex monitorMutex;
        std::condition_variable changed;
        int available = potions;
        int waiting = 0;

        auto request = [&](int id) {
            barrier.arrive_and_wait();
            std::unique_lock lock(monitorMutex);
            ++waiting;
            logLine(logMutex, log, QStringLiteral("Hilo %1:espera recurso (esperando=%2)")
                        .arg(id).arg(waiting));
            changed.wait(lock, [&] { return available > 0; });
            --waiting;
            --available;
            consumed.fetch_add(1, std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: notificado, consume pociÃ³n (quedan %2)")
                        .arg(id).arg(available));
        };

        std::vector<std::jthread> threads;
        threads.reserve(workers);
        for (int i = 1; i <= workers; ++i) threads.emplace_back([&, i] { request(i); });
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        {
            std::lock_guard lock(monitorMutex);
            available += 3;
            logLine(logMutex, log, QStringLiteral("ReposiciÃ³n: +3 pociones â†’ notify_all"));
        }
        changed.notify_all();
    } else {
        std::atomic<int> available{potions};
        auto request = [&](int id) {
            barrier.arrive_and_wait();
            const int observed = available.load(std::memory_order_relaxed);
            if (observed <= 0) {
                logLine(logMutex, log, QStringLiteral("Hilo %1: falla (no hay espera ni notificaciÃ³n)").arg(id));
                return;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(300));
            available.store(observed - 1, std::memory_order_relaxed);
            consumed.fetch_add(1, std::memory_order_relaxed);
            conflicts.fetch_add(1, std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: consume sin protecciÃ³n").arg(id));
        };
        std::vector<std::jthread> threads;
        threads.reserve(workers);
        for (int i = 1; i <= workers; ++i) threads.emplace_back([&, i] { request(i); });
    }

    result.obtained = QStringLiteral("Consumidas %1/%2 Â· conflictos %3")
                          .arg(consumed.load()).arg(workers).arg(conflicts.load());
    result.passed = consumed.load() == workers;
    result.log = log;
    result.details = synchronized
        ? QStringLiteral("Los hilos se suspenden hasta que el predicado es verdadero.")
        : QStringLiteral("Sin monitor no hay espera: las peticiones fallan o se duplican.");
    return result;
}

ExperimentResult ExperimentRunner::spinLockExperiment(bool useSpinLock, int workers,
                                                      int iterations, int repetitions) {
    workers = std::clamp(workers, 1, 8);
    iterations = std::clamp(iterations, 100, 50000);
    repetitions = std::clamp(repetitions, 1, 10);

    ExperimentResult result;
    result.index = 3;
    result.name = useSpinLock ? QStringLiteral("Experimento 4 Â· Spinlock")
                              : QStringLiteral("Experimento 4 Â· MÃºtex (comparaciÃ³n)");
    result.configuration = QString::number(workers) + QStringLiteral(" hilos Â· ")
                         + QString::number(iterations) + QStringLiteral(" ops Â· ")
                         + QString::number(repetitions) + QStringLiteral(" repeticiones");
    result.synchronized = useSpinLock;
    result.expected = QString::number(static_cast<long long>(workers) * iterations)
                    + QStringLiteral(" incrementos exactos");
    result.mechanism = useSpinLock ? QStringLiteral("std::atomic_flag (SpinLock::lock)")
                                   : QStringLiteral("std::mutex (std::lock_guard)");
    result.sourceReference = QStringLiteral("SpinLock::lock/try_lock; ExperimentRunner::spinLockExperiment");

    SpinLock spin;
    std::mutex mutex;
    std::atomic<long long> counter{0};
    double totalElapsed = 0.0;
    double totalWait = 0.0;
    long long finalValue = 0;

    for (int rep = 0; rep < repetitions; ++rep) {
        counter.store(0, std::memory_order_relaxed);
        std::atomic<double> waitSum{0.0};
        std::barrier<> barrier(workers);
        const auto start = Clock::now();
        std::vector<std::jthread> threads;
        threads.reserve(workers);
        for (int w = 0; w < workers; ++w) {
            threads.emplace_back([&] {
                barrier.arrive_and_wait();
                for (int i = 0; i < iterations; ++i) {
                    if (useSpinLock) {
                        const auto t0 = Clock::now();
                        while (!spin.try_lock()) {
                            std::this_thread::yield();
                        }
                        waitSum.fetch_add(std::chrono::duration<double, std::milli>(
                            Clock::now() - t0).count(), std::memory_order_relaxed);
                        counter.fetch_add(1, std::memory_order_relaxed);
                        spin.unlock();
                    } else {
                        const auto t0 = Clock::now();
                        mutex.lock();
                        waitSum.fetch_add(std::chrono::duration<double, std::milli>(
                            Clock::now() - t0).count(), std::memory_order_relaxed);
                        counter.fetch_add(1, std::memory_order_relaxed);
                        mutex.unlock();
                    }
                }
            });
        }
        threads.clear();
        totalElapsed += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        totalWait += waitSum.load(std::memory_order_relaxed);
        finalValue = counter.load(std::memory_order_relaxed);
    }

    const double average = totalElapsed / repetitions;
    result.obtained = QStringLiteral("Resultado %1 Â· total %2 Â· media %3 Â· espera %4 Â· giros spin %5")
                          .arg(finalValue).arg(ms(totalElapsed)).arg(ms(average))
                          .arg(ms(totalWait)).arg(spin.spins());
    result.passed = finalValue == static_cast<long long>(workers) * iterations;
    result.log << QStringLiteral("Repeticiones: %1").arg(repetitions)
               << QStringLiteral("Tiempo total: %1").arg(ms(totalElapsed))
               << QStringLiteral("Tiempo medio por repeticiÃ³n: %1").arg(ms(average))
               << QStringLiteral("Tiempo acumulado esperando el bloqueo: %1").arg(ms(totalWait))
               << QStringLiteral("ContenciÃ³n (giros del spinlock): %1").arg(spin.spins())
               << QStringLiteral("Resultado final: %1").arg(finalValue);
    result.details = QStringLiteral("El rendimiento depende del equipo, la carga y la duraciÃ³n de la secciÃ³n crÃ­tica.");
    return result;
}

ExperimentResult ExperimentRunner::messageQueueExperiment(int producers, int messagesPerProducer) {
    producers = std::clamp(producers, 1, 6);
    messagesPerProducer = std::clamp(messagesPerProducer, 1, 100);

    struct Message { int id = 0; int producer = 0; };

    ExperimentResult result;
    result.index = 4;
    result.name = QStringLiteral("Experimento 5 Â· Paso de mensajes");
    result.configuration = QString::number(producers) + QStringLiteral(" productores Â· ")
                         + QString::number(messagesPerProducer) + QStringLiteral(" mensajes c/u");
    result.synchronized = true;
    result.expected = QStringLiteral("Procesados = ")
                    + QString::number(producers * messagesPerProducer)
                    + QStringLiteral(" Â· pendientes = 0");
    result.mechanism = QStringLiteral("MessageQueue<T>: mutex + condition_variable + close()");
    result.sourceReference = QStringLiteral("MessageQueue::push/pop/close; EventDispatcher");

    MessageQueue<Message> queue(256);
    std::atomic<int> sent{0};
    std::atomic<int> processed{0};
    std::mutex logMutex;
    QStringList log;
    std::atomic<bool> consumerFinished{false};

    std::jthread consumer([&] {
        int lastId = -1;
        while (true) {
            Message message;
            if (!queue.pop(message, std::stop_token{})) break;
            ++processed;
            lastId = message.id;
            if (processed % 10 == 0) {
                logLine(logMutex, log, QStringLiteral("Consumidor: %1 mensajes Â· Ãºltimo id %2 Â· pendientes %3")
                            .arg(processed.load()).arg(lastId).arg(static_cast<int>(queue.size())));
            }
        }
        consumerFinished.store(true, std::memory_order_relaxed);
    });

    std::vector<std::jthread> threads;
    threads.reserve(producers);
    for (int p = 1; p <= producers; ++p) {
        threads.emplace_back([&, p] {
            for (int i = 0; i < messagesPerProducer; ++i) {
                Message message{p * 1000 + i, p};
                queue.push(message);
                sent.fetch_add(1, std::memory_order_relaxed);
                if (i == 0) {
                    logLine(logMutex, log, QStringLiteral("Productor %1: primer mensaje id %2")
                                .arg(p).arg(message.id));
                }
            }
            logLine(logMutex, log, QStringLiteral("Productor %1: termina").arg(p));
        });
    }
    threads.clear();
    queue.close();
    // El consumidor sale cuando la cola estÃ¡ cerrada y vacÃ­a.
    int guard = 0;
    while (!consumerFinished.load(std::memory_order_relaxed) && guard++ < 500) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    result.obtained = QStringLiteral("Enviados %1 Â· procesados %2 Â· pendientes %3")
                          .arg(sent.load()).arg(processed.load()).arg(static_cast<int>(queue.size()));
    result.passed = processed.load() == producers * messagesPerProducer && queue.size() == 0;
    result.log = log;
    result.details = QStringLiteral("Cierre ordenado: close() despierta al consumidor y evacÃºa la cola.");
    return result;
}

ExperimentResult ExperimentRunner::atomicExperiment(bool synchronized, int workers, int increments) {
    workers = std::clamp(workers, 2, 8);
    increments = std::clamp(increments, 100, 50000);

    ExperimentResult result;
    result.index = 5;
    result.name = QStringLiteral("Experimento 6 Â· Operaciones atÃ³micas");
    result.configuration = QString::number(workers) + QStringLiteral(" hilos Â· ")
                         + QString::number(increments) + QStringLiteral(" incrementos c/u");
    result.synchronized = synchronized;
    result.expected = QString::number(static_cast<long long>(workers) * increments);
    result.mechanism = synchronized ? QStringLiteral("std::atomic::fetch_add (indivisible)")
                                    : QStringLiteral("load() + sleep + store() (no atÃ³mico compuesto)");
    result.sourceReference = QStringLiteral("ExperimentRunner::atomicExperiment; SynchronizationManager");

    std::atomic<int> counter{0};
    std::atomic<int> conflicts{0};
    std::barrier<> barrier(workers);
    std::vector<std::jthread> threads;
    threads.reserve(workers);
    for (int w = 0; w < workers; ++w) {
        threads.emplace_back([&, w] {
            barrier.arrive_and_wait();
            if (synchronized) {
                for (int i = 0; i < increments; ++i) {
                    counter.fetch_add(1, std::memory_order_relaxed);
                }
            } else {
                for (int i = 0; i < increments; ++i) {
                    const int observed = counter.load(std::memory_order_relaxed);
                    std::this_thread::sleep_for(std::chrono::microseconds(20));
                    counter.store(observed + 1, std::memory_order_relaxed);
                    if (i % 37 == 0) conflicts.fetch_add(1, std::memory_order_relaxed);
                }
            }
            Q_UNUSED(w);
        });
    }
    threads.clear();

    const int obtained = counter.load();
    result.obtained = QString::number(obtained);
    result.passed = obtained == workers * increments;
    result.log << QStringLiteral("Hilos: %1").arg(workers)
               << QStringLiteral("Incrementos por hilo: %1").arg(increments)
               << QStringLiteral("Esperado: %1").arg(result.expected)
               << QStringLiteral("Obtenido: %1").arg(obtained)
               << QStringLiteral("Eventos de contenciÃ³n: %1").arg(conflicts.load());
    result.details = synchronized
        ? QStringLiteral("fetch_add garantiza la atomicidad de la operaciÃ³n completa.")
        : QStringLiteral("load/store separados pierden actualizaciones aunque usen atÃ³micos.");
    return result;
}

ExperimentResult ExperimentRunner::run(const ExperimentRequest& request) {
    switch (request.index) {
    case 0: return mutexExperiment(request.synchronized);
    case 1: return semaphoreExperiment(request.workers, request.capacity, request.synchronized);
    case 2: return monitorExperiment(request.workers, std::max(1, request.workers - 2), request.synchronized);
    case 3: return spinLockExperiment(request.synchronized, request.workers, request.iterations,
                                      request.repetitions);
    case 4: return messageQueueExperiment(std::max(1, request.workers),
                                          std::max(1, request.iterations / 20));
    case 5: return atomicExperiment(request.synchronized, request.workers, request.iterations);
    default: return {};
    }
}

} // namespace bs


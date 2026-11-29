#include "ExperimentRunner.h"
#include "MessageQueue.h"
#include "SpinLock.h"
#include <algorithm>
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <semaphore>
#include <thread>
#include <vector>

namespace bs {

namespace {
using Clock = std::chrono::steady_clock;

void logLine(std::mutex& mutex, QStringList& log, const QString& line) {
    std::lock_guard lock(mutex);
    if (log.size() < 220) log.push_back(line);
}

void report(const ExperimentProgress& progress, int percent, const QString& message) {
    if (progress) progress(percent, message);
}

QString ms(double value) { return QString::number(value, 'f', 3) + QStringLiteral(" ms"); }

bool isCancelled(std::stop_token stop) { return stop.stop_requested(); }

ExperimentResult cancelledResult(const ExperimentResult& base) {
    ExperimentResult result = base;
    result.obtained = QStringLiteral("Cancelado");
    result.details = QStringLiteral("El experimento se detuvo antes de completarse.");
    result.passed = false;
    result.status = ExperimentStatus::Cancelled;
    for (auto& state : result.threadStates) {
        state.state = QStringLiteral("Cancelado");
        state.finished = true;
    }
    return result;
}

void fillStates(ExperimentResult& result, int count, const QString& state,
                const QString& operation, const QString& outcome) {
    result.threadStates.clear();
    for (int i = 1; i <= count; ++i) {
        ExperimentThreadState thread;
        thread.id = i;
        thread.state = state;
        thread.operation = operation;
        thread.result = outcome;
        thread.finished = true;
        result.threadStates.push_back(thread);
    }
}
} // namespace

void ExperimentRunner::finalizeStatus(ExperimentResult& result, bool cancelled) {
    if (cancelled) {
        result = cancelledResult(result);
        return;
    }
    if (result.status == ExperimentStatus::Cancelled) return;
    if (result.expectInconsistency) {
        // "passed == false" significa que SÍ se reprodujo la inconsistencia.
        result.status = result.passed ? ExperimentStatus::NotReproduced
                                      : ExperimentStatus::ExpectedMismatch;
    } else {
        result.status = result.passed ? ExperimentStatus::Passed
                                      : ExperimentStatus::UnexpectedError;
    }
}

ExperimentResult ExperimentRunner::mutexExperiment(bool synchronized, std::stop_token stop,
                                                   ExperimentProgress progress) {
    ExperimentResult result;
    result.index = 0;
    result.name = QStringLiteral("Experimento 1 · Mútex");
    result.configuration = QStringLiteral("A = 30 daño, B = 40 daño, HP inicial = 100");
    result.synchronized = synchronized;
    result.expectInconsistency = !synchronized;
    result.expected = QStringLiteral("100 − 30 − 40 = 30 HP");
    result.mechanism = QStringLiteral("std::mutex / std::lock_guard sobre vida compartida");
    result.sourceReference = QStringLiteral("ExperimentRunner::mutexExperiment; Boss::applyDamageDetailed");
    if (isCancelled(stop)) return cancelledResult(result);

    report(progress, 10, QStringLiteral("Preparando dos hilos atacantes"));
    std::atomic<int> hp{100};
    std::mutex logMutex;
    QStringList log;
    std::barrier<> barrier(2);
    std::barrier<> readBarrier(2); // ambas lecturas ocurren antes de cualquier escritura
    std::mutex hpMutex; // local a la ejecución, no static

    auto attack = [&](int id, int damage) {
        barrier.arrive_and_wait();
        if (synchronized) {
            std::lock_guard lock(hpMutex);
            logLine(logMutex, log, QStringLiteral("Hilo %1: adquiere mútex").arg(id));
            const int before = hp.load(std::memory_order_relaxed);
            const int after = std::max(0, before - damage);
            hp.store(after, std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: −%2 → %3 HP, libera mútex")
                        .arg(id).arg(damage).arg(after));
        } else {
            const int observed = hp.load(std::memory_order_relaxed);
            readBarrier.arrive_and_wait();
            std::this_thread::sleep_for(std::chrono::microseconds(700));
            hp.store(std::max(0, observed - damage), std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: lee %2, escribe %3 (sin mútex)")
                        .arg(id).arg(observed).arg(hp.load()));
        }
    };

    report(progress, 35, QStringLiteral("Ejecutando lectura/escritura concurrente"));
    std::jthread a([&] { attack(1, 30); });
    std::jthread b([&] { attack(2, 40); });
    a.join();
    b.join();

    if (isCancelled(stop)) return cancelledResult(result);
    report(progress, 90, QStringLiteral("Verificando vida final"));

    const int obtained = hp.load();
    result.obtained = QString::number(obtained) + QStringLiteral(" HP");
    result.passed = obtained == 30;
    result.log = log;
    fillStates(result, 2,
               synchronized ? QStringLiteral("Finalizado") : QStringLiteral("Intercalado"),
               synchronized ? QStringLiteral("Mútex adquirido") : QStringLiteral("Lectura/escritura separadas"),
               synchronized ? QStringLiteral("30 HP exactos") : QStringLiteral("Actualización perdida"));
    result.details = synchronized
        ? QStringLiteral("Exclusión mutua: ninguna actualización se pierde.")
        : QStringLiteral("Lectura y escritura separadas: una actualización se pierde.");
    return result;
}

ExperimentResult ExperimentRunner::semaphoreExperiment(int workers, int capacity,
                                                       bool synchronized, std::stop_token stop,
                                                       ExperimentProgress progress) {
    workers = std::clamp(workers, 2, 8);
    capacity = std::clamp(capacity, 1, 4);

    ExperimentResult result;
    result.index = 1;
    result.name = QStringLiteral("Experimento 2 · Semáforos");
    result.configuration = QString::number(workers) + QStringLiteral(" héroes · capacidad ")
                         + QString::number(capacity);
    result.synchronized = synchronized;
    result.expectInconsistency = !synchronized;
    result.expected = QStringLiteral("Ocupación máxima ≤ ") + QString::number(capacity)
                    + QStringLiteral(" · todos admitidos");
    result.mechanism = QStringLiteral("std::counting_semaphore + monitor con condition_variable");
    result.sourceReference = QStringLiteral("ExperimentRunner::semaphoreExperiment; HealingStation::acquire");
    if (isCancelled(stop)) return cancelledResult(result);

    report(progress, 10, QStringLiteral("Creando permisos y barrera de inicio"));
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
                logLine(logMutex, log, QStringLiteral("Hilo %1: excede capacidad (sin semáforo)").arg(id));
            }
        }
        const int current = occupancy.fetch_add(1, std::memory_order_relaxed) + 1;
        int seen = maxOccupancy.load(std::memory_order_relaxed);
        while (current > seen && !maxOccupancy.compare_exchange_weak(seen, current)) {}
        admitted.fetch_add(1, std::memory_order_relaxed);
        logLine(logMutex, log, QStringLiteral("Hilo %1: admitido (ocupación %2/%3)")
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

    report(progress, 35, QStringLiteral("Hilos compitiendo por la estación"));
    std::vector<std::jthread> threads;
    threads.reserve(static_cast<std::size_t>(workers));
    for (int i = 1; i <= workers; ++i) threads.emplace_back([&, i] { visitor(i); });
    threads.clear();

    if (isCancelled(stop)) return cancelledResult(result);
    report(progress, 90, QStringLiteral("Midiendo ocupación máxima"));

    result.obtained = QStringLiteral("Máximo %1 · admitidos %2/%3")
                          .arg(maxOccupancy.load()).arg(admitted.load()).arg(workers);
    result.passed = maxOccupancy.load() <= capacity && admitted.load() == workers;
    result.log = log;
    fillStates(result, workers,
               synchronized ? QStringLiteral("Finalizado") : QStringLiteral("Sin control"),
               synchronized ? QStringLiteral("Espera y liberación de permiso")
                            : QStringLiteral("Entrada sin contador protegido"),
               synchronized ? QStringLiteral("Ocupación dentro de capacidad")
                            : QStringLiteral("Ocupación observada"));
    result.details = QStringLiteral("Permisos disponibles al inicio: %1. acquire() bloquea a los hilos restantes.")
                         .arg(capacity);
    return result;
}

ExperimentResult ExperimentRunner::monitorExperiment(int workers, int potions,
                                                     bool synchronized, std::stop_token stop,
                                                     ExperimentProgress progress) {
    workers = std::clamp(workers, 2, 8);
    potions = std::clamp(potions, 1, 6);

    ExperimentResult result;
    result.index = 2;
    result.name = QStringLiteral("Experimento 3 · Monitores");
    result.configuration = QString::number(workers) + QStringLiteral(" peticiones · ")
                         + QString::number(potions) + QStringLiteral(" pociones iniciales · reposición +3");
    result.synchronized = synchronized;
    result.expectInconsistency = !synchronized;
    result.expected = QStringLiteral("Consumidas = ") + QString::number(workers)
                    + QStringLiteral(" (espera + notificación)");
    result.mechanism = QStringLiteral("mutex + condition_variable::wait(predicado) + notify_all");
    result.sourceReference = QStringLiteral("ExperimentRunner::monitorExperiment; HealingStation");
    if (isCancelled(stop)) return cancelledResult(result);

    report(progress, 10, QStringLiteral("Preparando monitor y hilos consumidores"));
    std::mutex logMutex;
    QStringList log;
    std::atomic<int> consumed{0};
    std::atomic<int> conflicts{0};
    std::barrier<> barrier(workers);

    std::vector<std::jthread> threads;
    threads.reserve(static_cast<std::size_t>(workers));

    if (synchronized) {
        std::mutex monitorMutex;
        std::condition_variable changed;
        int available = potions;
        int waiting = 0;

        auto request = [&](int id) {
            barrier.arrive_and_wait();
            std::unique_lock lock(monitorMutex);
            ++waiting;
            logLine(logMutex, log, QStringLiteral("Hilo %1: espera recurso (esperando=%2)")
                        .arg(id).arg(waiting));
            changed.wait(lock, [&] { return available > 0 || stop.stop_requested(); });
            if (stop.stop_requested()) {
                --waiting;
                changed.notify_all();
                return;
            }
            --waiting;
            --available;
            consumed.fetch_add(1, std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: notificado, consume poción (quedan %2)")
                        .arg(id).arg(available));
            if (available > 0 && waiting > 0) {
                changed.notify_all();
            }
        };

        report(progress, 35, QStringLiteral("Hilos esperando dentro del monitor"));
        for (int i = 1; i <= workers; ++i) threads.emplace_back([&, i] { request(i); });
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        {
            std::lock_guard lock(monitorMutex);
            available += 3;
            logLine(logMutex, log, QStringLiteral("Reposición: +3 pociones → notify_all"));
        }
        changed.notify_all();
        // Los hilos capturan este estado por referencia: se unen antes de
        // que salgan de alcance el mútex, el monitor y los contadores.
        threads.clear();
    } else {
        std::atomic<int> available{potions};
        auto request = [&](int id) {
            barrier.arrive_and_wait();
            if (stop.stop_requested()) return;
            const int observed = available.load(std::memory_order_relaxed);
            if (observed <= 0) {
                logLine(logMutex, log, QStringLiteral("Hilo %1: falla (no hay espera ni notificación)").arg(id));
                return;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(300));
            available.store(observed - 1, std::memory_order_relaxed);
            consumed.fetch_add(1, std::memory_order_relaxed);
            conflicts.fetch_add(1, std::memory_order_relaxed);
            logLine(logMutex, log, QStringLiteral("Hilo %1: consume sin protección").arg(id));
        };
        report(progress, 35, QStringLiteral("Peticiones sin espera ni notificación"));
        for (int i = 1; i <= workers; ++i) threads.emplace_back([&, i] { request(i); });
        threads.clear();
    }

    if (isCancelled(stop)) return cancelledResult(result);
    report(progress, 90, QStringLiteral("Contabilizando pociones consumidas"));

    result.obtained = QStringLiteral("Consumidas %1/%2 · conflictos %3")
                          .arg(consumed.load()).arg(workers).arg(conflicts.load());
    result.passed = consumed.load() == workers;
    result.log = log;
    fillStates(result, workers,
               synchronized ? QStringLiteral("Notificado") : QStringLiteral("Sin espera"),
               synchronized ? QStringLiteral("wait(predicado) dentro del monitor")
                            : QStringLiteral("load/store sin monitor"),
               synchronized ? QStringLiteral("Consume cuando hay recurso")
                            : QStringLiteral("Puede fallar o duplicarse"));
    result.details = synchronized
        ? QStringLiteral("Los hilos se suspenden hasta que el predicado es verdadero.")
        : QStringLiteral("Sin monitor no hay espera: las peticiones fallan o se duplican.");
    return result;
}

ExperimentResult ExperimentRunner::spinLockExperiment(bool useSpinLock, int workers,
                                                      int iterations, int repetitions,
                                                      std::stop_token stop,
                                                      ExperimentProgress progress) {
    workers = std::clamp(workers, 1, 8);
    iterations = std::clamp(iterations, 100, 50000);
    repetitions = std::clamp(repetitions, 1, 10);

    ExperimentResult result;
    result.index = 3;
    result.name = useSpinLock ? QStringLiteral("Experimento 4 · Spinlock")
                              : QStringLiteral("Experimento 4 · Mútex (comparación)");
    result.configuration = QString::number(workers) + QStringLiteral(" hilos · ")
                         + QString::number(iterations) + QStringLiteral(" ops · ")
                         + QString::number(repetitions) + QStringLiteral(" repeticiones");
    result.synchronized = useSpinLock;
    result.expected = QString::number(static_cast<long long>(workers) * iterations)
                    + QStringLiteral(" incrementos exactos");
    result.mechanism = useSpinLock ? QStringLiteral("std::atomic_flag (SpinLock::lock)")
                                   : QStringLiteral("std::mutex (std::lock_guard)");
    result.sourceReference = QStringLiteral("SpinLock::lock/try_lock; ExperimentRunner::spinLockExperiment");
    if (isCancelled(stop)) return cancelledResult(result);

    SpinLock spin;
    std::mutex mutex;
    std::atomic<long long> counter{0};
    double totalElapsed = 0.0;
    double totalWait = 0.0;
    long long finalValue = 0;

    for (int rep = 0; rep < repetitions; ++rep) {
        if (isCancelled(stop)) return cancelledResult(result);
        report(progress, 10 + (rep * 80 / repetitions),
               QStringLiteral("Repetición %1 de %2").arg(rep + 1).arg(repetitions));
        counter.store(0, std::memory_order_relaxed);
        std::atomic<double> waitSum{0.0};
        std::barrier<> barrier(static_cast<std::ptrdiff_t>(workers));
        const auto start = Clock::now();
        std::vector<std::jthread> threads;
        threads.reserve(static_cast<std::size_t>(workers));
        for (int w = 0; w < workers; ++w) {
            threads.emplace_back([&] {
                barrier.arrive_and_wait();
                for (int i = 0; i < iterations; ++i) {
                    if (useSpinLock) {
                        const auto t0 = Clock::now();
                        while (!spin.try_lock()) std::this_thread::yield();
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

    if (isCancelled(stop)) return cancelledResult(result);
    report(progress, 92, QStringLiteral("Calculando medias y contención"));

    const double average = totalElapsed / repetitions;
    result.obtained = QStringLiteral("Resultado %1 · total %2 · media %3 · espera %4 · giros spin %5")
                          .arg(finalValue).arg(ms(totalElapsed)).arg(ms(average))
                          .arg(ms(totalWait)).arg(spin.spins());
    result.passed = finalValue == static_cast<long long>(workers) * iterations;
    result.log << QStringLiteral("Repeticiones: %1").arg(repetitions)
               << QStringLiteral("Tiempo total: %1").arg(ms(totalElapsed))
               << QStringLiteral("Tiempo medio por repetición: %1").arg(ms(average))
               << QStringLiteral("Tiempo acumulado esperando el bloqueo: %1").arg(ms(totalWait))
               << QStringLiteral("Contención (giros del spinlock): %1").arg(spin.spins())
               << QStringLiteral("Resultado final: %1").arg(finalValue);
    fillStates(result, workers, QStringLiteral("Finalizado"),
               useSpinLock ? QStringLiteral("try_lock + yield") : QStringLiteral("std::lock_guard"),
               QStringLiteral("Contador exacto"));
    result.details = QStringLiteral("El rendimiento depende del equipo, la carga y la duración de la sección crítica.");
    return result;
}

ExperimentResult ExperimentRunner::messageQueueExperiment(int producers,
                                                          int messagesPerProducer,
                                                          std::stop_token stop,
                                                          ExperimentProgress progress) {
    producers = std::clamp(producers, 1, 6);
    messagesPerProducer = std::clamp(messagesPerProducer, 1, 100);

    struct Message { int id = 0; int producer = 0; };

    ExperimentResult result;
    result.index = 4;
    result.name = QStringLiteral("Experimento 5 · Paso de mensajes");
    result.configuration = QString::number(producers) + QStringLiteral(" productores · ")
                         + QString::number(messagesPerProducer) + QStringLiteral(" mensajes c/u");
    result.synchronized = true;
    result.expected = QStringLiteral("Procesados = ")
                    + QString::number(producers * messagesPerProducer)
                    + QStringLiteral(" · pendientes = 0");
    result.mechanism = QStringLiteral("MessageQueue<T>: mutex + condition_variable_any + close()");
    result.sourceReference = QStringLiteral("MessageQueue::push/pop/close; EventDispatcher");
    if (isCancelled(stop)) return cancelledResult(result);

    report(progress, 10, QStringLiteral("Iniciando consumidor y productores"));
    MessageQueue<Message> queue(256);
    std::atomic<int> sent{0};
    std::atomic<int> processed{0};
    std::mutex logMutex;
    QStringList log;
    std::atomic<bool> consumerFinished{false};

    std::jthread consumer([&](std::stop_token token) {
        int lastId = -1;
        while (true) {
            Message message;
            if (!queue.pop(message, token)) break;
            ++processed;
            lastId = message.id;
            if (processed % 10 == 0) {
                logLine(logMutex, log, QStringLiteral("Consumidor: %1 mensajes · último id %2 · pendientes %3")
                            .arg(processed.load()).arg(lastId).arg(static_cast<int>(queue.size())));
            }
        }
        consumerFinished.store(true, std::memory_order_relaxed);
    }, stop);

    std::vector<std::jthread> threads;
    threads.reserve(static_cast<std::size_t>(producers));
    for (int p = 1; p <= producers; ++p) {
        threads.emplace_back([&, p] {
            for (int i = 0; i < messagesPerProducer; ++i) {
                if (stop.stop_requested()) break;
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
    report(progress, 75, QStringLiteral("Cerrando cola y evacuando mensajes"));
    int guard = 0;
    while (!consumerFinished.load(std::memory_order_relaxed) && guard++ < 500) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    consumer.request_stop();
    consumer.join();

    if (isCancelled(stop)) return cancelledResult(result);
    report(progress, 92, QStringLiteral("Verificando mensajes procesados"));

    result.obtained = QStringLiteral("Enviados %1 · procesados %2 · pendientes %3")
                          .arg(sent.load()).arg(processed.load()).arg(static_cast<int>(queue.size()));
    result.passed = processed.load() == producers * messagesPerProducer && queue.size() == 0;
    result.log = log;
    fillStates(result, producers + 1, QStringLiteral("Finalizado"),
               producers + 1 == 2 ? QStringLiteral("Productor + consumidor")
                                  : QStringLiteral("Productor / consumidor"),
               QStringLiteral("Cola drenada"));
    result.details = QStringLiteral("Cierre ordenado: close() despierta al consumidor y evacúa la cola.");
    return result;
}

ExperimentResult ExperimentRunner::atomicExperiment(bool synchronized, int workers,
                                                    int increments, std::stop_token stop,
                                                    ExperimentProgress progress) {
    workers = std::clamp(workers, 2, 8);
    increments = std::clamp(increments, 100, 50000);

    ExperimentResult result;
    result.index = 5;
    result.name = QStringLiteral("Experimento 6 · Operaciones atómicas");
    result.configuration = QString::number(workers) + QStringLiteral(" hilos · ")
                         + QString::number(increments) + QStringLiteral(" incrementos c/u");
    result.synchronized = synchronized;
    result.expectInconsistency = !synchronized;
    result.expected = QString::number(static_cast<long long>(workers) * increments);
    result.mechanism = synchronized ? QStringLiteral("std::atomic::fetch_add (indivisible)")
                                    : QStringLiteral("load() + sleep + store() (no atómico compuesto)");
    result.sourceReference = QStringLiteral("ExperimentRunner::atomicExperiment; SynchronizationManager");
    if (isCancelled(stop)) return cancelledResult(result);

    report(progress, 10, QStringLiteral("Preparando contador atómico compartido"));
    std::atomic<int> counter{0};
    std::atomic<int> conflicts{0};
    std::barrier<> barrier(workers);
    std::vector<std::jthread> threads;
    threads.reserve(static_cast<std::size_t>(workers));
    for (int w = 0; w < workers; ++w) {
        threads.emplace_back([&, w] {
            barrier.arrive_and_wait();
            if (synchronized) {
                for (int i = 0; i < increments; ++i) {
                    counter.fetch_add(1, std::memory_order_relaxed);
                }
            } else {
                for (int i = 0; i < increments; ++i) {
                    if (stop.stop_requested()) break;
                    const int observed = counter.load(std::memory_order_relaxed);
                    std::this_thread::sleep_for(std::chrono::microseconds(20));
                    counter.store(observed + 1, std::memory_order_relaxed);
                    if (i % 37 == 0) conflicts.fetch_add(1, std::memory_order_relaxed);
                }
            }
            Q_UNUSED(w);
        });
    }
    report(progress, 45, QStringLiteral("Incrementando desde varios hilos"));
    threads.clear();

    if (isCancelled(stop)) return cancelledResult(result);
    report(progress, 92, QStringLiteral("Comparando con el valor esperado"));

    const int obtained = counter.load();
    result.obtained = QString::number(obtained);
    result.passed = obtained == workers * increments;
    result.log << QStringLiteral("Hilos: %1").arg(workers)
               << QStringLiteral("Incrementos por hilo: %1").arg(increments)
               << QStringLiteral("Esperado: %1").arg(result.expected)
               << QStringLiteral("Obtenido: %1").arg(obtained)
               << QStringLiteral("Eventos de contención: %1").arg(conflicts.load());
    fillStates(result, workers, QStringLiteral("Finalizado"),
               synchronized ? QStringLiteral("fetch_add") : QStringLiteral("load + sleep + store"),
               synchronized ? QStringLiteral("Incrementos exactos") : QStringLiteral("Actualizaciones perdidas"));
    result.details = synchronized
        ? QStringLiteral("fetch_add garantiza la atomicidad de la operación completa.")
        : QStringLiteral("load/store separados pierden actualizaciones aunque usen atómicos.");
    return result;
}

ExperimentResult ExperimentRunner::run(const ExperimentRequest& request,
                                       std::stop_token stop,
                                       ExperimentProgress progress) {
    ExperimentResult result;
    switch (request.index) {
    case 0: result = mutexExperiment(request.synchronized, stop, progress); break;
    case 1: result = semaphoreExperiment(request.workers, request.capacity,
                                         request.synchronized, stop, progress); break;
    case 2: result = monitorExperiment(request.workers, std::max(1, request.workers - 2),
                                       request.synchronized, stop, progress); break;
    case 3: result = spinLockExperiment(request.synchronized, request.workers, request.iterations,
                                        request.repetitions, stop, progress); break;
    case 4: result = messageQueueExperiment(std::max(1, request.workers),
                                            std::max(1, request.iterations / 20), stop, progress); break;
    case 5: result = atomicExperiment(request.synchronized, request.workers,
                                      request.iterations, stop, progress); break;
    default: break;
    }
    finalizeStatus(result, stop.stop_requested());
    if (progress) progress(100, QStringLiteral("Experimento finalizado"));
    return result;
}

} // namespace bs

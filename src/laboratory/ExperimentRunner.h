#pragma once
#include "Types.h"
#include <QStringList>
#include <QVector>
#include <functional>
#include <stop_token>

namespace bs {

struct ExperimentRequest {
    int index = 0;            // 0..5
    bool synchronized = true; // en spinlock: true = SpinLock, false = std::mutex
    int workers = 5;
    int capacity = 2;
    int iterations = 1000;
    int repetitions = 3;
    int seed = 12345;
};

struct ExperimentThreadState {
    int id = 0;
    QString state;
    QString operation;
    QString result;
    int waitMs = 0;
    bool finished = true;
};

struct ExperimentResult {
    int index = 0;
    QString name;
    QString configuration;
    bool synchronized = true;
    QString expected;
    QString obtained;
    bool passed = false;
    ExperimentStatus status = ExperimentStatus::Running;
    // true cuando la INCONSISTENCIA es el resultado esperado (modo sin protección).
    bool expectInconsistency = false;
    QStringList log;
    QVector<ExperimentThreadState> threadStates;
    QString mechanism;
    QString sourceReference;
    QString details;
};

// progreso: 0..100 y mensaje legible para la interfaz.
using ExperimentProgress = std::function<void(int, const QString&)>;

// Los seis experimentos usan hilos reales y barreras/intercalados
// controlados. Nunca producen carreras de datos sobre variables ordinarias.
class ExperimentRunner {
public:
    static ExperimentResult run(const ExperimentRequest& request,
                                std::stop_token stop = {},
                                ExperimentProgress progress = {});

    static ExperimentResult mutexExperiment(bool synchronized,
                                            std::stop_token stop = {},
                                            ExperimentProgress progress = {});
    static ExperimentResult semaphoreExperiment(int workers, int capacity, bool synchronized,
                                                std::stop_token stop = {},
                                                ExperimentProgress progress = {});
    static ExperimentResult monitorExperiment(int workers, int potions, bool synchronized,
                                              std::stop_token stop = {},
                                              ExperimentProgress progress = {});
    static ExperimentResult spinLockExperiment(bool useSpinLock, int workers, int iterations,
                                               int repetitions,
                                               std::stop_token stop = {},
                                               ExperimentProgress progress = {});
    static ExperimentResult messageQueueExperiment(int producers, int messagesPerProducer,
                                                   std::stop_token stop = {},
                                                   ExperimentProgress progress = {});
    static ExperimentResult atomicExperiment(bool synchronized, int workers, int increments,
                                             std::stop_token stop = {},
                                             ExperimentProgress progress = {});

private:
    static void finalizeStatus(ExperimentResult& result, bool cancelled);
};

} // namespace bs

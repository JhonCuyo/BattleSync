#pragma once
#include "Types.h"
#include <QStringList>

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

struct ExperimentResult {
    int index = 0;
    QString name;
    QString configuration;
    bool synchronized = true;
    QString expected;
    QString obtained;
    bool passed = false;
    QStringList log;
    QString mechanism;
    QString sourceReference;
    QString details;
};

// Los seis experimentos usan hilos reales y barreras/intercalados
// controlados. Nunca producen carreras de datos sobre variables ordinarias.
class ExperimentRunner {
public:
    static ExperimentResult run(const ExperimentRequest& request);

    static ExperimentResult mutexExperiment(bool synchronized);
    static ExperimentResult semaphoreExperiment(int workers, int capacity, bool synchronized);
    static ExperimentResult monitorExperiment(int workers, int potions, bool synchronized);
    static ExperimentResult spinLockExperiment(bool useSpinLock, int workers,
                                               int iterations, int repetitions);
    static ExperimentResult messageQueueExperiment(int producers, int messagesPerProducer);
    static ExperimentResult atomicExperiment(bool synchronized, int workers, int increments);
};

} // namespace bs

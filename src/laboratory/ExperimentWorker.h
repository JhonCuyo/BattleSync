#pragma once
#include "ExperimentRunner.h"
#include <QObject>
#include <stop_token>

namespace bs {

// Ejecuta un experimento en un QThread distinto del hilo de la interfaz.
// La cancelación solo toca un std::stop_source (seguro entre hilos); los
// resultados se entregan por señales Qt ya registradas como metatipos.
class ExperimentWorker final : public QObject {
    Q_OBJECT
public:
    explicit ExperimentWorker(QObject* parent = nullptr);

    // Llamado desde la UI: no accede a widgets, solo solicita la parada.
    void requestCancel();

signals:
    void started(int index);
    void progress(int percent, const QString& message);
    void finished(const bs::ExperimentResult& result);
    void cancelled();

public slots:
    void run(const bs::ExperimentRequest& request);

private:
    std::stop_source stopSource_;
};

} // namespace bs

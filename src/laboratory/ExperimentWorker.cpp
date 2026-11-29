#include "ExperimentWorker.h"
#include <QMetaType>

namespace bs {

ExperimentWorker::ExperimentWorker(QObject* parent) : QObject(parent) {
    qRegisterMetaType<ExperimentResult>("bs::ExperimentResult");
}

void ExperimentWorker::requestCancel() { stopSource_.request_stop(); }

void ExperimentWorker::run(const ExperimentRequest& request) {
    stopSource_ = std::stop_source{};
    const std::stop_token token = stopSource_.get_token();

    emit started(request.index);
    emit progress(5, QStringLiteral("Preparando hilos del experimento"));

    const ExperimentResult result = ExperimentRunner::run(
        request, token,
        [this](int percent, const QString& message) { emit progress(percent, message); });

    if (token.stop_requested()) emit cancelled();
    emit progress(100, token.stop_requested() ? QStringLiteral("Cancelado")
                                              : QStringLiteral("Completado"));
    emit finished(result);
}

} // namespace bs

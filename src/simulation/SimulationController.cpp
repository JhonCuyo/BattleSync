#include "SimulationController.h"
#include <QMetaType>

namespace bs {

SimulationController::SimulationController(QObject* parent) : QObject(parent) {
    qRegisterMetaType<GameSnapshot>("bs::GameSnapshot");
    qRegisterMetaType<QVector<GameEvent>>("QVector<bs::GameEvent>");
    connect(&timer_, &QTimer::timeout, this, &SimulationController::poll);
}

SimulationController::~SimulationController() {
    timer_.stop();
    if (session_) session_->stop();
}

void SimulationController::start(const GameConfiguration& configuration) {
    if (session_) session_->stop();
    finishedNotified_ = false;
    session_ = std::make_unique<GameSession>(configuration);
    snapshot_ = session_->snapshot();
    emit snapshotReady(snapshot_);
    session_->start();
    timer_.start(40); // 25 Hz: refresco agrupado, sin bloquear la UI
}

void SimulationController::pause(bool value) {
    if (session_) session_->pause(value);
}

void SimulationController::togglePause() {
    if (session_) session_->togglePause();
}

void SimulationController::stop() {
    timer_.stop();
    if (!session_) return;
    session_->stop();
    // La cancelación también se notifica: la UI puede volver al menú y
    // decidir NO guardar una partida inconclusa.
    snapshot_ = session_->snapshot();
    emit snapshotReady(snapshot_);
    const auto events = session_->drainEvents(200);
    if (!events.empty()) {
        QVector<GameEvent> batch;
        batch.reserve(static_cast<qsizetype>(events.size()));
        for (const auto& event : events) batch.push_back(event);
        emit eventsReady(batch);
    }
    if (!finishedNotified_) {
        finishedNotified_ = true;
        emit battleFinished(snapshot_);
    }
}

void SimulationController::submit(PlayerAction action) {
    if (session_) session_->submitCommand({action});
}

void SimulationController::setSpeed(double speed) {
    if (session_) session_->setSpeed(speed);
}

void SimulationController::poll() {
    if (!session_) return;

    const bool finishedNow = !finishedNotified_ && session_->outcome() != Outcome::Ongoing;
    if (finishedNow) {
        // El resultado ya está decidido: se cierra la partida de forma
        // ordenada ANTES de publicar la instantánea final.
        timer_.stop();
        session_->finalizeBattle();
    }

    snapshot_ = session_->snapshot();
    emit snapshotReady(snapshot_);

    // Drenaje completo (varios lotes si hiciera falta) para no perder los
    // eventos de recompensa generados durante el cierre.
    for (int batchIndex = 0; batchIndex < 8; ++batchIndex) {
        const auto events = session_->drainEvents(200);
        if (events.empty()) break;
        QVector<GameEvent> batch;
        batch.reserve(static_cast<qsizetype>(events.size()));
        for (const auto& event : events) batch.push_back(event);
        emit eventsReady(batch);
    }

    if (finishedNow) {
        finishedNotified_ = true;
        snapshot_ = session_->snapshot();
        emit battleFinished(snapshot_);
    }
}

} // namespace bs

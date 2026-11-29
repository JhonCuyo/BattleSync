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
    if (session_) session_->stop();
}

void SimulationController::submit(PlayerAction action) {
    if (session_) session_->submitCommand({action});
}

void SimulationController::setSpeed(double speed) {
    if (session_) session_->setSpeed(speed);
}

void SimulationController::poll() {
    if (!session_) return;
    snapshot_ = session_->snapshot();
    emit snapshotReady(snapshot_);

    const auto events = session_->drainEvents(200);
    if (!events.empty()) {
        QVector<GameEvent> batch;
        batch.reserve(static_cast<qsizetype>(events.size()));
        for (const auto& event : events) batch.push_back(event);
        emit eventsReady(batch);
    }

    if (!finishedNotified_ && snapshot_.outcome != Outcome::Ongoing) {
        finishedNotified_ = true;
        timer_.stop();
        session_->stop();
        emit battleFinished(snapshot_);
    }
}

} // namespace bs

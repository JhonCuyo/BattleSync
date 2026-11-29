#pragma once
#include "GameSession.h"
#include <QObject>
#include <QTimer>
#include <QVector>
#include <memory>

namespace bs {

// Puente Qt: sondea el motor en el hilo principal y publica instantáneas.
// Ningún hilo del juego toca widgets ni señales directamente.
class SimulationController : public QObject {
    Q_OBJECT
public:
    explicit SimulationController(QObject* parent = nullptr);
    ~SimulationController() override;

    void start(const GameConfiguration& configuration);
    void pause(bool value);
    void togglePause();
    void stop();
    void submit(PlayerAction action);
    void setSpeed(double speed);
    const GameSnapshot& lastSnapshot() const { return snapshot_; }
    bool hasSession() const { return session_ != nullptr; }

signals:
    void snapshotReady(const bs::GameSnapshot& snapshot);
    void eventsReady(const QVector<bs::GameEvent>& events);
    void battleFinished(const bs::GameSnapshot& snapshot);

private slots:
    void poll();

private:
    std::unique_ptr<GameSession> session_;
    QTimer timer_;
    GameSnapshot snapshot_;
    bool finishedNotified_ = false;
};

} // namespace bs

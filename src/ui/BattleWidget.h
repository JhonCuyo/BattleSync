#pragma once
#include "BattleContext.h"
#include "GameEvent.h"
#include "Types.h"
#include <QFrame>
#include <QKeyEvent>
#include <QPointer>
#include <QVector>

class QGraphicsView;
class QLabel;
class QProgressBar;
class QPushButton;
class QSlider;
class QPlainTextEdit;
class QResizeEvent;
class QShowEvent;
class QTabWidget;
class QTimer;
class QTreeWidget;

namespace bs {

class GameScene;
class SimulationController;

class BattleWidget : public QFrame {
    Q_OBJECT
public:
    explicit BattleWidget(SimulationController* controller, QWidget* parent = nullptr);

    void updateSnapshot(const GameSnapshot& snapshot);
    void appendEvents(const QVector<GameEvent>& events);
    void resetForNewBattle();
    void setVisualEffects(bool enabled);

signals:
    void exitRequested();

private slots:
    void onPauseClicked();
    void onSpeedChanged(int value);
    void onTogglePanel();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    struct HeroCard {
        QLabel* icon = nullptr;
        QLabel* name = nullptr;
        QProgressBar* health = nullptr;
        QLabel* state = nullptr;
        QLabel* info = nullptr;
    };

    void buildUi();
    void updateMonitor(const GameSnapshot& snapshot);
    void updateResources(const GameSnapshot& snapshot);
    void fitArena();
    void send(PlayerAction action);

    SimulationController* controller_ = nullptr;
    GameScene* scene_ = nullptr;
    QGraphicsView* view_ = nullptr;
    QLabel* bossName_ = nullptr;
    QLabel* bossPhase_ = nullptr;
    QLabel* timerLabel_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QProgressBar* bossHealth_ = nullptr;
    QPushButton* pauseButton_ = nullptr;
    QSlider* speedSlider_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    QFrame* technicalPanel_ = nullptr;
    QTreeWidget* threadTree_ = nullptr;
    QTreeWidget* resourceTree_ = nullptr;
    QPlainTextEdit* eventLog_ = nullptr;
    QVector<HeroCard> cards_;
    GameSnapshot lastSnapshot_;
    int monitorTick_ = 0;
};

} // namespace bs

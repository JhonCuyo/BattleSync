#pragma once
#include "BattleContext.h"
#include "GameEvent.h"
#include "Types.h"
#include "components/GameWidgets.h"
#include <QFrame>
#include <QKeyEvent>
#include <QPixmap>
#include <QVector>

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QResizeEvent;
class QShowEvent;
class QSlider;
class QSplitter;
class QTabWidget;
class QTreeWidget;
class QVBoxLayout;

namespace bs {

class GameScene;
class SimulationController;
namespace ui { class ArenaView; }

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
    void onToggleHelp();
    void onEventFilterChanged(int index);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    struct HeroHudCard {
        QFrame* frame = nullptr;
        QLabel* portrait = nullptr;
        QLabel* name = nullptr;
        ui::HealthBar* health = nullptr;
        ui::StatusIndicator* status = nullptr;
        QLabel* skill = nullptr;
        QLabel* cooldown = nullptr;
        QLabel* resources = nullptr;
        HeroClass heroClass = HeroClass::Warrior;
        QPixmap normalPixmap;
        QPixmap dimmedPixmap;
    };

    void buildUi();
    void buildBossZone(QVBoxLayout* root);
    void buildArenaZone(QVBoxLayout* root);
    void buildTechnicalPanel();
    void buildHud(QVBoxLayout* root);
    void buildActionBar(QVBoxLayout* root);
    void buildOverlays();
    void rebuildTechnicalModels();
    void updateMonitor(const GameSnapshot& snapshot);
    void updateResources(const GameSnapshot& snapshot);
    void updateOverlays(bool paused);
    void fitArena();
    void send(PlayerAction action);
    bool isGameKey(int key) const;
    void refreshPortrait(HeroHudCard& card, HeroClass heroClass);

    SimulationController* controller_ = nullptr;
    GameScene* scene_ = nullptr;
    ui::ArenaView* view_ = nullptr;
    QSplitter* centerSplitter_ = nullptr;

    QLabel* bossPhaseLabel_ = nullptr;
    QLabel* difficultyLabel_ = nullptr;
    QLabel* timerLabel_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    ui::HealthBar* bossHealth_ = nullptr;
    QPushButton* pauseButton_ = nullptr;
    QPushButton* panelButton_ = nullptr;
    QSlider* speedSlider_ = nullptr;

    QFrame* technicalPanel_ = nullptr;
    QTreeWidget* threadTree_ = nullptr;
    QTreeWidget* resourceTree_ = nullptr;
    QTreeWidget* syncTree_ = nullptr;
    QTreeWidget* statsTree_ = nullptr;
    QPlainTextEdit* eventLog_ = nullptr;
    QComboBox* eventFilterCombo_ = nullptr;
    ui::HealthBar* potionBar_ = nullptr;
    ui::HealthBar* stationBar_ = nullptr;
    ui::HealthBar* chestBar_ = nullptr;

    QFrame* pauseOverlay_ = nullptr;
    QFrame* helpOverlay_ = nullptr;

    QVector<HeroHudCard> cards_;
    GameSnapshot lastSnapshot_;
    BossPhase lastBossPhase_ = BossPhase::Guardian;
    int monitorTick_ = 0;
};

} // namespace bs

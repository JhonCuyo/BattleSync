#pragma once
#include "CsvRepository.h"
#include "GameConfiguration.h"
#include "SimulationController.h"
#include <QMainWindow>
#include <QStackedWidget>
#include <QVector>

class QLabel;

namespace bs {

class BattleWidget;
class CreditsWidget;
class HistoryWidget;
class LaboratoryWidget;
class MenuWidget;
class ResultsWidget;
class SettingsWidget;
class SetupWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void startBattle(const GameConfiguration& configuration);
    void showMenu();
    void showSetup();
    void showLaboratory();
    void showHistory();
    void showSettings();
    void showCredits();
    void onBattleFinished(const GameSnapshot& snapshot);
    void replayBattle();

private:
    QStackedWidget* stack_ = nullptr;
    MenuWidget* menu_ = nullptr;
    SetupWidget* setup_ = nullptr;
    BattleWidget* battle_ = nullptr;
    LaboratoryWidget* laboratory_ = nullptr;
    HistoryWidget* history_ = nullptr;
    SettingsWidget* settings_ = nullptr;
    ResultsWidget* results_ = nullptr;
    CreditsWidget* credits_ = nullptr;
    QLabel* statusLabel_ = nullptr;

    SimulationController controller_;
    CsvRepository repository_;
    QVector<GameEvent> currentEvents_;
    GameConfiguration lastConfiguration_;
    QString currentMatchId_;
    bool resultSaved_ = false;
};

} // namespace bs

#include "MainWindow.h"
#include "BattleWidget.h"
#include "CreditsWidget.h"
#include "HistoryWidget.h"
#include "LaboratoryWidget.h"
#include "MenuWidget.h"
#include "ResultsWidget.h"
#include "SettingsWidget.h"
#include "SetupWidget.h"
#include <QLabel>
#include <QSettings>
#include <QStatusBar>
#include <QUuid>

namespace bs {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), controller_(this), repository_() {
    setWindowTitle(QStringLiteral("BattleSync 3.0 · Concurrent Boss Battle"));
    setWindowIcon(QIcon(QStringLiteral(":/assets/icons/logo.svg")));

    menu_ = new MenuWidget(this);
    setup_ = new SetupWidget(this);
    battle_ = new BattleWidget(&controller_, this);
    laboratory_ = new LaboratoryWidget(repository_, this);
    history_ = new HistoryWidget(repository_, this);
    settings_ = new SettingsWidget(this);
    results_ = new ResultsWidget(this);
    credits_ = new CreditsWidget(this);

    stack_ = new QStackedWidget(this);
    stack_->setObjectName(QStringLiteral("mainStack"));
    menu_->setObjectName(QStringLiteral("pageMenu"));
    setup_->setObjectName(QStringLiteral("pageSetup"));
    battle_->setObjectName(QStringLiteral("pageBattle"));
    laboratory_->setObjectName(QStringLiteral("pageLaboratory"));
    history_->setObjectName(QStringLiteral("pageHistory"));
    settings_->setObjectName(QStringLiteral("pageSettings"));
    results_->setObjectName(QStringLiteral("pageResults"));
    credits_->setObjectName(QStringLiteral("pageCredits"));
    stack_->addWidget(menu_);
    stack_->addWidget(setup_);
    stack_->addWidget(battle_);
    stack_->addWidget(laboratory_);
    stack_->addWidget(history_);
    stack_->addWidget(settings_);
    stack_->addWidget(results_);
    stack_->addWidget(credits_);
    setCentralWidget(stack_);

    // Los QSettings se aplican realmente al iniciar, no solo se guardan.
    QSettings stored(QStringLiteral("UNSA"), QStringLiteral("BattleSync"));
    resize(stored.value(QStringLiteral("resolution"), QSize(1366, 768)).toSize());
    if (stored.value(QStringLiteral("fullScreen"), false).toBool()) showFullScreen();
    lastConfiguration_.speed = stored.value(QStringLiteral("defaultSpeed"), 100).toInt() / 100.0;
    battle_->setVisualEffects(stored.value(QStringLiteral("visualEffects"), true).toBool());
    setup_->setConfiguration(lastConfiguration_);

    statusLabel_ = new QLabel(QStringLiteral("Listo · BattleSync 3.0"), this);
    statusBar()->addPermanentWidget(statusLabel_);

    connect(menu_, &MenuWidget::playRequested, this, &MainWindow::showSetup);
    connect(menu_, &MenuWidget::laboratoryRequested, this, &MainWindow::showLaboratory);
    connect(menu_, &MenuWidget::historyRequested, this, &MainWindow::showHistory);
    connect(menu_, &MenuWidget::settingsRequested, this, &MainWindow::showSettings);
    connect(menu_, &MenuWidget::creditsRequested, this, &MainWindow::showCredits);
    connect(menu_, &MenuWidget::quitRequested, this, &MainWindow::close);

    connect(setup_, &SetupWidget::backRequested, this, &MainWindow::showMenu);
    connect(setup_, &SetupWidget::startRequested, this, &MainWindow::startBattle);

    connect(battle_, &BattleWidget::exitRequested, [this] { showMenu(); });
    connect(&controller_, &SimulationController::snapshotReady,
            battle_, &BattleWidget::updateSnapshot);
    connect(&controller_, &SimulationController::eventsReady, this,
            [this](const QVector<GameEvent>& events) {
                for (const auto& event : events) {
                    if (currentEvents_.size() < 2000) currentEvents_.push_back(event);
                }
                battle_->appendEvents(events);
            });
    connect(&controller_, &SimulationController::battleFinished,
            this, &MainWindow::onBattleFinished);

    connect(results_, &ResultsWidget::replayRequested, this, &MainWindow::replayBattle);
    connect(results_, &ResultsWidget::menuRequested, this, &MainWindow::showMenu);
    connect(laboratory_, &LaboratoryWidget::backRequested, this, &MainWindow::showMenu);
    connect(history_, &HistoryWidget::backRequested, this, &MainWindow::showMenu);
    connect(settings_, &SettingsWidget::backRequested, this, &MainWindow::showMenu);
    connect(settings_, &SettingsWidget::resolutionRequested, this,
            [this](const QSize& size, bool fullScreen) {
                if (fullScreen) showFullScreen();
                else {
                    showNormal();
                    resize(size);
                }
            });
    connect(settings_, &SettingsWidget::simulationDefaultsApplied, this,
            [this](double speed, bool visualEffects) {
                lastConfiguration_.speed = speed;
                controller_.setSpeed(speed);
                battle_->setVisualEffects(visualEffects);
            });
    connect(credits_, &CreditsWidget::backRequested, this, &MainWindow::showMenu);
}

MainWindow::~MainWindow() {
    controller_.stop();
}

void MainWindow::startBattle(const GameConfiguration& configuration) {
    lastConfiguration_ = configuration.sanitized();
    currentEvents_.clear();
    currentMatchId_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
    resultSaved_ = false;
    battle_->resetForNewBattle();
    statusLabel_->setText(QStringLiteral("Batalla en curso · semilla %1 · %2")
                               .arg(lastConfiguration_.seed)
                               .arg(lastConfiguration_.synchronization
                                        ? QStringLiteral("sincronizada")
                                        : QStringLiteral("sin sincronización lógica")));
    stack_->setCurrentWidget(battle_);
    controller_.start(lastConfiguration_);
}

void MainWindow::showMenu() {
    if (controller_.hasSession()) controller_.stop();
    stack_->setCurrentWidget(menu_);
    statusLabel_->setText(QStringLiteral("Listo · BattleSync 3.0"));
}

void MainWindow::showSetup() {
    setup_->setConfiguration(lastConfiguration_);
    stack_->setCurrentWidget(setup_);
}

void MainWindow::showLaboratory() { stack_->setCurrentWidget(laboratory_); }

void MainWindow::showHistory() {
    history_->refresh();
    stack_->setCurrentWidget(history_);
}

void MainWindow::showSettings() { stack_->setCurrentWidget(settings_); }
void MainWindow::showCredits() { stack_->setCurrentWidget(credits_); }

void MainWindow::onBattleFinished(const GameSnapshot& snapshot) {
    // Una cancelación no es un resultado: no se persiste ni se muestra como derrota.
    if (snapshot.outcome == Outcome::Cancelled) {
        statusLabel_->setText(QStringLiteral("Partida cancelada"));
        return;
    }
    if (resultSaved_) return;
    resultSaved_ = true;

    repository_.saveMatch(currentMatchId_, snapshot, currentEvents_);
    QVector<CharacterRecord> characters;
    for (const auto& match : repository_.loadMatches()) {
        if (match.id == currentMatchId_) {
            characters = match.characters;
            break;
        }
    }
    results_->setResult(snapshot, characters);
    switch (snapshot.outcome) {
    case Outcome::Victory:
        statusLabel_->setText(QStringLiteral("Resultado: VICTORIA")); break;
    case Outcome::Defeat:
        statusLabel_->setText(QStringLiteral("Resultado: DERROTA")); break;
    case Outcome::Cancelled:
    case Outcome::Ongoing:
        break;
    }
    stack_->setCurrentWidget(results_);
}

void MainWindow::replayBattle() {
    startBattle(lastConfiguration_);
}

} // namespace bs

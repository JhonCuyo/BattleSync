#include "BattleWidget.h"
#include "GameScene.h"
#include "SimulationController.h"
#include "Theme.h"
#include "components/ArenaView.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QSettings>
#include <QShowEvent>
#include <QSlider>
#include <QSplitter>
#include <QTabWidget>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <algorithm>

namespace bs {
namespace {

QString heroFileName(HeroClass c) {
    switch (c) {
    case HeroClass::Warrior: return QStringLiteral("warrior");
    case HeroClass::Mage: return QStringLiteral("mage");
    case HeroClass::Archer: return QStringLiteral("archer");
    case HeroClass::Assassin: return QStringLiteral("assassin");
    case HeroClass::Healer: return QStringLiteral("healer");
    }
    return QStringLiteral("warrior");
}

QString threadGlyph(const QString& state) {
    if (state.contains(QStringLiteral("Esperando"))) return QStringLiteral("◷ ");
    if (state.contains(QStringLiteral("Finalizado"))) return QStringLiteral("✓ ");
    if (state.contains(QStringLiteral("Ejecutando"))) return QStringLiteral("▸ ");
    return QStringLiteral("· ");
}

QString eventColor(EventType type) {
    switch (type) {
    case EventType::Critical:
    case EventType::Special:
    case EventType::Phase:
    case EventType::Reward: return QStringLiteral("#C6A15B");
    case EventType::Damage:
    case EventType::HeroDown:
    case EventType::Conflict:
    case EventType::Telegraph: return QStringLiteral("#D96270");
    case EventType::Heal:
    case EventType::Potion:
    case EventType::Station: return QStringLiteral("#7FC49B");
    case EventType::Hint:
    case EventType::Replenish: return QStringLiteral("#B69AD6");
    default: return QStringLiteral("#E8DFC9");
    }
}

QPixmap dimmed(const QPixmap& source) {
    QPixmap result = source;
    QPainter painter(&result);
    painter.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    painter.fillRect(result.rect(), QColor(8, 8, 10, 190));
    painter.end();
    return result;
}

} // namespace

BattleWidget::BattleWidget(SimulationController* controller, QWidget* parent)
    : QFrame(parent), controller_(controller) {
    buildUi();
    rebuildTechnicalModels();
    setFocusPolicy(Qt::StrongFocus);
    view_->installEventFilter(this);

    QSettings stored(QStringLiteral("UNSA"), QStringLiteral("BattleSync"));
    const bool panelVisible = stored.value(QStringLiteral("technicalPanelVisible"), true).toBool();
    technicalPanel_->setVisible(panelVisible);
    panelButton_->setChecked(panelVisible);
    const int panelWidth = stored.value(QStringLiteral("technicalPanelWidth"), 340).toInt();
    if (panelVisible && centerSplitter_->count() == 2) {
        QList<int> sizes = centerSplitter_->sizes();
        sizes[1] = qBound(260, panelWidth, 720);
        centerSplitter_->setSizes(sizes);
    }
    connect(centerSplitter_, &QSplitter::splitterMoved, this, [this] {
        QSettings settings(QStringLiteral("UNSA"), QStringLiteral("BattleSync"));
        settings.setValue(QStringLiteral("technicalPanelWidth"), technicalPanel_->width());
    });
}

void BattleWidget::buildUi() {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(7);
    buildBossZone(root);
    buildArenaZone(root);
    buildHud(root);
    buildActionBar(root);
    buildOverlays();
}

void BattleWidget::buildBossZone(QVBoxLayout* root) {
    auto* bossZone = new QFrame(this);
    bossZone->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QVBoxLayout(bossZone);
    layout->setContentsMargins(14, 8, 14, 8);
    layout->setSpacing(4);

    auto* titleRow = new QHBoxLayout();
    auto* name = new QLabel(QStringLiteral("THE ABYSS GUARDIAN"), bossZone);
    name->setObjectName(QStringLiteral("title"));
    bossPhaseLabel_ = new QLabel(QStringLiteral("FASE I · GUARDIÁN"), bossZone);
    bossPhaseLabel_->setObjectName(QStringLiteral("gold"));
    difficultyLabel_ = new QLabel(QStringLiteral("NORMAL"), bossZone);
    difficultyLabel_->setObjectName(QStringLiteral("hint"));
    timerLabel_ = new QLabel(QStringLiteral("00:00"), bossZone);
    timerLabel_->setObjectName(QStringLiteral("gold"));
    titleRow->addWidget(name);
    titleRow->addStretch(1);
    titleRow->addWidget(bossPhaseLabel_);
    titleRow->addWidget(difficultyLabel_);
    titleRow->addWidget(timerLabel_);
    layout->addLayout(titleRow);

    bossHealth_ = new ui::HealthBar(ui::HealthBar::Role::Boss, bossZone);
    bossHealth_->setValues(2000, 2000);
    layout->addWidget(bossHealth_);

    auto* accent = new QFrame(bossZone);
    accent->setObjectName(QStringLiteral("accentBlood"));
    accent->setFixedHeight(2);
    layout->addWidget(accent);
    root->addWidget(bossZone);
}

void BattleWidget::buildArenaZone(QVBoxLayout* root) {
    scene_ = new GameScene(this);
    view_ = new ui::ArenaView(this);
    view_->setScene(scene_);
    view_->setMinimumHeight(260);
    view_->setObjectName(QStringLiteral("arenaView"));

    technicalPanel_ = new QFrame(this);
    technicalPanel_->setObjectName(QStringLiteral("panel"));
    technicalPanel_->setMinimumWidth(260);
    buildTechnicalPanel();

    centerSplitter_ = new QSplitter(Qt::Horizontal, this);
    centerSplitter_->setObjectName(QStringLiteral("arenaSplitter"));
    centerSplitter_->addWidget(view_);
    centerSplitter_->addWidget(technicalPanel_);
    centerSplitter_->setStretchFactor(0, 1);
    centerSplitter_->setStretchFactor(1, 0);
    centerSplitter_->setChildrenCollapsible(false);
    root->addWidget(centerSplitter_, 1);

    connect(view_, &ui::ArenaView::arenaResized, this, [this] {
        if (pauseOverlay_) pauseOverlay_->setGeometry(view_->rect());
        if (helpOverlay_) helpOverlay_->setGeometry(view_->rect());
    });
}

void BattleWidget::buildTechnicalPanel() {
    auto* layout = new QVBoxLayout(technicalPanel_);
    layout->setContentsMargins(6, 6, 6, 6);
    auto* tabs = new QTabWidget(technicalPanel_);

    threadTree_ = new QTreeWidget(tabs);
    threadTree_->setColumnCount(7);
    threadTree_->setHeaderLabels({QStringLiteral("Id"), QStringLiteral("Personaje"),
                                  QStringLiteral("Estado"), QStringLiteral("Operación"),
                                  QStringLiteral("Recurso"), QStringLiteral("Espera"),
                                  QStringLiteral("Ops")});
    threadTree_->setRootIsDecorated(false);
    threadTree_->setAlternatingRowColors(true);
    threadTree_->header()->setSectionResizeMode(0, QHeaderView::Fixed);
    threadTree_->setColumnWidth(0, 34);

    auto* resourcesTab = new QFrame(tabs);
    auto* resourceLayout = new QVBoxLayout(resourcesTab);
    resourceLayout->setContentsMargins(4, 6, 4, 4);
    potionBar_ = new ui::HealthBar(ui::HealthBar::Role::Resource, resourcesTab);
    stationBar_ = new ui::HealthBar(ui::HealthBar::Role::Resource, resourcesTab);
    chestBar_ = new ui::HealthBar(ui::HealthBar::Role::Resource, resourcesTab);
    resourceLayout->addWidget(new QLabel(QStringLiteral("POCIONES"), resourcesTab));
    resourceLayout->addWidget(potionBar_);
    resourceLayout->addWidget(new QLabel(QStringLiteral("ESTACIÓN DE CURACIÓN"), resourcesTab));
    resourceLayout->addWidget(stationBar_);
    resourceLayout->addWidget(new QLabel(QStringLiteral("COFRE"), resourcesTab));
    resourceLayout->addWidget(chestBar_);

    resourceTree_ = new QTreeWidget(resourcesTab);
    resourceTree_->setColumnCount(2);
    resourceTree_->setHeaderLabels({QStringLiteral("Recurso"), QStringLiteral("Estado real")});
    resourceTree_->setRootIsDecorated(false);
    resourceTree_->setAlternatingRowColors(true);
    resourceLayout->addWidget(resourceTree_, 1);

    auto* eventsTab = new QFrame(tabs);
    auto* eventsLayout = new QVBoxLayout(eventsTab);
    eventsLayout->setContentsMargins(4, 6, 4, 4);
    eventFilterCombo_ = new QComboBox(eventsTab);
    eventFilterCombo_->addItem(QStringLiteral("Todos los eventos"));
    const QStringList filters = {QStringLiteral("Ataque"), QStringLiteral("Crítico"),
                                 QStringLiteral("Daño"), QStringLiteral("Curación"),
                                 QStringLiteral("Fase"), QStringLiteral("Sincronización"),
                                 QStringLiteral("Conflicto lógico")};
    eventFilterCombo_->addItems(filters);
    connect(eventFilterCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BattleWidget::onEventFilterChanged);
    eventLog_ = new QPlainTextEdit(eventsTab);
    eventLog_->setReadOnly(true);
    eventLog_->setMaximumBlockCount(300);
    eventsLayout->addWidget(eventFilterCombo_);
    eventsLayout->addWidget(eventLog_, 1);

    syncTree_ = new QTreeWidget(tabs);
    syncTree_->setColumnCount(3);
    syncTree_->setHeaderLabels({QStringLiteral("Mecanismo"), QStringLiteral("Uso"), QStringLiteral("Estado")});
    syncTree_->setRootIsDecorated(false);
    syncTree_->setAlternatingRowColors(true);

    statsTree_ = new QTreeWidget(tabs);
    statsTree_->setColumnCount(2);
    statsTree_->setHeaderLabels({QStringLiteral("Métrica"), QStringLiteral("Valor real")});
    statsTree_->setRootIsDecorated(false);
    statsTree_->setAlternatingRowColors(true);

    tabs->addTab(threadTree_, QStringLiteral("Hilos"));
    tabs->addTab(resourcesTab, QStringLiteral("Recursos"));
    tabs->addTab(eventsTab, QStringLiteral("Eventos"));
    tabs->addTab(syncTree_, QStringLiteral("Sincronización"));
    tabs->addTab(statsTree_, QStringLiteral("Estadísticas"));
    layout->addWidget(tabs);
}

void BattleWidget::buildHud(QVBoxLayout* root) {
    auto* hud = new QFrame(this);
    hud->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QHBoxLayout(hud);
    layout->setContentsMargins(6, 5, 6, 5);
    layout->setSpacing(6);

    for (int i = 0; i < 5; ++i) {
        HeroHudCard card;
        card.frame = new QFrame(hud);
        card.frame->setObjectName(QStringLiteral("panel"));
        auto* cardLayout = new QVBoxLayout(card.frame);
        cardLayout->setContentsMargins(6, 5, 6, 5);
        cardLayout->setSpacing(3);

        auto* head = new QHBoxLayout();
        card.portrait = new QLabel(card.frame);
        card.portrait->setFixedSize(46, 46);
        card.portrait->setAlignment(Qt::AlignCenter);
        card.name = new QLabel(QStringLiteral("Héroe"), card.frame);
        card.name->setObjectName(QStringLiteral("gold"));
        head->addWidget(card.portrait);
        head->addWidget(card.name, 1);
        cardLayout->addLayout(head);

        card.health = new ui::HealthBar(ui::HealthBar::Role::Hero, card.frame);
        card.health->setValues(100, 100);
        cardLayout->addWidget(card.health);

        card.status = new ui::StatusIndicator(QStringLiteral("Inactivo"),
                                               ui::StatusIndicator::State::Idle, card.frame);
        cardLayout->addWidget(card.status);

        auto* detail = new QHBoxLayout();
        card.skill = new QLabel(card.frame);
        card.skill->setFixedSize(22, 22);
        card.skill->setAlignment(Qt::AlignCenter);
        card.cooldown = new QLabel(QStringLiteral("CD 0"), card.frame);
        card.cooldown->setObjectName(QStringLiteral("hint"));
        card.resources = new QLabel(card.frame);
        card.resources->setObjectName(QStringLiteral("hint"));
        detail->addWidget(card.skill);
        detail->addWidget(card.cooldown);
        detail->addStretch(1);
        detail->addWidget(card.resources);
        cardLayout->addLayout(detail);
        layout->addWidget(card.frame, 1);
        cards_.push_back(card);
    }
    root->addWidget(hud);
}

void BattleWidget::buildActionBar(QVBoxLayout* root) {
    auto* bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(6);

    pauseButton_ = new QPushButton(QStringLiteral("⏸ Pausa"), bar);
    pauseButton_->setObjectName(QStringLiteral("gameButton"));
    pauseButton_->setProperty("role", QStringLiteral("primary"));
    pauseButton_->setToolTip(QStringLiteral("Pausar o reanudar la simulación (Esc)"));
    connect(pauseButton_, &QPushButton::clicked, this, &BattleWidget::onPauseClicked);

    auto* stopButton = new QPushButton(QStringLiteral("■ Detener"), bar);
    stopButton->setObjectName(QStringLiteral("gameButton"));
    stopButton->setProperty("role", QStringLiteral("destructive"));
    stopButton->setToolTip(QStringLiteral("Detener la partida actual"));
    connect(stopButton, &QPushButton::clicked, controller_, &SimulationController::stop);

    layout->addWidget(pauseButton_);
    layout->addWidget(stopButton);

    layout->addWidget(new QLabel(QStringLiteral("Velocidad"), bar));
    speedSlider_ = new QSlider(Qt::Horizontal, bar);
    speedSlider_->setRange(25, 400);
    speedSlider_->setValue(100);
    speedSlider_->setFixedWidth(130);
    speedSlider_->setToolTip(QStringLiteral("Velocidad de simulación"));
    connect(speedSlider_, &QSlider::valueChanged, this, &BattleWidget::onSpeedChanged);
    speedLabel_ = new QLabel(QStringLiteral("×1.00"), bar);
    speedLabel_->setObjectName(QStringLiteral("gold"));
    layout->addWidget(speedSlider_);
    layout->addWidget(speedLabel_);
    layout->addStretch(1);

    panelButton_ = new QPushButton(QStringLiteral("◧ Panel técnico"), bar);
    panelButton_->setObjectName(QStringLiteral("gameButton"));
    panelButton_->setProperty("role", QStringLiteral("ghost"));
    panelButton_->setCheckable(true);
    panelButton_->setToolTip(QStringLiteral("Mostrar u ocultar el panel técnico"));
    connect(panelButton_, &QPushButton::clicked, this, &BattleWidget::onTogglePanel);

    auto* helpButton = new QPushButton(QStringLiteral("? Controles"), bar);
    helpButton->setObjectName(QStringLiteral("gameButton"));
    helpButton->setProperty("role", QStringLiteral("ghost"));
    helpButton->setToolTip(QStringLiteral("Consultar la guía de controles durante la partida"));
    connect(helpButton, &QPushButton::clicked, this, &BattleWidget::onToggleHelp);

    auto* exitButton = new QPushButton(QStringLiteral("Salir"), bar);
    exitButton->setObjectName(QStringLiteral("gameButton"));
    exitButton->setProperty("role", QStringLiteral("destructive"));
    connect(exitButton, &QPushButton::clicked, this, &BattleWidget::exitRequested);

    layout->addWidget(panelButton_);
    layout->addWidget(helpButton);
    layout->addWidget(exitButton);
    root->addWidget(bar);
}

void BattleWidget::buildOverlays() {
    pauseOverlay_ = new QFrame(view_);
    pauseOverlay_->setObjectName(QStringLiteral("panelSub"));
    pauseOverlay_->setStyleSheet(QStringLiteral(
        "QFrame#panelSub { background: rgba(8,8,10,215); border: 1px solid #C6A15B; border-radius: 8px; }"));
    auto* pauseLayout = new QVBoxLayout(pauseOverlay_);
    pauseLayout->setAlignment(Qt::AlignCenter);
    pauseLayout->setSpacing(10);
    auto* title = new QLabel(QStringLiteral("PARTIDA EN PAUSA"), pauseOverlay_);
    title->setObjectName(QStringLiteral("title"));
    title->setAlignment(Qt::AlignCenter);
    auto* subtitle = new QLabel(QStringLiteral("La simulación y todos sus hilos están detenidos."), pauseOverlay_);
    subtitle->setObjectName(QStringLiteral("hint"));
    subtitle->setAlignment(Qt::AlignCenter);
    auto* resume = new QPushButton(QStringLiteral("▶ Reanudar"), pauseOverlay_);
    resume->setObjectName(QStringLiteral("gameButton"));
    resume->setProperty("role", QStringLiteral("primary"));
    connect(resume, &QPushButton::clicked, this, &BattleWidget::onPauseClicked);
    auto* controls = new QPushButton(QStringLiteral("? Consultar controles"), pauseOverlay_);
    controls->setObjectName(QStringLiteral("gameButton"));
    controls->setProperty("role", QStringLiteral("navigation"));
    connect(controls, &QPushButton::clicked, this, &BattleWidget::onToggleHelp);
    auto* abandon = new QPushButton(QStringLiteral("Abandonar partida"), pauseOverlay_);
    abandon->setObjectName(QStringLiteral("gameButton"));
    abandon->setProperty("role", QStringLiteral("destructive"));
    connect(abandon, &QPushButton::clicked, this, &BattleWidget::exitRequested);
    pauseLayout->addWidget(title);
    pauseLayout->addWidget(subtitle);
    pauseLayout->addWidget(resume);
    pauseLayout->addWidget(controls);
    pauseLayout->addWidget(abandon);
    pauseOverlay_->setGeometry(view_->rect());
    pauseOverlay_->hide();

    helpOverlay_ = new QFrame(view_);
    helpOverlay_->setObjectName(QStringLiteral("panelSub"));
    helpOverlay_->setStyleSheet(QStringLiteral(
        "QFrame#panelSub { background: rgba(8,8,10,225); border: 1px solid #7954A3; border-radius: 8px; }"));
    auto* helpLayout = new QVBoxLayout(helpOverlay_);
    helpLayout->setAlignment(Qt::AlignCenter);
    helpLayout->setSpacing(8);
    auto* helpTitle = new QLabel(QStringLiteral("GUÍA DE CONTROLES"), helpOverlay_);
    helpTitle->setObjectName(QStringLiteral("title"));
    helpTitle->setAlignment(Qt::AlignCenter);
    auto* guide = new QLabel(
        QStringLiteral("WASD · mover\nEspacio · ataque básico\nQ · habilidad especial\n"
                       "E · usar estación / recurso\nR · beber poción\nF · defender\n"
                       "Esc · pausa y menú de partida"), helpOverlay_);
    guide->setAlignment(Qt::AlignCenter);
    guide->setObjectName(QStringLiteral("hint"));
    auto* close = new QPushButton(QStringLiteral("Cerrar"), helpOverlay_);
    close->setObjectName(QStringLiteral("gameButton"));
    close->setProperty("role", QStringLiteral("primary"));
    connect(close, &QPushButton::clicked, this, &BattleWidget::onToggleHelp);
    helpLayout->addWidget(helpTitle);
    helpLayout->addWidget(guide);
    helpLayout->addWidget(close);
    helpOverlay_->setGeometry(view_->rect());
    helpOverlay_->hide();
}

void BattleWidget::rebuildTechnicalModels() {
    threadTree_->clear();
    for (int id = 0; id < 6; ++id) {
        threadTree_->addTopLevelItem(new QTreeWidgetItem({QString::number(id)}));
    }
    resourceTree_->clear();
    const QStringList resourceKeys = {
        QStringLiteral("Pociones"), QStringLiteral("Estación de curación"),
        QStringLiteral("Cofre"), QStringLiteral("Bloqueos adquiridos/liberados"),
        QStringLiteral("Mensajes publicados/procesados"), QStringLiteral("Secciones críticas"),
        QStringLiteral("Conflictos lógicos"), QStringLiteral("Hilos activos/esperando/finalizados"),
        QStringLiteral("Daño / curación total"), QStringLiteral("Sincronización")
    };
    for (const auto& key : resourceKeys) {
        resourceTree_->addTopLevelItem(new QTreeWidgetItem({key, QStringLiteral("—")}));
    }
    syncTree_->clear();
    const QStringList mechanisms = {
        QStringLiteral("Mútex"), QStringLiteral("Semáforos"), QStringLiteral("Monitores"),
        QStringLiteral("Spinlocks"), QStringLiteral("Paso de mensajes"),
        QStringLiteral("Operaciones atómicas")
    };
    for (int i = 0; i < mechanisms.size(); ++i) {
        const bool inBattle = i < 4;
        syncTree_->addTopLevelItem(new QTreeWidgetItem({
            mechanisms[i],
            inBattle ? QStringLiteral("Combate real") : QStringLiteral("Laboratorio"),
            QStringLiteral("Activo")
        }));
    }
    statsTree_->clear();
    const QStringList metrics = {
        QStringLiteral("Daño total"), QStringLiteral("Curación total"),
        QStringLiteral("Ataques"), QStringLiteral("Pociones usadas"),
        QStringLiteral("Recompensas"), QStringLiteral("Hilos activos"),
        QStringLiteral("Hilos esperando"), QStringLiteral("Conflictos")
    };
    for (const auto& metric : metrics) {
        statsTree_->addTopLevelItem(new QTreeWidgetItem({metric, QStringLiteral("0")}));
    }
}

void BattleWidget::refreshPortrait(HeroHudCard& card, HeroClass heroClass) {
    if (card.heroClass == heroClass && !card.normalPixmap.isNull()) return;
    card.heroClass = heroClass;
    const QString name = heroFileName(heroClass);
    const QString portraitPath = QStringLiteral(":/assets/characters/portraits/%1.svg").arg(name);
    QPixmap pixmap(portraitPath);
    if (pixmap.isNull()) pixmap = QPixmap(iconForClass(heroClass));
    card.normalPixmap = pixmap.scaled(44, 44, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    card.dimmedPixmap = dimmed(card.normalPixmap);
}

void BattleWidget::updateSnapshot(const GameSnapshot& snapshot) {
    lastSnapshot_ = snapshot;
    bossHealth_->setValues(snapshot.boss.hp, std::max(1, snapshot.boss.maxHp));
    bossPhaseLabel_->setText(bossPhaseName(snapshot.boss.phase).toUpper());
    difficultyLabel_->setText(snapshot.difficultyName.isEmpty()
                                  ? QStringLiteral("NORMAL") : snapshot.difficultyName.toUpper());
    const int seconds = snapshot.elapsedMs / 1000;
    timerLabel_->setText(QStringLiteral("%1:%2")
                             .arg(seconds / 60, 2, 10, QChar('0'))
                             .arg(seconds % 60, 2, 10, QChar('0')));
    pauseButton_->setText(snapshot.paused ? QStringLiteral("▶ Reanudar")
                                          : QStringLiteral("⏸ Pausa"));
    speedLabel_->setText(QStringLiteral("×%1").arg(snapshot.speed, 0, 'f', 2));

    for (int i = 0; i < cards_.size() && static_cast<std::size_t>(i) < snapshot.heroes.size(); ++i) {
        const auto& hero = snapshot.heroes[static_cast<std::size_t>(i)];
        auto& card = cards_[i];
        refreshPortrait(card, hero.heroClass);
        const bool dead = hero.hp <= 0;
        card.portrait->setPixmap(dead ? card.dimmedPixmap : card.normalPixmap);
        card.frame->setProperty("defeated", dead);
        card.frame->style()->unpolish(card.frame);
        card.frame->style()->polish(card.frame);
        card.name->setText(hero.name + (hero.manualControlled ? QStringLiteral("  (TÚ)") : QString()));
        card.health->setValues(hero.hp, hero.maxHp);
        card.status->setText(heroStateName(hero.state));
        const ui::StatusIndicator::State visualState =
            dead ? ui::StatusIndicator::State::Disabled
            : hero.state == HeroState::Attacking ? ui::StatusIndicator::State::Active
            : hero.state == HeroState::WaitingResource ? ui::StatusIndicator::State::Waiting
            : hero.state == HeroState::Defending ? ui::StatusIndicator::State::Blocked
            : hero.state == HeroState::Healing ? ui::StatusIndicator::State::Success
            : ui::StatusIndicator::State::Idle;
        card.status->setState(visualState);
        QPixmap skill(skillIconForClass(hero.heroClass));
        card.skill->setPixmap(skill.scaled(20, 20, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        card.cooldown->setText(QStringLiteral("CD %1").arg(hero.cooldownMs));
        card.resources->setText(QStringLiteral("P %1 · DMG %2").arg(hero.potions).arg(hero.damage));
    }

    scene_->updateSnapshot(snapshot);
    updateOverlays(snapshot.paused);
    if (++monitorTick_ % 5 == 0) {
        updateMonitor(snapshot);
        updateResources(snapshot);
    }
}

void BattleWidget::updateMonitor(const GameSnapshot& snapshot) {
    for (const auto& thread : snapshot.threads) {
        auto* item = threadTree_->topLevelItem(thread.id);
        if (!item) continue;
        item->setText(1, thread.name);
        item->setText(2, threadGlyph(thread.state) + thread.state);
        item->setText(3, thread.operation);
        item->setText(4, thread.resource);
        item->setText(5, QString::number(thread.waitMs) + QStringLiteral(" ms"));
        item->setText(6, QString::number(thread.operations));
        const QString color = thread.finished ? QStringLiteral("#6A6470")
                            : thread.state.contains(QStringLiteral("Esperando")) ? QStringLiteral("#C6A15B")
                            : thread.state == QStringLiteral("Ejecutando") ? QStringLiteral("#7FC49B")
                                                                          : QStringLiteral("#E8DFC9");
        for (int c = 0; c < item->columnCount(); ++c) item->setForeground(c, QBrush(QColor(color)));
    }
    auto setMetric = [this](int row, const QString& value) {
        if (auto* item = statsTree_->topLevelItem(row)) item->setText(1, value);
    };
    setMetric(0, QString::number(snapshot.stats.totalDamage));
    setMetric(1, QString::number(snapshot.stats.totalHealing));
    setMetric(2, QString::number(snapshot.stats.totalAttacks));
    setMetric(3, QString::number(snapshot.stats.totalPotionsUsed));
    setMetric(4, QString::number(snapshot.stats.totalRewards));
    setMetric(5, QString::number(snapshot.stats.threadsActive));
    setMetric(6, QString::number(snapshot.stats.threadsWaiting));
    setMetric(7, QString::number(snapshot.sync.conflicts));
    auto setSync = [this](int row, const QString& state) {
        if (auto* item = syncTree_->topLevelItem(row)) item->setText(2, state);
    };
    setSync(0, QStringLiteral("%1 adq.").arg(snapshot.sync.lockAcquisitions));
    setSync(1, QStringLiteral("%1 ops.").arg(snapshot.sync.spinOperations));
    setSync(2, QStringLiteral("%1 sec.").arg(snapshot.sync.criticalSections));
    setSync(3, QStringLiteral("%1 ops.").arg(snapshot.sync.spinOperations));
    setSync(4, QStringLiteral("%1 / %2").arg(snapshot.sync.messagesPublished)
                   .arg(snapshot.sync.messagesProcessed));
    setSync(5, snapshot.synchronization ? QStringLiteral("Activo") : QStringLiteral("Demo"));
}

void BattleWidget::updateResources(const GameSnapshot& snapshot) {
    potionBar_->setValues(snapshot.resources.potionsAvailable,
                          std::max(1, snapshot.resources.potionsInitial));
    stationBar_->setValues(snapshot.resources.stationOccupied,
                           std::max(1, snapshot.resources.stationCapacity));
    chestBar_->setValues(snapshot.resources.chestOpen ? snapshot.resources.chestRemaining : 0,
                         std::max(1, snapshot.resources.chestRemaining));

    auto setValue = [this](const QString& key, const QString& value) {
        for (int i = 0; i < resourceTree_->topLevelItemCount(); ++i) {
            auto* item = resourceTree_->topLevelItem(i);
            if (item && item->text(0) == key) {
                item->setText(1, value);
                return;
            }
        }
    };
    setValue(QStringLiteral("Pociones"), QStringLiteral("%1/%2 · bloqueos %3")
                 .arg(snapshot.resources.potionsAvailable).arg(snapshot.resources.potionsInitial)
                 .arg(snapshot.resources.potionsLocked));
    setValue(QStringLiteral("Estación de curación"), QStringLiteral("%1/%2 · esperando %3")
                 .arg(snapshot.resources.stationOccupied).arg(snapshot.resources.stationCapacity)
                 .arg(snapshot.resources.stationWaiting));
    setValue(QStringLiteral("Cofre"), snapshot.resources.chestOpen
                 ? QStringLiteral("ABIERTO · %1 restantes · %3 entregados")
                     .arg(snapshot.resources.chestRemaining).arg(snapshot.resources.rewardsClaimed)
                 : QStringLiteral("Cerrado"));
    setValue(QStringLiteral("Bloqueos adquiridos/liberados"),
             QStringLiteral("%1 / %2").arg(snapshot.sync.lockAcquisitions).arg(snapshot.sync.lockReleases));
    setValue(QStringLiteral("Mensajes publicados/procesados"),
             QStringLiteral("%1 / %2").arg(snapshot.sync.messagesPublished).arg(snapshot.sync.messagesProcessed));
    setValue(QStringLiteral("Secciones críticas"), QString::number(snapshot.sync.criticalSections));
    setValue(QStringLiteral("Conflictos lógicos"), QString::number(snapshot.sync.conflicts));
    setValue(QStringLiteral("Hilos activos/esperando/finalizados"),
             QStringLiteral("%1 / %2 / %3").arg(snapshot.stats.threadsActive)
                 .arg(snapshot.stats.threadsWaiting).arg(snapshot.stats.threadsFinished));
    setValue(QStringLiteral("Daño / curación total"),
             QStringLiteral("%1 / %2").arg(snapshot.stats.totalDamage).arg(snapshot.stats.totalHealing));
    setValue(QStringLiteral("Sincronización"), snapshot.synchronization
                 ? QStringLiteral("Activada") : QStringLiteral("DESACTIVADA (demo)"));
}

void BattleWidget::appendEvents(const QVector<GameEvent>& events) {
    scene_->applyEvents(events, lastSnapshot_);
    const int filter = eventFilterCombo_ ? eventFilterCombo_->currentIndex() : 0;
    for (const auto& event : events) {
        const QString typeName = eventTypeName(event.type);
        bool skip = false;
        switch (filter) {
        case 1: skip = !(event.type == EventType::Attack || event.type == EventType::Special); break;
        case 2: skip = event.type != EventType::Critical; break;
        case 3: skip = !(event.type == EventType::Damage || event.type == EventType::HeroDown); break;
        case 4: skip = !(event.type == EventType::Heal || event.type == EventType::Potion
                         || event.type == EventType::Station); break;
        case 5: skip = event.type != EventType::Phase; break;
        case 6: skip = event.type != EventType::Synchronization; break;
        case 7: skip = event.type != EventType::Conflict; break;
        default: break;
        }
        if (skip) continue;
        QTextCursor cursor = eventLog_->textCursor();
        cursor.movePosition(QTextCursor::End);
        QTextCharFormat format;
        format.setForeground(QColor(eventColor(event.type)));
        cursor.setCharFormat(format);
        cursor.insertText(QStringLiteral("[%1 ms] %2 · %3\n")
                              .arg(event.elapsedMs).arg(typeName, event.text));
        eventLog_->setTextCursor(cursor);
    }
}

void BattleWidget::onPauseClicked() { controller_->togglePause(); }

void BattleWidget::onSpeedChanged(int value) {
    const double speed = value / 100.0;
    speedLabel_->setText(QStringLiteral("×%1").arg(speed, 0, 'f', 2));
    controller_->setSpeed(speed);
}

void BattleWidget::onTogglePanel() {
    const bool visible = !technicalPanel_->isVisible();
    technicalPanel_->setVisible(visible);
    panelButton_->setChecked(visible);
    QSettings settings(QStringLiteral("UNSA"), QStringLiteral("BattleSync"));
    settings.setValue(QStringLiteral("technicalPanelVisible"), visible);
    settings.setValue(QStringLiteral("technicalPanelWidth"), technicalPanel_->width());
    QTimer::singleShot(0, this, [this] { fitArena(); });
}

void BattleWidget::onToggleHelp() {
    if (!helpOverlay_) return;
    const bool show = !helpOverlay_->isVisible();
    helpOverlay_->setVisible(show);
    if (show) helpOverlay_->raise();
}

void BattleWidget::onEventFilterChanged(int) { /* El filtro se aplica al insertar eventos. */ }

void BattleWidget::updateOverlays(bool paused) {
    if (pauseOverlay_) {
        pauseOverlay_->setVisible(paused && !helpOverlay_->isVisible());
        if (pauseOverlay_->isVisible()) pauseOverlay_->raise();
    }
}

void BattleWidget::send(PlayerAction action) { controller_->submit(action); }

bool BattleWidget::isGameKey(int key) const {
    switch (key) {
    case Qt::Key_W:
    case Qt::Key_A:
    case Qt::Key_S:
    case Qt::Key_D:
    case Qt::Key_Space:
    case Qt::Key_Q:
    case Qt::Key_E:
    case Qt::Key_R:
    case Qt::Key_F:
    case Qt::Key_Escape: return true;
    default: return false;
    }
}

void BattleWidget::keyPressEvent(QKeyEvent* event) {
    if (!isGameKey(event->key())) {
        QFrame::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
    case Qt::Key_W: send(PlayerAction::MoveUp); break;
    case Qt::Key_A: send(PlayerAction::MoveLeft); break;
    case Qt::Key_S: send(PlayerAction::MoveDown); break;
    case Qt::Key_D: send(PlayerAction::MoveRight); break;
    case Qt::Key_Space: send(PlayerAction::BasicAttack); break;
    case Qt::Key_Q: send(PlayerAction::Special); break;
    case Qt::Key_E: send(PlayerAction::Interact); break;
    case Qt::Key_R: send(PlayerAction::Potion); break;
    case Qt::Key_F: send(PlayerAction::Defend); break;
    case Qt::Key_Escape: controller_->togglePause(); break;
    default: break;
    }
    event->accept();
    setFocus();
}

bool BattleWidget::eventFilter(QObject* watched, QEvent* event) {
    // Solo la arena redirige las teclas de juego. Los botones, sliders y tablas
    // conservan su navegación y activación normal por teclado.
    if (watched == view_ && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (isGameKey(keyEvent->key())) {
            keyPressEvent(keyEvent);
            return true;
        }
    }
    return QFrame::eventFilter(watched, event);
}

void BattleWidget::showEvent(QShowEvent* event) {
    QFrame::showEvent(event);
    fitArena();
    setFocus();
}

void BattleWidget::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    fitArena();
}

void BattleWidget::fitArena() {
    if (view_) view_->fitArena();
}

void BattleWidget::setVisualEffects(bool enabled) {
    if (scene_) scene_->setVisualEffects(enabled);
}

void BattleWidget::resetForNewBattle() {
    eventLog_->clear();
    rebuildTechnicalModels();
    monitorTick_ = 0;
    if (helpOverlay_) helpOverlay_->hide();
    if (pauseOverlay_) pauseOverlay_->hide();
    setFocus();
}

} // namespace bs

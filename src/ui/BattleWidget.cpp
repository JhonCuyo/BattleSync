#include "BattleWidget.h"
#include "GameScene.h"
#include "SimulationController.h"
#include <QBrush>
#include <QColor>
#include <QEvent>
#include <QFont>
#include <QResizeEvent>
#include <QShowEvent>
#include <QGraphicsView>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPainter>
#include <algorithm>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QTabWidget>
#include <QTextCursor>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace bs {

BattleWidget::BattleWidget(SimulationController* controller, QWidget* parent)
    : QFrame(parent), controller_(controller) {
    buildUi();
    setFocusPolicy(Qt::StrongFocus);
    // Los botones y la vista pueden tomar el foco al pulsarlos; redirigimos
    // sus eventos de teclado para que WASD/Q/E/R/F sigan funcionando siempre.
    for (auto* child : findChildren<QWidget*>()) child->installEventFilter(this);
}

void BattleWidget::buildUi() {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(6);

    auto* top = new QFrame(this);
    top->setObjectName(QStringLiteral("panel"));
    auto* topLayout = new QHBoxLayout(top);
    bossName_ = new QLabel(QStringLiteral("THE ABYSS GUARDIAN"), top);
    bossName_->setObjectName(QStringLiteral("title"));
    bossHealth_ = new QProgressBar(top);
    bossHealth_->setFormat(QStringLiteral("%v / %m HP"));
    bossPhase_ = new QLabel(QStringLiteral("Fase I · Guardian"), top);
    timerLabel_ = new QLabel(QStringLiteral("00:00"), top);
    timerLabel_->setObjectName(QStringLiteral("gold"));

    auto* pauseButton = new QPushButton(QStringLiteral("⏸ Pausa"), top);
    pauseButton_ = pauseButton;
    connect(pauseButton, &QPushButton::clicked, this, &BattleWidget::onPauseClicked);

    auto* stopButton = new QPushButton(QStringLiteral("■ Detener"), top);
    connect(stopButton, &QPushButton::clicked, controller_, &SimulationController::stop);

    speedSlider_ = new QSlider(Qt::Horizontal, top);
    speedSlider_->setRange(25, 400);
    speedSlider_->setValue(100);
    speedSlider_->setFixedWidth(140);
    connect(speedSlider_, &QSlider::valueChanged, this, &BattleWidget::onSpeedChanged);
    speedLabel_ = new QLabel(QStringLiteral("×1.00"), top);

    auto* toggle = new QPushButton(QStringLiteral("◧ Panel técnico"), top);
    connect(toggle, &QPushButton::clicked, this, &BattleWidget::onTogglePanel);

    auto* exitButton = new QPushButton(QStringLiteral("Salir"), top);
    connect(exitButton, &QPushButton::clicked, this, &BattleWidget::exitRequested);

    topLayout->addWidget(bossName_);
    topLayout->addWidget(bossHealth_, 1);
    topLayout->addWidget(bossPhase_);
    topLayout->addWidget(timerLabel_);
    topLayout->addWidget(pauseButton);
    topLayout->addWidget(stopButton);
    topLayout->addWidget(new QLabel(QStringLiteral("Velocidad"), top));
    topLayout->addWidget(speedSlider_);
    topLayout->addWidget(speedLabel_);
    topLayout->addWidget(toggle);
    topLayout->addWidget(exitButton);
    root->addWidget(top);

    auto* centerLayout = new QHBoxLayout();
    scene_ = new GameScene(this);
    view_ = new QGraphicsView(scene_, this);
    view_->setRenderHint(QPainter::Antialiasing, true);
    view_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view_->setMinimumHeight(340);
    centerLayout->addWidget(view_, 1);

    technicalPanel_ = new QFrame(this);
    technicalPanel_->setObjectName(QStringLiteral("panel"));
    technicalPanel_->setMinimumWidth(300);
    auto* techLayout = new QVBoxLayout(technicalPanel_);

    auto* tabs = new QTabWidget(technicalPanel_);
    threadTree_ = new QTreeWidget(tabs);
    threadTree_->setColumnCount(7);
    threadTree_->setHeaderLabels({QStringLiteral("Id"), QStringLiteral("Nombre"),
                                  QStringLiteral("Estado"), QStringLiteral("Operación"),
                                  QStringLiteral("Recurso"), QStringLiteral("Espera"),
                                  QStringLiteral("Ops")});
    threadTree_->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    threadTree_->setRootIsDecorated(false);
    for (int id = 0; id < 6; ++id) {
        threadTree_->addTopLevelItem(new QTreeWidgetItem({QString::number(id)}));
    }

    resourceTree_ = new QTreeWidget(tabs);
    resourceTree_->setColumnCount(2);
    resourceTree_->setHeaderLabels({QStringLiteral("Recurso"), QStringLiteral("Estado")});
    resourceTree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    resourceTree_->setRootIsDecorated(false);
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

    eventLog_ = new QPlainTextEdit(tabs);
    eventLog_->setReadOnly(true);
    eventLog_->setMaximumBlockCount(300);

    tabs->addTab(threadTree_, QStringLiteral("Hilos"));
    tabs->addTab(resourceTree_, QStringLiteral("Recursos"));
    tabs->addTab(eventLog_, QStringLiteral("Eventos"));
    techLayout->addWidget(tabs);
    centerLayout->addWidget(technicalPanel_);
    root->addLayout(centerLayout, 1);

    auto* bottom = new QFrame(this);
    bottom->setObjectName(QStringLiteral("panel"));
    auto* cardLayout = new QHBoxLayout(bottom);
    cardLayout->setContentsMargins(6, 4, 6, 4);
    for (int i = 0; i < 5; ++i) {
        auto* card = new QFrame(bottom);
        card->setObjectName(QStringLiteral("panel"));
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(5, 4, 5, 4);
        layout->setSpacing(2);
        HeroCard c;
        c.icon = new QLabel(card);
        c.icon->setAlignment(Qt::AlignCenter);
        c.icon->setFixedHeight(38);
        c.name = new QLabel(QStringLiteral("Héroe"), card);
        c.name->setObjectName(QStringLiteral("gold"));
        c.health = new QProgressBar(card);
        c.health->setObjectName(QStringLiteral("heal"));
        c.health->setFixedHeight(15);
        c.state = new QLabel(QStringLiteral("Inactivo"), card);
        c.state->setObjectName(QStringLiteral("hint"));
        c.info = new QLabel(QString(), card);
        c.info->setObjectName(QStringLiteral("hint"));
        c.info->setWordWrap(true);
        layout->addWidget(c.icon);
        layout->addWidget(c.name);
        layout->addWidget(c.health);
        layout->addWidget(c.state);
        layout->addWidget(c.info);
        cardLayout->addWidget(card, 1);
        cards_.push_back(c);
    }
    root->addWidget(bottom);

    statusLabel_ = new QLabel(
        QStringLiteral("WASD mover · Espacio atacar · Q habilidad · E estación · R poción · F defender · Esc pausa"),
        this);
    statusLabel_->setObjectName(QStringLiteral("hint"));
    root->addWidget(statusLabel_);
}

void BattleWidget::updateSnapshot(const GameSnapshot& snapshot) {
    lastSnapshot_ = snapshot;
    bossHealth_->setRange(0, std::max(1, snapshot.boss.maxHp));
    bossHealth_->setValue(snapshot.boss.hp);
    bossPhase_->setText(bossPhaseName(snapshot.boss.phase));
    const int seconds = snapshot.elapsedMs / 1000;
    timerLabel_->setText(QStringLiteral("%1:%2")
                             .arg(seconds / 60, 2, 10, QChar('0'))
                             .arg(seconds % 60, 2, 10, QChar('0')));
    pauseButton_->setText(snapshot.paused ? QStringLiteral("▶ Reanudar")
                                          : QStringLiteral("⏸ Pausa"));
    speedLabel_->setText(QStringLiteral("×%1").arg(snapshot.speed, 0, 'f', 2));

    for (int i = 0; i < cards_.size() && static_cast<std::size_t>(i) < snapshot.heroes.size(); ++i) {
        const auto& hero = snapshot.heroes[i];
        auto& card = cards_[i];
        card.icon->setPixmap(QPixmap(iconForClass(hero.heroClass))
                                 .scaled(34, 38, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        card.name->setText(hero.name + (hero.manualControlled ? QStringLiteral(" (TÚ)") : QString()));
        card.health->setRange(0, hero.maxHp);
        card.health->setValue(hero.hp);
        card.state->setText(heroStateName(hero.state));
        card.info->setText(QStringLiteral("Daño %1 · CD %2 ms · pociones %3")
                               .arg(hero.damage).arg(hero.cooldownMs).arg(hero.potions));
        const bool dead = hero.hp <= 0;
        card.icon->setStyleSheet(dead ? QStringLiteral("opacity: 0.25;")
                                      : QStringLiteral("opacity: 1.0;"));
    }

    scene_->updateSnapshot(snapshot);
    if (++monitorTick_ % 5 == 0) {
        updateMonitor(snapshot);
        updateResources(snapshot);
    }
    if (snapshot.paused) statusLabel_->setText(QStringLiteral("PAUSA ACTIVA · pulsa Esc o el botón para reanudar"));
    else if (snapshot.outcome == Outcome::Victory) statusLabel_->setText(QStringLiteral("¡VICTORIA!"));
    else if (snapshot.outcome == Outcome::Defeat) statusLabel_->setText(QStringLiteral("DERROTA · todos los héroes cayeron"));
}

void BattleWidget::updateMonitor(const GameSnapshot& snapshot) {
    for (const auto& thread : snapshot.threads) {
        // Las filas se crean una sola vez: se actualizan, no se reconstruyen.
        auto* item = threadTree_->topLevelItem(thread.id);
        if (!item) continue;
        item->setText(1, thread.name);
        item->setText(2, thread.state);
        item->setText(3, thread.operation);
        item->setText(4, thread.resource);
        item->setText(5, QString::number(thread.waitMs) + QStringLiteral(" ms"));
        item->setText(6, QString::number(thread.operations));
        const QString color = thread.finished ? QStringLiteral("#6f626b")
                            : thread.state.contains(QStringLiteral("Esperando"))
                                ? QStringLiteral("#e6c675")
                            : thread.state == QStringLiteral("Ejecutando") ? QStringLiteral("#8fd6a2")
                                                                          : QStringLiteral("#d9cdbd");
        for (int c = 0; c < item->columnCount(); ++c) item->setForeground(c, QBrush(QColor(color)));
    }
}

void BattleWidget::updateResources(const GameSnapshot& snapshot) {
    auto setValue = [this](const QString& key, const QString& value) {
        for (int i = 0; i < resourceTree_->topLevelItemCount(); ++i) {
            auto* item = resourceTree_->topLevelItem(i);
            if (item && item->text(0) == key) {
                item->setText(1, value);
                return;
            }
        }
    };
    setValue(QStringLiteral("Pociones"), QStringLiteral("%1/%2 (bloqueos %3)")
                 .arg(snapshot.resources.potionsAvailable).arg(snapshot.resources.potionsInitial)
                 .arg(snapshot.resources.potionsLocked));
    setValue(QStringLiteral("Estación de curación"), QStringLiteral("%1/%2 ocupadas · %3 esperando · bloqueos %4")
                 .arg(snapshot.resources.stationOccupied).arg(snapshot.resources.stationCapacity)
                 .arg(snapshot.resources.stationWaiting).arg(snapshot.resources.stationLocked));
    setValue(QStringLiteral("Cofre"), snapshot.resources.chestOpen
                 ? QStringLiteral("ABIERTO · %1 objetos · %2 entregados · bloqueos %3")
                     .arg(snapshot.resources.chestRemaining).arg(snapshot.resources.rewardsClaimed)
                     .arg(snapshot.resources.chestLocked)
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
    for (const auto& event : events) {
        QString color = QStringLiteral("#d9cdbd");
        switch (event.type) {
        case EventType::Critical:
        case EventType::Special:
        case EventType::Phase: color = QStringLiteral("#e6c675"); break;
        case EventType::Damage:
        case EventType::HeroDown: color = QStringLiteral("#ff7a7a"); break;
        case EventType::Heal:
        case EventType::Potion:
        case EventType::Station: color = QStringLiteral("#8fd6a2"); break;
        case EventType::Conflict:
        case EventType::Telegraph: color = QStringLiteral("#ff5b63"); break;
        case EventType::Hint:
        case EventType::Replenish: color = QStringLiteral("#e6c675"); break;
        default: break;
        }
        QTextCursor cursor = eventLog_->textCursor();
        cursor.movePosition(QTextCursor::End);
        QTextCharFormat format;
        format.setForeground(QColor(color));
        cursor.setCharFormat(format);
        cursor.insertText(QStringLiteral("[%1 ms] %2 · %3\n")
                              .arg(event.elapsedMs).arg(eventTypeName(event.type), event.text));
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
    technicalPanel_->setVisible(!technicalPanel_->isVisible());
}

void BattleWidget::send(PlayerAction action) {
    controller_->submit(action);
}

void BattleWidget::keyPressEvent(QKeyEvent* event) {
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
    default: QFrame::keyPressEvent(event); return;
    }
    event->accept();
}

bool BattleWidget::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::KeyPress) {
        keyPressEvent(static_cast<QKeyEvent*>(event));
        return true;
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
    if (view_ && scene_) view_->fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
}

void BattleWidget::setVisualEffects(bool enabled) {
    if (scene_) scene_->setVisualEffects(enabled);
}

void BattleWidget::resetForNewBattle() {
    eventLog_->clear();
    threadTree_->clear();
    resourceTree_->clear();
    monitorTick_ = 0;
    setFocus();
}

} // namespace bs

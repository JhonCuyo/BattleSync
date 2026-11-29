#include "ResultsWidget.h"

#include "Theme.h"
#include "components/GameWidgets.h"

#include <QAbstractItemView>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <utility>

namespace bs {
namespace {

void clearLayout(QLayout* layout) {
    if (!layout) return;
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->setParent(nullptr);
            delete widget;
        } else if (QLayout* child = item->layout()) {
            clearLayout(child);
            delete child;
        }
        delete item;
    }
}

QString formatDuration(int elapsedMs) {
    const int seconds = qMax(0, elapsedMs) / 1000;
    return QStringLiteral("%1:%2")
        .arg(seconds / 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0'));
}

ui::StatCard* addCard(QGridLayout* grid, int row, int column, const QString& label,
                      const QString& value, const char* accent) {
    auto* card = new ui::StatCard(label, value, QString::fromLatin1(accent));
    grid->addWidget(card, row, column);
    return card;
}

QTableWidget* makeHeroTable(QWidget* parent, const QVector<CharacterRecord>& heroes) {
    auto* table = new QTableWidget(parent);
    table->setColumnCount(9);
    table->setHorizontalHeaderLabels({QStringLiteral("Personaje"), QStringLiteral("Clase"),
                                      QStringLiteral("Vida"), QStringLiteral("Daño"),
                                      QStringLiteral("Recibido"), QStringLiteral("Curación"),
                                      QStringLiteral("Ataques"), QStringLiteral("Especiales"),
                                      QStringLiteral("Pociones")});
    table->setRowCount(heroes.size());
    table->verticalHeader()->setVisible(false);
    table->setAlternatingRowColors(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int i = 0; i < heroes.size(); ++i) {
        const auto& hero = heroes.at(i);
        const QStringList values = {
            hero.name, hero.heroClass,
            QStringLiteral("%1/%2").arg(hero.hp).arg(hero.maxHp),
            QString::number(hero.damageDealt), QString::number(hero.damageTaken),
            QString::number(hero.healing), QString::number(hero.attacks),
            QString::number(hero.specials), QString::number(hero.potionsUsed)
        };
        for (int column = 0; column < values.size(); ++column) {
            auto* item = new QTableWidgetItem(values.at(column));
            item->setTextAlignment(Qt::Alignment(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap));
            table->setItem(i, column, item);
        }
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    return table;
}

} // namespace

ResultsWidget::ResultsWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("pageResults"));
    buildUi();
}

void ResultsWidget::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 14, 20, 14);
    root->setSpacing(10);

    auto* header = new ui::SectionHeader(
        QStringLiteral("INFORME DE BATALLA"),
        QStringLiteral("Resultado y métricas registradas por el motor al finalizar la partida."),
        this);
    root->addWidget(header);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("resultsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    auto* content = new QFrame(scroll);
    content->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Banner de resultado -------------------------------------------------
    auto* banner = new QFrame(content);
    banner->setObjectName(QStringLiteral("panel"));
    auto* bannerLayout = new QVBoxLayout(banner);
    bannerLayout->setContentsMargins(18, 14, 18, 16);
    bannerLayout->setSpacing(6);
    auto* accent = new QFrame(banner);
    accent->setObjectName(QStringLiteral("accentGold"));
    accent->setFixedHeight(2);
    bannerLayout->addWidget(accent);

    bannerTitle_ = new QLabel(QStringLiteral("SIN RESULTADO"), banner);
    bannerTitle_->setObjectName(QStringLiteral("hint"));
    bannerTitle_->setFont(theme::displayFont(30));
    bannerTitle_->setAlignment(Qt::AlignCenter);
    bannerLayout->addWidget(bannerTitle_);

    bannerSubtitle_ = new QLabel(
        QStringLiteral("Los datos aparecerán al finalizar una batalla."), banner);
    bannerSubtitle_->setObjectName(QStringLiteral("hint"));
    bannerSubtitle_->setAlignment(Qt::AlignCenter);
    bannerSubtitle_->setWordWrap(true);
    bannerLayout->addWidget(bannerSubtitle_);

    auto* indicators = new QHBoxLayout();
    indicators->setSpacing(18);
    outcomeStatus_ = new ui::StatusIndicator(QStringLiteral("Sin datos"),
                                             ui::StatusIndicator::State::Idle, banner);
    syncStatus_ = new ui::StatusIndicator(QString(), ui::StatusIndicator::State::Idle, banner);
    syncStatus_->setVisible(false);
    indicators->addStretch(1);
    indicators->addWidget(outcomeStatus_);
    indicators->addWidget(syncStatus_);
    indicators->addStretch(1);
    bannerLayout->addLayout(indicators);
    layout->addWidget(banner);

    // Métricas ------------------------------------------------------------
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("MÉTRICAS DE LA PARTIDA"),
        QStringLiteral("Totales globales calculados durante la simulación."), content));
    metricsGrid_ = new QGridLayout();
    metricsGrid_->setSpacing(8);
    layout->addLayout(metricsGrid_);

    // Recursos y sincronización -------------------------------------------
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("RECURSOS COMPARTIDOS"),
        QStringLiteral("Estado de pociones, estación y cofre al terminar la batalla."), content));
    resourcesGrid_ = new QGridLayout();
    resourcesGrid_->setSpacing(8);
    layout->addLayout(resourcesGrid_);

    // Equipo --------------------------------------------------------------
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("EQUIPO"),
        QStringLiteral("Registro individual de cada personaje participante."), content));
    teamGrid_ = new QGridLayout();
    teamGrid_->setSpacing(8);
    layout->addLayout(teamGrid_);

    // Hilos ---------------------------------------------------------------
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("HILOS DE EJECUCIÓN"),
        QStringLiteral("Actividad de los hilos registrada por el motor durante la partida."), content));
    threadTable_ = new QTableWidget(content);
    threadTable_->setColumnCount(8);
    threadTable_->setHorizontalHeaderLabels({QStringLiteral("Hilo"), QStringLiteral("Nombre"),
                                             QStringLiteral("Estado"), QStringLiteral("Operación"),
                                             QStringLiteral("Recurso"), QStringLiteral("Espera (ms)"),
                                             QStringLiteral("Operaciones"), QStringLiteral("Finalizado")});
    threadTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    threadTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    threadTable_->setAlternatingRowColors(true);
    threadTable_->verticalHeader()->setVisible(false);
    threadTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    threadTable_->horizontalHeader()->setStretchLastSection(true);
    threadTable_->setMinimumHeight(140);
    threadTable_->setVisible(false);
    layout->addWidget(threadTable_);
    threadHint_ = new QLabel(QStringLiteral("Aún no hay resultados de batalla."), content);
    threadHint_->setObjectName(QStringLiteral("hint"));
    threadHint_->setWordWrap(true);
    layout->addWidget(threadHint_);

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // Acciones ------------------------------------------------------------
    auto* actions = new QHBoxLayout();
    actions->setSpacing(8);
    detailsButton_ = new ui::GameButton(QStringLiteral("DETALLES"),
                                        ui::GameButton::Role::Secondary,
                                        QString(), this);
    auto* history = new ui::GameButton(QStringLiteral("HISTORIAL"),
                                       ui::GameButton::Role::Navigation, QString(), this);
    auto* replay = new ui::GameButton(QStringLiteral("VOLVER A JUGAR"),
                                      ui::GameButton::Role::Primary, QString(), this);
    auto* menu = new ui::GameButton(QStringLiteral("VOLVER AL MENÚ"),
                                    ui::GameButton::Role::Ghost, QString(), this);
    replay->setMinimumHeight(42);
    detailsButton_->setToolTip(QStringLiteral("Muestra las estadísticas completas por personaje."));
    history->setToolTip(QStringLiteral("Consulta las partidas guardadas en el historial."));
    replay->setToolTip(QStringLiteral("Inicia una nueva batalla con la misma configuración."));
    menu->setToolTip(QStringLiteral("Regresa al menú principal."));
    connect(detailsButton_, &QPushButton::clicked, this, &ResultsWidget::showDetails);
    connect(history, &QPushButton::clicked, this, &ResultsWidget::showHistory);
    connect(replay, &QPushButton::clicked, this, &ResultsWidget::replayRequested);
    connect(menu, &QPushButton::clicked, this, &ResultsWidget::menuRequested);
    actions->addWidget(detailsButton_);
    actions->addWidget(history);
    actions->addStretch(1);
    actions->addWidget(menu);
    actions->addWidget(replay);
    root->addLayout(actions);
}

void ResultsWidget::setResult(const GameSnapshot& snapshot,
                              const QVector<CharacterRecord>& characters) {
    lastSnapshot_ = snapshot;
    lastCharacters_ = characters;
    updateBanner(snapshot);
    populateMetrics(snapshot);
    populateResources(snapshot);
    populateTeam(snapshot, characters);
    populateThreads(snapshot);
}

void ResultsWidget::updateBanner(const GameSnapshot& snapshot) {
    QString title;
    const char* objectName = "hint";
    ui::StatusIndicator::State state = ui::StatusIndicator::State::Idle;
    switch (snapshot.outcome) {
    case Outcome::Victory:
        title = QStringLiteral("¡VICTORIA!");
        objectName = "victory";
        state = ui::StatusIndicator::State::Success;
        break;
    case Outcome::Defeat:
        title = QStringLiteral("DERROTA");
        objectName = "danger";
        state = ui::StatusIndicator::State::Danger;
        break;
    case Outcome::Cancelled:
        title = QStringLiteral("PARTIDA CANCELADA");
        objectName = "hint";
        state = ui::StatusIndicator::State::Disabled;
        break;
    case Outcome::Ongoing:
        title = QStringLiteral("PARTIDA EN CURSO");
        objectName = "gold";
        state = ui::StatusIndicator::State::Waiting;
        break;
    }
    bannerTitle_->setText(title);
    bannerTitle_->setObjectName(QString::fromLatin1(objectName));
    bannerTitle_->style()->unpolish(bannerTitle_);
    bannerTitle_->style()->polish(bannerTitle_);
    bannerTitle_->update();
    outcomeStatus_->setText(outcomeName(snapshot.outcome));
    outcomeStatus_->setState(state);

    QString subtitle = QStringLiteral("%1 · %2 · Semilla %3 · Duración %4")
                           .arg(snapshot.mode == GameMode::Manual
                                    ? QStringLiteral("Manual") : QStringLiteral("Automático"))
                           .arg(snapshot.difficultyName)
                           .arg(snapshot.seed)
                           .arg(formatDuration(snapshot.elapsedMs));
    if (snapshot.outcome == Outcome::Cancelled) {
        subtitle.append(QStringLiteral(" · No guardada en el historial"));
    }
    bannerSubtitle_->setText(subtitle);

    syncStatus_->setVisible(true);
    syncStatus_->setText(snapshot.synchronization
                             ? QStringLiteral("Sincronización activada")
                             : QStringLiteral("Sincronización desactivada (demostración)"));
    syncStatus_->setState(snapshot.synchronization
                              ? ui::StatusIndicator::State::Active
                              : ui::StatusIndicator::State::Disabled);
}

void ResultsWidget::populateMetrics(const GameSnapshot& snapshot) {
    clearLayout(metricsGrid_);
    const QString heroes = snapshot.heroes.empty()
        ? QString::number(snapshot.stats.heroesAlive)
        : QStringLiteral("%1/%2").arg(snapshot.stats.heroesAlive)
                                 .arg(static_cast<int>(snapshot.heroes.size()));
    int index = 0;
    const auto put = [this, &index](const QString& label, const QString& value,
                                    const char* accent) {
        addCard(metricsGrid_, index / 4, index % 4, label, value, accent);
        ++index;
    };
    put(QStringLiteral("Duración"), formatDuration(snapshot.elapsedMs), theme::color::Gold);
    put(QStringLiteral("Héroes vivos"), heroes, theme::color::Vital);
    put(QStringLiteral("Daño total"), QString::number(snapshot.stats.totalDamage), theme::color::Blood);
    put(QStringLiteral("Curación total"), QString::number(snapshot.stats.totalHealing), theme::color::Vital);
    put(QStringLiteral("Ataques"), QString::number(snapshot.stats.totalAttacks), theme::color::Gold);
    put(QStringLiteral("Pociones usadas"), QString::number(snapshot.stats.totalPotionsUsed), theme::color::Arcane);
    put(QStringLiteral("Objetos obtenidos"), QString::number(snapshot.stats.totalRewards), theme::color::Gold);
    put(QStringLiteral("Conflictos lógicos"), QString::number(snapshot.sync.conflicts), theme::color::Blood);
}

void ResultsWidget::populateResources(const GameSnapshot& snapshot) {
    clearLayout(resourcesGrid_);
    const auto& resources = snapshot.resources;
    int index = 0;
    const auto put = [this, &index](const QString& label, const QString& value,
                                    const char* accent) {
        addCard(resourcesGrid_, index / 3, index % 3, label, value, accent);
        ++index;
    };
    put(QStringLiteral("Pociones"),
        QStringLiteral("%1/%2").arg(resources.potionsAvailable).arg(resources.potionsInitial),
        theme::color::Vital);
    put(QStringLiteral("Estación"),
        QStringLiteral("%1/%2").arg(resources.stationOccupied).arg(resources.stationCapacity),
        theme::color::Arcane);
    put(QStringLiteral("Esperando estación"), QString::number(resources.stationWaiting),
        theme::color::Gold);
    put(QStringLiteral("Cofre"), resources.chestOpen
        ? QStringLiteral("Abierto · %1 restantes").arg(resources.chestRemaining)
        : QStringLiteral("Cerrado"),
        theme::color::Gold);
    put(QStringLiteral("Recompensas"), QString::number(resources.rewardsClaimed),
        theme::color::Gold);
    const unsigned long long locks = resources.potionsLocked + resources.stationLocked
                                   + resources.chestLocked;
    put(QStringLiteral("Recursos bloqueados"), QString::number(locks), theme::color::Blood);
}

void ResultsWidget::populateTeam(const GameSnapshot& snapshot,
                                 const QVector<CharacterRecord>& characters) {
    clearLayout(teamGrid_);
    const QVector<CharacterRecord> heroes = effectiveCharacters(snapshot, characters);
    if (heroes.isEmpty()) {
        auto* hint = new QLabel(
            QStringLiteral("No hay registro de personajes para esta partida."));
        hint->setObjectName(QStringLiteral("hint"));
        hint->setWordWrap(true);
        teamGrid_->addWidget(hint, 0, 0, 1, 3);
        return;
    }
    for (int i = 0; i < heroes.size(); ++i) {
        const auto& hero = heroes.at(i);
        auto* card = new QFrame();
        card->setObjectName(QStringLiteral("panelSub"));
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(10, 8, 10, 8);
        layout->setSpacing(4);

        auto* name = new QLabel(hero.name, card);
        name->setObjectName(QStringLiteral("gold"));
        name->setFont(theme::displayFont(12));
        auto* className = new QLabel(hero.heroClass, card);
        className->setObjectName(QStringLiteral("hint"));
        auto* health = new ui::HealthBar(ui::HealthBar::Role::Hero, card);
        health->setValues(hero.hp, hero.maxHp);
        auto* stats = new QLabel(
            QStringLiteral("Daño %1 · Curación %2 · Ataques %3")
                .arg(hero.damageDealt).arg(hero.healing).arg(hero.attacks), card);
        stats->setObjectName(QStringLiteral("hint"));
        stats->setWordWrap(true);
        auto* inventory = new QLabel(hero.inventory.isEmpty()
                                         ? QStringLiteral("Sin objetos registrados")
                                         : QStringLiteral("Objetos: %1").arg(hero.inventory), card);
        inventory->setObjectName(QStringLiteral("hint"));
        inventory->setWordWrap(true);

        layout->addWidget(name);
        layout->addWidget(className);
        layout->addWidget(health);
        layout->addWidget(stats);
        layout->addWidget(inventory);
        teamGrid_->addWidget(card, i / 3, i % 3);
    }
}

void ResultsWidget::populateThreads(const GameSnapshot& snapshot) {
    threadTable_->setSortingEnabled(false);
    threadTable_->setRowCount(0);
    for (const auto& thread : snapshot.threads) {
        const int row = threadTable_->rowCount();
        threadTable_->insertRow(row);
        const QStringList values = {
            QString::number(thread.id), thread.name, thread.state, thread.operation,
            thread.resource, QString::number(thread.waitMs),
            QString::number(thread.operations), thread.finished
                ? QStringLiteral("Sí") : QStringLiteral("No")
        };
        for (int column = 0; column < values.size(); ++column) {
            auto* item = new QTableWidgetItem(values.at(column));
            item->setTextAlignment(Qt::Alignment(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap));
            threadTable_->setItem(row, column, item);
        }
    }
    threadTable_->setSortingEnabled(true);
    const bool empty = snapshot.threads.empty();
    threadTable_->setVisible(!empty);
    threadHint_->setText(empty ? QStringLiteral("El motor no registró hilos en esta partida.")
                               : QString());
    threadHint_->setVisible(empty);
}

QVector<CharacterRecord> ResultsWidget::effectiveCharacters(
    const GameSnapshot& snapshot, const QVector<CharacterRecord>& characters) {
    if (!characters.isEmpty()) return characters;
    QVector<CharacterRecord> records;
    for (const auto& hero : snapshot.heroes) {
        CharacterRecord record;
        record.name = hero.name;
        record.heroClass = heroClassName(hero.heroClass);
        record.hp = hero.hp;
        record.maxHp = hero.maxHp;
        record.damageDealt = hero.damageDealt;
        record.damageTaken = hero.damageTaken;
        record.healing = hero.healingDone;
        record.attacks = hero.attacks;
        record.specials = hero.specials;
        record.potionsUsed = hero.potionsUsed;
        record.rewards = hero.rewards;
        QStringList items;
        for (int id : hero.inventory) items << QString::number(id);
        record.inventory = items.join(u',');
        records.push_back(std::move(record));
    }
    return records;
}

void ResultsWidget::showDetails() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Detalle de la partida"));
    dialog.resize(920, 460);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("DETALLE POR PERSONAJE"),
        QStringLiteral("Valores reales registrados al finalizar la batalla."), &dialog));
    layout->addWidget(makeHeroTable(&dialog, lastCharacters_));

    QStringList parts;
    for (const auto& hero : lastCharacters_) {
        parts << QStringLiteral("%1 [%2]").arg(hero.name, hero.inventory.isEmpty()
                                                     ? QStringLiteral("vacío") : hero.inventory);
    }
    auto* inventory = new QLabel(parts.isEmpty()
                                     ? QStringLiteral("Inventarios: sin registros.")
                                     : QStringLiteral("Inventarios: ") + parts.join(QStringLiteral(" · ")),
                                 &dialog);
    inventory->setObjectName(QStringLiteral("hint"));
    inventory->setWordWrap(true);
    layout->addWidget(inventory);

    auto* close = new ui::GameButton(QStringLiteral("CERRAR"),
                                     ui::GameButton::Role::Secondary, QString(), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

void ResultsWidget::showHistory() {
    CsvRepository repository;
    QVector<MatchRecord> matches = repository.loadMatches();
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Historial de partidas"));
    dialog.resize(840, 420);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("HISTORIAL"),
        QStringLiteral("Partidas finalizadas guardadas por BattleSync."), &dialog));

    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(6);
    table->setHorizontalHeaderLabels({QStringLiteral("Fecha"), QStringLiteral("Resultado"),
                                      QStringLiteral("Modo"), QStringLiteral("Dificultad"),
                                      QStringLiteral("Duración"), QStringLiteral("Daño")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    // Las partidas se appendean en orden cronológico: mostramos primero las recientes.
    const int total = static_cast<int>(matches.size());
    const int first = qMax(0, total - 25);
    table->setRowCount(total - first);
    for (int row = first; row < total; ++row) {
        const auto& match = matches.at(row);
        const int target = total - 1 - row;
        const QStringList values = {
            match.date, match.outcome, match.mode, match.difficulty,
            QStringLiteral("%1 s").arg(match.durationMs / 1000.0, 0, 'f', 1),
            QString::number(match.totalDamage)
        };
        for (int column = 0; column < values.size(); ++column) {
            table->setItem(target, column, new QTableWidgetItem(values.at(column)));
        }
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table, 1);

    auto* hint = new QLabel(QStringLiteral("Datos: ") + repository.matchesPath(), &dialog);
    hint->setObjectName(QStringLiteral("hint"));
    layout->addWidget(hint);

    auto* close = new ui::GameButton(QStringLiteral("CERRAR"),
                                     ui::GameButton::Role::Ghost, QString(), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

} // namespace bs

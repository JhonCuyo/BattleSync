#include "HistoryWidget.h"

#include "Theme.h"
#include "components/GameWidgets.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace bs {

HistoryWidget::HistoryWidget(CsvRepository& repository, QWidget* parent)
    : QFrame(parent), repository_(repository) {
    setObjectName(QStringLiteral("pageHistory"));
    buildUi();
    refresh();
}

void HistoryWidget::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(10);

    root->addWidget(new ui::SectionHeader(
        QStringLiteral("HISTORIAL DE PARTIDAS"),
        QStringLiteral("Registros reales de partidas finalizadas guardadas por la aplicación."),
        this));

    // Filtros -------------------------------------------------------------
    auto* filters = new QFrame(this);
    filters->setObjectName(QStringLiteral("panel"));
    auto* filterLayout = new QGridLayout(filters);
    filterLayout->setContentsMargins(12, 10, 12, 10);
    filterLayout->setSpacing(8);

    dateFilter_ = new QLineEdit(filters);
    dateFilter_->setPlaceholderText(QStringLiteral("Fecha YYYY-MM-DD"));
    dateFilter_->setToolTip(QStringLiteral("Filtra por cualquier fragmento de la fecha ISO."));
    dateFilter_->setMinimumWidth(170);
    modeFilter_ = new QComboBox(filters);
    modeFilter_->addItems({QStringLiteral("Todos los modos"), QStringLiteral("Automático"),
                           QStringLiteral("Manual")});
    modeFilter_->setToolTip(QStringLiteral("Modo de control de la partida."));
    outcomeFilter_ = new QComboBox(filters);
    outcomeFilter_->addItems({QStringLiteral("Todos los resultados"), QStringLiteral("Victoria"),
                              QStringLiteral("Derrota")});
    outcomeFilter_->setToolTip(QStringLiteral("Desenlace registrado en el CSV."));
    syncOnly_ = new QCheckBox(QStringLiteral("Solo sincronizadas"), filters);
    syncOnly_->setToolTip(QStringLiteral("Muestra únicamente partidas con sincronización activada."));

    auto* clear = new ui::GameButton(QStringLiteral("LIMPIAR FILTROS"),
                                     ui::GameButton::Role::Ghost, QString(), filters);
    auto* refreshButton = new ui::GameButton(QStringLiteral("ACTUALIZAR"),
                                             ui::GameButton::Role::Secondary, QString(), filters);
    clear->setToolTip(QStringLiteral("Restablece todos los filtros."));
    refreshButton->setToolTip(QStringLiteral("Vuelve a leer el archivo de partidas."));

    filterLayout->addWidget(new QLabel(QStringLiteral("Buscar"), filters), 0, 0);
    filterLayout->addWidget(dateFilter_, 0, 1);
    filterLayout->addWidget(new QLabel(QStringLiteral("Modo"), filters), 0, 2);
    filterLayout->addWidget(modeFilter_, 0, 3);
    filterLayout->addWidget(new QLabel(QStringLiteral("Resultado"), filters), 0, 4);
    filterLayout->addWidget(outcomeFilter_, 0, 5);
    filterLayout->addWidget(syncOnly_, 1, 1);
    filterLayout->addItem(new QSpacerItem(20, 10, QSizePolicy::Expanding, QSizePolicy::Minimum), 1, 2);
    filterLayout->addWidget(clear, 1, 4);
    filterLayout->addWidget(refreshButton, 1, 5);
    root->addWidget(filters);

    connect(refreshButton, &QPushButton::clicked, this, &HistoryWidget::refresh);
    connect(clear, &QPushButton::clicked, this, &HistoryWidget::clearFilters);
    connect(dateFilter_, &QLineEdit::textChanged, this, &HistoryWidget::applyFilters);
    connect(modeFilter_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &HistoryWidget::applyFilters);
    connect(outcomeFilter_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &HistoryWidget::applyFilters);
    connect(syncOnly_, &QCheckBox::toggled, this, &HistoryWidget::applyFilters);

    // Tabla ---------------------------------------------------------------
    auto* tablePanel = new QFrame(this);
    tablePanel->setObjectName(QStringLiteral("panel"));
    auto* tableLayout = new QVBoxLayout(tablePanel);
    tableLayout->setContentsMargins(10, 8, 10, 8);
    tableLayout->setSpacing(6);

    table_ = new QTableWidget(tablePanel);
    table_->setColumnCount(11);
    table_->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Fecha"),
                                       QStringLiteral("Modo"), QStringLiteral("Sincronización"),
                                       QStringLiteral("Dificultad"), QStringLiteral("Duración"),
                                       QStringLiteral("Resultado"), QStringLiteral("Vivos"),
                                       QStringLiteral("Daño"), QStringLiteral("Curación"),
                                       QStringLiteral("Conflictos")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setMinimumSectionSize(64);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setMinimumHeight(180);
    tableLayout->addWidget(table_, 1);

    emptyState_ = new QFrame(tablePanel);
    emptyState_->setObjectName(QStringLiteral("panelSub"));
    emptyState_->setVisible(false);
    auto* emptyLayout = new QVBoxLayout(emptyState_);
    emptyLayout->setContentsMargins(16, 12, 16, 12);
    auto* emptyStatus = new ui::StatusIndicator(
        QStringLiteral("Sin filas para mostrar"), ui::StatusIndicator::State::Idle, emptyState_);
    emptyHint_ = new QLabel(emptyState_);
    emptyHint_->setObjectName(QStringLiteral("hint"));
    emptyHint_->setWordWrap(true);
    emptyHint_->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyStatus, 0, Qt::AlignCenter);
    emptyLayout->addWidget(emptyHint_, 0, Qt::AlignCenter);
    tableLayout->addWidget(emptyState_);
    root->addWidget(tablePanel, 1);

    // Estado y acciones ---------------------------------------------------
    auto* bottom = new QHBoxLayout();
    bottom->setSpacing(8);
    status_ = new ui::StatusIndicator(QStringLiteral("Listo"),
                                      ui::StatusIndicator::State::Idle, this);
    countLabel_ = new QLabel(this);
    countLabel_->setObjectName(QStringLiteral("hint"));
    auto* details = new ui::GameButton(QStringLiteral("VER RESULTADO"),
                                       ui::GameButton::Role::Secondary, QString(), this);
    auto* compare = new ui::GameButton(QStringLiteral("COMPARAR 2 PARTIDAS"),
                                       ui::GameButton::Role::Secondary, QString(), this);
    auto* exportButton = new ui::GameButton(QStringLiteral("EXPORTAR CSV"),
                                            ui::GameButton::Role::Navigation, QString(), this);
    auto* back = new ui::GameButton(QStringLiteral("VOLVER AL MENÚ"),
                                    ui::GameButton::Role::Ghost, QString(), this);
    details->setToolTip(QStringLiteral("Muestra el desglose de la fila seleccionada."));
    compare->setToolTip(QStringLiteral("Selecciona dos filas (Ctrl+clic) para compararlas."));
    exportButton->setToolTip(QStringLiteral("Exporta las estadísticas reales a un archivo CSV."));
    back->setToolTip(QStringLiteral("Regresa al menú principal."));
    connect(details, &QPushButton::clicked, this, &HistoryWidget::showDetails);
    connect(compare, &QPushButton::clicked, this, &HistoryWidget::compareMatches);
    connect(exportButton, &QPushButton::clicked, this, &HistoryWidget::exportCsv);
    connect(back, &QPushButton::clicked, this, &HistoryWidget::backRequested);

    bottom->addWidget(status_);
    bottom->addWidget(countLabel_);
    bottom->addStretch(1);
    bottom->addWidget(back);
    bottom->addWidget(exportButton);
    bottom->addWidget(compare);
    bottom->addWidget(details);
    root->addLayout(bottom);

    auto* hint = new QLabel(QStringLiteral("Datos: ") + repository_.matchesPath(), this);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);
    root->addWidget(hint);
}

void HistoryWidget::refresh() {
    status_->setText(QStringLiteral("Cargando registros…"));
    status_->setState(ui::StatusIndicator::State::Waiting);
    table_->setEnabled(false);
    status_->repaint();
    allMatches_ = repository_.loadMatches();
    table_->setEnabled(true);
    applyFilters();
}

void HistoryWidget::clearFilters() {
    dateFilter_->clear();
    modeFilter_->setCurrentIndex(0);
    outcomeFilter_->setCurrentIndex(0);
    syncOnly_->setChecked(false);
}

void HistoryWidget::applyFilters() {
    const QString date = dateFilter_->text().trimmed();
    const int mode = modeFilter_->currentIndex();
    const int outcome = outcomeFilter_->currentIndex();
    const bool syncOnly = syncOnly_->isChecked();

    table_->setSortingEnabled(false);
    table_->setRowCount(0);
    int shown = 0;
    for (const auto& match : allMatches_) {
        if (!date.isEmpty() && !match.date.contains(date)) continue;
        if (mode == 1 && match.mode != QStringLiteral("Automático")) continue;
        if (mode == 2 && match.mode != QStringLiteral("Manual")) continue;
        if (outcome == 1 && match.outcome != QStringLiteral("Victoria")) continue;
        if (outcome == 2 && match.outcome != QStringLiteral("Derrota")) continue;
        if (syncOnly && match.synchronization != QStringLiteral("Activada")) continue;
        fillTableRow(table_, shown++, match);
    }
    table_->setSortingEnabled(true);

    const bool filtering = !date.isEmpty() || mode != 0 || outcome != 0 || syncOnly;
    emptyState_->setVisible(shown == 0);
    emptyHint_->setText(shown != 0 ? QString()
                        : allMatches_.isEmpty()
                            ? QStringLiteral("Todavía no hay partidas finalizadas guardadas.")
                            : filtering
                                ? QStringLiteral("Ninguna partida coincide con los filtros actuales.")
                                : QStringLiteral("El archivo no contiene partidas legibles."));
    status_->setText(shown == 0 ? QStringLiteral("Sin resultados")
                                : QStringLiteral("Registros cargados"));
    status_->setState(shown == 0 ? ui::StatusIndicator::State::Idle
                                 : ui::StatusIndicator::State::Active);
    countLabel_->setText(QStringLiteral("%1 de %2 partidas")
                             .arg(shown).arg(allMatches_.size()));
}

void HistoryWidget::fillTableRow(QTableWidget* table, int row, const MatchRecord& match) {
    table->insertRow(row);
    const QStringList values = {
        match.id.left(8), match.date, match.mode, match.synchronization, match.difficulty,
        QStringLiteral("%1 s").arg(match.durationMs / 1000.0, 0, 'f', 1), match.outcome,
        QString::number(match.heroesAlive), QString::number(match.totalDamage),
        QString::number(match.totalHealing), QString::number(match.conflicts)
    };
    for (int column = 0; column < values.size(); ++column) {
        auto* item = new QTableWidgetItem(values.at(column));
        item->setData(Qt::UserRole, match.id);
        item->setTextAlignment(Qt::Alignment(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap));
        table->setItem(row, column, item);
    }
}

void HistoryWidget::showDetails() {
    if (table_->currentRow() < 0 || !table_->item(table_->currentRow(), 0)) {
        QMessageBox::information(this, QStringLiteral("Historial"),
                                 QStringLiteral("Selecciona una partida."));
        return;
    }
    const QString id = table_->item(table_->currentRow(), 0)->data(Qt::UserRole).toString();
    MatchRecord selected;
    bool found = false;
    for (const auto& match : allMatches_) {
        if (match.id == id) {
            selected = match;
            found = true;
            break;
        }
    }
    if (!found) return;

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Resultado de la partida"));
    dialog.resize(900, 440);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("%1 · %2 · %3")
            .arg(selected.date, selected.mode, selected.outcome),
        QStringLiteral("%1 · %2 · %3 vivos")
            .arg(selected.difficulty, selected.synchronization)
            .arg(selected.heroesAlive), &dialog));
    auto* summary = new QLabel(
        QStringLiteral("Duración %1 s · Daño %2 · Curación %3 · Conflictos %4")
            .arg(selected.durationMs / 1000.0, 0, 'f', 1)
            .arg(selected.totalDamage)
            .arg(selected.totalHealing)
            .arg(selected.conflicts), &dialog);
    summary->setObjectName(QStringLiteral("hint"));
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(8);
    table->setHorizontalHeaderLabels({QStringLiteral("Personaje"), QStringLiteral("Clase"),
                                      QStringLiteral("Vida"), QStringLiteral("Daño"),
                                      QStringLiteral("Curación"), QStringLiteral("Ataques"),
                                      QStringLiteral("Pociones"), QStringLiteral("Inventario")});
    table->setRowCount(selected.characters.size());
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    for (int i = 0; i < selected.characters.size(); ++i) {
        const auto& hero = selected.characters.at(i);
        const QStringList values = {hero.name, hero.heroClass,
                                    QStringLiteral("%1/%2").arg(hero.hp).arg(hero.maxHp),
                                    QString::number(hero.damageDealt),
                                    QString::number(hero.healing),
                                    QString::number(hero.attacks),
                                    QString::number(hero.potionsUsed), hero.inventory};
        for (int column = 0; column < values.size(); ++column) {
            auto* item = new QTableWidgetItem(values.at(column));
            item->setTextAlignment(Qt::Alignment(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap));
            table->setItem(i, column, item);
        }
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table, 1);

    auto* close = new ui::GameButton(QStringLiteral("CERRAR"),
                                     ui::GameButton::Role::Secondary, QString(), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

void HistoryWidget::compareMatches() {
    const auto rows = table_->selectedItems();
    QVector<QString> ids;
    for (auto* item : rows) {
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty() && !ids.contains(id)) ids.push_back(id);
    }
    if (ids.size() != 2) {
        QMessageBox::information(this, QStringLiteral("Comparar"),
                                 QStringLiteral("Selecciona exactamente dos partidas (Ctrl+clic)."));
        return;
    }
    MatchRecord a, b;
    for (const auto& match : allMatches_) {
        if (match.id == ids[0]) a = match;
        if (match.id == ids[1]) b = match;
    }
    const QStringList labels = {QStringLiteral("Duración (s)"), QStringLiteral("Resultado"),
                                QStringLiteral("Daño total"), QStringLiteral("Curación total"),
                                QStringLiteral("Pociones"), QStringLiteral("Conflictos")};
    const QStringList va = {QString::number(a.durationMs / 1000.0, 'f', 1), a.outcome,
                            QString::number(a.totalDamage), QString::number(a.totalHealing),
                            QString::number(a.potionsUsed), QString::number(a.conflicts)};
    const QStringList vb = {QString::number(b.durationMs / 1000.0, 'f', 1), b.outcome,
                            QString::number(b.totalDamage), QString::number(b.totalHealing),
                            QString::number(b.potionsUsed), QString::number(b.conflicts)};

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Comparación de partidas"));
    dialog.resize(560, 340);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("COMPARACIÓN"),
        QStringLiteral("Métricas reales de las dos partidas seleccionadas."), &dialog));
    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels({QStringLiteral("Métrica"), ids[0].left(8), ids[1].left(8)});
    table->setRowCount(labels.size());
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->setVisible(false);
    for (int i = 0; i < labels.size(); ++i) {
        table->setItem(i, 0, new QTableWidgetItem(labels[i]));
        table->setItem(i, 1, new QTableWidgetItem(va[i]));
        table->setItem(i, 2, new QTableWidgetItem(vb[i]));
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table, 1);

    auto* close = new ui::GameButton(QStringLiteral("CERRAR"),
                                     ui::GameButton::Role::Secondary, QString(), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

void HistoryWidget::exportCsv() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exportar estadísticas"),
                                                       QStringLiteral("battlesync_estadisticas.csv"),
                                                       QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty()) return;
    if (!repository_.exportStatistics(path)) {
        QMessageBox::warning(this, QStringLiteral("Exportar"),
                             QStringLiteral("No se pudo escribir el archivo."));
    } else {
        QMessageBox::information(this, QStringLiteral("Exportar"),
                                 QStringLiteral("Estadísticas exportadas correctamente."));
    }
}

} // namespace bs

#include "HistoryWidget.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace bs {

HistoryWidget::HistoryWidget(CsvRepository& repository, QWidget* parent)
    : QFrame(parent), repository_(repository) {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);

    auto* title = new QLabel(QStringLiteral("HISTORIAL DE PARTIDAS"), this);
    title->setObjectName(QStringLiteral("title"));
    root->addWidget(title);

    auto* filters = new QHBoxLayout();
    dateFilter_ = new QLineEdit(this);
    dateFilter_->setPlaceholderText(QStringLiteral("Filtrar por fecha (YYYY-MM-DD)"));
    modeFilter_ = new QComboBox(this);
    modeFilter_->addItems({QStringLiteral("Todos los modos"), QStringLiteral("Automático"),
                           QStringLiteral("Manual")});
    outcomeFilter_ = new QComboBox(this);
    outcomeFilter_->addItems({QStringLiteral("Todos los resultados"), QStringLiteral("Victoria"),
                              QStringLiteral("Derrota")});
    syncOnly_ = new QCheckBox(QStringLiteral("Solo sincronizadas"), this);
    auto* refreshButton = new QPushButton(QStringLiteral("Actualizar"), this);
    auto* details = new QPushButton(QStringLiteral("Ver resultado"), this);
    auto* compare = new QPushButton(QStringLiteral("Comparar"), this);
    auto* exportButton = new QPushButton(QStringLiteral("Exportar CSV"), this);
    auto* back = new QPushButton(QStringLiteral("Volver al menú"), this);

    connect(refreshButton, &QPushButton::clicked, this, &HistoryWidget::refresh);
    connect(dateFilter_, &QLineEdit::textChanged, this, &HistoryWidget::applyFilters);
    connect(modeFilter_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &HistoryWidget::applyFilters);
    connect(outcomeFilter_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &HistoryWidget::applyFilters);
    connect(syncOnly_, &QCheckBox::toggled, this, &HistoryWidget::applyFilters);
    connect(details, &QPushButton::clicked, this, &HistoryWidget::showDetails);
    connect(compare, &QPushButton::clicked, this, &HistoryWidget::compareMatches);
    connect(exportButton, &QPushButton::clicked, this, &HistoryWidget::exportCsv);
    connect(back, &QPushButton::clicked, this, &HistoryWidget::backRequested);

    filters->addWidget(dateFilter_);
    filters->addWidget(modeFilter_);
    filters->addWidget(outcomeFilter_);
    filters->addWidget(syncOnly_);
    filters->addWidget(refreshButton);
    root->addLayout(filters);

    table_ = new QTableWidget(this);
    table_->setColumnCount(10);
    table_->setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Fecha"),
                                       QStringLiteral("Modo"), QStringLiteral("Sincronización"),
                                       QStringLiteral("Dificultad"), QStringLiteral("Duración"),
                                       QStringLiteral("Resultado"), QStringLiteral("Daño"),
                                       QStringLiteral("Curación"), QStringLiteral("Conflictos")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::MultiSelection);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    root->addWidget(table_, 1);

    auto* actions = new QHBoxLayout();
    actions->addStretch();
    actions->addWidget(details);
    actions->addWidget(compare);
    actions->addWidget(exportButton);
    actions->addWidget(back);
    root->addLayout(actions);

    auto* hint = new QLabel(QStringLiteral("Datos: ") + repository_.matchesPath(), this);
    hint->setObjectName(QStringLiteral("hint"));
    root->addWidget(hint);

    refresh();
}

void HistoryWidget::refresh() {
    allMatches_ = repository_.loadMatches();
    applyFilters();
}

void HistoryWidget::applyFilters() {
    const QString date = dateFilter_->text().trimmed();
    const int mode = modeFilter_->currentIndex();
    const int outcome = outcomeFilter_->currentIndex();
    const bool syncOnly = syncOnly_->isChecked();

    table_->setRowCount(0);
    for (const auto& match : allMatches_) {
        if (!date.isEmpty() && !match.date.contains(date)) continue;
        if (mode == 1 && match.mode != QStringLiteral("Automático")) continue;
        if (mode == 2 && match.mode != QStringLiteral("Manual")) continue;
        if (outcome == 1 && match.outcome != QStringLiteral("Victoria")) continue;
        if (outcome == 2 && match.outcome != QStringLiteral("Derrota")) continue;
        if (syncOnly && match.synchronization != QStringLiteral("Activada")) continue;

        const int row = table_->rowCount();
        table_->insertRow(row);
        const QStringList values = {
            match.id.left(8), match.date, match.mode, match.synchronization, match.difficulty,
            QStringLiteral("%1 s").arg(match.durationMs / 1000.0, 0, 'f', 1), match.outcome,
            QString::number(match.totalDamage), QString::number(match.totalHealing),
            QString::number(match.conflicts)
        };
        for (int c = 0; c < values.size(); ++c) {
            auto* item = new QTableWidgetItem(values.at(c));
            item->setData(Qt::UserRole, match.id);
            table_->setItem(row, c, item);
        }
    }
}

void HistoryWidget::showDetails() {
    if (table_->currentRow() < 0) {
        QMessageBox::information(this, QStringLiteral("Historial"),
                                 QStringLiteral("Selecciona una partida."));
        return;
    }
    const QString id = table_->item(table_->currentRow(), 0)->data(Qt::UserRole).toString();
    MatchRecord selected;
    for (const auto& match : allMatches_) if (match.id == id) { selected = match; break; }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Resultado de la partida"));
    dialog.resize(720, 400);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel(QStringLiteral("%1 · %2 · %3 · %4")
                                     .arg(selected.date, selected.mode, selected.outcome,
                                          selected.difficulty), &dialog));
    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(8);
    table->setHorizontalHeaderLabels({QStringLiteral("Personaje"), QStringLiteral("Vida"),
                                      QStringLiteral("Daño"), QStringLiteral("Curación"),
                                      QStringLiteral("Ataques"), QStringLiteral("Pociones"),
                                      QStringLiteral("Objetos"), QStringLiteral("Inventario")});
    table->setRowCount(selected.characters.size());
    for (int i = 0; i < selected.characters.size(); ++i) {
        const auto& hero = selected.characters[i];
        const QStringList values = {hero.name,
                                    QStringLiteral("%1/%2").arg(hero.hp).arg(hero.maxHp),
                                    QString::number(hero.damageDealt), QString::number(hero.healing),
                                    QString::number(hero.attacks), QString::number(hero.potionsUsed),
                                    QString::number(hero.rewards), hero.inventory};
        for (int c = 0; c < values.size(); ++c) table->setItem(i, c, new QTableWidgetItem(values.at(c)));
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table);
    auto* close = new QPushButton(QStringLiteral("Cerrar"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close);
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
    dialog.resize(520, 320);
    auto* layout = new QVBoxLayout(&dialog);
    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels({QStringLiteral("Métrica"), ids[0].left(8), ids[1].left(8)});
    table->setRowCount(labels.size());
    for (int i = 0; i < labels.size(); ++i) {
        table->setItem(i, 0, new QTableWidgetItem(labels[i]));
        table->setItem(i, 1, new QTableWidgetItem(va[i]));
        table->setItem(i, 2, new QTableWidgetItem(vb[i]));
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table);
    auto* close = new QPushButton(QStringLiteral("Cerrar"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close);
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

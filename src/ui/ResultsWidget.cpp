#include "ResultsWidget.h"
#include <QDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace bs {

ResultsWidget::ResultsWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);
    root->setAlignment(Qt::AlignCenter);
    root->setSpacing(14);

    title_ = new QLabel(this);
    title_->setObjectName(QStringLiteral("title"));
    title_->setAlignment(Qt::AlignCenter);

    summary_ = new QLabel(this);
    summary_->setAlignment(Qt::AlignCenter);
    summary_->setWordWrap(true);

    totals_ = new QLabel(this);
    totals_->setAlignment(Qt::AlignCenter);
    totals_->setWordWrap(true);

    auto* buttons = new QHBoxLayout();
    detailsButton_ = new QPushButton(QStringLiteral("Consultar detalles"), this);
    auto* replay = new QPushButton(QStringLiteral("Volver a jugar"), this);
    auto* menu = new QPushButton(QStringLiteral("Volver al menú"), this);
    replay->setObjectName(QStringLiteral("primary"));
    connect(detailsButton_, &QPushButton::clicked, this, &ResultsWidget::showDetails);
    connect(replay, &QPushButton::clicked, this, &ResultsWidget::replayRequested);
    connect(menu, &QPushButton::clicked, this, &ResultsWidget::menuRequested);
    buttons->addWidget(detailsButton_);
    buttons->addWidget(replay);
    buttons->addWidget(menu);

    root->addWidget(title_);
    root->addWidget(summary_);
    root->addWidget(totals_);
    root->addLayout(buttons);
}

void ResultsWidget::setResult(const GameSnapshot& snapshot,
                              const QVector<CharacterRecord>& characters) {
    lastSnapshot_ = snapshot;
    lastCharacters_ = characters;
    const bool victory = snapshot.outcome == Outcome::Victory;
    title_->setText(victory ? QStringLiteral("¡VICTORIA!") : QStringLiteral("DERROTA"));
    title_->setStyleSheet(victory ? QStringLiteral("color: #e6c675; font-size: 42px;")
                                  : QStringLiteral("color: #ff6a6a; font-size: 42px;"));

    const int seconds = snapshot.elapsedMs / 1000;
    summary_->setText(QStringLiteral("Duración: %1:%2 · Supervivientes: %3/5 · Dificultad: %4")
                          .arg(seconds / 60, 2, 10, QChar('0'))
                          .arg(seconds % 60, 2, 10, QChar('0'))
                          .arg(snapshot.stats.heroesAlive)
                          .arg(snapshot.difficultyName));

    QStringList lines;
    lines << QStringLiteral("Daño total al jefe: %1").arg(snapshot.stats.totalDamage)
          << QStringLiteral("Curación total: %1").arg(snapshot.stats.totalHealing)
          << QStringLiteral("Ataques ejecutados: %1").arg(snapshot.stats.totalAttacks)
          << QStringLiteral("Pociones consumidas: %1").arg(snapshot.stats.totalPotionsUsed)
          << QStringLiteral("Objetos obtenidos: %1").arg(snapshot.stats.totalRewards)
          << QStringLiteral("Conflictos lógicos detectados: %1").arg(snapshot.sync.conflicts)
          << QStringLiteral("Bloqueos adquiridos/liberados: %1 / %2")
                 .arg(snapshot.sync.lockAcquisitions).arg(snapshot.sync.lockReleases)
          << QStringLiteral("Mensajes procesados: %1").arg(snapshot.sync.messagesProcessed)
          << QStringLiteral("Sincronización: %1").arg(snapshot.synchronization
                 ? QStringLiteral("activada") : QStringLiteral("DESACTIVADA (demostración)"));
    totals_->setText(lines.join(u'\n'));
}

void ResultsWidget::showDetails() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Detalles de la partida"));
    dialog.resize(760, 420);
    auto* layout = new QVBoxLayout(&dialog);

    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(9);
    table->setHorizontalHeaderLabels({QStringLiteral("Personaje"), QStringLiteral("Vida"),
                                      QStringLiteral("Daño"), QStringLiteral("Recibido"),
                                      QStringLiteral("Curación"), QStringLiteral("Ataques"),
                                      QStringLiteral("Especiales"), QStringLiteral("Pociones"),
                                      QStringLiteral("Objetos")});
    table->setRowCount(lastCharacters_.size());
    for (int i = 0; i < lastCharacters_.size(); ++i) {
        const auto& hero = lastCharacters_[i];
        const QStringList values = {
            hero.name, QStringLiteral("%1/%2").arg(hero.hp).arg(hero.maxHp),
            QString::number(hero.damageDealt), QString::number(hero.damageTaken),
            QString::number(hero.healing), QString::number(hero.attacks),
            QString::number(hero.specials), QString::number(hero.potionsUsed),
            QString::number(hero.rewards)
        };
        for (int c = 0; c < values.size(); ++c) {
            table->setItem(i, c, new QTableWidgetItem(values.at(c)));
        }
    }
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table);

    auto* inventory = new QLabel(QStringLiteral("Inventarios: "), &dialog);
    QStringList parts;
    for (const auto& hero : lastCharacters_) {
        parts << QStringLiteral("%1 [%2]").arg(hero.name, hero.inventory.isEmpty()
                                                       ? QStringLiteral("vacío") : hero.inventory);
    }
    inventory->setText(QStringLiteral("Inventarios: ") + parts.join(QStringLiteral(" · ")));
    inventory->setWordWrap(true);
    layout->addWidget(inventory);

    auto* close = new QPushButton(QStringLiteral("Cerrar"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close);
    dialog.exec();
}

} // namespace bs

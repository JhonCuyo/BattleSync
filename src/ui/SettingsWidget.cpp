#include "SettingsWidget.h"

#include "Theme.h"
#include "components/GameWidgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace bs {

SettingsWidget::SettingsWidget(QWidget* parent)
    : QFrame(parent), settings_(QStringLiteral("UNSA"), QStringLiteral("BattleSync")) {
    setObjectName(QStringLiteral("pageSettings"));
    buildUi();
    restore();
}

void SettingsWidget::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 14, 20, 14);
    root->setSpacing(10);

    root->addWidget(new ui::SectionHeader(
        QStringLiteral("CONFIGURACIÓN"),
        QStringLiteral("Ajustes guardados con QSettings y aplicados por la aplicación."), this));

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("settingsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* content = new QFrame(scroll);
    content->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Pantalla ------------------------------------------------------------
    auto* display = new QGroupBox(QStringLiteral("PANTALLA"), content);
    auto* displayForm = new QFormLayout(display);
    displayForm->setSpacing(8);

    resolutionCombo_ = new QComboBox(display);
    resolutionCombo_->addItem(QStringLiteral("1366 × 768 (recomendada)"), QSize(1366, 768));
    resolutionCombo_->addItem(QStringLiteral("1280 × 720"), QSize(1280, 720));
    resolutionCombo_->addItem(QStringLiteral("1920 × 1080"), QSize(1920, 1080));
    resolutionCombo_->addItem(QStringLiteral("2560 × 1440"), QSize(2560, 1440));
    resolutionCombo_->setToolTip(
        QStringLiteral("Tamaño de la ventana al aplicar y al iniciar la aplicación."));
    displayForm->addRow(QStringLiteral("Resolución:"), resolutionCombo_);

    fullScreenCheck_ = new QCheckBox(QStringLiteral("Pantalla completa"), display);
    fullScreenCheck_->setToolTip(
        QStringLiteral("Si está activada, la ventana se abre a pantalla completa."));
    displayForm->addRow(QStringLiteral("Modo:"), fullScreenCheck_);

    auto* displayHint = new QLabel(
        QStringLiteral("La resolución se aplica al pulsar «Aplicar y guardar» y se recupera "
                       "automáticamente al iniciar."), display);
    displayHint->setObjectName(QStringLiteral("hint"));
    displayHint->setWordWrap(true);
    displayForm->addRow(displayHint);
    layout->addWidget(display);

    // Simulación ----------------------------------------------------------
    auto* simulation = new QGroupBox(QStringLiteral("SIMULACIÓN"), content);
    auto* simulationForm = new QFormLayout(simulation);
    simulationForm->setSpacing(8);

    defaultSpeed_ = new QSpinBox(simulation);
    defaultSpeed_->setRange(25, 400);
    defaultSpeed_->setSingleStep(25);
    defaultSpeed_->setSuffix(QStringLiteral(" %"));
    defaultSpeed_->setToolTip(
        QStringLiteral("Velocidad inicial de la batalla: 100 % es el ritmo normal."));
    simulationForm->addRow(QStringLiteral("Velocidad inicial:"), defaultSpeed_);

    visualEffects_ = new QCheckBox(QStringLiteral("Efectos visuales en la arena"), simulation);
    visualEffects_->setToolTip(
        QStringLiteral("Activa partículas y efectos de la arena; al desactivarlos se reduce "
                       "la carga gráfica."));
    simulationForm->addRow(QStringLiteral("Gráficos:"), visualEffects_);

    auto* simulationHint = new QLabel(
        QStringLiteral("Estos valores se guardan y se aplican a la simulación al pulsar "
                       "«Aplicar y guardar»."), simulation);
    simulationHint->setObjectName(QStringLiteral("hint"));
    simulationHint->setWordWrap(true);
    simulationForm->addRow(simulationHint);
    layout->addWidget(simulation);

    auto* audioHint = new QLabel(
        QStringLiteral("BattleSync no incluye audio: no hay controles de volumen."), content);
    audioHint->setObjectName(QStringLiteral("hint"));
    audioHint->setWordWrap(true);
    layout->addWidget(audioHint);
    layout->addStretch(1);

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // Acciones ------------------------------------------------------------
    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    auto* applyButton = new ui::GameButton(QStringLiteral("APLICAR Y GUARDAR"),
                                           ui::GameButton::Role::Primary, QString(), this);
    auto* restoreButton = new ui::GameButton(QStringLiteral("RESTAURAR VALORES"),
                                             ui::GameButton::Role::Secondary, QString(), this);
    auto* backButton = new ui::GameButton(QStringLiteral("VOLVER AL MENÚ"),
                                          ui::GameButton::Role::Ghost, QString(), this);
    applyButton->setToolTip(QStringLiteral("Guarda la configuración y aplica los cambios."));
    restoreButton->setToolTip(QStringLiteral("Vuelve a cargar los valores guardados."));
    backButton->setToolTip(QStringLiteral("Regresa al menú principal."));
    connect(applyButton, &QPushButton::clicked, this, &SettingsWidget::apply);
    connect(restoreButton, &QPushButton::clicked, this, &SettingsWidget::restore);
    connect(backButton, &QPushButton::clicked, this, &SettingsWidget::backRequested);
    buttons->addWidget(applyButton);
    buttons->addWidget(restoreButton);
    buttons->addStretch(1);
    buttons->addWidget(backButton);
    root->addLayout(buttons);
}

void SettingsWidget::apply() {
    settings_.setValue(QStringLiteral("resolution"), resolutionCombo_->currentData());
    settings_.setValue(QStringLiteral("fullScreen"), fullScreenCheck_->isChecked());
    settings_.setValue(QStringLiteral("defaultSpeed"), defaultSpeed_->value());
    settings_.setValue(QStringLiteral("visualEffects"), visualEffects_->isChecked());
    settings_.sync();
    emit resolutionRequested(resolutionCombo_->currentData().toSize(),
                             fullScreenCheck_->isChecked());
    emit simulationDefaultsApplied(defaultSpeed_->value() / 100.0,
                                   visualEffects_->isChecked());
}

void SettingsWidget::restore() {
    const QSize saved = settings_.value(QStringLiteral("resolution"), QSize(1366, 768)).toSize();
    const int index = resolutionCombo_->findData(saved);
    resolutionCombo_->setCurrentIndex(index < 0 ? 0 : index);
    fullScreenCheck_->setChecked(settings_.value(QStringLiteral("fullScreen"), false).toBool());
    defaultSpeed_->setValue(settings_.value(QStringLiteral("defaultSpeed"), 100).toInt());
    visualEffects_->setChecked(settings_.value(QStringLiteral("visualEffects"), true).toBool());
}

} // namespace bs

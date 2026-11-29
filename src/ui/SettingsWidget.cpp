#include "SettingsWidget.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace bs {

SettingsWidget::SettingsWidget(QWidget* parent) : QFrame(parent), settings_(
    QStringLiteral("UNSA"), QStringLiteral("BattleSync")) {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);
    root->setAlignment(Qt::AlignCenter);

    auto* title = new QLabel(QStringLiteral("CONFIGURACIÓN GENERAL"), this);
    title->setObjectName(QStringLiteral("title"));
    title->setAlignment(Qt::AlignCenter);
    root->addWidget(title);

    auto* group = new QGroupBox(QStringLiteral("Pantalla y audio"), this);
    auto* form = new QFormLayout(group);

    resolutionCombo_ = new QComboBox(group);
    resolutionCombo_->addItem(QStringLiteral("1366 × 768 (recomendada)"), QSize(1366, 768));
    resolutionCombo_->addItem(QStringLiteral("1920 × 1080"), QSize(1920, 1080));
    resolutionCombo_->addItem(QStringLiteral("1280 × 720"), QSize(1280, 720));
    form->addRow(QStringLiteral("Resolución:"), resolutionCombo_);

    fullScreenCheck_ = new QCheckBox(QStringLiteral("Pantalla completa"), group);
    form->addRow(QStringLiteral("Modo:"), fullScreenCheck_);

    masterVolume_ = new QSlider(Qt::Horizontal, group);
    masterVolume_->setRange(0, 100);
    effectsVolume_ = new QSlider(Qt::Horizontal, group);
    effectsVolume_->setRange(0, 100);
    musicVolume_ = new QSlider(Qt::Horizontal, group);
    musicVolume_->setRange(0, 100);
    form->addRow(QStringLiteral("Volumen general:"), masterVolume_);
    form->addRow(QStringLiteral("Volumen de efectos:"), effectsVolume_);
    form->addRow(QStringLiteral("Volumen de música:"), musicVolume_);

    defaultSpeed_ = new QSpinBox(group);
    defaultSpeed_->setRange(25, 400);
    defaultSpeed_->setSuffix(QStringLiteral(" %"));
    form->addRow(QStringLiteral("Velocidad predeterminada:"), defaultSpeed_);

    visualEffects_ = new QCheckBox(QStringLiteral("Activar efectos visuales"), group);
    visualEffects_->setChecked(true);
    form->addRow(QStringLiteral("Gráficos:"), visualEffects_);

    root->addWidget(group);

    auto* note = new QLabel(
        QStringLiteral("BattleSync no incluye archivos de audio: los volúmenes se conservan "
                       "en la configuración para una futura capa de sonido."), this);
    note->setObjectName(QStringLiteral("hint"));
    note->setWordWrap(true);
    root->addWidget(note);

    auto* buttons = new QHBoxLayout();
    auto* applyButton = new QPushButton(QStringLiteral("Aplicar y guardar"), this);
    auto* restoreButton = new QPushButton(QStringLiteral("Restaurar valores"), this);
    auto* backButton = new QPushButton(QStringLiteral("Volver al menú"), this);
    connect(applyButton, &QPushButton::clicked, this, &SettingsWidget::apply);
    connect(restoreButton, &QPushButton::clicked, this, &SettingsWidget::restore);
    connect(backButton, &QPushButton::clicked, this, &SettingsWidget::backRequested);
    buttons->addWidget(applyButton);
    buttons->addWidget(restoreButton);
    buttons->addWidget(backButton);
    root->addLayout(buttons);

    restore();
}

void SettingsWidget::apply() {
    settings_.setValue(QStringLiteral("resolution"), resolutionCombo_->currentData());
    settings_.setValue(QStringLiteral("fullScreen"), fullScreenCheck_->isChecked());
    settings_.setValue(QStringLiteral("masterVolume"), masterVolume_->value());
    settings_.setValue(QStringLiteral("effectsVolume"), effectsVolume_->value());
    settings_.setValue(QStringLiteral("musicVolume"), musicVolume_->value());
    settings_.setValue(QStringLiteral("defaultSpeed"), defaultSpeed_->value());
    settings_.setValue(QStringLiteral("visualEffects"), visualEffects_->isChecked());
    settings_.sync();
    const QSize size = resolutionCombo_->currentData().toSize();
    emit resolutionRequested(size, fullScreenCheck_->isChecked());
    emit simulationDefaultsApplied(defaultSpeed_->value() / 100.0,
                                   visualEffects_->isChecked());
}

void SettingsWidget::restore() {
    const QSize saved = settings_.value(QStringLiteral("resolution"), QSize(1366, 768)).toSize();
    const int index = resolutionCombo_->findData(saved);
    resolutionCombo_->setCurrentIndex(index < 0 ? 0 : index);
    fullScreenCheck_->setChecked(settings_.value(QStringLiteral("fullScreen"), false).toBool());
    masterVolume_->setValue(settings_.value(QStringLiteral("masterVolume"), 70).toInt());
    effectsVolume_->setValue(settings_.value(QStringLiteral("effectsVolume"), 80).toInt());
    musicVolume_->setValue(settings_.value(QStringLiteral("musicVolume"), 40).toInt());
    defaultSpeed_->setValue(settings_.value(QStringLiteral("defaultSpeed"), 100).toInt());
    visualEffects_->setChecked(settings_.value(QStringLiteral("visualEffects"), true).toBool());
}

} // namespace bs

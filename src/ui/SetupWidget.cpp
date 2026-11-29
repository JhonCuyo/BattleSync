#include "SetupWidget.h"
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

SetupWidget::SetupWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);
    root->setAlignment(Qt::AlignCenter);

    auto* title = new QLabel(QStringLiteral("CONFIGURACIÓN DE PARTIDA"), this);
    title->setObjectName(QStringLiteral("title"));
    title->setAlignment(Qt::AlignCenter);
    root->addWidget(title);

    auto* group = new QGroupBox(QStringLiteral("Parámetros del combate"), this);
    auto* form = new QFormLayout(group);

    modeCombo_ = new QComboBox(group);
    modeCombo_->addItem(QStringLiteral("Automático (todos los héroes con IA)"),
                        QVariant(static_cast<int>(GameMode::Automatic)));
    modeCombo_->addItem(QStringLiteral("Manual (controlas a un héroe)"),
                        QVariant(static_cast<int>(GameMode::Manual)));
    form->addRow(QStringLiteral("Modo de juego:"), modeCombo_);

    classCombo_ = new QComboBox(group);
    for (HeroClass c : {HeroClass::Warrior, HeroClass::Mage, HeroClass::Archer,
                        HeroClass::Assassin, HeroClass::Healer}) {
        classCombo_->addItem(heroClassName(c), QVariant(static_cast<int>(c)));
    }
    form->addRow(QStringLiteral("Personaje controlado:"), classCombo_);

    difficultyCombo_ = new QComboBox(group);
    difficultyCombo_->addItems({QStringLiteral("Novato"), QStringLiteral("Normal"),
                                QStringLiteral("Pesadilla")});
    difficultyCombo_->setCurrentIndex(1);
    form->addRow(QStringLiteral("Dificultad:"), difficultyCombo_);

    syncCheck_ = new QCheckBox(QStringLiteral("Sincronización lógica activada"), group);
    syncCheck_->setChecked(true);
    form->addRow(QStringLiteral("Mecanismos:"), syncCheck_);

    speedSlider_ = new QSlider(Qt::Horizontal, group);
    speedSlider_->setRange(25, 400);
    speedSlider_->setValue(100);
    speedLabel_ = new QLabel(QStringLiteral("×1.00"), group);
    auto* speedLayout = new QHBoxLayout();
    speedLayout->addWidget(speedSlider_);
    speedLayout->addWidget(speedLabel_);
    form->addRow(QStringLiteral("Velocidad:"), speedLayout);
    connect(speedSlider_, &QSlider::valueChanged, this, &SetupWidget::updateSpeedLabel);

    potionsSpin_ = new QSpinBox(group);
    potionsSpin_->setRange(1, 10);
    potionsSpin_->setValue(5);
    form->addRow(QStringLiteral("Pociones iniciales:"), potionsSpin_);

    capacitySpin_ = new QSpinBox(group);
    capacitySpin_->setRange(1, 4);
    capacitySpin_->setValue(2);
    form->addRow(QStringLiteral("Capacidad de la estación:"), capacitySpin_);

    seedSpin_ = new QSpinBox(group);
    seedSpin_->setRange(1, 999999);
    seedSpin_->setValue(12345);
    form->addRow(QStringLiteral("Semilla reproducible:"), seedSpin_);

    root->addWidget(group, 0, Qt::AlignCenter);

    auto* note = new QLabel(
        QStringLiteral("El modo sin sincronización demuestra pérdida de actualizaciones, "
                       "pociones duplicadas y recompensas repetidas sin causar carreras de datos reales."),
        this);
    note->setObjectName(QStringLiteral("hint"));
    note->setWordWrap(true);
    note->setMaximumWidth(620);
    note->setAlignment(Qt::AlignCenter);
    root->addWidget(note);

    auto* buttons = new QHBoxLayout();
    auto* back = new QPushButton(QStringLiteral("Volver al menú"), this);
    auto* start = new QPushButton(QStringLiteral("INICIAR BATALLA"), this);
    start->setObjectName(QStringLiteral("primary"));
    connect(back, &QPushButton::clicked, this, &SetupWidget::backRequested);
    connect(start, &QPushButton::clicked, this, [this] {
        GameConfiguration configuration;
        configuration.mode = static_cast<GameMode>(modeCombo_->currentData().toInt());
        configuration.manualClass = static_cast<HeroClass>(classCombo_->currentData().toInt());
        configuration.difficulty = difficultyCombo_->currentIndex();
        configuration.synchronization = syncCheck_->isChecked();
        configuration.speed = speedSlider_->value() / 100.0;
        configuration.initialPotions = potionsSpin_->value();
        configuration.stationCapacity = capacitySpin_->value();
        configuration.seed = seedSpin_->value();
        emit startRequested(configuration);
    });
    buttons->addWidget(back);
    buttons->addWidget(start);
    root->addLayout(buttons);
}

void SetupWidget::setConfiguration(const GameConfiguration& configuration) {
    modeCombo_->setCurrentIndex(configuration.mode == GameMode::Manual ? 1 : 0);
    classCombo_->setCurrentIndex(static_cast<int>(configuration.manualClass));
    difficultyCombo_->setCurrentIndex(configuration.difficulty);
    syncCheck_->setChecked(configuration.synchronization);
    speedSlider_->setValue(static_cast<int>(configuration.speed * 100));
    potionsSpin_->setValue(configuration.initialPotions);
    capacitySpin_->setValue(configuration.stationCapacity);
    seedSpin_->setValue(configuration.seed);
}

void SetupWidget::updateSpeedLabel(int value) {
    const double speed = value / 100.0;
    speedLabel_->setText(QStringLiteral("×%1").arg(speed, 0, 'f', 2));
    emit speedPreview(speed);
}

} // namespace bs

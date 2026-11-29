#include "SetupWidget.h"

#include "Theme.h"

#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace bs {
namespace {

struct HeroInfo {
    HeroClass heroClass;
    const char* file;
    const char* name;
    const char* className;
    int hp;
    int damage;
    int intervalMs;
    const char* skill;
    const char* role;
};

const HeroInfo kHeroes[] = {
    {HeroClass::Warrior, "warrior", "Guerrero", "VANGUARDIA", 180, 25, 900,
     "Escudo de defensa", "Tanque: resiste y protege al grupo."},
    {HeroClass::Mage, "mage", "Mago", "ARCANO", 100, 40, 1250,
     "Canalización arcana", "Alto daño mágico a costa de fragilidad."},
    {HeroClass::Archer, "archer", "Arquero", "PRECISIÓN", 120, 30, 850,
     "Disparo múltiple", "Tres flechas por habilidad especial."},
    {HeroClass::Assassin, "assassin", "Asesino", "SIGILO", 110, 20, 480,
     "Ataque doble", "Esquiva pasiva y golpes muy rápidos."},
    {HeroClass::Healer, "healer", "Sanador", "SOSTÉN", 130, 15, 1100,
     "Curación grupal", "Mantiene vivos a los cinco héroes."}
};

QString portraitPath(const char* file) {
    return QStringLiteral(":/assets/characters/portraits/%1.svg").arg(QString::fromLatin1(file));
}

} // namespace

SetupWidget::SetupWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("pageSetup"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(10);

    auto* header = new ui::SectionHeader(
        QStringLiteral("SELECCIÓN DE HÉROE"),
        QStringLiteral("Configura la partida. Los atributos mostrados son los reales del motor."), this);
    root->addWidget(header);

    scrollArea_ = new QScrollArea(this);
    scrollArea_->setWidgetResizable(true);
    scrollArea_->setFrameShape(QFrame::NoFrame);
    auto* content = new QFrame(scrollArea_);
    content->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(12);

    // Modo de juego ------------------------------------------------------
    auto* modeBox = new QGroupBox(QStringLiteral("MODO DE JUEGO"), content);
    auto* modeLayout = new QHBoxLayout(modeBox);
    modeGroup_ = new QButtonGroup(modeBox);
    auto* automatic = new QPushButton(QStringLiteral("AUTOMÁTICO"), modeBox);
    auto* manual = new QPushButton(QStringLiteral("MANUAL"), modeBox);
    for (QPushButton* button : {automatic, manual}) {
        button->setObjectName(QStringLiteral("gameButton"));
        button->setProperty("role", QStringLiteral("navigation"));
        button->setCheckable(true);
    }
    automatic->setToolTip(QStringLiteral("Los cinco héroes son controlados por la IA."));
    manual->setToolTip(QStringLiteral("Controlas a un héroe con WASD y habilidades."));
    modeGroup_->addButton(automatic, 0);
    modeGroup_->addButton(manual, 1);
    automatic->setChecked(true);
    modeLayout->addWidget(automatic);
    modeLayout->addWidget(manual);
    modeHint_ = new QLabel(
        QStringLiteral("Modo automático: los cinco héroes serán controlados por la inteligencia artificial."),
        modeBox);
    modeHint_->setObjectName(QStringLiteral("hint"));
    modeHint_->setWordWrap(true);
    modeLayout->addWidget(modeHint_, 1);
    layout->addWidget(modeBox);
    connect(modeGroup_, &QButtonGroup::idClicked,
            this, &SetupWidget::onModeChanged);

    // Tarjetas de héroes --------------------------------------------------
    auto* heroesBox = new QGroupBox(QStringLiteral("PERSONAJE CONTROLADO"), content);
    auto* heroesLayout = new QVBoxLayout(heroesBox);
    auto* grid = new QGridLayout();
    grid->setSpacing(8);
    heroGroup_ = new QButtonGroup(heroesBox);
    for (int i = 0; i < 5; ++i) {
        const HeroInfo& info = kHeroes[i];
        auto* card = new ui::HeroCard(QString::fromLatin1(info.name),
                                      QString::fromLatin1(info.className),
                                      portraitPath(info.file), heroesBox);
        card->setStats(QStringLiteral("VIDA %1 · DAÑO %2 · ATAQUE %3 ms")
                           .arg(info.hp).arg(info.damage).arg(info.intervalMs));
        card->setDescription(QStringLiteral("%1 · %2")
                                 .arg(QString::fromLatin1(info.skill),
                                      QString::fromLatin1(info.role)));
        card->setToolTip(QStringLiteral("%1: %2").arg(QString::fromLatin1(info.name),
                                                     QString::fromLatin1(info.role)));
        heroGroup_->addButton(card, i);
        heroCards_.push_back(card);
        grid->addWidget(card, i / 3, i % 3);
    }
    cardsEnabled(false);
    heroesLayout->addLayout(grid);

    auto* preview = new QFrame(heroesBox);
    preview->setObjectName(QStringLiteral("panelSub"));
    auto* previewLayout = new QHBoxLayout(preview);
    previewPortrait_ = new QLabel(preview);
    previewPortrait_->setFixedSize(120, 120);
    previewPortrait_->setAlignment(Qt::AlignCenter);
    previewName_ = new QLabel(preview);
    previewName_->setObjectName(QStringLiteral("title"));
    previewSkill_ = new QLabel(preview);
    previewSkill_->setObjectName(QStringLiteral("hint"));
    previewSkill_->setWordWrap(true);
    previewLayout->addWidget(previewPortrait_);
    previewLayout->addWidget(previewName_, 1);
    previewLayout->addWidget(previewSkill_, 1);
    heroesLayout->addWidget(preview);
    layout->addWidget(heroesBox);
    connect(heroGroup_, &QButtonGroup::idClicked,
            this, &SetupWidget::onHeroSelected);
    heroGroup_->button(0)->setChecked(true);

    // Dificultad ---------------------------------------------------------
    auto* difficultyBox = new QGroupBox(QStringLiteral("DIFICULTAD"), content);
    auto* difficultyLayout = new QHBoxLayout(difficultyBox);
    difficultyGroup_ = new QButtonGroup(difficultyBox);
    const QStringList difficulties = {QStringLiteral("NOVATO"), QStringLiteral("NORMAL"),
                                      QStringLiteral("PESADILLA")};
    const QStringList difficultyHints = {
        QStringLiteral("Más margen para aprender."),
        QStringLiteral("Equilibrio estándar."),
        QStringLiteral("El jefe castiga los errores.")};
    for (int i = 0; i < difficulties.size(); ++i) {
        auto* button = new QPushButton(difficulties[i], difficultyBox);
        button->setObjectName(QStringLiteral("gameButton"));
        button->setProperty("role", QStringLiteral("navigation"));
        button->setCheckable(true);
        button->setToolTip(difficultyHints[i]);
        difficultyGroup_->addButton(button, i);
        difficultyLayout->addWidget(button);
    }
    difficultyGroup_->button(1)->setChecked(true);
    layout->addWidget(difficultyBox);
    connect(difficultyGroup_, &QButtonGroup::idClicked,
            this, &SetupWidget::onDifficultySelected);

    // Sincronización -----------------------------------------------------
    auto* syncBox = new QGroupBox(QStringLiteral("SINCRONIZACIÓN"), content);
    auto* syncLayout = new QHBoxLayout(syncBox);
    syncGroup_ = new QButtonGroup(syncBox);
    auto* syncOn = new QPushButton(QStringLiteral("ACTIVADA"), syncBox);
    auto* syncDemo = new QPushButton(QStringLiteral("DEMO SIN PROTECCIÓN"), syncBox);
    for (QPushButton* button : {syncOn, syncDemo}) {
        button->setObjectName(QStringLiteral("gameButton"));
        button->setProperty("role", QStringLiteral("navigation"));
        button->setCheckable(true);
    }
    syncOn->setToolTip(QStringLiteral("Mútex, semáforos, monitores y spinlocks protegen los recursos."));
    syncDemo->setToolTip(QStringLiteral("Muestra pérdidas y duplicados sin carreras de datos reales."));
    syncGroup_->addButton(syncOn, 0);
    syncGroup_->addButton(syncDemo, 1);
    syncOn->setChecked(true);
    syncLayout->addWidget(syncOn);
    syncLayout->addWidget(syncDemo);
    layout->addWidget(syncBox);
    connect(syncGroup_, &QButtonGroup::idClicked,
            this, &SetupWidget::onSyncSelected);

    // Avanzados (plegable) -----------------------------------------------
    advancedGroup_ = new QGroupBox(QStringLiteral("CONFIGURACIÓN AVANZADA"), content);
    advancedGroup_->setCheckable(true);
    advancedGroup_->setChecked(false);
    advancedGroup_->setToolTip(QStringLiteral("Parámetros académicos reproducibles."));
    auto* advancedLayout = new QHBoxLayout(advancedGroup_);
    speedSlider_ = new QSlider(Qt::Horizontal, advancedGroup_);
    speedSlider_->setObjectName(QStringLiteral("speedSlider"));
    speedSlider_->setRange(25, 400);
    speedSlider_->setValue(100);
    speedLabel_ = new QLabel(QStringLiteral("×1.00"), advancedGroup_);
    speedLabel_->setObjectName(QStringLiteral("gold"));
    potionsSpin_ = new QSpinBox(advancedGroup_);
    potionsSpin_->setRange(1, 10);
    potionsSpin_->setValue(5);
    capacitySpin_ = new QSpinBox(advancedGroup_);
    capacitySpin_->setRange(1, 4);
    capacitySpin_->setValue(2);
    seedSpin_ = new QSpinBox(advancedGroup_);
    seedSpin_->setRange(1, 999999);
    seedSpin_->setValue(12345);
    advancedLayout->addWidget(new QLabel(QStringLiteral("Velocidad"), advancedGroup_));
    advancedLayout->addWidget(speedSlider_);
    advancedLayout->addWidget(speedLabel_);
    advancedLayout->addWidget(new QLabel(QStringLiteral("Pociones"), advancedGroup_));
    advancedLayout->addWidget(potionsSpin_);
    advancedLayout->addWidget(new QLabel(QStringLiteral("Estación"), advancedGroup_));
    advancedLayout->addWidget(capacitySpin_);
    advancedLayout->addWidget(new QLabel(QStringLiteral("Semilla"), advancedGroup_));
    advancedLayout->addWidget(seedSpin_);
    layout->addWidget(advancedGroup_);
    connect(speedSlider_, &QSlider::valueChanged, this, &SetupWidget::updateSpeedLabel);

    scrollArea_->setWidget(content);
    root->addWidget(scrollArea_, 1);

    auto* buttons = new QHBoxLayout();
    auto* back = new QPushButton(QStringLiteral("Volver al menú"), this);
    back->setObjectName(QStringLiteral("gameButton"));
    back->setProperty("role", QStringLiteral("ghost"));
    auto* start = new QPushButton(QStringLiteral("INICIAR BATALLA"), this);
    start->setObjectName(QStringLiteral("gameButton"));
    start->setProperty("role", QStringLiteral("primary"));
    start->setMinimumHeight(44);
    connect(back, &QPushButton::clicked, this, &SetupWidget::backRequested);
    connect(start, &QPushButton::clicked, this, [this] {
        GameConfiguration configuration;
        configuration.mode = modeGroup_->checkedId() == 1 ? GameMode::Manual : GameMode::Automatic;
        configuration.manualClass = static_cast<HeroClass>(heroGroup_->checkedId());
        configuration.difficulty = difficultyGroup_->checkedId();
        configuration.synchronization = syncGroup_->checkedId() == 0;
        configuration.speed = speedSlider_->value() / 100.0;
        configuration.initialPotions = potionsSpin_->value();
        configuration.stationCapacity = capacitySpin_->value();
        configuration.seed = seedSpin_->value();
        emit startRequested(configuration);
    });
    buttons->addStretch(1);
    buttons->addWidget(back);
    buttons->addWidget(start);
    root->addLayout(buttons);

    rebuildPreview();
}

void SetupWidget::cardsEnabled(bool enabled) {
    for (auto* card : heroCards_) card->setEnabled(enabled);
}

void SetupWidget::onModeChanged(int id) {
    const bool manual = id == 1;
    cardsEnabled(manual);
    modeHint_->setText(manual
        ? QStringLiteral("Modo manual: elige un héroe y contrólalo con WASD, Espacio, Q, E, R y F.")
        : QStringLiteral("Modo automático: los cinco héroes serán controlados por la inteligencia artificial."));
    rebuildPreview();
}

void SetupWidget::onHeroSelected(int) { rebuildPreview(); }

void SetupWidget::onDifficultySelected(int) {}
void SetupWidget::onSyncSelected(int) {}

void SetupWidget::rebuildPreview() {
    const int index = qBound(0, heroGroup_ ? heroGroup_->checkedId() : 0, 4);
    const HeroInfo& info = kHeroes[index];
    QPixmap portrait(portraitPath(info.file));
    if (portrait.isNull()) portrait = QPixmap(iconForClass(info.heroClass));
    previewPortrait_->setPixmap(portrait.scaled(116, 116, Qt::KeepAspectRatio,
                                                Qt::SmoothTransformation));
    const bool manual = modeGroup_ && modeGroup_->checkedId() == 1;
    previewName_->setText(QStringLiteral("%1 · %2")
                              .arg(QString::fromLatin1(info.name),
                                   manual ? QStringLiteral("CONTROLADO POR TI")
                                          : QStringLiteral("CONTROLADO POR IA")));
    previewSkill_->setText(QStringLiteral("%1\nVida %2 · Daño %3 · Ataque cada %4 ms\n%5")
                               .arg(QString::fromLatin1(info.skill))
                               .arg(info.hp)
                               .arg(info.damage)
                               .arg(info.intervalMs)
                               .arg(QString::fromLatin1(info.role)));
}

void SetupWidget::setConfiguration(const GameConfiguration& configuration) {
    const QSignalBlocker modeBlock(modeGroup_);
    const QSignalBlocker heroBlock(heroGroup_);
    const QSignalBlocker difficultyBlock(difficultyGroup_);
    const QSignalBlocker syncBlock(syncGroup_);
    modeGroup_->button(configuration.mode == GameMode::Manual ? 1 : 0)->setChecked(true);
    heroGroup_->button(static_cast<int>(configuration.manualClass))->setChecked(true);
    difficultyGroup_->button(qBound(0, configuration.difficulty, 2))->setChecked(true);
    syncGroup_->button(configuration.synchronization ? 0 : 1)->setChecked(true);
    speedSlider_->setValue(static_cast<int>(configuration.speed * 100));
    potionsSpin_->setValue(configuration.initialPotions);
    capacitySpin_->setValue(configuration.stationCapacity);
    seedSpin_->setValue(configuration.seed);
    cardsEnabled(configuration.mode == GameMode::Manual);
    rebuildPreview();
}

void SetupWidget::updateSpeedLabel(int value) {
    const double speed = value / 100.0;
    speedLabel_->setText(QStringLiteral("×%1").arg(speed, 0, 'f', 2));
    emit speedPreview(speed);
}

} // namespace bs

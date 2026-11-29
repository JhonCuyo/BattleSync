#include "CreditsWidget.h"

#include "Theme.h"
#include "components/GameWidgets.h"

#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace bs {

CreditsWidget::CreditsWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("pageCredits"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 14, 20, 14);
    root->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("BATTLESYNC"), this);
    title->setObjectName(QStringLiteral("title"));
    title->setFont(theme::displayFont(34));
    title->setAlignment(Qt::AlignCenter);
    auto* subtitle = new QLabel(QStringLiteral("CONCURRENT BOSS BATTLE"), this);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    subtitle->setAlignment(Qt::AlignCenter);
    auto* accent = new QFrame(this);
    accent->setObjectName(QStringLiteral("accentGold"));
    accent->setFixedHeight(2);
    root->addWidget(title);
    root->addWidget(subtitle);
    root->addWidget(accent);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("creditsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setAlignment(Qt::AlignHCenter);
    auto* content = new QFrame(scroll);
    content->setObjectName(QStringLiteral("panelSub"));
    content->setMaximumWidth(960);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(18, 14, 18, 14);
    layout->setSpacing(12);

    // Proyecto ------------------------------------------------------------
    auto* project = new QGroupBox(QStringLiteral("PROYECTO"), content);
    auto* projectLayout = new QVBoxLayout(project);
    projectLayout->setSpacing(6);
    const QStringList projectLines = {
        QStringLiteral("Trabajo final · Sistemas Operativos"),
        QStringLiteral("Escuela Profesional de Ingeniería de Sistemas"),
        QStringLiteral("Universidad Nacional de San Agustín de Arequipa"),
        QStringLiteral("Docente: Mag. Roni Guillermo Apaza Aceituno"),
        QStringLiteral("Tema: Videojuegos y acceso a datos compartidos")
    };
    for (const auto& line : projectLines) {
        auto* label = new QLabel(line, project);
        label->setWordWrap(true);
        projectLayout->addWidget(label);
    }
    layout->addWidget(project);

    // Integrantes ---------------------------------------------------------
    auto* team = new QGroupBox(QStringLiteral("INTEGRANTES"), content);
    auto* teamGrid = new QGridLayout(team);
    teamGrid->setSpacing(8);
    const QStringList members = {QStringLiteral("Diego"), QStringLiteral("Wilber"),
                                 QStringLiteral("Jerry"), QStringLiteral("Jhon"),
                                 QStringLiteral("Jaime")};
    for (int i = 0; i < members.size(); ++i) {
        auto* label = new QLabel(members.at(i), team);
        label->setObjectName(QStringLiteral("gold"));
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
        teamGrid->addWidget(label, i / 3, i % 3);
    }
    layout->addWidget(team);

    // Recursos ------------------------------------------------------------
    auto* resources = new QGroupBox(QStringLiteral("RECURSOS GRÁFICOS"), content);
    auto* resourcesLayout = new QVBoxLayout(resources);
    auto* note = new QLabel(
        QStringLiteral("Recursos gráficos originales generados localmente "
                       "(scripts/generate_assets.py)."), resources);
    note->setObjectName(QStringLiteral("hint"));
    note->setWordWrap(true);
    resourcesLayout->addWidget(note);
    layout->addWidget(resources);
    layout->addStretch(1);

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    auto* back = new ui::GameButton(QStringLiteral("VOLVER AL MENÚ"),
                                    ui::GameButton::Role::Ghost, QString(), this);
    back->setToolTip(QStringLiteral("Regresa al menú principal."));
    connect(back, &QPushButton::clicked, this, &CreditsWidget::backRequested);
    root->addWidget(back, 0, Qt::AlignCenter);
}

} // namespace bs

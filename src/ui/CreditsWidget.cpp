#include "CreditsWidget.h"
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace bs {

CreditsWidget::CreditsWidget(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);
    root->setAlignment(Qt::AlignCenter);
    root->setSpacing(10);

    auto* title = new QLabel(QStringLiteral("BATTLESYNC"), this);
    title->setObjectName(QStringLiteral("title"));
    title->setAlignment(Qt::AlignCenter);

    const QStringList lines = {
        QStringLiteral("Concurrent Boss Battle"),
        QStringLiteral("Trabajo final · Sistemas Operativos"),
        QStringLiteral("Escuela Profesional de Ingeniería de Sistemas"),
        QStringLiteral("Universidad Nacional de San Agustín de Arequipa"),
        QStringLiteral("Docente: Mag. Roni Guillermo Apaza Aceituno"),
        QStringLiteral("Tema: Videojuegos y acceso a datos compartidos"),
        QString(),
        QStringLiteral("Integrantes"),
        QStringLiteral("Diego · Wilber · Jerry · Jhon · Jaime")
    };
    for (const auto& line : lines) {
        auto* label = new QLabel(line, this);
        label->setAlignment(Qt::AlignCenter);
        if (line == QStringLiteral("Integrantes")) label->setObjectName(QStringLiteral("gold"));
        root->addWidget(label);
    }

    auto* note = new QLabel(
        QStringLiteral("Recursos gráficos originales generados localmente (scripts/generate_assets.py)."),
        this);
    note->setObjectName(QStringLiteral("hint"));
    note->setAlignment(Qt::AlignCenter);
    root->addWidget(note);

    auto* back = new QPushButton(QStringLiteral("Volver al menú"), this);
    connect(back, &QPushButton::clicked, this, &CreditsWidget::backRequested);
    root->addWidget(back, 0, Qt::AlignCenter);
}

} // namespace bs

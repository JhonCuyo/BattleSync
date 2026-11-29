#include "Theme.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QStringList>

namespace bs {
namespace theme {

QString styleSheet() {
    QFile file(QStringLiteral(":/styles/dark.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(file.readAll());
}

void apply(QApplication* application) {
    if (!application) return;
    application->setStyleSheet(styleSheet());
    application->setFont(textFont());
}

QFont displayFont(int pointSize, bool bold) {
    QFont font(QStringList{QStringLiteral("Palatino Linotype"), QStringLiteral("Georgia"),
                           QStringLiteral("Times New Roman")});
    font.setPointSize(pointSize);
    font.setBold(bold);
    font.setLetterSpacing(QFont::AbsoluteSpacing, 1);
    return font;
}

QFont textFont(int pointSize) {
    QFont font(QStringList{QStringLiteral("Segoe UI"), QStringLiteral("Arial")});
    font.setPointSize(pointSize);
    return font;
}

} // namespace theme
} // namespace bs

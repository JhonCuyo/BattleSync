#pragma once

#include <QString>

class QApplication;
class QFont;

namespace bs {
namespace theme {

// Paleta canónica de V3. El QSS y los componentes pintados usan estos mismos
// valores para que la identidad visual no dependa de copias dispersas.
namespace color {
constexpr const char* Abyss = "#08080A";
constexpr const char* Ash = "#18171C";
constexpr const char* Slate = "#24222A";
constexpr const char* Blood = "#8C2332";
constexpr const char* Gold = "#C6A15B";
constexpr const char* Arcane = "#7954A3";
constexpr const char* Vital = "#4F9870";
constexpr const char* Text = "#E8DFC9";
constexpr const char* Muted = "#9A9182";
constexpr const char* Line = "#3A3340";
} // namespace color

namespace spacing {
constexpr int Xs = 4;
constexpr int Sm = 8;
constexpr int Md = 12;
constexpr int Lg = 20;
constexpr int Xl = 32;
} // namespace spacing

QString styleSheet();
void apply(QApplication* application);
QFont displayFont(int pointSize = 18, bool bold = true);
QFont textFont(int pointSize = 10);

} // namespace theme
} // namespace bs

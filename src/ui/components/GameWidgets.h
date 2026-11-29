#pragma once

#include <QFrame>
#include <QPushButton>
#include <QString>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QPixmap;

namespace bs {
namespace ui {

// Botón temático. El rol se expone como propiedad dinámica para que el QSS
// pueda diferenciar acciones principales, navegación y acciones peligrosas.
class GameButton : public QPushButton {
    Q_OBJECT
public:
    enum class Role { Primary, Secondary, Navigation, Destructive, Ghost };
    Q_ENUM(Role)

    explicit GameButton(const QString& text, Role role = Role::Secondary,
                        const QString& iconPath = QString(), QWidget* parent = nullptr);

    void setRole(Role role);
    Role role() const { return role_; }

private:
    Role role_;
};

// Encabezado reutilizable para secciones de cualquier pantalla.
class SectionHeader : public QWidget {
    Q_OBJECT
public:
    explicit SectionHeader(const QString& title, const QString& subtitle = QString(),
                           QWidget* parent = nullptr);
    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);

private:
    QLabel* title_ = nullptr;
    QLabel* subtitle_ = nullptr;
};

// Barra pintada, con texto real y colores por función (jefe, héroe, recurso).
class HealthBar : public QWidget {
    Q_OBJECT
public:
    enum class Role { Boss, Hero, Resource };
    Q_ENUM(Role)

    explicit HealthBar(Role role = Role::Hero, QWidget* parent = nullptr);
    void setValues(int current, int maximum);
    void setRole(Role role);
    int current() const { return current_; }
    int maximum() const { return maximum_; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Role role_;
    int current_ = 0;
    int maximum_ = 1;
};

// Estado con símbolo y texto: nunca depende solo del color.
class StatusIndicator : public QWidget {
    Q_OBJECT
public:
    enum class State { Idle, Active, Waiting, Blocked, Success, Danger, Disabled };
    Q_ENUM(State)

    explicit StatusIndicator(const QString& text = QString(), State state = State::Idle,
                             QWidget* parent = nullptr);
    void setText(const QString& text);
    void setState(State state);

protected:
    void paintEvent(QPaintEvent* event) override;
    QSize sizeHint() const override;

private:
    QString text_;
    State state_;
};

// Tarjeta compacta de métrica para paneles técnicos y resultados.
class StatCard : public QFrame {
    Q_OBJECT
public:
    explicit StatCard(const QString& label, const QString& value = QString(),
                      const QString& accent = QStringLiteral("#C6A15B"), QWidget* parent = nullptr);
    void setValue(const QString& value);

private:
    QLabel* value_ = nullptr;
};

// Tarjeta seleccionable de héroe para la pantalla de selección.
class HeroCard : public QPushButton {
    Q_OBJECT
public:
    explicit HeroCard(const QString& name, const QString& heroClass, const QString& portraitPath,
                      QWidget* parent = nullptr);
    void setStats(const QString& line);
    void setDescription(const QString& description);

private:
    QLabel* portrait_ = nullptr;
    QLabel* stats_ = nullptr;
    QLabel* description_ = nullptr;
};

} // namespace ui
} // namespace bs

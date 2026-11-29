#pragma once
#include <QFrame>
#include <QSettings>
#include <QSize>

class QCheckBox;
class QComboBox;
class QSpinBox;

namespace bs {

// Solo se exponen opciones que QSettings persiste y la aplicación aplica
// realmente. BattleSync no incorpora audio, por lo que no hay controles de
// volumen.
class SettingsWidget : public QFrame {
    Q_OBJECT
public:
    explicit SettingsWidget(QWidget* parent = nullptr);

signals:
    void backRequested();
    void resolutionRequested(const QSize& size, bool fullScreen);
    void simulationDefaultsApplied(double speed, bool visualEffects);

private slots:
    void apply();
    void restore();

private:
    void buildUi();

    QSettings settings_;
    QComboBox* resolutionCombo_ = nullptr;
    QCheckBox* fullScreenCheck_ = nullptr;
    QSpinBox* defaultSpeed_ = nullptr;
    QCheckBox* visualEffects_ = nullptr;
};

} // namespace bs

#pragma once
#include <QFrame>
#include <QSettings>
#include <QSize>

class QCheckBox;
class QComboBox;
class QSlider;
class QSpinBox;

namespace bs {

// La configuración se persiste con QSettings. El proyecto no incorpora audio
// (ver docs/RECURSOS_Y_LICENCIAS.md): los controles de volumen quedan
// almacenados y listos para una futura capa de sonido.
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
    QSettings settings_;
    QComboBox* resolutionCombo_ = nullptr;
    QCheckBox* fullScreenCheck_ = nullptr;
    QSlider* masterVolume_ = nullptr;
    QSlider* effectsVolume_ = nullptr;
    QSlider* musicVolume_ = nullptr;
    QSpinBox* defaultSpeed_ = nullptr;
    QCheckBox* visualEffects_ = nullptr;
};

} // namespace bs

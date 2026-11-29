#pragma once
#include "GameConfiguration.h"
#include <QFrame>

class QCheckBox;
class QComboBox;
class QLabel;
class QSlider;
class QSpinBox;

namespace bs {

class SetupWidget : public QFrame {
    Q_OBJECT
public:
    explicit SetupWidget(QWidget* parent = nullptr);
    void setConfiguration(const GameConfiguration& configuration);

signals:
    void startRequested(const bs::GameConfiguration& configuration);
    void backRequested();
    void speedPreview(double speed);

private slots:
    void updateSpeedLabel(int value);

private:
    QComboBox* modeCombo_ = nullptr;
    QComboBox* classCombo_ = nullptr;
    QComboBox* difficultyCombo_ = nullptr;
    QCheckBox* syncCheck_ = nullptr;
    QSlider* speedSlider_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    QSpinBox* potionsSpin_ = nullptr;
    QSpinBox* capacitySpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
};

} // namespace bs

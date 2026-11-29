#pragma once
#include "GameConfiguration.h"
#include "components/GameWidgets.h"
#include <QFrame>
#include <QVector>

class QButtonGroup;
class QGroupBox;
class QLabel;
class QScrollArea;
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
    void onModeChanged(int id);
    void onHeroSelected(int id);
    void onDifficultySelected(int id);
    void onSyncSelected(int id);

private:
    void rebuildPreview();
    void cardsEnabled(bool enabled);

    QButtonGroup* modeGroup_ = nullptr;
    QButtonGroup* heroGroup_ = nullptr;
    QButtonGroup* difficultyGroup_ = nullptr;
    QButtonGroup* syncGroup_ = nullptr;
    QVector<ui::HeroCard*> heroCards_;
    QLabel* previewPortrait_ = nullptr;
    QLabel* previewName_ = nullptr;
    QLabel* previewSkill_ = nullptr;
    QLabel* modeHint_ = nullptr;
    QGroupBox* advancedGroup_ = nullptr;
    QSlider* speedSlider_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    QSpinBox* potionsSpin_ = nullptr;
    QSpinBox* capacitySpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QScrollArea* scrollArea_ = nullptr;
};

} // namespace bs

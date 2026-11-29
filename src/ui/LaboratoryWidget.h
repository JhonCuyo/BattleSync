#pragma once
#include "ExperimentRunner.h"
#include <QFrame>
#include <QPointer>
#include <QVector>

class QButtonGroup;
class QCheckBox;
class QLabel;
class QPlainTextEdit;
class QScrollArea;
class QSpinBox;
class QThread;
class QVBoxLayout;

namespace bs {

class CsvRepository;
class ExperimentWorker;
namespace ui {
class GameButton;
class MechanismStage;
class StatCard;
}

class LaboratoryWidget : public QFrame {
    Q_OBJECT
public:
    explicit LaboratoryWidget(CsvRepository& repository, QWidget* parent = nullptr);
    ~LaboratoryWidget() override;

signals:
    void backRequested();

private slots:
    void runExperiment();
    void cancelExperiment();
    void resetExperiment();
    void changeExperiment(int index);
    void onExperimentStarted(int index);
    void onExperimentProgress(int percent, const QString& message);
    void onExperimentFinished(const ExperimentResult& result);

private:
    void showExplanation(int index);
    void showResult(const ExperimentResult& result);
    void setControlsEnabled(bool enabled);
    ExperimentRequest request() const;

    CsvRepository& repository_;
    int experimentIndex_ = 0;
    QButtonGroup* experimentGroup_ = nullptr;
    QVector<ui::GameButton*> experimentButtons_;
    QCheckBox* syncCheck_ = nullptr;
    QSpinBox* workersSpin_ = nullptr;
    QSpinBox* capacitySpin_ = nullptr;
    QSpinBox* iterationsSpin_ = nullptr;
    QSpinBox* repetitionsSpin_ = nullptr;
    QLabel* explanationTitle_ = nullptr;
    QLabel* explanationText_ = nullptr;
    ui::MechanismStage* stage_ = nullptr;
    ui::StatCard* expectedCard_ = nullptr;
    ui::StatCard* obtainedCard_ = nullptr;
    QLabel* verdictLabel_ = nullptr;
    QLabel* detailsLabel_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    ui::GameButton* runButton_ = nullptr;
    ui::GameButton* cancelButton_ = nullptr;
    QScrollArea* scrollArea_ = nullptr;

    QThread* workerThread_ = nullptr;
    QPointer<ExperimentWorker> worker_;
};

} // namespace bs

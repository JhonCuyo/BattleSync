#pragma once
#include "ExperimentRunner.h"
#include <QFrame>
#include <QPointer>

class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QPlainTextEdit;
class QThread;
class QTreeWidget;

namespace bs {

class CsvRepository;
class ExperimentWorker;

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
    QComboBox* experimentCombo_ = nullptr;
    QCheckBox* syncCheck_ = nullptr;
    QSpinBox* workersSpin_ = nullptr;
    QSpinBox* capacitySpin_ = nullptr;
    QSpinBox* iterationsSpin_ = nullptr;
    QSpinBox* repetitionsSpin_ = nullptr;
    QLabel* explanation_ = nullptr;
    QLabel* progressLabel_ = nullptr;
    QProgressBar* progressBar_ = nullptr;
    QLabel* expectedLabel_ = nullptr;
    QLabel* obtainedLabel_ = nullptr;
    QLabel* verdictLabel_ = nullptr;
    QLabel* referenceLabel_ = nullptr;
    QTreeWidget* threadTree_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QPushButton* runButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;

    QThread* workerThread_ = nullptr;
    QPointer<ExperimentWorker> worker_;
};

} // namespace bs

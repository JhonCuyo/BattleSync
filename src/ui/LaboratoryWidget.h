#pragma once
#include "ExperimentRunner.h"
#include <QFrame>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QPlainTextEdit;
class QTreeWidget;

namespace bs {

class CsvRepository;

class LaboratoryWidget : public QFrame {
    Q_OBJECT
public:
    explicit LaboratoryWidget(CsvRepository& repository, QWidget* parent = nullptr);

signals:
    void backRequested();

private slots:
    void runExperiment();
    void resetExperiment();
    void changeExperiment(int index);

private:
    void showExplanation(int index);
    void showResult(const ExperimentResult& result);
    ExperimentRequest request() const;

    CsvRepository& repository_;
    QComboBox* experimentCombo_ = nullptr;
    QCheckBox* syncCheck_ = nullptr;
    QSpinBox* workersSpin_ = nullptr;
    QSpinBox* capacitySpin_ = nullptr;
    QSpinBox* iterationsSpin_ = nullptr;
    QSpinBox* repetitionsSpin_ = nullptr;
    QLabel* explanation_ = nullptr;
    QLabel* expectedLabel_ = nullptr;
    QLabel* obtainedLabel_ = nullptr;
    QLabel* verdictLabel_ = nullptr;
    QLabel* referenceLabel_ = nullptr;
    QTreeWidget* threadTree_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
};

} // namespace bs

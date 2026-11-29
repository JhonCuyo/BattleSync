#pragma once
#include "ExperimentRunner.h"
#include "GameWidgets.h"
#include <QWidget>
#include <QVector>

class QGridLayout;
class QLabel;
class QProgressBar;

namespace bs {
namespace ui {

// Escenario visual del laboratorio. Solo representa datos reales del
// ExperimentResult: estados de hilos, operación, resultado y espera.
class MechanismStage : public QWidget {
    Q_OBJECT
public:
    explicit MechanismStage(QWidget* parent = nullptr);

    void setProgress(int percent, const QString& message);
    void setResult(const ExperimentResult& result);
    void clear();

private:
    void ensureRows(int count);
    void setRow(int row, const QString& thread, const QString& state,
                const QString& operation, const QString& result, int waitMs);

    QLabel* status_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QGridLayout* lanes_ = nullptr;
    QVector<QLabel*> threadLabels_;
    QVector<ui::StatusIndicator*> stateLabels_;
    QVector<QLabel*> operationLabels_;
    QVector<QLabel*> resultLabels_;
    QVector<QLabel*> waitLabels_;
};

} // namespace ui
} // namespace bs

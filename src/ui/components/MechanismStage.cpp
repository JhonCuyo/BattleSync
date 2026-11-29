#include "MechanismStage.h"

#include "Theme.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QVBoxLayout>

namespace bs {
namespace {

ui::StatusIndicator::State stateFor(const QString& text) {
    if (text.contains(QStringLiteral("Finalizado"))) return ui::StatusIndicator::State::Success;
    if (text.contains(QStringLiteral("Esperando"))) return ui::StatusIndicator::State::Waiting;
    if (text.contains(QStringLiteral("Bloqueado"))) return ui::StatusIndicator::State::Blocked;
    if (text.contains(QStringLiteral("Error"))) return ui::StatusIndicator::State::Danger;
    if (text.contains(QStringLiteral("Ejecutando"))) return ui::StatusIndicator::State::Active;
    return ui::StatusIndicator::State::Idle;
}

} // namespace

namespace ui {

MechanismStage::MechanismStage(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("mechanismStage"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(7);

    auto* header = new QHBoxLayout();
    status_ = new QLabel(QStringLiteral("Listo para ejecutar"), this);
    status_->setObjectName(QStringLiteral("hint"));
    progress_ = new QProgressBar(this);
    progress_->setObjectName(QStringLiteral("labProgress"));
    progress_->setRange(0, 100);
    progress_->setValue(0);
    progress_->setFixedWidth(180);
    header->addWidget(status_, 1);
    header->addWidget(progress_);
    root->addLayout(header);

    lanes_ = new QGridLayout();
    lanes_->setHorizontalSpacing(8);
    lanes_->setVerticalSpacing(4);
    root->addLayout(lanes_, 1);
    ensureRows(8);
}

void MechanismStage::ensureRows(int count) {
    while (threadLabels_.size() < count) {
        const int row = threadLabels_.size();
        auto* thread = new QLabel(QStringLiteral("Hilo %1").arg(row), this);
        thread->setObjectName(QStringLiteral("heroClass"));
        thread->setFixedWidth(58);
        auto* state = new ui::StatusIndicator(QStringLiteral("Inactivo"),
                                              ui::StatusIndicator::State::Disabled, this);
        state->setMinimumWidth(110);
        auto* operation = new QLabel(QStringLiteral("—"), this);
        auto* result = new QLabel(QStringLiteral("—"), this);
        result->setObjectName(QStringLiteral("gold"));
        auto* wait = new QLabel(QStringLiteral("0 ms"), this);
        wait->setObjectName(QStringLiteral("hint"));
        wait->setFixedWidth(64);

        lanes_->addWidget(thread, row, 0);
        lanes_->addWidget(state, row, 1);
        lanes_->addWidget(operation, row, 2);
        lanes_->addWidget(result, row, 3);
        lanes_->addWidget(wait, row, 4);
        lanes_->setColumnStretch(2, 2);
        lanes_->setColumnStretch(3, 1);

        threadLabels_.push_back(thread);
        stateLabels_.push_back(state);
        operationLabels_.push_back(operation);
        resultLabels_.push_back(result);
        waitLabels_.push_back(wait);
    }
}

void MechanismStage::setRow(int row, const QString& thread, const QString& state,
                            const QString& operation, const QString& resultValue, int waitMs) {
    ensureRows(row + 1);
    threadLabels_[row]->setText(thread);
    stateLabels_[row]->setText(state.isEmpty() ? QStringLiteral("Inactivo") : state);
    stateLabels_[row]->setState(stateFor(state));
    operationLabels_[row]->setText(operation.isEmpty() ? QStringLiteral("—") : operation);
    resultLabels_[row]->setText(resultValue.isEmpty() ? QStringLiteral("—") : resultValue);
    waitLabels_[row]->setText(QStringLiteral("%1 ms").arg(waitMs));
}

void MechanismStage::setProgress(int percent, const QString& message) {
    progress_->setValue(qBound(0, percent, 100));
    status_->setText(message.isEmpty() ? QStringLiteral("Ejecutando…") : message);
}

void MechanismStage::setResult(const ExperimentResult& result) {
    progress_->setValue(100);
    status_->setText(QStringLiteral("Experimento finalizado · %1")
                         .arg(experimentStatusName(result.status)));
    for (int row = 0; row < qMax(8, result.threadStates.size()); ++row) {
        const bool hasData = row < result.threadStates.size();
        const auto& state = hasData ? result.threadStates[row] : ExperimentThreadState{};
        setRow(row,
               hasData ? QStringLiteral("Hilo %1").arg(state.id) : QStringLiteral("Hilo %1").arg(row),
               hasData ? state.state : QStringLiteral("Inactivo"),
               hasData ? state.operation : QString(),
               hasData ? state.result : QString(),
               hasData ? state.waitMs : 0);
    }
}

void MechanismStage::clear() {
    progress_->setValue(0);
    status_->setText(QStringLiteral("Listo para ejecutar"));
    for (int row = 0; row < threadLabels_.size(); ++row) {
        setRow(row, QStringLiteral("Hilo %1").arg(row), QStringLiteral("Inactivo"),
               QString(), QString(), 0);
    }
}

} // namespace ui
} // namespace bs

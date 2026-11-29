#include "LaboratoryWidget.h"
#include "CsvRepository.h"
#include "ExperimentWorker.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QThread>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUuid>
#include <QVBoxLayout>

namespace bs {

namespace {
const char* kExplanations[] = {
    "MÚTEX — Dos héroes atacan una vida compartida (100 HP). Sin exclusión mutua, las lecturas y "
    "escrituras se intercalan y una actualización se pierde. Con std::mutex el resultado es 30 HP.",
    "SEMÁFOROS — Cinco héroes compiten por una estación con capacidad limitada. El semáforo contador "
    "garantiza que nunca se supere la capacidad; los demás esperan un permiso y lo liberan al salir.",
    "MONITORES — Los hilos esperan dentro del monitor mientras no haya pociones. La variable de condición "
    "con predicado evita despertar espurios; notify_all() despierta a todos tras reponer recursos.",
    "SPINLOCKS — Se compara un spinlock (std::atomic_flag) con std::mutex bajo igual carga. El spinlock "
    "gira activamente: conviene en secciones muy breves; el mútex cede la CPU al contendor.",
    "PASO DE MENSAJES — Varios productores envían mensajes a una cola segura; un consumidor los procesa "
    "y close() permite un cierre ordenado sin perder los mensajes ya encolados.",
    "OPERACIONES ATÓMICAS — fetch_add es indivisible. Una pareja load/store, aunque ambos sean atómicos, "
    "no es atómica como operación compuesta y pierde incrementos bajo contención."
};
} // namespace

LaboratoryWidget::LaboratoryWidget(CsvRepository& repository, QWidget* parent)
    : QFrame(parent), repository_(repository) {
    setObjectName(QStringLiteral("panel"));
    auto* root = new QVBoxLayout(this);

    auto* title = new QLabel(QStringLiteral("LABORATORIO DE CONCURRENCIA"), this);
    title->setObjectName(QStringLiteral("title"));
    title->setAlignment(Qt::AlignCenter);
    root->addWidget(title);

    auto* configuration = new QGroupBox(QStringLiteral("Configuración del experimento"), this);
    auto* form = new QFormLayout(configuration);
    experimentCombo_ = new QComboBox(configuration);
    experimentCombo_->addItems({
        QStringLiteral("1 · Mútex — actualización perdida"),
        QStringLiteral("2 · Semáforos — estación de curación"),
        QStringLiteral("3 · Monitores — espera y notificación"),
        QStringLiteral("4 · Spinlocks — comparativa con mútex"),
        QStringLiteral("5 · Paso de mensajes — productores/consumidor"),
        QStringLiteral("6 · Operaciones atómicas — incrementos")
    });
    form->addRow(QStringLiteral("Experimento:"), experimentCombo_);

    syncCheck_ = new QCheckBox(QStringLiteral("Mecanismo de sincronización activado"), configuration);
    syncCheck_->setChecked(true);
    form->addRow(QStringLiteral("Modo:"), syncCheck_);

    workersSpin_ = new QSpinBox(configuration);
    workersSpin_->setRange(2, 8);
    workersSpin_->setValue(5);
    form->addRow(QStringLiteral("Número de hilos:"), workersSpin_);

    capacitySpin_ = new QSpinBox(configuration);
    capacitySpin_->setRange(1, 4);
    capacitySpin_->setValue(2);
    form->addRow(QStringLiteral("Capacidad / pociones:"), capacitySpin_);

    iterationsSpin_ = new QSpinBox(configuration);
    iterationsSpin_->setRange(100, 20000);
    iterationsSpin_->setValue(2000);
    form->addRow(QStringLiteral("Operaciones:"), iterationsSpin_);

    repetitionsSpin_ = new QSpinBox(configuration);
    repetitionsSpin_->setRange(1, 6);
    repetitionsSpin_->setValue(2);
    form->addRow(QStringLiteral("Repeticiones:"), repetitionsSpin_);
    root->addWidget(configuration);

    explanation_ = new QLabel(this);
    explanation_->setWordWrap(true);
    explanation_->setObjectName(QStringLiteral("gold"));
    root->addWidget(explanation_);

    auto* buttons = new QHBoxLayout();
    runButton_ = new QPushButton(QStringLiteral("EJECUTAR EXPERIMENTO"), this);
    runButton_->setObjectName(QStringLiteral("primary"));
    cancelButton_ = new QPushButton(QStringLiteral("Cancelar"), this);
    cancelButton_->setEnabled(false);
    auto* resetButton = new QPushButton(QStringLiteral("Reiniciar"), this);
    auto* backButton = new QPushButton(QStringLiteral("Volver al menú"), this);
    connect(runButton_, &QPushButton::clicked, this, &LaboratoryWidget::runExperiment);
    connect(cancelButton_, &QPushButton::clicked, this, &LaboratoryWidget::cancelExperiment);
    connect(resetButton, &QPushButton::clicked, this, &LaboratoryWidget::resetExperiment);
    connect(backButton, &QPushButton::clicked, this, &LaboratoryWidget::backRequested);
    connect(experimentCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &LaboratoryWidget::changeExperiment);
    buttons->addWidget(runButton_);
    buttons->addWidget(cancelButton_);
    buttons->addWidget(resetButton);
    buttons->addStretch();
    buttons->addWidget(backButton);
    root->addLayout(buttons);

    progressBar_ = new QProgressBar(this);
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    progressLabel_ = new QLabel(QStringLiteral("Estado: listo"), this);
    progressLabel_->setObjectName(QStringLiteral("hint"));
    root->addWidget(progressBar_);
    root->addWidget(progressLabel_);

    expectedLabel_ = new QLabel(QStringLiteral("Resultado esperado: —"), this);
    obtainedLabel_ = new QLabel(QStringLiteral("Resultado obtenido: —"), this);
    verdictLabel_ = new QLabel(QStringLiteral("Estado: —"), this);
    referenceLabel_ = new QLabel(QStringLiteral("Referencia: —"), this);
    referenceLabel_->setObjectName(QStringLiteral("hint"));
    for (auto* label : {expectedLabel_, obtainedLabel_, verdictLabel_, referenceLabel_}) {
        label->setWordWrap(true);
        root->addWidget(label);
    }

    auto* lower = new QHBoxLayout();
    threadTree_ = new QTreeWidget(this);
    threadTree_->setColumnCount(5);
    threadTree_->setHeaderLabels({QStringLiteral("Hilo"), QStringLiteral("Estado"),
                                  QStringLiteral("Operación"), QStringLiteral("Resultado"),
                                  QStringLiteral("Espera (ms)")});
    threadTree_->setRootIsDecorated(false);
    log_ = new QPlainTextEdit(this);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(240);
    lower->addWidget(threadTree_, 1);
    lower->addWidget(log_, 2);
    root->addLayout(lower, 1);

    changeExperiment(0);
}

LaboratoryWidget::~LaboratoryWidget() {
    if (worker_) worker_->requestCancel();
    if (workerThread_) {
        workerThread_->quit();
        workerThread_->wait(2000);
    }
}

ExperimentRequest LaboratoryWidget::request() const {
    ExperimentRequest r;
    r.index = experimentCombo_->currentIndex();
    r.synchronized = syncCheck_->isChecked();
    r.workers = workersSpin_->value();
    r.capacity = capacitySpin_->value();
    r.iterations = iterationsSpin_->value();
    r.repetitions = repetitionsSpin_->value();
    return r;
}

void LaboratoryWidget::showExplanation(int index) {
    if (index < 0 || index >= 6) return;
    explanation_->setText(QString::fromUtf8(kExplanations[index]));
}

void LaboratoryWidget::changeExperiment(int index) {
    showExplanation(index);
    resetExperiment();
}

void LaboratoryWidget::resetExperiment() {
    expectedLabel_->setText(QStringLiteral("Resultado esperado: —"));
    obtainedLabel_->setText(QStringLiteral("Resultado obtenido: —"));
    verdictLabel_->setText(QStringLiteral("Estado: —"));
    verdictLabel_->setStyleSheet(QString());
    referenceLabel_->setText(QStringLiteral("Referencia: —"));
    progressLabel_->setText(QStringLiteral("Estado: listo"));
    progressBar_->setValue(0);
    threadTree_->clear();
    log_->clear();
}

void LaboratoryWidget::setControlsEnabled(bool enabled) {
    experimentCombo_->setEnabled(enabled);
    syncCheck_->setEnabled(enabled);
    workersSpin_->setEnabled(enabled);
    capacitySpin_->setEnabled(enabled);
    iterationsSpin_->setEnabled(enabled);
    repetitionsSpin_->setEnabled(enabled);
    runButton_->setEnabled(enabled);
    cancelButton_->setEnabled(!enabled);
}

void LaboratoryWidget::runExperiment() {
    if (workerThread_ && workerThread_->isRunning()) return;
    const ExperimentRequest config = request();
    resetExperiment();
    setControlsEnabled(false);

    workerThread_ = new QThread(this);
    worker_ = new ExperimentWorker();
    worker_->moveToThread(workerThread_);

    connect(worker_, &ExperimentWorker::started, this, &LaboratoryWidget::onExperimentStarted);
    connect(worker_, &ExperimentWorker::progress, this, &LaboratoryWidget::onExperimentProgress);
    connect(worker_, &ExperimentWorker::finished, this, &LaboratoryWidget::onExperimentFinished);
    connect(worker_, &ExperimentWorker::finished, workerThread_, &QThread::quit);
    connect(worker_, &ExperimentWorker::cancelled, this, [this] {
        progressLabel_->setText(QStringLiteral("Cancelando hilos…"));
    });
    connect(workerThread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(workerThread_, &QThread::finished, this, [this] {
        if (workerThread_) {
            workerThread_->deleteLater();
            workerThread_ = nullptr;
        }
    });

    workerThread_->start();
    QMetaObject::invokeMethod(worker_, [worker = worker_, config] { worker->run(config); },
                              Qt::QueuedConnection);
}

void LaboratoryWidget::cancelExperiment() {
    if (!worker_) return;
    worker_->requestCancel();
    progressLabel_->setText(QStringLiteral("Cancelando hilos…"));
    cancelButton_->setEnabled(false);
}

void LaboratoryWidget::onExperimentStarted(int index) {
    progressLabel_->setText(QStringLiteral("Ejecutando experimento %1 en QThread").
                            arg(index + 1));
}

void LaboratoryWidget::onExperimentProgress(int percent, const QString& message) {
    progressBar_->setValue(std::clamp(percent, 0, 100));
    progressLabel_->setText(message);
}

void LaboratoryWidget::onExperimentFinished(const ExperimentResult& result) {
    showResult(result);
    setControlsEnabled(true);

    if (result.status != ExperimentStatus::Cancelled) {
        ExperimentRecord record;
        record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        record.date = QDateTime::currentDateTime().toString(Qt::ISODate);
        record.experiment = result.name;
        record.configuration = result.configuration;
        record.synchronized = result.synchronized ? QStringLiteral("Activada")
                                                  : QStringLiteral("Desactivada");
        record.expected = result.expected;
        record.obtained = result.obtained;
        record.passed = experimentStatusName(result.status);
        record.details = result.details;
        repository_.saveExperiment(record);
    } else {
        progressLabel_->setText(QStringLiteral("Experimento cancelado"));
    }
}

void LaboratoryWidget::showResult(const ExperimentResult& result) {
    expectedLabel_->setText(QStringLiteral("Resultado esperado: %1").arg(result.expected));
    obtainedLabel_->setText(QStringLiteral("Resultado obtenido: %1").arg(result.obtained));

    const bool success = result.status == ExperimentStatus::Passed
                         || result.status == ExperimentStatus::ExpectedMismatch;
    verdictLabel_->setText(QStringLiteral("ESTADO: %1").arg(experimentStatusName(result.status)));
    verdictLabel_->setStyleSheet(success ? QStringLiteral("color: #8fd6a2; font-weight: bold;")
                                         : QStringLiteral("color: #ff6a6a; font-weight: bold;"));
    referenceLabel_->setText(QStringLiteral("Mecanismo: %1\nCódigo: %2\n%3")
                                 .arg(result.mechanism, result.sourceReference, result.details));

    threadTree_->clear();
    for (const auto& state : result.threadStates) {
        auto* item = new QTreeWidgetItem({
            QStringLiteral("Hilo %1").arg(state.id), state.state, state.operation,
            state.result, QString::number(state.waitMs)
        });
        threadTree_->addTopLevelItem(item);
    }
    log_->clear();
    for (const auto& line : result.log) log_->appendPlainText(line);
}

} // namespace bs

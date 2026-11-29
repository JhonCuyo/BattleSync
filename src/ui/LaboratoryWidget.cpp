#include "LaboratoryWidget.h"

#include "CsvRepository.h"
#include "ExperimentWorker.h"
#include "Theme.h"
#include "components/GameWidgets.h"
#include "components/MechanismStage.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyle>
#include <QThread>
#include <QVBoxLayout>
#include <QUuid>
#include <algorithm>

namespace bs {
namespace {

const char* kNames[] = {
    "Mútex — actualización perdida",
    "Semáforos — estación de curación",
    "Monitores — espera y notificación",
    "Spinlocks — comparativa con mútex",
    "Paso de mensajes — productores/consumidor",
    "Operaciones atómicas — incrementos"
};

const char* kIcons[] = {
    "shield", "resource", "clock", "critical", "arrow", "ring"
};

const char* kExplanations[] = {
    "Dos héroes atacan una vida compartida (100 HP). Sin exclusión mutua, las lecturas y "
    "escrituras se intercalan y una actualización se pierde. Con std::mutex el resultado es 30 HP.",
    "Cinco héroes compiten por una estación con capacidad limitada. El semáforo contador "
    "garantiza que nunca se supere la capacidad; los demás esperan un permiso y lo liberan al salir.",
    "Los hilos esperan dentro del monitor mientras no haya pociones. La variable de condición "
    "con predicado evita despertar espurios; notify_all() despierta a todos tras reponer recursos.",
    "Se compara un spinlock (std::atomic_flag) con std::mutex bajo igual carga. El spinlock "
    "gira activamente: conviene en secciones muy breves; el mútex cede la CPU al contendor.",
    "Varios productores envían mensajes a una cola segura; un consumidor los procesa "
    "y close() permite un cierre ordenado sin perder los mensajes ya encolados.",
    "fetch_add es indivisible. Una pareja load/store, aunque ambos sean atómicos, "
    "no es atómica como operación compuesta y pierde incrementos bajo contención."
};

QString iconPath(const char* name) {
    return QStringLiteral(":/assets/icons/%1.svg").arg(QString::fromLatin1(name));
}

} // namespace

LaboratoryWidget::LaboratoryWidget(CsvRepository& repository, QWidget* parent)
    : QFrame(parent), repository_(repository) {
    setObjectName(QStringLiteral("pageLaboratory"));

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(12);

    // Navegación por mecanismos ------------------------------------------
    auto* nav = new QFrame(this);
    nav->setObjectName(QStringLiteral("panelSub"));
    nav->setFixedWidth(286);
    auto* navLayout = new QVBoxLayout(nav);
    navLayout->setContentsMargins(12, 14, 12, 14);
    navLayout->setSpacing(7);
    navLayout->addWidget(new ui::SectionHeader(
        QStringLiteral("MECANISMOS"),
        QStringLiteral("Seis experimentos con hilos reales."), nav));

    experimentGroup_ = new QButtonGroup(nav);
    for (int i = 0; i < 6; ++i) {
        auto* button = new ui::GameButton(QString::fromLatin1(kNames[i]),
                                          ui::GameButton::Role::Navigation,
                                          iconPath(kIcons[i]), nav);
        button->setCheckable(true);
        button->setToolTip(QStringLiteral("Seleccionar el experimento %1").arg(i + 1));
        experimentGroup_->addButton(button, i);
        experimentButtons_.push_back(button);
        navLayout->addWidget(button);
    }
    experimentGroup_->button(0)->setChecked(true);
    connect(experimentGroup_, &QButtonGroup::idClicked,
            this, &LaboratoryWidget::changeExperiment);

    navLayout->addStretch(1);
    auto* back = new ui::GameButton(QStringLiteral("Volver al menú"),
                                    ui::GameButton::Role::Ghost,
                                    QStringLiteral(":/assets/icons/nav_exit.svg"), nav);
    connect(back, &QPushButton::clicked, this, &LaboratoryWidget::backRequested);
    navLayout->addWidget(back);
    root->addWidget(nav);

    // Contenido -----------------------------------------------------------
    scrollArea_ = new QScrollArea(this);
    scrollArea_->setWidgetResizable(true);
    scrollArea_->setFrameShape(QFrame::NoFrame);
    auto* content = new QFrame(scrollArea_);
    content->setObjectName(QStringLiteral("panelSub"));
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(16, 12, 16, 14);
    layout->setSpacing(10);

    layout->addWidget(new ui::SectionHeader(
        QStringLiteral("LABORATORIO DE CONCURRENCIA"),
        QStringLiteral("Cada resultado y cada hilo mostrado procede del experimento ejecutado."),
        content));

    auto* explanation = new QFrame(content);
    explanation->setObjectName(QStringLiteral("panel"));
    auto* explanationLayout = new QVBoxLayout(explanation);
    explanationLayout->setContentsMargins(14, 10, 14, 10);
    explanationLayout->setSpacing(4);
    explanationTitle_ = new QLabel(explanation);
    explanationTitle_->setObjectName(QStringLiteral("sectionTitle"));
    explanationTitle_->setFont(theme::displayFont(17));
    explanationText_ = new QLabel(explanation);
    explanationText_->setObjectName(QStringLiteral("hint"));
    explanationText_->setWordWrap(true);
    explanationLayout->addWidget(explanationTitle_);
    explanationLayout->addWidget(explanationText_);
    layout->addWidget(explanation);

    auto* config = new QGroupBox(QStringLiteral("CONFIGURACIÓN DEL EXPERIMENTO"), content);
    auto* configLayout = new QHBoxLayout(config);
    configLayout->setSpacing(10);
    syncCheck_ = new QCheckBox(QStringLiteral("Sincronización activada"), config);
    syncCheck_->setChecked(true);
    syncCheck_->setToolTip(QStringLiteral("Activa el mecanismo real bajo estudio; al desactivarlo se observa la inconsistencia esperada."));
    configLayout->addWidget(syncCheck_);

    auto* grid = new QGridLayout();
    workersSpin_ = new QSpinBox(config);
    workersSpin_->setRange(2, 8);
    workersSpin_->setValue(5);
    workersSpin_->setToolTip(QStringLiteral("Número real de hilos del experimento."));
    capacitySpin_ = new QSpinBox(config);
    capacitySpin_->setRange(1, 4);
    capacitySpin_->setValue(2);
    capacitySpin_->setToolTip(QStringLiteral("Capacidad real de la estación o número de pociones."));
    iterationsSpin_ = new QSpinBox(config);
    iterationsSpin_->setRange(100, 20000);
    iterationsSpin_->setValue(2000);
    iterationsSpin_->setToolTip(QStringLiteral("Operaciones a realizar por hilo."));
    repetitionsSpin_ = new QSpinBox(config);
    repetitionsSpin_->setRange(1, 6);
    repetitionsSpin_->setValue(2);
    repetitionsSpin_->setToolTip(QStringLiteral("Repeticiones independientes de la medición."));

    grid->addWidget(new QLabel(QStringLiteral("Hilos"), config), 0, 0);
    grid->addWidget(workersSpin_, 0, 1);
    grid->addWidget(new QLabel(QStringLiteral("Capacidad"), config), 0, 2);
    grid->addWidget(capacitySpin_, 0, 3);
    grid->addWidget(new QLabel(QStringLiteral("Operaciones"), config), 1, 0);
    grid->addWidget(iterationsSpin_, 1, 1);
    grid->addWidget(new QLabel(QStringLiteral("Repeticiones"), config), 1, 2);
    grid->addWidget(repetitionsSpin_, 1, 3);
    configLayout->addLayout(grid, 1);
    layout->addWidget(config);

    auto* buttons = new QHBoxLayout();
    runButton_ = new ui::GameButton(QStringLiteral("EJECUTAR EXPERIMENTO"),
                                    ui::GameButton::Role::Primary,
                                    QStringLiteral(":/assets/icons/nav_play.svg"), content);
    cancelButton_ = new ui::GameButton(QStringLiteral("Cancelar"),
                                       ui::GameButton::Role::Destructive,
                                       QStringLiteral(":/assets/icons/nav_exit.svg"), content);
    auto* reset = new ui::GameButton(QStringLiteral("Reiniciar"),
                                     ui::GameButton::Role::Ghost, QString(), content);
    cancelButton_->setEnabled(false);
    connect(runButton_, &QPushButton::clicked, this, &LaboratoryWidget::runExperiment);
    connect(cancelButton_, &QPushButton::clicked, this, &LaboratoryWidget::cancelExperiment);
    connect(reset, &QPushButton::clicked, this, &LaboratoryWidget::resetExperiment);
    buttons->addWidget(runButton_);
    buttons->addWidget(cancelButton_);
    buttons->addWidget(reset);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    auto* stageFrame = new QFrame(content);
    stageFrame->setObjectName(QStringLiteral("panel"));
    auto* stageLayout = new QVBoxLayout(stageFrame);
    stageLayout->setContentsMargins(4, 4, 4, 4);
    stage_ = new ui::MechanismStage(stageFrame);
    stageLayout->addWidget(stage_);
    layout->addWidget(stageFrame, 1);

    auto* results = new QHBoxLayout();
    expectedCard_ = new ui::StatCard(QStringLiteral("Resultado esperado"), QStringLiteral("—"),
                                     QStringLiteral("#C6A15B"), content);
    obtainedCard_ = new ui::StatCard(QStringLiteral("Resultado obtenido"), QStringLiteral("—"),
                                     QStringLiteral("#C6A15B"), content);
    results->addWidget(expectedCard_);
    results->addWidget(obtainedCard_);
    layout->addLayout(results);

    verdictLabel_ = new QLabel(QStringLiteral("Estado: —"), content);
    verdictLabel_->setObjectName(QStringLiteral("hint"));
    verdictLabel_->setWordWrap(true);
    detailsLabel_ = new QLabel(QStringLiteral("Referencia: —"), content);
    detailsLabel_->setObjectName(QStringLiteral("hint"));
    detailsLabel_->setWordWrap(true);
    layout->addWidget(verdictLabel_);
    layout->addWidget(detailsLabel_);

    layout->addWidget(new QLabel(QStringLiteral("REGISTRO REAL DEL EXPERIMENTO"), content));
    log_ = new QPlainTextEdit(content);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(240);
    log_->setMinimumHeight(100);
    layout->addWidget(log_, 1);

    scrollArea_->setWidget(content);
    root->addWidget(scrollArea_, 1);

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
    r.index = experimentIndex_;
    r.synchronized = syncCheck_->isChecked();
    r.workers = workersSpin_->value();
    r.capacity = capacitySpin_->value();
    r.iterations = iterationsSpin_->value();
    r.repetitions = repetitionsSpin_->value();
    return r;
}

void LaboratoryWidget::showExplanation(int index) {
    if (index < 0 || index >= 6) return;
    explanationTitle_->setText(QString::fromLatin1(kNames[index]));
    explanationText_->setText(QString::fromUtf8(kExplanations[index]));
}

void LaboratoryWidget::changeExperiment(int index) {
    if (index < 0 || index >= 6) return;
    experimentIndex_ = index;
    showExplanation(index);
    resetExperiment();
}

void LaboratoryWidget::resetExperiment() {
    expectedCard_->setValue(QStringLiteral("—"));
    obtainedCard_->setValue(QStringLiteral("—"));
    verdictLabel_->setObjectName(QStringLiteral("hint"));
    verdictLabel_->setText(QStringLiteral("Estado: —"));
    verdictLabel_->style()->unpolish(verdictLabel_);
    verdictLabel_->style()->polish(verdictLabel_);
    detailsLabel_->setText(QStringLiteral("Referencia: —"));
    stage_->clear();
    log_->clear();
}

void LaboratoryWidget::setControlsEnabled(bool enabled) {
    syncCheck_->setEnabled(enabled);
    workersSpin_->setEnabled(enabled);
    capacitySpin_->setEnabled(enabled);
    iterationsSpin_->setEnabled(enabled);
    repetitionsSpin_->setEnabled(enabled);
    runButton_->setEnabled(enabled);
    cancelButton_->setEnabled(!enabled);
    for (auto* button : experimentButtons_) button->setEnabled(enabled);
}

void LaboratoryWidget::runExperiment() {
    if (workerThread_ && workerThread_->isRunning()) return;
    const ExperimentRequest config = request();
    resetExperiment();
    setControlsEnabled(false);
    stage_->setProgress(0, QStringLiteral("Preparando hilos…"));

    workerThread_ = new QThread(this);
    worker_ = new ExperimentWorker();
    worker_->moveToThread(workerThread_);

    connect(worker_, &ExperimentWorker::started, this, &LaboratoryWidget::onExperimentStarted);
    connect(worker_, &ExperimentWorker::progress, this, &LaboratoryWidget::onExperimentProgress);
    connect(worker_, &ExperimentWorker::finished, this, &LaboratoryWidget::onExperimentFinished);
    connect(worker_, &ExperimentWorker::finished, workerThread_, &QThread::quit);
    connect(worker_, &ExperimentWorker::cancelled, this, [this] {
        stage_->setProgress(0, QStringLiteral("Cancelando hilos…"));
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
    stage_->setProgress(0, QStringLiteral("Cancelando hilos…"));
    cancelButton_->setEnabled(false);
}

void LaboratoryWidget::onExperimentStarted(int index) {
    stage_->setProgress(0, QStringLiteral("Ejecutando experimento %1 en QThread…").arg(index + 1));
}

void LaboratoryWidget::onExperimentProgress(int percent, const QString& message) {
    stage_->setProgress(std::clamp(percent, 0, 100), message);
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
    }
}

void LaboratoryWidget::showResult(const ExperimentResult& result) {
    expectedCard_->setValue(result.expected);
    obtainedCard_->setValue(result.obtained);

    const bool success = result.status == ExperimentStatus::Passed
                         || result.status == ExperimentStatus::ExpectedMismatch;
    verdictLabel_->setObjectName(success ? QStringLiteral("victory")
                                         : QStringLiteral("danger"));
    verdictLabel_->setText(QStringLiteral("ESTADO: %1").arg(experimentStatusName(result.status)));
    verdictLabel_->style()->unpolish(verdictLabel_);
    verdictLabel_->style()->polish(verdictLabel_);
    detailsLabel_->setText(QStringLiteral("Mecanismo: %1 · Código: %2%3")
                               .arg(result.mechanism, result.sourceReference,
                                    result.details.isEmpty() ? QString()
                                                             : QStringLiteral("\n%1").arg(result.details)));

    stage_->setResult(result);
    log_->clear();
    for (const auto& line : result.log) log_->appendPlainText(line);
}

} // namespace bs

#include "CsvRepository.h"
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <algorithm>

namespace bs {

namespace {
const char* kMatchHeader =
    "id,fecha,modo,sincronizacion,dificultad,duracion_ms,resultado,vida_jefe,vida_jefe_max,"
    "heroes_vivos,daño_total,curacion_total,pociones_usadas,conflictos,hilos_activos,hilos_esperando";
const char* kCharacterHeader =
    "partida_id,personaje,clase,vida,vida_max,dano_causado,dano_recibido,curacion,ataques,"
    "especiales,pociones,recompensas,inventario";
const char* kStatisticsHeader =
    "partida_id,adquisiciones_bloqueos,liberaciones_bloqueos,mensajes_publicados,mensajes_procesados,"
    "secciones_criticas,spin_operaciones,daño_total,curacion_total";
const char* kEventsHeader =
    "partida_id,evento_id,tiempo_ms,tipo,actor,objetivo,valor,texto,mecanismo";
const char* kExperimentsHeader =
    "id,fecha,experimento,configuracion,sincronizado,esperado,obtenido,resultado,detalles";

QString defaultDirectory() {
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (path.isEmpty()) path = QDir::homePath() + QStringLiteral("/BattleSync");
    return path;
}
} // namespace

CsvRepository::CsvRepository() : CsvRepository(defaultDirectory()) {}

CsvRepository::CsvRepository(const QString& directory)
    : directory_(QDir::cleanPath(directory)) {
    if (directory_.isEmpty()) directory_ = defaultDirectory();
    QDir().mkpath(directory_);
    ensureHeaders();
}

QString CsvRepository::matchesPath() const { return directory_ + QStringLiteral("/partidas.csv"); }
QString CsvRepository::charactersPath() const { return directory_ + QStringLiteral("/personajes.csv"); }
QString CsvRepository::statisticsPath() const { return directory_ + QStringLiteral("/estadisticas.csv"); }
QString CsvRepository::eventsPath() const { return directory_ + QStringLiteral("/eventos.csv"); }
QString CsvRepository::experimentsPath() const { return directory_ + QStringLiteral("/experimentos.csv"); }

void CsvRepository::ensureHeaders() const {
    struct Header { QString path; const char* line; };
    const Header headers[] = {
        {matchesPath(), kMatchHeader}, {charactersPath(), kCharacterHeader},
        {statisticsPath(), kStatisticsHeader}, {eventsPath(), kEventsHeader},
        {experimentsPath(), kExperimentsHeader}
    };
    for (const auto& header : headers) {
        QFile file(header.path);
        if (file.exists() && file.size() > 0) continue;
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream stream(&file);
            stream << QString::fromUtf8(header.line) << u'\n';
            stream.flush();
            file.close();
        }
    }
}

QString CsvRepository::escapeField(QString field) {
    field.replace(u'"', QStringLiteral("\"\""));
    if (field.contains(u',') || field.contains(u'\n') || field.contains(u'"')) {
        QString quoted;
        quoted += u'"';
        quoted += field;
        quoted += u'"';
        return quoted;
    }
    return field;
}

QStringList CsvRepository::parseLine(const QString& line) {
    QStringList fields;
    QString current;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (ch == u'"') {
            if (quoted && i + 1 < line.size() && line.at(i + 1) == u'"') {
                current += u'"';
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (ch == u',' && !quoted) {
            fields.push_back(current);
            current.clear();
        } else {
            current += ch;
        }
    }
    fields.push_back(current);
    return fields;
}

QVector<QStringList> CsvRepository::readRows(const QString& path) {
    QVector<QStringList> rows;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return rows;
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    bool first = true;
    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        if (first) { first = false; continue; }
        if (line.trimmed().isEmpty()) continue;
        rows.push_back(parseLine(line));
    }
    return rows;
}

bool CsvRepository::appendLines(const QString& path, const QStringList& lines, QString* error) {
    QByteArray existing;
    QFile input(path);
    if (input.exists()) {
        if (!input.open(QIODevice::ReadOnly)) {
            if (error) *error = input.errorString();
            return false;
        }
        existing = input.readAll();
        input.close();
        if (!existing.isEmpty() && !existing.endsWith('\n')) existing.append('\n');
    }

    // QSaveFile: se escribe un archivo temporal y se reemplaza el original
    // solo si todo el contenido se escribió correctamente.
    QSaveFile output(path);
    output.setDirectWriteFallback(false);
    if (!output.open(QIODevice::WriteOnly)) {
        if (error) *error = output.errorString();
        return false;
    }
    output.write(existing);
    QTextStream stream(&output);
    stream.setEncoding(QStringConverter::Utf8);
    for (const auto& line : lines) stream << line << u'\n';
    stream.flush();
    if (!output.commit()) {
        if (error) *error = output.errorString();
        return false;
    }
    return true;
}

namespace {
QString joinFields(const QStringList& fields) {
    QStringList escaped;
    escaped.reserve(fields.size());
    for (const auto& field : fields) escaped.push_back(CsvRepository::escapeField(field));
    return escaped.join(u',');
}
} // namespace

bool CsvRepository::saveMatch(const QString& matchId, const GameSnapshot& snapshot,
                              const QVector<GameEvent>& events) {
    std::lock_guard lock(mutex_);
    ensureHeaders();
    lastError_.clear();
    if (snapshot.outcome == Outcome::Ongoing || snapshot.outcome == Outcome::Cancelled) {
        lastError_ = QStringLiteral("Partida no finalizada: no se persiste");
        return false;
    }

    const QString date = QDateTime::currentDateTime().toString(Qt::ISODate);
    const QString outcome = snapshot.outcome == Outcome::Victory ? QStringLiteral("Victoria")
                          : snapshot.outcome == Outcome::Defeat ? QStringLiteral("Derrota")
                                                                : QStringLiteral("Cancelado");

    QStringList matchLines;
    matchLines << joinFields({
        matchId, date,
        snapshot.mode == GameMode::Manual ? QStringLiteral("Manual") : QStringLiteral("Automático"),
        snapshot.synchronization ? QStringLiteral("Activada") : QStringLiteral("Desactivada"),
        snapshot.difficultyName, QString::number(snapshot.elapsedMs), outcome,
        QString::number(snapshot.boss.hp), QString::number(snapshot.boss.maxHp),
        QString::number(snapshot.stats.heroesAlive),
        QString::number(snapshot.stats.totalDamage), QString::number(snapshot.stats.totalHealing),
        QString::number(snapshot.stats.totalPotionsUsed), QString::number(snapshot.sync.conflicts),
        QString::number(snapshot.stats.threadsActive), QString::number(snapshot.stats.threadsWaiting)
    });

    QStringList characterLines;
    for (const auto& hero : snapshot.heroes) {
        QStringList items;
        for (int id : hero.inventory) items << QString::number(id);
        characterLines << joinFields({
            matchId, hero.name, heroClassName(hero.heroClass), QString::number(hero.hp),
            QString::number(hero.maxHp), QString::number(hero.damageDealt),
            QString::number(hero.damageTaken), QString::number(hero.healingDone),
            QString::number(hero.attacks), QString::number(hero.specials),
            QString::number(hero.potionsUsed), QString::number(hero.rewards),
            items.join(u',')
        });
    }

    const QStringList statisticsLines {
        joinFields({
            matchId, QString::number(snapshot.sync.lockAcquisitions),
            QString::number(snapshot.sync.lockReleases),
            QString::number(snapshot.sync.messagesPublished),
            QString::number(snapshot.sync.messagesProcessed),
            QString::number(snapshot.sync.criticalSections),
            QString::number(snapshot.sync.spinOperations),
            QString::number(snapshot.stats.totalDamage),
            QString::number(snapshot.stats.totalHealing)
        })
    };

    QStringList eventLines;
    const int limit = std::min(static_cast<int>(events.size()), 250);
    for (int i = 0; i < limit; ++i) {
        const auto& event = events.at(i);
        eventLines << joinFields({
            matchId, QString::number(event.id), QString::number(event.elapsedMs),
            eventTypeName(event.type), QString::number(event.actorId),
            QString::number(event.targetId), QString::number(event.value),
            event.text, event.mechanism
        });
    }

    bool ok = appendLines(matchesPath(), matchLines, &lastError_);
    ok = appendLines(charactersPath(), characterLines, &lastError_) && ok;
    ok = appendLines(statisticsPath(), statisticsLines, &lastError_) && ok;
    ok = appendLines(eventsPath(), eventLines, &lastError_) && ok;
    return ok;
}

QVector<MatchRecord> CsvRepository::loadMatches() const {
    std::lock_guard lock(mutex_);
    QVector<MatchRecord> matches;
    QHash<QString, int> index;
    for (const auto& row : readRows(matchesPath())) {
        if (row.size() < 16) continue;
        MatchRecord match;
        match.id = row.value(0);
        match.date = row.value(1);
        match.mode = row.value(2);
        match.synchronization = row.value(3);
        match.difficulty = row.value(4);
        match.durationMs = row.value(5).toInt();
        match.outcome = row.value(6);
        match.bossHp = row.value(7).toInt();
        match.heroesAlive = row.value(9).toInt();
        match.totalDamage = row.value(10).toLongLong();
        match.totalHealing = row.value(11).toLongLong();
        match.potionsUsed = row.value(12).toLongLong();
        match.conflicts = row.value(13).toULongLong();
        // Un identificador repetido (p. ej. una partida guardada dos veces)
        // debe aparecer una sola vez: conservamos el registro más reciente.
        const auto existing = index.constFind(match.id);
        if (existing != index.constEnd()) {
            matches[existing.value()] = std::move(match);
        } else {
            index.insert(match.id, matches.size());
            matches.push_back(std::move(match));
        }
    }
    QHash<QString, QVector<CharacterRecord>> byMatch;
    for (const auto& row : readRows(charactersPath())) {
        if (row.size() < 13) continue;
        CharacterRecord hero;
        hero.name = row.value(1);
        hero.heroClass = row.value(2);
        hero.hp = row.value(3).toInt();
        hero.maxHp = row.value(4).toInt();
        hero.damageDealt = row.value(5).toLongLong();
        hero.damageTaken = row.value(6).toLongLong();
        hero.healing = row.value(7).toLongLong();
        hero.attacks = row.value(8).toLongLong();
        hero.specials = row.value(9).toLongLong();
        hero.potionsUsed = row.value(10).toLongLong();
        hero.rewards = row.value(11).toLongLong();
        hero.inventory = row.value(12);
        byMatch[row.value(0)].push_back(std::move(hero));
    }
    // Cada partida guarda exactamente cinco héroes. Si el mismo id apareció
    // varias veces, nos quedamos con el último bloque de cinco filas.
    for (auto it = byMatch.constBegin(); it != byMatch.constEnd(); ++it) {
        const auto matchIndex = index.constFind(it.key());
        if (matchIndex == index.constEnd()) continue;
        const auto& heroes = it.value();
        const qsizetype first = std::max<qsizetype>(0, heroes.size() - 5);
        for (qsizetype i = first; i < heroes.size(); ++i) {
            matches[matchIndex.value()].characters.push_back(heroes.at(i));
        }
    }
    return matches;
}

bool CsvRepository::saveExperiment(const ExperimentRecord& record) {
    std::lock_guard lock(mutex_);
    ensureHeaders();
    lastError_.clear();
    return appendLines(experimentsPath(), {
        joinFields({
            record.id, record.date, record.experiment, record.configuration,
            record.synchronized, record.expected, record.obtained, record.passed, record.details
        })
    }, &lastError_);
}

QVector<ExperimentRecord> CsvRepository::loadExperiments() const {
    std::lock_guard lock(mutex_);
    QVector<ExperimentRecord> records;
    for (const auto& row : readRows(experimentsPath())) {
        if (row.size() < 9) continue;
        ExperimentRecord record;
        record.id = row.value(0);
        record.date = row.value(1);
        record.experiment = row.value(2);
        record.configuration = row.value(3);
        record.synchronized = row.value(4);
        record.expected = row.value(5);
        record.obtained = row.value(6);
        record.passed = row.value(7);
        record.details = row.value(8);
        records.push_back(std::move(record));
    }
    return records;
}

bool CsvRepository::exportStatistics(const QString& filePath) const {
    std::lock_guard lock(mutex_);
    QFile::remove(filePath);
    return QFile::copy(matchesPath(), filePath);
}

} // namespace bs

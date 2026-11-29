#include "CsvRepository.h"
#include <QDir>
#include <QFile>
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
} // namespace

CsvRepository::CsvRepository() {
    directory_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory_.isEmpty()) directory_ = QDir::homePath() + QStringLiteral("/BattleSync");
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

static void appendLine(const QString& path, const QStringList& fields) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    for (int i = 0; i < fields.size(); ++i) {
        if (i) stream << u',';
        stream << bs::CsvRepository::escapeField(fields.at(i));
    }
    stream << u'\n';
    stream.flush();
}

void CsvRepository::saveMatch(const QString& matchId, const GameSnapshot& snapshot,
                              const QVector<GameEvent>& events) {
    std::lock_guard lock(mutex_);
    ensureHeaders();
    const QString date = QDateTime::currentDateTime().toString(Qt::ISODate);
    const QString outcome = snapshot.outcome == Outcome::Victory ? QStringLiteral("Victoria")
                          : snapshot.outcome == Outcome::Defeat ? QStringLiteral("Derrota")
                                                                : QStringLiteral("En curso");

    appendLine(matchesPath(), {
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

    for (const auto& hero : snapshot.heroes) {
        QStringList items;
        for (int id : hero.inventory) items << QString::number(id);
        appendLine(charactersPath(), {
            matchId, hero.name, heroClassName(hero.heroClass), QString::number(hero.hp),
            QString::number(hero.maxHp), QString::number(hero.damageDealt),
            QString::number(hero.damageTaken), QString::number(hero.healingDone),
            QString::number(hero.attacks), QString::number(hero.specials),
            QString::number(hero.potionsUsed), QString::number(hero.rewards),
            items.join(u',')
        });
    }

    appendLine(statisticsPath(), {
        matchId, QString::number(snapshot.sync.lockAcquisitions),
        QString::number(snapshot.sync.lockReleases),
        QString::number(snapshot.sync.messagesPublished),
        QString::number(snapshot.sync.messagesProcessed),
        QString::number(snapshot.sync.criticalSections),
        QString::number(snapshot.sync.spinOperations),
        QString::number(snapshot.stats.totalDamage),
        QString::number(snapshot.stats.totalHealing)
    });

    const int limit = std::min(static_cast<int>(events.size()), 250);
    for (int i = 0; i < limit; ++i) {
        const auto& event = events.at(i);
        appendLine(eventsPath(), {
            matchId, QString::number(event.id), QString::number(event.elapsedMs),
            eventTypeName(event.type), QString::number(event.actorId),
            QString::number(event.targetId), QString::number(event.value),
            event.text, event.mechanism
        });
    }
}

QVector<MatchRecord> CsvRepository::loadMatches() const {
    std::lock_guard lock(mutex_);
    QVector<MatchRecord> matches;
    QHash<QString, int> index;
    for (const auto& row : readRows(matchesPath())) {
        if (row.size() < 11) continue;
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

void CsvRepository::saveExperiment(const ExperimentRecord& record) {
    std::lock_guard lock(mutex_);
    ensureHeaders();
    appendLine(experimentsPath(), {
        record.id, record.date, record.experiment, record.configuration,
        record.synchronized, record.expected, record.obtained, record.passed, record.details
    });
}

QVector<ExperimentRecord> CsvRepository::loadExperiments() const {
    std::lock_guard lock(mutex_);
    QVector<ExperimentRecord> records;
    for (const auto& row : readRows(experimentsPath())) {
        if (row.size() < 8) continue;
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

#pragma once
#include "GameEvent.h"
#include "Types.h"
#include <QDateTime>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>
#include <mutex>

namespace bs {

struct CharacterRecord {
    QString name;
    QString heroClass;
    int hp = 0;
    int maxHp = 0;
    long long damageDealt = 0;
    long long damageTaken = 0;
    long long healing = 0;
    long long attacks = 0;
    long long specials = 0;
    long long potionsUsed = 0;
    long long rewards = 0;
    QString inventory;
};

struct MatchRecord {
    QString id;
    QString date;
    QString mode;
    QString synchronization;
    QString difficulty;
    int durationMs = 0;
    QString outcome;
    int bossHp = 0;
    int heroesAlive = 0;
    long long totalDamage = 0;
    long long totalHealing = 0;
    long long potionsUsed = 0;
    unsigned long long conflicts = 0;
    QVector<CharacterRecord> characters;
};

struct ExperimentRecord {
    QString id;
    QString date;
    QString experiment;
    QString configuration;
    QString synchronized;
    QString expected;
    QString obtained;
    QString passed;
    QString details;
};

// Escritura centralizada: una única instancia protege todos los archivos.
// Crea automáticamente el directorio de datos y los encabezados CSV.
class CsvRepository {
public:
    CsvRepository();

    QString dataDirectory() const { return directory_; }
    QString matchesPath() const;
    QString charactersPath() const;
    QString statisticsPath() const;
    QString eventsPath() const;
    QString experimentsPath() const;

    void saveMatch(const QString& matchId, const GameSnapshot& snapshot,
                   const QVector<GameEvent>& events);
    QVector<MatchRecord> loadMatches() const;
    QVector<ExperimentRecord> loadExperiments() const;
    void saveExperiment(const ExperimentRecord& record);
    bool exportStatistics(const QString& filePath) const;
    static QString escapeField(QString field);

private:
    static QStringList parseLine(const QString& line);
    static QVector<QStringList> readRows(const QString& path);
    void ensureHeaders() const;

    mutable std::mutex mutex_;
    QString directory_;
};

} // namespace bs

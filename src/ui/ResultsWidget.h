#pragma once
#include "Types.h"
#include <QFrame>
#include <QVector>

#include "CsvRepository.h"

class QGridLayout;
class QLabel;
class QScrollArea;
class QTableWidget;

namespace bs {

namespace ui {
class GameButton;
class StatCard;
class StatusIndicator;
} // namespace ui

class ResultsWidget : public QFrame {
    Q_OBJECT
public:
    explicit ResultsWidget(QWidget* parent = nullptr);
    void setResult(const GameSnapshot& snapshot, const QVector<CharacterRecord>& characters);

signals:
    void replayRequested();
    void menuRequested();

private slots:
    void showDetails();
    void showHistory();

private:
    void buildUi();
    void updateBanner(const GameSnapshot& snapshot);
    void populateMetrics(const GameSnapshot& snapshot);
    void populateResources(const GameSnapshot& snapshot);
    void populateTeam(const GameSnapshot& snapshot, const QVector<CharacterRecord>& characters);
    void populateThreads(const GameSnapshot& snapshot);
    static QVector<CharacterRecord> effectiveCharacters(
        const GameSnapshot& snapshot, const QVector<CharacterRecord>& characters);

    QLabel* bannerTitle_ = nullptr;
    QLabel* bannerSubtitle_ = nullptr;
    ui::StatusIndicator* outcomeStatus_ = nullptr;
    ui::StatusIndicator* syncStatus_ = nullptr;
    QGridLayout* metricsGrid_ = nullptr;
    QGridLayout* resourcesGrid_ = nullptr;
    QGridLayout* teamGrid_ = nullptr;
    QTableWidget* threadTable_ = nullptr;
    QLabel* threadHint_ = nullptr;
    ui::GameButton* detailsButton_ = nullptr;
    GameSnapshot lastSnapshot_;
    QVector<CharacterRecord> lastCharacters_;
};

} // namespace bs

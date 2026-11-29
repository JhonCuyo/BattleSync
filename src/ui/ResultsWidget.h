#pragma once
#include "Types.h"
#include <QFrame>
#include <QVector>

#include "CsvRepository.h"

class QLabel;
class QPushButton;

namespace bs {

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

private:
    QLabel* title_ = nullptr;
    QLabel* summary_ = nullptr;
    QLabel* totals_ = nullptr;
    QPushButton* detailsButton_ = nullptr;
    GameSnapshot lastSnapshot_;
    QVector<CharacterRecord> lastCharacters_;
};

} // namespace bs

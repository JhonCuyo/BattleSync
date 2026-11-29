#pragma once
#include "CsvRepository.h"
#include <QFrame>

class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace bs {

namespace ui {
class GameButton;
class StatusIndicator;
} // namespace ui

class HistoryWidget : public QFrame {
    Q_OBJECT
public:
    explicit HistoryWidget(CsvRepository& repository, QWidget* parent = nullptr);
    void refresh();

signals:
    void backRequested();

private slots:
    void applyFilters();
    void showDetails();
    void compareMatches();
    void exportCsv();
    void clearFilters();

private:
    void buildUi();
    static void fillTableRow(QTableWidget* table, int row, const MatchRecord& match);

    CsvRepository& repository_;
    QVector<MatchRecord> allMatches_;
    QTableWidget* table_ = nullptr;
    QLineEdit* dateFilter_ = nullptr;
    QComboBox* modeFilter_ = nullptr;
    QComboBox* outcomeFilter_ = nullptr;
    QCheckBox* syncOnly_ = nullptr;
    ui::StatusIndicator* status_ = nullptr;
    QLabel* countLabel_ = nullptr;
    QFrame* emptyState_ = nullptr;
    QLabel* emptyHint_ = nullptr;
};

} // namespace bs

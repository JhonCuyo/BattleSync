#pragma once
#include "CsvRepository.h"
#include <QFrame>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace bs {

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

private:
    CsvRepository& repository_;
    QVector<MatchRecord> allMatches_;
    QTableWidget* table_ = nullptr;
    QLineEdit* dateFilter_ = nullptr;
    QComboBox* modeFilter_ = nullptr;
    QComboBox* outcomeFilter_ = nullptr;
    QCheckBox* syncOnly_ = nullptr;
};

} // namespace bs

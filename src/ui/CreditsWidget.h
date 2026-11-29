#pragma once
#include <QFrame>

namespace bs {

class CreditsWidget : public QFrame {
    Q_OBJECT
public:
    explicit CreditsWidget(QWidget* parent = nullptr);
signals:
    void backRequested();
};

} // namespace bs

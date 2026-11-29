#pragma once
#include <QFrame>
#include <QLabel>

class QPushButton;
class QTimer;

namespace bs {

class MenuWidget : public QFrame {
    Q_OBJECT
public:
    explicit MenuWidget(QWidget* parent = nullptr);

signals:
    void playRequested();
    void laboratoryRequested();
    void historyRequested();
    void settingsRequested();
    void creditsRequested();
    void quitRequested();

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void ambientTick();

private:
    QLabel* background_ = nullptr;
    QLabel* logo_ = nullptr;
    QLabel* tagline_ = nullptr;
    QTimer* ambient_ = nullptr;
    double phase_ = 0.0;
};

} // namespace bs

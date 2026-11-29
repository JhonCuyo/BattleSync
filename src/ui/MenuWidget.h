#pragma once
#include <QFrame>
#include <QLabel>
#include <QVector>

class QHideEvent;
class QPaintEvent;
class QShowEvent;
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
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void ambientTick();

private:
    QLabel* tagline_ = nullptr;
    QTimer* ambient_ = nullptr;
    double phase_ = 0.0;
    QVector<QPointF> embers_;
};

} // namespace bs

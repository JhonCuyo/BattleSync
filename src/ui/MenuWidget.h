#pragma once
#include <QFrame>
#include <QLabel>
#include <QPixmap>
#include <QSize>
#include <QVector>

class QHideEvent;
class QResizeEvent;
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
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void ambientTick();

private:
    void rebuildBackground();

    QLabel* tagline_ = nullptr;
    QTimer* ambient_ = nullptr;
    double phase_ = 0.0;
    QPixmap background_;
    QPixmap scaledBackground_;
    QSize cachedSize_;
    QVector<QPointF> embers_;
};

} // namespace bs

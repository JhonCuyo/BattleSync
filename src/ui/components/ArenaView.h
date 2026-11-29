#pragma once

#include <QGraphicsView>

namespace bs {
namespace ui {

// QGraphicsView especializada: mantiene el rect lógico 960x540 centrado y
// proporcional sin depender de fitInView en cada resize de forma recursiva.
class ArenaView : public QGraphicsView {
    Q_OBJECT
public:
    explicit ArenaView(QWidget* parent = nullptr);

    void fitArena();

signals:
    void arenaResized();

protected:
    void resizeEvent(QResizeEvent* event) override;
};

} // namespace ui
} // namespace bs

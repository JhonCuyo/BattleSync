#include "ArenaView.h"

#include <QResizeEvent>
#include <QTimer>

namespace bs {
namespace ui {

ArenaView::ArenaView(QWidget* parent) : QGraphicsView(parent) {
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setRenderHint(QPainter::Antialiasing, true);
    setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    setAlignment(Qt::AlignCenter);
}

void ArenaView::fitArena() {
    if (!scene()) return;
    setUpdatesEnabled(false);
    fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
    setUpdatesEnabled(true);
}

void ArenaView::resizeEvent(QResizeEvent* event) {
    QGraphicsView::resizeEvent(event);
    // Diferir el ajuste un ciclo evita bucles con QSplitter y con el layout.
    QTimer::singleShot(0, this, [this] {
        fitArena();
        emit arenaResized();
    });
}

} // namespace ui
} // namespace bs

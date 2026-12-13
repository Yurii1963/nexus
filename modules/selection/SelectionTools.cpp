#include "modules/selection/SelectionTools.h"

#include <algorithm>
#include <cmath>

namespace nexus {

namespace {
QPainterPath combinePaths(const QPainterPath& orig, const QPainterPath& next, Qt::KeyboardModifiers m) {
    if (orig.isEmpty()) return next;
    if (m & Qt::ShiftModifier) return orig.united(next);
    if (m & Qt::AltModifier) return orig.subtracted(next);
    return next;
}
QPointF clampToDoc(const QPointF& p, const Document* d) {
    if (!d) return p;
    return {std::clamp(p.x(), 0.0, double(d->width())), std::clamp(p.y(), 0.0, double(d->height()))};
}
}  // namespace

QPainterPath RectSelectTool::shape(const QPointF& a, const QPointF& b, bool constrain) const {
    QPointF e = b;
    if (constrain) {
        const double m = std::max(std::abs(b.x() - a.x()), std::abs(b.y() - a.y()));
        e = a + QPointF(b.x() < a.x() ? -m : m, b.y() < a.y() ? -m : m);
    }
    QRectF r = QRectF(QPointF(std::round(a.x()), std::round(a.y())),
                      QPointF(std::round(e.x()), std::round(e.y()))).normalized();
    r = r.intersected(QRectF(0, 0, ctx_.document()->width(), ctx_.document()->height()));
    QPainterPath p;
    if (!r.isEmpty()) p.addRect(r);
    return p;
}
QPainterPath RectSelectTool::combine(const QPainterPath& next) const { return combinePaths(original_, next, mods_); }

void RectSelectTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !ctx_.document()) return;
    original_ = ctx_.selection();
    mods_ = e.modifiers & (Qt::ShiftModifier | Qt::AltModifier);
    start_ = clampToDoc(e.pos, ctx_.document());
    dragging_ = true;
    moved_ = false;
}
void RectSelectTool::move(const ToolEvent& e) {
    if (!dragging_) return;
    moved_ = true;
    ctx_.setSelection(combine(shape(start_, clampToDoc(e.pos, ctx_.document()),
                                    (e.modifiers & Qt::ShiftModifier) && !(mods_ & Qt::ShiftModifier))));
}
void RectSelectTool::release(const ToolEvent& e) {
    if (!dragging_) return;
    dragging_ = false;
    if (!moved_ || shape(start_, clampToDoc(e.pos, ctx_.document()), false).isEmpty()) {
        if (!mods_) ctx_.clearSelection(); else ctx_.setSelection(original_);
    }
}
void RectSelectTool::cancel() {
    if (dragging_) { dragging_ = false; ctx_.setSelection(original_); }
}

QPainterPath FreehandSelectTool::build() const {
    QPainterPath p;
    if (points_.size() >= 3) {
        p.addPolygon(points_);
        p.closeSubpath();
        QPainterPath r;
        r.addRect(0, 0, ctx_.document()->width(), ctx_.document()->height());
        p = p.intersected(r);
    }
    return p;
}
void FreehandSelectTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !ctx_.document()) return;
    original_ = ctx_.selection();
    mods_ = e.modifiers & (Qt::ShiftModifier | Qt::AltModifier);
    points_.clear();
    points_ << clampToDoc(e.pos, ctx_.document());
    dragging_ = true;
}
void FreehandSelectTool::move(const ToolEvent& e) {
    if (!dragging_) return;
    points_ << clampToDoc(e.pos, ctx_.document());
    QPainterPath p;
    p.addPolygon(points_);
    p.closeSubpath();
    ctx_.setSelection(combinePaths(original_, p, mods_));
}
void FreehandSelectTool::release(const ToolEvent&) {
    if (!dragging_) return;
    dragging_ = false;
    const QPainterPath done = build();
    if (done.isEmpty()) {
        if (!mods_) ctx_.clearSelection(); else ctx_.setSelection(original_);
    } else {
        ctx_.setSelection(combinePaths(original_, done, mods_));
    }
    points_.clear();
}
void FreehandSelectTool::cancel() {
    if (dragging_) { dragging_ = false; points_.clear(); ctx_.setSelection(original_); }
}

}  // namespace nexus

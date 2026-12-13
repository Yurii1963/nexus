#include "modules/transforms/TransformTools.h"

#include <QtMath>
#include <algorithm>
#include <cmath>

namespace nexus {

void MoveTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    if (!fe_.begin(ctx_)) { emit message(QStringLiteral("Нечего перемещать: слой пуст")); return; }
    start_ = e.pos;
    dragging_ = true;
}
void MoveTool::move(const ToolEvent& e) {
    if (!dragging_) return;
    QPointF d = e.pos - start_;
    if (e.modifiers & Qt::ShiftModifier) { if (std::abs(d.x()) > std::abs(d.y())) d.setY(0); else d.setX(0); }
    fe_.apply(QTransform::fromTranslate(std::round(d.x()), std::round(d.y())));
}
void MoveTool::release(const ToolEvent& e) {
    if (!dragging_) return;
    move(e);
    dragging_ = false;
    fe_.commit(QStringLiteral("Перемещение"));
}
void MoveTool::cancel() {
    if (dragging_) { fe_.cancel(); dragging_ = false; }
}

QPointF TransformTool::handlePos(const QRectF& b, int h) {
    switch (h) {
    case 0: return b.topLeft();
    case 1: return {b.center().x(), b.top()};
    case 2: return b.topRight();
    case 3: return {b.right(), b.center().y()};
    case 4: return b.bottomRight();
    case 5: return {b.center().x(), b.bottom()};
    case 6: return b.bottomLeft();
    default: return {b.left(), b.center().y()};
    }
}

QRectF TransformTool::currentBox() const {
    Document* doc = ctx_.document();
    if (!doc) return {};
    if (ctx_.hasSelection()) return ctx_.selection().boundingRect().toAlignedRect().intersected(doc->rect());
    const int key = doc->undoStack()->index();
    if (key != cacheKey_ || doc->currentFrame() != cacheFrame_ || doc->currentLayerId() != cacheLayer_) {
        cachedBounds_ = contentBounds(doc->cel(doc->currentFrame(), doc->currentLayerId()));
        cacheKey_ = key;
        cacheFrame_ = doc->currentFrame();
        cacheLayer_ = doc->currentLayerId();
    }
    return cachedBounds_;
}

int TransformTool::hitHandle(const QRectF& box, const QPointF& pos) const {
    const double tol = 9.0 / (view_ ? std::max(0.05, view_->zoom()) : 1.0);
    int best = -1;
    double bestDist = tol;
    for (int h = 0; h < 8; ++h) {
        const QPointF hp = handlePos(box, h);
        const double d = std::hypot(pos.x() - hp.x(), pos.y() - hp.y());
        if (d <= bestDist) { bestDist = d; best = h; }
    }
    return best;
}

void TransformTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    const QRectF box = currentBox();
    if (box.isEmpty()) { emit message(QStringLiteral("Нечего трансформировать: слой пуст")); return; }
    const int h = hitHandle(box, e.pos);
    mode_ = h >= 0 ? Mode::Scale : (box.contains(e.pos) ? Mode::Move : Mode::Rotate);
    handle_ = h;
    if (!fe_.begin(ctx_)) { mode_ = Mode::None; return; }
    box_ = QRectF(fe_.sourceRect());
    start_ = e.pos;
    lastT_ = QTransform();
    emit overlayChanged();
}

QTransform TransformTool::transformFor(const ToolEvent& e) const {
    QTransform t;
    const bool shift = e.modifiers & Qt::ShiftModifier;
    switch (mode_) {
    case Mode::Move: {
        QPointF d = e.pos - start_;
        if (shift) { if (std::abs(d.x()) > std::abs(d.y())) d.setY(0); else d.setX(0); }
        t.translate(std::round(d.x()), std::round(d.y()));
        break;
    }
    case Mode::Scale: {
        const QPointF a = handlePos(box_, (handle_ + 4) % 8);
        const QPointF hp = handlePos(box_, handle_);
        const bool affX = handle_ != 1 && handle_ != 5;
        const bool affY = handle_ != 3 && handle_ != 7;
        double sx = affX && std::abs(hp.x() - a.x()) > 1e-6 ? (e.pos.x() - a.x()) / (hp.x() - a.x()) : 1.0;
        double sy = affY && std::abs(hp.y() - a.y()) > 1e-6 ? (e.pos.y() - a.y()) / (hp.y() - a.y()) : 1.0;
        if (shift && handle_ % 2 == 0) { const double s = std::abs(sx) > std::abs(sy) ? sx : sy; sx = sy = s; }
        auto guard = [](double v) { return std::abs(v) < 0.02 ? std::copysign(0.02, v == 0 ? 1.0 : v) : v; };
        sx = guard(sx); sy = guard(sy);
        t.translate(a.x(), a.y());
        t.scale(sx, sy);
        t.translate(-a.x(), -a.y());
        break;
    }
    case Mode::Rotate: {
        const QPointF c = box_.center();
        double ang = qRadiansToDegrees(std::atan2(e.pos.y() - c.y(), e.pos.x() - c.x()) -
                                       std::atan2(start_.y() - c.y(), start_.x() - c.x()));
        if (shift) ang = std::round(ang / 15.0) * 15.0;
        t.translate(c.x(), c.y());
        t.rotate(ang);
        t.translate(-c.x(), -c.y());
        break;
    }
    case Mode::None: break;
    }
    return t;
}

void TransformTool::move(const ToolEvent& e) {
    if (mode_ == Mode::None) return;
    lastT_ = transformFor(e);
    fe_.apply(lastT_);
    emit overlayChanged();
}
void TransformTool::release(const ToolEvent& e) {
    if (mode_ == Mode::None) return;
    lastT_ = transformFor(e);
    fe_.apply(lastT_);
    fe_.commit(QStringLiteral("Трансформация"));
    mode_ = Mode::None;
    emit overlayChanged();
}
void TransformTool::cancel() {
    if (mode_ != Mode::None) { fe_.cancel(); mode_ = Mode::None; emit overlayChanged(); }
}

void TransformTool::paintOverlay(QPainter& p, const ViewTransform& v) {
    if (!ctx_.document()) return;
    const bool dragging = mode_ != Mode::None;
    const QRectF box = dragging ? box_ : currentBox();
    if (box.isEmpty()) return;
    const QTransform t = dragging ? lastT_ : QTransform();
    QPolygonF poly;
    for (const QPointF& c : {box.topLeft(), box.topRight(), box.bottomRight(), box.bottomLeft()})
        poly << v.toView(t.map(c));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(Qt::black, 3));
    p.drawPolygon(poly);
    p.setPen(QPen(QColor(90, 170, 255), 1.5));
    p.drawPolygon(poly);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::white);
    for (int h = 0; h < 8; ++h) {
        const QPointF c = v.toView(t.map(handlePos(box, h)));
        p.drawRect(QRectF(c.x() - 4, c.y() - 4, 8, 8));
    }
}

}  // namespace nexus

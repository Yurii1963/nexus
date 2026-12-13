#include "modules/drawing/DrawingTools.h"

#include <QLinearGradient>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

#include "core/rendering/Compositor.h"
#include "modules/drawing/FloodFill.h"

namespace nexus {

QString StrokeTool::id() const {
    switch (kind_) {
    case Kind::Brush: return QStringLiteral("brush");
    case Kind::Pencil: return QStringLiteral("pencil");
    case Kind::Eraser: return QStringLiteral("eraser");
    }
    return {};
}
QString StrokeTool::name() const {
    switch (kind_) {
    case Kind::Brush: return QStringLiteral("Кисть");
    case Kind::Pencil: return QStringLiteral("Карандаш");
    case Kind::Eraser: return QStringLiteral("Ластик");
    }
    return {};
}
int StrokeTool::options() const {
    switch (kind_) {
    case Kind::Brush: return OptBrushSize | OptHardness | OptOpacity | OptFlow | OptSmoothing | OptTip;
    case Kind::Pencil: return OptBrushSize | OptOpacity | OptSmoothing | OptTip;
    case Kind::Eraser: return OptBrushSize | OptHardness | OptOpacity | OptFlow | OptSmoothing | OptTip;
    }
    return 0;
}

void StrokeTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    stroke_ = std::make_unique<BrushStroke>(
        ctx_, kind_ == Kind::Eraser ? BrushStroke::Mode::Erase : BrushStroke::Mode::Paint, kind_ == Kind::Pencil);
    const bool straight = (e.modifiers & Qt::ShiftModifier) && hasLast_;
    if (!stroke_->begin(straight ? lastPoint_ : e.pos)) { stroke_.reset(); return; }
    if (straight) stroke_->lineTo(e.pos);
    lastPoint_ = e.pos;
    hasLast_ = true;
}
void StrokeTool::move(const ToolEvent& e) {
    if (!stroke_) return;
    stroke_->lineTo(e.pos);
    lastPoint_ = e.pos;
}
void StrokeTool::release(const ToolEvent& e) {
    if (!stroke_) return;
    stroke_->lineTo(e.pos);
    stroke_->end();
    stroke_.reset();
    lastPoint_ = e.pos;
}
void StrokeTool::cancel() {
    if (stroke_) { stroke_->cancel(); stroke_.reset(); }
}

void FillTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    Document* doc = ctx_.document();
    CelEdit edit;
    if (!edit.begin(doc, doc->currentFrame(), doc->currentLayerId())) return;
    QImage mask;
    if (ctx_.hasSelection()) mask = selectionMask(doc->size(), ctx_.selection());
    QColor c = ctx_.foreground();
    c.setAlphaF(c.alphaF() * std::clamp(ctx_.brush.opacity / 100.0, 0.0, 1.0));
    const QRect r = floodFill(edit.image(), e.pos.toPoint(), c, ctx_.tolerance, mask.isNull() ? nullptr : &mask);
    if (r.isEmpty()) { edit.cancel(); return; }
    edit.touch(r);
    edit.commit(QStringLiteral("Заливка"));
}

void GradientTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    Document* doc = ctx_.document();
    if (!edit_.begin(doc, doc->currentFrame(), doc->currentLayerId())) return;
    start_ = cur_ = e.pos;
    dragging_ = true;
    emit overlayChanged();
}
void GradientTool::render(const QPointF& to) {
    Document* doc = ctx_.document();
    cur_ = to;
    edit_.restoreRect(doc->rect());
    QPainter p(&edit_.image());
    p.setRenderHint(QPainter::Antialiasing, ctx_.antialias);
    if (ctx_.hasSelection()) p.setClipPath(ctx_.selection());
    QColor c0 = ctx_.foreground();
    QColor c1 = ctx_.gradientColors == GradientColors::ForegroundToBackground ? ctx_.background()
                                                                              : QColor(c0.red(), c0.green(), c0.blue(), 0);
    QLinearGradient lg(start_, to);
    QRadialGradient rg(start_, std::max(1.0, std::hypot(to.x() - start_.x(), to.y() - start_.y())));
    QGradient* g = ctx_.gradientKind == GradientKind::Linear ? static_cast<QGradient*>(&lg) : static_cast<QGradient*>(&rg);
    g->setColorAt(0, c0);
    g->setColorAt(1, c1);
    p.setOpacity(std::clamp(ctx_.brush.opacity / 100.0, 0.01, 1.0));
    p.fillRect(doc->rect(), QBrush(*g));
    p.end();
    edit_.touch(doc->rect());
}
void GradientTool::move(const ToolEvent& e) {
    if (!dragging_) return;
    render(e.pos);
    emit overlayChanged();
}
void GradientTool::release(const ToolEvent& e) {
    if (!dragging_) return;
    dragging_ = false;
    if (std::hypot(e.pos.x() - start_.x(), e.pos.y() - start_.y()) < 1.0) edit_.cancel();
    else { render(e.pos); edit_.commit(QStringLiteral("Градиент")); }
    emit overlayChanged();
}
void GradientTool::cancel() {
    if (dragging_) { edit_.cancel(); dragging_ = false; }
}
void GradientTool::paintOverlay(QPainter& p, const ViewTransform& v) {
    if (!dragging_) return;
    p.setPen(QPen(Qt::white, 1.5));
    p.drawLine(v.toView(start_), v.toView(cur_));
    p.setBrush(Qt::white);
    p.setPen(Qt::black);
    p.drawEllipse(v.toView(start_), 4, 4);
    p.drawEllipse(v.toView(cur_), 4, 4);
}

void EyedropperTool::pick(const ToolEvent& e) {
    Document* doc = ctx_.document();
    if (!doc) return;
    const QPoint pt(int(std::floor(e.pos.x())), int(std::floor(e.pos.y())));
    QColor c = compositor::samplePixel(doc->data(), doc->currentFrame(), pt);
    if (c.alpha() == 0) return;
    if ((e.buttons & Qt::RightButton) || (e.modifiers & Qt::AltModifier)) ctx_.setBackground(c);
    else ctx_.setForeground(c);
}

QString ShapeTool::id() const {
    switch (shape_) {
    case Shape::Line: return QStringLiteral("line");
    case Shape::Rect: return QStringLiteral("rect");
    case Shape::Ellipse: return QStringLiteral("ellipse");
    }
    return {};
}
QString ShapeTool::name() const {
    switch (shape_) {
    case Shape::Line: return QStringLiteral("Линия");
    case Shape::Rect: return QStringLiteral("Прямоугольник");
    case Shape::Ellipse: return QStringLiteral("Эллипс");
    }
    return {};
}
int ShapeTool::options() const {
    return OptBrushSize | OptOpacity | OptAntialias | (shape_ == Shape::Line ? 0 : OptShapeFill);
}

void ShapeTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    Document* doc = ctx_.document();
    if (!edit_.begin(doc, doc->currentFrame(), doc->currentLayerId())) return;
    start_ = e.pos;
    dragging_ = true;
    lastRect_ = QRect();
}

void ShapeTool::render(const QPointF& toIn, Qt::KeyboardModifiers mods) {
    QPointF to = toIn;
    const bool shift = mods & Qt::ShiftModifier;
    QPointF d = to - start_;
    if (shift) {
        if (shape_ == Shape::Line) {
            const double len = std::hypot(d.x(), d.y());
            const double ang = std::round(std::atan2(d.y(), d.x()) / (M_PI / 4)) * (M_PI / 4);
            to = start_ + QPointF(std::cos(ang) * len, std::sin(ang) * len);
        } else {
            const double m = std::max(std::abs(d.x()), std::abs(d.y()));
            to = start_ + QPointF(d.x() < 0 ? -m : m, d.y() < 0 ? -m : m);
        }
    }
    const int pad = int(ctx_.brush.size) + 3;
    const QRect now = QRectF(start_, to).normalized().toAlignedRect().adjusted(-pad, -pad, pad, pad);
    const QRect area = lastRect_.isNull() ? now : now.united(lastRect_);
    edit_.restoreRect(area);
    {
        QPainter p(&edit_.image());
        p.setRenderHint(QPainter::Antialiasing, ctx_.antialias);
        if (ctx_.hasSelection()) p.setClipPath(ctx_.selection());
        p.setOpacity(std::clamp(ctx_.brush.opacity / 100.0, 0.01, 1.0));
        QPen pen(ctx_.foreground(), std::max(1, ctx_.brush.size));
        pen.setCapStyle(ctx_.antialias ? Qt::RoundCap : Qt::SquareCap);
        pen.setJoinStyle(shape_ == Shape::Rect && !ctx_.antialias ? Qt::MiterJoin : Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(shape_ != Shape::Line && ctx_.fillShapes ? QBrush(ctx_.background()) : QBrush(Qt::NoBrush));
        const QRectF rc = QRectF(start_, to).normalized();
        switch (shape_) {
        case Shape::Line: p.drawLine(start_, to); break;
        case Shape::Rect: p.drawRect(rc); break;
        case Shape::Ellipse: p.drawEllipse(rc); break;
        }
    }
    edit_.touch(area);
    lastRect_ = now;
}

void ShapeTool::move(const ToolEvent& e) {
    if (dragging_) render(e.pos, e.modifiers);
}
void ShapeTool::release(const ToolEvent& e) {
    if (!dragging_) return;
    dragging_ = false;
    render(e.pos, e.modifiers);
    edit_.commit(name());
}
void ShapeTool::cancel() {
    if (dragging_) { edit_.cancel(); dragging_ = false; }
}

}  // namespace nexus

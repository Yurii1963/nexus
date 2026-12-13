#include "ui/canvas/CanvasWidget.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <cmath>

#include "core/rendering/Compositor.h"

namespace nexus::ui {

CanvasWidget::CanvasWidget(EditorContext& ctx, QWidget* parent) : QWidget(parent), ctx_(ctx) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(200, 150);

    QPixmap chk(16, 16);
    chk.fill(QColor(0x3a, 0x3d, 0x44));
    QPainter p(&chk);
    p.fillRect(0, 0, 8, 8, QColor(0x4a, 0x4e, 0x56));
    p.fillRect(8, 8, 8, 8, QColor(0x4a, 0x4e, 0x56));
    p.end();
    checker_ = QBrush(chk);

    antsTimer_.setInterval(140);
    connect(&antsTimer_, &QTimer::timeout, this, [this] { antsPhase_ = (antsPhase_ + 1) % 8; if (ctx_.hasSelection()) update(); });
    antsTimer_.start();
    connect(&ctx_, &EditorContext::documentChanged, this, [this] { onDocumentChanged(); });
    connect(&ctx_, &EditorContext::selectionChanged, this, [this] { update(); });
    connect(&ctx_, &EditorContext::settingsChanged, this, [this] { update(); });
    onDocumentChanged();
}

void CanvasWidget::setTool(Tool* t) {
    if (tool_) { tool_->deactivate(); disconnect(tool_, nullptr, this, nullptr); }
    tool_ = t;
    if (tool_) {
        tool_->setView(&view_);
        connect(tool_, &Tool::overlayChanged, this, [this] { update(); });
        tool_->activate();
    }
    updateCursor();
    update();
}

void CanvasWidget::onDocumentChanged() {
    for (auto* c : {&cCel_, &cLayers_, &cProps_, &cFrame_, &cFrames_, &cStack_, &cKeys_, &cPivot_}) disconnect(*c);
    Document* d = ctx_.document();
    if (d) {
        view_.setImageSize(d->size());
        cCel_ = connect(d, &Document::celChanged, this, [this](int f, int l, const QRect& r) { onCelChanged(f, l, r); });
        cLayers_ = connect(d, &Document::layersChanged, this, [this] { invalidateAll(); });
        cProps_ = connect(d, &Document::layerPropertiesChanged, this, [this] { invalidateAll(); });
        cFrame_ = connect(d, &Document::currentFrameChanged, this, [this] { invalidateAll(); });
        cFrames_ = connect(d, &Document::framesChanged, this, [this] { invalidateAll(); });
        cPivot_ = connect(d, &Document::pivotChanged, this, [this] { update(); });
        cKeys_ = connect(d, &Document::keysChanged, this, [this] { invalidateAll(); });
        lastUndoIndex_ = d->undoStack()->index();
        cStack_ = connect(d->undoStack(), &QUndoStack::indexChanged, this, [this](int i) {
            if (i != lastUndoIndex_) { lastUndoIndex_ = i; invalidateOnion(); }
        });
    }
    invalidateAll();
    zoomFit();
}

void CanvasWidget::invalidateAll() {
    compositeDirty_ = true;
    onionDirty_ = true;
    update();
}

void CanvasWidget::setOnionSkin(bool on, int before, int after) {
    onion_ = on; onionBeforeN_ = qBound(0, before, 5); onionAfterN_ = qBound(0, after, 5);
    onionDirty_ = true;
    update();
}

void CanvasWidget::rebuildComposite() {
    Document* d = ctx_.document();
    composite_ = d ? compositor::renderFrame(d->data(), d->currentFrame()) : QImage();
    compositeDirty_ = false;
}

void CanvasWidget::rebuildOnion() {
    onionBefore_ = onionAfter_ = QImage();
    onionDirty_ = false;
    Document* d = ctx_.document();
    if (!d || !onion_) return;
    auto accumulate = [&](int from, int to, int step, const QColor& tint, QImage& out) {
        out = compositor::transparentImage(d->size());
        QPainter p(&out);
        int n = 0;
        for (int f = from; f != to && n < 5; f += step, ++n) {
            if (f < 0 || f >= d->frameCount()) break;
            const int dist = n + 1;
            p.setOpacity(std::max(0.12, 0.5 / dist));
            p.drawImage(0, 0, compositor::renderTinted(d->data(), f, tint));
        }
    };
    const int cur = d->currentFrame();
    if (onionBeforeN_ > 0) {
        const int lo = std::max(-1, cur - 1 - onionBeforeN_);
        accumulate(cur - 1, lo, -1, QColor(255, 80, 80), onionBefore_);
    }
    if (onionAfterN_ > 0) {
        const int hi = std::min(d->frameCount(), cur + 1 + onionAfterN_);
        accumulate(cur + 1, hi, 1, QColor(80, 220, 120), onionAfter_);
    }
}

void CanvasWidget::onCelChanged(int frame, int, const QRect& r) {
    Document* d = ctx_.document();
    if (!d || frame != d->currentFrame()) return;
    if (compositeDirty_ || composite_.size() != d->size()) { compositeDirty_ = true; update(); return; }
    compositor::renderRegion(d->data(), frame, composite_, r);
    const QRectF vr = view_.imageToView().mapRect(QRectF(r).adjusted(-1, -1, 1, 1));
    update(vr.toAlignedRect().adjusted(-2, -2, 2, 2));
}

QRectF CanvasWidget::visibleImageRect() const {
    QPolygonF poly;
    for (QPointF c : {QPointF(0, 0), QPointF(width(), 0), QPointF(width(), height()), QPointF(0, height())}) poly << view_.toImage(c);
    return poly.boundingRect().intersected(QRectF(QPointF(0, 0), view_.imageSize()));
}

void CanvasWidget::drawGrid(QPainter& p, double step, const QColor& color) {
    const QRectF vis = visibleImageRect();
    if (vis.isEmpty()) return;
    QPen pen(color, 0);
    pen.setCosmetic(true);
    p.setPen(pen);
    const int x0 = int(std::floor(vis.left() / step)), x1 = int(std::ceil(vis.right() / step));
    const int y0 = int(std::floor(vis.top() / step)), y1 = int(std::ceil(vis.bottom() / step));
    const QRectF img(QPointF(0, 0), view_.imageSize());
    for (int i = x0; i <= x1; ++i) p.drawLine(QPointF(i * step, img.top()), QPointF(i * step, img.bottom()));
    for (int j = y0; j <= y1; ++j) p.drawLine(QPointF(img.left(), j * step), QPointF(img.right(), j * step));
}

void CanvasWidget::paintEvent(QPaintEvent* ev) {
    QPainter p(this);
    p.fillRect(ev->rect(), QColor(0x25, 0x27, 0x2c));
    Document* d = ctx_.document();
    if (!d) {
        p.setPen(QColor(0x80, 0x85, 0x90));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Создайте или откройте проект (Ctrl+N / Ctrl+O)"));
        return;
    }
    if (compositeDirty_ || composite_.size() != d->size()) rebuildComposite();
    if (onionDirty_) rebuildOnion();

    const QTransform t = view_.imageToView();
    const double zoom = view_.zoom();
    const QRectF imgRect(QPointF(0, 0), view_.imageSize());

    // шахматный фон строго внутри (возможно повёрнутого) изображения
    QPainterPath clip;
    clip.addPolygon(t.map(QPolygonF(imgRect)));
    p.save();
    p.setClipPath(clip);
    p.fillRect(rect(), checker_);
    p.restore();

    p.save();
    p.setTransform(t);
    const bool smooth = zoom < 1.0 || (std::fmod(view_.rotation(), 90.0) != 0.0 && zoom < 2.0);
    p.setRenderHint(QPainter::SmoothPixmapTransform, smooth);
    if (onion_) {
        p.setOpacity(0.8);
        if (!onionBefore_.isNull()) p.drawImage(0, 0, onionBefore_);
        if (!onionAfter_.isNull()) p.drawImage(0, 0, onionAfter_);
        p.setOpacity(1.0);
    }
    p.drawImage(0, 0, composite_);

    if (grid_ && zoom * gridStep_ >= 4) drawGrid(p, gridStep_, QColor(255, 255, 255, 60));
    if (pixelGrid_ && zoom >= 6) drawGrid(p, 1, QColor(255, 255, 255, 40));
    if (border_) {
        QPen pen(QColor(0x4d, 0xa3, 0xff), 0);
        pen.setCosmetic(true);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(imgRect);
    }
    p.restore();

    if (ctx_.hasSelection()) {
        const QPainterPath path = t.map(ctx_.selection());
        QPen white(Qt::white, 1);
        white.setDashPattern({4, 4});
        white.setDashOffset(antsPhase_);
        QPen black(Qt::black, 1);
        black.setDashPattern({4, 4});
        black.setDashOffset(antsPhase_ + 4);
        p.setBrush(Qt::NoBrush);
        p.setPen(black);
        p.drawPath(path);
        p.setPen(white);
        p.drawPath(path);
    }

    if (pivot_ && ctx_.document()) {
        const QPointF c = view_.toView(ctx_.document()->data().effectivePivot());
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(0, 0, 0, 200), 3));
        p.drawLine(c + QPointF(-10, 0), c + QPointF(10, 0)); p.drawLine(c + QPointF(0, -10), c + QPointF(0, 10));
        p.setPen(QPen(QColor(255, 80, 200), 1.5));
        p.drawLine(c + QPointF(-10, 0), c + QPointF(10, 0)); p.drawLine(c + QPointF(0, -10), c + QPointF(0, 10));
        p.setBrush(Qt::NoBrush); p.drawEllipse(c, 5, 5);
        p.restore();
    }
    if (tool_) tool_->paintOverlay(p, view_);

    if (tool_ && tool_->showsBrushCursor() && mouseInside_ && !panning_ && inputEnabled_) {
        const double r = std::max(0.5, ctx_.brush.size * zoom / 2.0);
        p.setBrush(Qt::NoBrush);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(0, 0, 0, 200), 3));
        if (r < 2.5) { p.drawLine(mousePos_ + QPointF(-6, 0), mousePos_ + QPointF(6, 0)); p.drawLine(mousePos_ + QPointF(0, -6), mousePos_ + QPointF(0, 6)); }
        else p.drawEllipse(mousePos_, r, r);
        p.setPen(QPen(Qt::white, 1));
        if (r < 2.5) { p.drawLine(mousePos_ + QPointF(-6, 0), mousePos_ + QPointF(6, 0)); p.drawLine(mousePos_ + QPointF(0, -6), mousePos_ + QPointF(0, 6)); }
        else p.drawEllipse(mousePos_, r, r);
    }
}

void CanvasWidget::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    view_.setViewSize(size());
    if (firstShow_ && ctx_.document()) { firstShow_ = false; zoomFit(); }
    emit viewChanged();
}

ToolEvent CanvasWidget::makeEvent(QMouseEvent* e, Qt::MouseButton button) const {
    ToolEvent te;
    te.pos = view_.toImage(e->position());
    te.button = button;
    te.buttons = e->buttons();
    te.modifiers = e->modifiers();
    return te;
}

void CanvasWidget::updateCursor() {
    if (panning_ || spaceDown_) { setCursor(panning_ ? Qt::ClosedHandCursor : Qt::OpenHandCursor); return; }
    if (tool_ && tool_->showsBrushCursor()) setCursor(Qt::BlankCursor);
    else setCursor(tool_ ? tool_->cursorShape() : Qt::ArrowCursor);
}

void CanvasWidget::mousePressEvent(QMouseEvent* e) {
    setFocus();
    lastMouse_ = e->position();
    if (e->button() == Qt::MiddleButton || (spaceDown_ && e->button() == Qt::LeftButton)) {
        panning_ = true;
        updateCursor();
        return;
    }
    if (!tool_ || !ctx_.document() || !inputEnabled_ || toolActive_) return;
    toolActive_ = true;
    toolButton_ = e->button();
    tool_->press(makeEvent(e, e->button()));
    update();
}

void CanvasWidget::mouseMoveEvent(QMouseEvent* e) {
    mousePos_ = e->position();
    mouseInside_ = true;
    const QPointF ip = view_.toImage(e->position());
    const bool inside = ctx_.document() && QRectF(QPointF(0, 0), view_.imageSize()).contains(ip);
    emit cursorImagePos(ip, inside);
    if (panning_) {
        view_.panBy(e->position() - lastMouse_);
        lastMouse_ = e->position();
        emit viewChanged();
        update();
        return;
    }
    if (toolActive_ && tool_) tool_->move(makeEvent(e, toolButton_));
    if (tool_ && tool_->showsBrushCursor()) update();
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (panning_ && (e->button() == Qt::MiddleButton || e->button() == Qt::LeftButton)) {
        panning_ = false;
        updateCursor();
        return;
    }
    if (toolActive_ && e->button() == toolButton_ && tool_) {
        toolActive_ = false;
        tool_->release(makeEvent(e, e->button()));
        toolButton_ = Qt::NoButton;
        update();
    }
}

void CanvasWidget::wheelEvent(QWheelEvent* e) {
    const double steps = e->angleDelta().y() / 120.0;
    if (steps == 0) return;
    if ((e->modifiers() & Qt::ControlModifier) && (e->modifiers() & Qt::ShiftModifier)) view_.rotateBy(5.0 * steps);
    else if (e->modifiers() & Qt::ShiftModifier) view_.panBy(QPointF(120.0 * steps, 0));
    else if (e->modifiers() & Qt::AltModifier) view_.panBy(QPointF(0, 120.0 * steps));
    else view_.zoomAt(e->position(), std::pow(1.2, steps));
    emit viewChanged();
    update();
}

void CanvasWidget::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) { spaceDown_ = true; updateCursor(); return; }
    if (e->key() == Qt::Key_Escape && tool_) { tool_->cancel(); toolActive_ = false; update(); return; }
    QWidget::keyPressEvent(e);
}
void CanvasWidget::keyReleaseEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) { spaceDown_ = false; updateCursor(); return; }
    QWidget::keyReleaseEvent(e);
}
void CanvasWidget::leaveEvent(QEvent*) { mouseInside_ = false; update(); }
void CanvasWidget::enterEvent(QEnterEvent*) { mouseInside_ = true; updateCursor(); }

void CanvasWidget::zoomIn() { view_.zoomAt(QPointF(width() / 2.0, height() / 2.0), 1.25); emit viewChanged(); update(); }
void CanvasWidget::zoomOut() { view_.zoomAt(QPointF(width() / 2.0, height() / 2.0), 0.8); emit viewChanged(); update(); }
void CanvasWidget::zoomFit() { view_.setViewSize(size()); view_.fit(); emit viewChanged(); update(); }
void CanvasWidget::zoomActual() { view_.actualSize(); emit viewChanged(); update(); }
void CanvasWidget::rotateBy(double deg) { view_.rotateBy(deg); emit viewChanged(); update(); }
void CanvasWidget::resetRotation() { view_.setRotation(0); emit viewChanged(); update(); }

}  // namespace nexus::ui

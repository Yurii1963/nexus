#include "ui/panels/PreviewPanel.h"

#include <QPainter>

#include "core/rendering/Compositor.h"

namespace nexus::ui {

PreviewPanel::PreviewPanel(EditorContext& ctx, QWidget* parent) : QWidget(parent), ctx_(ctx) {
    setMinimumSize(120, 90);
    throttle_.setSingleShot(true);
    throttle_.setInterval(30);
    connect(&throttle_, &QTimer::timeout, this, [this] { dirty_ = true; update(); });
    connect(&ctx_, &EditorContext::documentChanged, this, [this] { onDocumentChanged(); });
    onDocumentChanged();
}

void PreviewPanel::onDocumentChanged() {
    for (auto& c : conns_) disconnect(c);
    conns_.clear();
    if (Document* d = ctx_.document()) {
        auto kick = [this] { if (!throttle_.isActive()) throttle_.start(); };
        conns_ << connect(d, &Document::currentFrameChanged, this, kick);
        conns_ << connect(d, &Document::celChanged, this, kick);
        conns_ << connect(d, &Document::layersChanged, this, kick);
        conns_ << connect(d, &Document::layerPropertiesChanged, this, kick);
        conns_ << connect(d, &Document::framesChanged, this, kick);
    }
    dirty_ = true;
    update();
}

void PreviewPanel::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(0x2b, 0x2d, 0x33));
    Document* d = ctx_.document();
    if (!d) return;
    if (dirty_) { frame_ = compositor::renderFrame(d->data(), d->currentFrame()); dirty_ = false; }
    const double s = std::min((width() - 8.0) / d->width(), (height() - 8.0) / d->height());
    const QSizeF sz(d->width() * s, d->height() * s);
    const QRectF target((width() - sz.width()) / 2, (height() - sz.height()) / 2, sz.width(), sz.height());
    p.fillRect(target, QColor(0xf2, 0xf2, 0xf2));
    p.setRenderHint(QPainter::SmoothPixmapTransform, s < 1.0);
    p.drawImage(target, frame_);
}

}  // namespace nexus::ui

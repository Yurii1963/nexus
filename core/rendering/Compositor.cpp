#include "core/rendering/Compositor.h"

#include <QPainter>

namespace nexus::compositor {

QImage transparentImage(const QSize& size) {
    QImage im(size, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    return im;
}

void renderRegion(const DocData& d, int frame, QImage& target, const QRect& regionIn) {
    if (frame < 0 || frame >= d.frames.size()) return;
    const QRect r = regionIn.intersected(QRect(0, 0, d.width, d.height));
    if (r.isEmpty() || target.isNull()) return;
    QPainter p(&target);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(r, Qt::transparent);
    p.setClipRect(r);
    const Frame& f = d.frames.at(frame);
    for (const LayerInfo& L : d.layers) {
        if (!L.visible) continue;
        auto it = f.cels.constFind(L.id);
        if (it == f.cels.constEnd() || it->isNull()) continue;
        p.setOpacity(L.opacity);
        p.setCompositionMode(compositionModeFor(L.blend));
        p.drawImage(r.topLeft(), *it, r);
    }
}

QImage renderFrame(const DocData& d, int frame) {
    QImage out = transparentImage({d.width, d.height});
    renderRegion(d, frame, out, QRect(0, 0, d.width, d.height));
    return out;
}

QImage flatten(const QImage& img, const QColor& bg) {
    QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(bg);
    QPainter p(&out);
    p.drawImage(0, 0, img);
    return out;
}

QImage renderTinted(const DocData& d, int frame, const QColor& tint) {
    QImage out = renderFrame(d, frame);
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(out.rect(), tint);
    return out;
}

QColor samplePixel(const DocData& d, int frame, const QPoint& pt) {
    if (pt.x() < 0 || pt.y() < 0 || pt.x() >= d.width || pt.y() >= d.height) return QColor(0, 0, 0, 0);
    QImage one = transparentImage({1, 1});
    QPainter p(&one);
    p.translate(-pt);
    const Frame& f = d.frames.at(frame);
    for (const LayerInfo& L : d.layers) {
        if (!L.visible) continue;
        auto it = f.cels.constFind(L.id);
        if (it == f.cels.constEnd() || it->isNull()) continue;
        p.setOpacity(L.opacity);
        p.setCompositionMode(compositionModeFor(L.blend));
        p.drawImage(0, 0, *it);
    }
    p.end();
    return QColor::fromRgba(one.convertToFormat(QImage::Format_ARGB32).pixel(0, 0));
}

}  // namespace nexus::compositor

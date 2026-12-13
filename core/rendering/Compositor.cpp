#include "core/rendering/Compositor.h"

#include <QPainter>
#include <QTransform>
#include <cmath>

namespace nexus::compositor {

QImage transparentImage(const QSize& size) {
    QImage im(size, QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    return im;
}

namespace {

QTransform keyTransform(const Keyframe& k, const QSize& canvas) {
    const double cx = canvas.width() / 2.0, cy = canvas.height() / 2.0;
    QTransform t;
    t.translate(cx + k.x, cy + k.y);
    t.rotate(k.rotation);
    t.scale(k.scale, k.scale);
    t.translate(-cx, -cy);
    return t;
}

bool isIdentity(const Keyframe& k) {
    return qFuzzyIsNull(k.x) && qFuzzyIsNull(k.y) && qFuzzyCompare(k.scale, 1.0) && qFuzzyIsNull(k.rotation);
}

using KeyMap = QHash<int, QMap<int, Keyframe>>;   // layerId -> (кадр -> ключ)

KeyMap collectKeys(const DocData& d) {
    KeyMap m;
    for (int i = 0; i < d.frames.size(); ++i)
        for (auto it = d.frames[i].keys.constBegin(); it != d.frames[i].keys.constEnd(); ++it) m[it.key()].insert(i, it.value());
    return m;
}
inline Keyframe keyFor(const KeyMap& km, int layerId, int frame) {
    auto it = km.constFind(layerId);
    return it == km.constEnd() ? Keyframe() : evaluateKeys(*it, frame);
}

/// Рисует слой (с маской и анимацией) в painter, который уже настроен на нужный буфер.
void drawLeaf(QPainter& p, const DocData& d, const KeyMap& km, const Frame& f, int frame, const LayerInfo& L, const QRect& r) {
    auto it = f.cels.constFind(L.id);
    if (it == f.cels.constEnd() || it->isNull()) return;
    const Keyframe k = keyFor(km, L.id, frame);
    const double opacity = L.opacity * k.opacity;
    if (opacity <= 0.0) return;

    QImage masked;
    const QImage* src = &*it;
    if (L.hasMask && L.maskEnabled) {
        auto mi = f.cels.constFind(maskKey(L.id));
        if (mi != f.cels.constEnd() && !mi->isNull() && mi->size() == it->size()) {
            masked = *it;                                   // копия при записи
            QPainter mp(&masked);
            mp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            mp.drawImage(0, 0, *mi);
            src = &masked;
        }
    }
    p.setOpacity(std::clamp(opacity, 0.0, 1.0));
    p.setCompositionMode(compositionModeFor(L.blend));
    if (isIdentity(k)) {
        p.drawImage(r.topLeft(), *src, r);
    } else {
        p.save();
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setTransform(keyTransform(k, QSize(d.width, d.height)), true);
        p.drawImage(0, 0, *src);
        p.restore();
    }
}

void drawChildren(QPainter& p, const DocData& d, const KeyMap& km, const Frame& f, int frame, int parentId, const QRect& r, int depth) {
    if (depth > 32) return;                                  // защита от циклов в повреждённом проекте
    for (const LayerInfo& L : d.layers) {
        if (L.parentId != parentId || !L.visible) continue;
        if (!L.isGroup) { drawLeaf(p, d, km, f, frame, L, r); continue; }
        // группа: рисуем детей в отдельный буфер и накладываем целиком
        QImage buf(r.size(), QImage::Format_ARGB32_Premultiplied);
        buf.fill(Qt::transparent);
        {
            QPainter gp(&buf);
            gp.translate(-r.topLeft());
            gp.setClipRect(r);
            drawChildren(gp, d, km, f, frame, L.id, r, depth + 1);
        }
        const Keyframe k = keyFor(km, L.id, frame);
        const double opacity = L.opacity * k.opacity;
        if (opacity <= 0.0) continue;
        if (L.hasMask && L.maskEnabled) {
            auto mi = f.cels.constFind(maskKey(L.id));
            if (mi != f.cels.constEnd() && !mi->isNull()) {
                QPainter mp(&buf);
                mp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                mp.drawImage(QPoint(0, 0), *mi, r);
            }
        }
        p.setOpacity(std::clamp(opacity, 0.0, 1.0));
        p.setCompositionMode(compositionModeFor(L.blend));
        if (isIdentity(k)) {
            p.drawImage(r.topLeft(), buf);
        } else {
            // анимированная группа: буфер на весь холст, чтобы поворот не обрезал содержимое
            QImage full(d.width, d.height, QImage::Format_ARGB32_Premultiplied);
            full.fill(Qt::transparent);
            {
                QPainter fp(&full);
                drawChildren(fp, d, km, f, frame, L.id, QRect(0, 0, d.width, d.height), depth + 1);
                if (L.hasMask && L.maskEnabled) {
                    auto mi = f.cels.constFind(maskKey(L.id));
                    if (mi != f.cels.constEnd() && !mi->isNull()) { fp.setCompositionMode(QPainter::CompositionMode_DestinationIn); fp.drawImage(0, 0, *mi); }
                }
            }
            p.save();
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.setTransform(keyTransform(k, QSize(d.width, d.height)), true);
            p.drawImage(0, 0, full);
            p.restore();
        }
    }
}

}  // namespace

/// target — буфер, чей левый верхний пиксель соответствует точке origin холста; r — область холста.
static void renderTo(const DocData& d, int frame, QImage& target, const QPoint& origin, const QRect& r) {
    QPainter p(&target);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(r.translated(-origin), Qt::transparent);
    p.setClipRect(r.translated(-origin));
    p.translate(-origin);
    drawChildren(p, d, collectKeys(d), d.frames.at(frame), frame, 0, r, 0);
}

void renderRegion(const DocData& d, int frame, QImage& target, const QRect& regionIn) {
    if (frame < 0 || frame >= d.frames.size()) return;
    const QRect r = regionIn.intersected(QRect(0, 0, d.width, d.height));
    if (r.isEmpty() || target.isNull()) return;
    renderTo(d, frame, target, QPoint(0, 0), r);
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
    if (frame < 0 || frame >= d.frames.size()) return QColor(0, 0, 0, 0);
    QImage one = transparentImage({1, 1});
    renderTo(d, frame, one, pt, QRect(pt, QSize(1, 1)));
    return QColor::fromRgba(one.convertToFormat(QImage::Format_ARGB32).pixel(0, 0));
}

}  // namespace nexus::compositor

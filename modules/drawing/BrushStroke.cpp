#include "modules/drawing/BrushStroke.h"

#include <QPainter>
#include <algorithm>
#include <cmath>

namespace nexus {

QImage BrushStroke::makeTip(const BrushSettings& s, const QColor& color, bool pixel) {
    const int d = std::clamp(s.size, 1, 1000);
    QImage tip(d, d, QImage::Format_ARGB32_Premultiplied);
    tip.fill(Qt::transparent);
    const double r = d / 2.0;
    const double hard = pixel ? 1.0 : std::clamp(s.hardness / 100.0, 0.0, 1.0);
    const double inner = r * hard;
    const double feather = pixel ? 0.0 : std::max(r - inner, 1.0);
    const double baseAlpha = color.alphaF();

    QImage mask;
    if (s.tip == BrushTip::Custom && !s.customTip.isNull()) {
        QImage scaled = s.customTip.scaled(d, d, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_ARGB32);
        mask = QImage(d, d, QImage::Format_Grayscale8);
        const bool useAlpha = s.customTip.hasAlphaChannel();
        for (int y = 0; y < d; ++y) {
            const QRgb* src = reinterpret_cast<const QRgb*>(scaled.constScanLine(y));
            uchar* dst = mask.scanLine(y);
            for (int x = 0; x < d; ++x)
                dst[x] = useAlpha ? qAlpha(src[x]) : uchar(255 - qGray(src[x]));
        }
    }

    for (int y = 0; y < d; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(tip.scanLine(y));
        for (int x = 0; x < d; ++x) {
            const double dx = x + 0.5 - r, dy = y + 0.5 - r;
            double a = 0;
            switch (s.tip) {
            case BrushTip::Round: {
                const double dist = std::sqrt(dx * dx + dy * dy);
                a = pixel ? (dist <= r ? 1.0 : 0.0) : std::clamp((r - dist) / feather, 0.0, 1.0);
                break;
            }
            case BrushTip::Square: {
                const double dist = std::max(std::abs(dx), std::abs(dy));
                a = pixel ? 1.0 : std::clamp((r - dist) / feather, 0.0, 1.0);
                break;
            }
            case BrushTip::Diamond: {
                const double dist = std::abs(dx) + std::abs(dy);
                a = pixel ? (dist <= r ? 1.0 : 0.0) : std::clamp((r - dist) / feather, 0.0, 1.0);
                break;
            }
            case BrushTip::Custom:
                a = mask.isNull() ? 0.0 : mask.constScanLine(y)[x] / 255.0;
                break;
            }
            if (pixel) a = a >= 0.5 ? 1.0 : 0.0;
            const int ia = int(std::lround(a * baseAlpha * 255.0));
            line[x] = qPremultiply(qRgba(color.red(), color.green(), color.blue(), ia));
        }
    }
    return tip;
}

BrushStroke::BrushStroke(EditorContext& ctx, Mode mode, bool pixelPerfect)
    : ctx_(ctx), mode_(mode), pixel_(pixelPerfect) {}

bool BrushStroke::begin(const QPointF& p) {
    Document* doc = ctx_.document();
    if (!doc || !edit_.begin(doc, doc->currentFrame(), doc->currentLayerId())) return false;
    const BrushSettings& s = ctx_.brush;
    stroke_ = QImage(doc->size(), QImage::Format_ARGB32_Premultiplied);
    stroke_.fill(Qt::transparent);
    QColor c = mode_ == Mode::Erase ? QColor(0, 0, 0) : ctx_.foreground();
    BrushSettings ts = s;
    if (pixel_) ts.hardness = 100;
    tip_ = makeTip(ts, c, pixel_);
    spacing_ = pixel_ ? 1.0 : std::max(1.0, s.size * 0.12);
    raw_ = smoothed_ = last_ = p;
    carry_ = 0;
    pending_ = QRect();
    stamp(p);
    flush();
    return true;
}

void BrushStroke::lineTo(const QPointF& p) {
    if (!edit_.active()) return;
    raw_ = p;
    const double k = 1.0 - std::min(0.95, ctx_.brush.smoothing / 100.0);
    smoothed_ += (p - smoothed_) * k;
    stampSegment(last_, smoothed_);
    last_ = smoothed_;
    flush();
}

bool BrushStroke::end() {
    if (!edit_.active()) return false;
    if (ctx_.brush.smoothing > 0) {
        stampSegment(last_, raw_);
        flush();
    }
    stroke_ = QImage();
    return edit_.commit(mode_ == Mode::Erase ? QStringLiteral("Ластик")
                                             : (pixel_ ? QStringLiteral("Карандаш") : QStringLiteral("Кисть")));
}

void BrushStroke::cancel() {
    edit_.cancel();
    stroke_ = QImage();
}

void BrushStroke::stampSegment(const QPointF& a, const QPointF& b) {
    const QPointF delta = b - a;
    const double len = std::hypot(delta.x(), delta.y());
    if (len < 1e-6) return;
    const QPointF dir = delta / len;
    double d = spacing_ - carry_;
    if (d > len) { carry_ += len; return; }
    while (d <= len) {
        stamp(a + dir * d);
        d += spacing_;
    }
    carry_ = len - (d - spacing_);
}

void BrushStroke::stamp(const QPointF& c) {
    const int d = tip_.width();
    QPainter p(&stroke_);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setOpacity(std::clamp(ctx_.brush.flow / 100.0, 0.01, 1.0));
    QRect r;
    if (pixel_) {
        const QPoint tl(int(std::floor(c.x())) - d / 2, int(std::floor(c.y())) - d / 2);
        p.drawImage(tl, tip_);
        r = QRect(tl, tip_.size());
    } else {
        const QPointF tl(c.x() - d / 2.0, c.y() - d / 2.0);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(tl, tip_);
        r = QRectF(tl, QSizeF(d, d)).toAlignedRect().adjusted(-1, -1, 1, 1);
    }
    pending_ = pending_.isNull() ? r : pending_.united(r);
}

void BrushStroke::flush() {
    const QRect r = pending_.intersected(stroke_.rect());
    pending_ = QRect();
    if (r.isEmpty()) return;
    {
        QPainter p(&edit_.image());
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(r.topLeft(), edit_.base(), r);
        if (ctx_.hasSelection()) {
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setClipPath(ctx_.selection());
        }
        p.setOpacity(std::clamp(ctx_.brush.opacity / 100.0, 0.01, 1.0));
        p.setCompositionMode(mode_ == Mode::Erase ? QPainter::CompositionMode_DestinationOut
                                                  : QPainter::CompositionMode_SourceOver);
        p.drawImage(r.topLeft(), stroke_, r);
    }
    edit_.touch(r);
}

}  // namespace nexus

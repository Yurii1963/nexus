#include "modules/filters/Filters.h"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/commands/CelEdit.h"

namespace nexus::filters {

const QVector<FilterInfo>& allFilters() {
    static const QVector<FilterInfo> v = {
        {Kind::Brightness, "brightness", "Яркость", "Яркость", -100, 100, 0, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Contrast, "contrast", "Контраст", "Контраст", -100, 100, 0, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Hue, "hue", "Тон", "Сдвиг тона (°)", -180, 180, 0, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Saturation, "saturation", "Насыщенность", "Насыщенность", -100, 100, 0, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Grayscale, "grayscale", "Оттенки серого", {}, 0, 0, 0, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Invert, "invert", "Инверсия", {}, 0, 0, 0, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Blur, "blur", "Размытие", "Радиус (px)", 1, 50, 3, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Sharpen, "sharpen", "Резкость", "Сила (%)", 1, 300, 100, {}, {}, 0, 0, 0, 0, 0, 0},
        {Kind::Levels, "levels", "Уровни", "Чёрная точка", 0, 254, 0, "Белая точка", "Гамма (x100)", 1, 255, 255, 10, 400, 100},
        {Kind::ColorBalance, "colorbalance", "Цветовой баланс", "Красный ↔ Голубой", -100, 100, 0, "Зелёный ↔ Пурпурный", "Синий ↔ Жёлтый", -100, 100, 0, -100, 100, 0},
    };
    return v;
}

const FilterInfo& info(Kind k) {
    for (const auto& f : allFilters()) if (f.kind == k) return f;
    return allFilters().first();
}

namespace {
inline int clamp8(double v) { return v < 0 ? 0 : (v > 255 ? 255 : int(v + 0.5)); }

void rgb2hsl(double r, double g, double b, double& h, double& s, double& l) {
    r /= 255; g /= 255; b /= 255;
    const double mx = std::max({r, g, b}), mn = std::min({r, g, b});
    l = (mx + mn) / 2;
    const double d = mx - mn;
    if (d < 1e-9) { h = s = 0; return; }
    s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
    if (mx == r) h = std::fmod((g - b) / d + (g < b ? 6 : 0), 6.0);
    else if (mx == g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h *= 60;
}
double hue2rgb(double p, double q, double t) {
    if (t < 0) t += 1; if (t > 1) t -= 1;
    if (t < 1.0 / 6) return p + (q - p) * 6 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
    return p;
}
void hsl2rgb(double h, double s, double l, int& r, int& g, int& b) {
    h /= 360;
    if (s < 1e-9) { r = g = b = clamp8(l * 255); return; }
    const double q = l < 0.5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    r = clamp8(hue2rgb(p, q, h + 1.0 / 3) * 255);
    g = clamp8(hue2rgb(p, q, h) * 255);
    b = clamp8(hue2rgb(p, q, h - 1.0 / 3) * 255);
}

QImage boxBlur(const QImage& src, int radius) {
    // три прохода box-blur ≈ гауссово размытие; работает в premultiplied — корректно для альфы
    const int w = src.width(), h = src.height();
    std::vector<float> cur(size_t(w) * h * 4), tmp(cur.size());
    for (int y = 0; y < h; ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            float* c = &cur[(size_t(y) * w + x) * 4];
            c[0] = qRed(row[x]); c[1] = qGreen(row[x]); c[2] = qBlue(row[x]); c[3] = qAlpha(row[x]);
        }
    }
    const int r = std::max(1, radius / 2 + 1);
    auto pass = [&](bool horizontal) {
        const int len = horizontal ? w : h, lines = horizontal ? h : w;
        for (int ln = 0; ln < lines; ++ln) {
            for (int ch = 0; ch < 4; ++ch) {
                auto at = [&](int i) -> float& {
                    i = std::clamp(i, 0, len - 1);
                    return cur[((horizontal ? size_t(ln) * w + i : size_t(i) * w + ln)) * 4 + ch];
                };
                double acc = 0;
                for (int i = -r; i <= r; ++i) acc += at(i);
                for (int i = 0; i < len; ++i) {
                    tmp[((horizontal ? size_t(ln) * w + i : size_t(i) * w + ln)) * 4 + ch] = float(acc / (2 * r + 1));
                    acc += at(i + r + 1) - at(i - r);
                }
            }
        }
        cur.swap(tmp);
    };
    for (int k = 0; k < 3; ++k) { pass(true); pass(false); }
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < h; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float* c = &cur[(size_t(y) * w + x) * 4];
            const int a = clamp8(c[3]);
            row[x] = qRgba(std::min(clamp8(c[0]), a), std::min(clamp8(c[1]), a), std::min(clamp8(c[2]), a), a);
        }
    }
    return out;
}
}  // namespace

QImage apply(const QImage& srcIn, Kind kind, const Params& p) {
    if (kind == Kind::Blur) return boxBlur(srcIn.convertToFormat(QImage::Format_ARGB32_Premultiplied), std::clamp(p.a, 1, 50));
    if (kind == Kind::Sharpen) {
        const QImage s = srcIn.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const QImage blur = boxBlur(s, 2);
        const double amt = std::clamp(p.a, 1, 300) / 100.0;
        QImage out(s.size(), QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < s.height(); ++y) {
            const QRgb* a = reinterpret_cast<const QRgb*>(s.constScanLine(y));
            const QRgb* b = reinterpret_cast<const QRgb*>(blur.constScanLine(y));
            QRgb* o = reinterpret_cast<QRgb*>(out.scanLine(y));
            for (int x = 0; x < s.width(); ++x) {
                const int al = qAlpha(a[x]);
                o[x] = qRgba(std::min(clamp8(qRed(a[x]) + (qRed(a[x]) - qRed(b[x])) * amt), al),
                             std::min(clamp8(qGreen(a[x]) + (qGreen(a[x]) - qGreen(b[x])) * amt), al),
                             std::min(clamp8(qBlue(a[x]) + (qBlue(a[x]) - qBlue(b[x])) * amt), al), al);
            }
        }
        return out;
    }

    QImage img = srcIn.convertToFormat(QImage::Format_ARGB32);  // непремультиплицированный
    // таблицы для яркости/контраста/уровней
    int lut[256];
    for (int i = 0; i < 256; ++i) lut[i] = i;
    bool useLut = false;
    if (kind == Kind::Brightness) {
        useLut = true;
        for (int i = 0; i < 256; ++i) lut[i] = clamp8(i + p.a * 2.55);
    } else if (kind == Kind::Contrast) {
        useLut = true;
        const double f = (259.0 * (p.a * 2.55 + 255)) / (255.0 * (259 - p.a * 2.55));
        for (int i = 0; i < 256; ++i) lut[i] = clamp8(f * (i - 128) + 128);
    } else if (kind == Kind::Levels) {
        useLut = true;
        const int bp = std::clamp(p.a, 0, 254), wp = std::clamp(p.b, bp + 1, 255);
        const double gamma = std::clamp(p.c, 10, 400) / 100.0;
        for (int i = 0; i < 256; ++i) {
            const double t = std::clamp((i - bp) / double(wp - bp), 0.0, 1.0);
            lut[i] = clamp8(std::pow(t, 1.0 / gamma) * 255);
        }
    }
    for (int y = 0; y < img.height(); ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QRgb px = row[x];
            const int a = qAlpha(px);
            if (a == 0) continue;
            int r = qRed(px), g = qGreen(px), b = qBlue(px);
            if (useLut) { r = lut[r]; g = lut[g]; b = lut[b]; }
            else switch (kind) {
            case Kind::Grayscale: { const int v = clamp8(0.299 * r + 0.587 * g + 0.114 * b); r = g = b = v; break; }
            case Kind::Invert: r = 255 - r; g = 255 - g; b = 255 - b; break;
            case Kind::Hue: case Kind::Saturation: {
                double h, s, l; rgb2hsl(r, g, b, h, s, l);
                if (kind == Kind::Hue) h = std::fmod(h + p.a + 360.0, 360.0);
                else s = std::clamp(p.a >= 0 ? s * (1 + p.a / 100.0) : s * (1 + p.a / 100.0), 0.0, 1.0);
                hsl2rgb(h, s, l, r, g, b);
                break;
            }
            case Kind::ColorBalance:
                r = clamp8(r + p.a * 1.28); g = clamp8(g + p.b * 1.28); b = clamp8(b - p.c * 1.28);
                break;
            default: break;
            }
            row[x] = qRgba(r, g, b, a);
        }
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

bool applyToCurrentLayer(Document& doc, const QPainterPath& selection, Kind kind, const Params& p) {
    const LayerInfo* L = doc.layerById(doc.currentLayerId());
    if (!L || L->locked || L->isGroup) return false;
    CelEdit ed;
    if (!ed.begin(&doc, doc.currentFrame(), doc.currentLayerId())) return false;
    const QImage filtered = apply(ed.base(), kind, p);
    {
        QPainter pr(&ed.image());
        pr.setCompositionMode(QPainter::CompositionMode_Source);
        if (!selection.isEmpty()) {
            pr.setRenderHint(QPainter::Antialiasing, true);
            pr.setClipPath(selection);
        }
        pr.drawImage(0, 0, filtered);
    }
    ed.touch(selection.isEmpty() ? doc.rect() : selection.boundingRect().toAlignedRect().adjusted(-1, -1, 1, 1));
    return ed.commit(info(kind).name);
}

QImage quantizeToPalette(const QImage& srcIn, const QVector<QRgb>& pal) {
    QImage img = srcIn.convertToFormat(QImage::Format_ARGB32);
    if (pal.isEmpty()) return srcIn;
    for (int y = 0; y < img.height(); ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const int a = qAlpha(row[x]);
            if (a == 0) continue;
            int best = 0;
            long bestD = -1;
            for (int i = 0; i < pal.size(); ++i) {
                const long dr = qRed(row[x]) - qRed(pal[i]), dg = qGreen(row[x]) - qGreen(pal[i]), db = qBlue(row[x]) - qBlue(pal[i]);
                const long d = dr * dr + dg * dg + db * db;
                if (bestD < 0 || d < bestD) { bestD = d; best = i; }
            }
            row[x] = qRgba(qRed(pal[best]), qGreen(pal[best]), qBlue(pal[best]), a);
        }
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

bool applyPaletteToCurrentLayer(Document& doc, const QPainterPath& selection, const QVector<QRgb>& palette) {
    const LayerInfo* L = doc.layerById(doc.currentLayerId());
    if (!L || L->locked || palette.isEmpty()) return false;
    CelEdit ed;
    if (!ed.begin(&doc, doc.currentFrame(), doc.currentLayerId())) return false;
    const QImage q = quantizeToPalette(ed.base(), palette);
    {
        QPainter pr(&ed.image());
        pr.setCompositionMode(QPainter::CompositionMode_Source);
        if (!selection.isEmpty()) { pr.setRenderHint(QPainter::Antialiasing, true); pr.setClipPath(selection); }
        pr.drawImage(0, 0, q);
    }
    ed.touch(doc.rect());
    return ed.commit(QStringLiteral("Привести к палитре"));
}

}  // namespace nexus::filters

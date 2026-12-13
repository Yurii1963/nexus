#include "modules/paper/PaperImport.h"

#include <QPainter>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <vector>

namespace nexus::paper {
namespace {

inline double clamp01(double v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
inline double smoothstep(double a, double b, double x) {
    if (b <= a) return x >= b ? 1.0 : 0.0;
    const double t = clamp01((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}

// --- «чистый лист»: оценка цвета бумаги в каждой точке ------------------------
// Уменьшаем фото, берём локальный максимум (штрихи темнее бумаги и пропадают), размываем, увеличиваем.
void maxFilter(std::vector<float>& a, int w, int h, int r) {
    std::vector<float> tmp(a.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float m = 0;
            for (int k = std::max(0, x - r); k <= std::min(w - 1, x + r); ++k) m = std::max(m, a[y * w + k]);
            tmp[y * w + x] = m;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float m = 0;
            for (int k = std::max(0, y - r); k <= std::min(h - 1, y + r); ++k) m = std::max(m, tmp[k * w + x]);
            a[y * w + x] = m;
        }
}
void boxBlur(std::vector<float>& a, int w, int h, int r) {
    std::vector<float> tmp(a.size());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double s = 0; int n = 0;
            for (int k = std::max(0, x - r); k <= std::min(w - 1, x + r); ++k) { s += a[y * w + k]; ++n; }
            tmp[y * w + x] = float(s / n);
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double s = 0; int n = 0;
            for (int k = std::max(0, y - r); k <= std::min(h - 1, y + r); ++k) { s += tmp[k * w + x]; ++n; }
            a[y * w + x] = float(s / n);
        }
}

/// Карта бумаги: 3 канала (R,G,B) полного размера, значения 0..255.
struct PaperMap {
    QImage small[3];   // Format_Grayscale8 в уменьшенном размере
    QSize full;
    void sample(int x, int y, float out[3]) const {
        // билинейная выборка из уменьшенной карты
        const double fx = (x + 0.5) * small[0].width() / full.width() - 0.5;
        const double fy = (y + 0.5) * small[0].height() / full.height() - 0.5;
        const int x0 = std::clamp(int(std::floor(fx)), 0, small[0].width() - 1), y0 = std::clamp(int(std::floor(fy)), 0, small[0].height() - 1);
        const int x1 = std::min(x0 + 1, small[0].width() - 1), y1 = std::min(y0 + 1, small[0].height() - 1);
        const double tx = clamp01(fx - x0), ty = clamp01(fy - y0);
        for (int c = 0; c < 3; ++c) {
            const uchar* p0 = small[c].constScanLine(y0);
            const uchar* p1 = small[c].constScanLine(y1);
            const double top = p0[x0] * (1 - tx) + p0[x1] * tx, bot = p1[x0] * (1 - tx) + p1[x1] * tx;
            out[c] = float(top * (1 - ty) + bot * ty);
        }
    }
};

PaperMap estimatePaper(const QImage& rgb, bool flatten) {
    PaperMap m;
    m.full = rgb.size();
    const int longSide = std::max(rgb.width(), rgb.height());
    const double scale = flatten ? std::min(1.0, 200.0 / longSide) : 1.0 / longSide;  // без выравнивания — карта 1×1 (одна «белая точка»)
    const int sw = std::max(1, int(std::lround(rgb.width() * scale))), sh = std::max(1, int(std::lround(rgb.height() * scale)));
    const QImage small = rgb.scaled(sw, sh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    for (int c = 0; c < 3; ++c) {
        std::vector<float> ch(size_t(sw) * sh);
        for (int y = 0; y < sh; ++y) {
            const QRgb* line = reinterpret_cast<const QRgb*>(small.constScanLine(y));
            for (int x = 0; x < sw; ++x) ch[size_t(y) * sw + x] = float(c == 0 ? qRed(line[x]) : c == 1 ? qGreen(line[x]) : qBlue(line[x]));
        }
        if (flatten) {
            if (sw >= 8 && sh >= 8) { maxFilter(ch, sw, sh, 3); boxBlur(ch, sw, sh, 2); }
        } else {
            // одна «белая точка»: высокий перцентиль яркости
            std::vector<float> s = ch; std::sort(s.begin(), s.end());
            const float v = s[size_t(s.size() * 0.9)];
            std::fill(ch.begin(), ch.end(), v);
        }
        m.small[c] = QImage(sw, sh, QImage::Format_Grayscale8);
        for (int y = 0; y < sh; ++y) {
            uchar* o = m.small[c].scanLine(y);
            for (int x = 0; x < sw; ++x) o[x] = uchar(std::clamp(int(std::lround(ch[size_t(y) * sw + x])), 1, 255));
        }
    }
    return m;
}

/// «Тёмность» штриха 0..1 для пикселя относительно бумаги.
inline double inkAmount(const float px[3], const float paper[3], Options::Mode mode) {
    double r[3];
    for (int c = 0; c < 3; ++c) r[c] = clamp01(px[c] / std::max(1.0f, paper[c]));
    if (mode == Options::Lines) {
        const double lum = 0.299 * r[0] + 0.587 * r[1] + 0.114 * r[2];
        return 1.0 - lum;
    }
    return 1.0 - std::min({r[0], r[1], r[2]});   // любой цвет, отличающийся от бумаги
}

QImage toRgb32(const QImage& src) { return src.convertToFormat(QImage::Format_RGB32); }

}  // namespace

// ------------------------------------------------------------------ лист
QPolygonF detectPaperQuad(const QImage& photo, bool* found) {
    if (found) *found = false;
    const QPolygonF whole({QPointF(0, 0), QPointF(photo.width(), 0), QPointF(photo.width(), photo.height()), QPointF(0, photo.height())});
    if (photo.isNull() || photo.width() < 16 || photo.height() < 16) return whole;
    const double s = std::min(1.0, 160.0 / std::max(photo.width(), photo.height()));
    const QImage g = photo.scaled(std::max(8, int(photo.width() * s)), std::max(8, int(photo.height() * s)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                         .convertToFormat(QImage::Format_Grayscale8);
    const int w = g.width(), h = g.height();
    // порог Оцу по яркости
    int hist[256] = {0};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) ++hist[g.constScanLine(y)[x]];
    const int total = w * h;
    double sumAll = 0; for (int i = 0; i < 256; ++i) sumAll += i * double(hist[i]);
    double wB = 0, sumB = 0, best = -1; int thr = 128;
    for (int t = 0; t < 256; ++t) {
        wB += hist[t]; if (wB == 0) continue;
        const double wF = total - wB; if (wF == 0) break;
        sumB += t * double(hist[t]);
        const double mB = sumB / wB, mF = (sumAll - sumB) / wF;
        const double var = wB * wF * (mB - mF) * (mB - mF);
        if (var > best) { best = var; thr = t; }
    }
    // самая большая светлая область
    std::vector<int> label(size_t(w) * h, 0);
    int bestLabel = 0, bestSize = 0, cur = 0;
    std::vector<int> stack;
    for (int y0 = 0; y0 < h; ++y0)
        for (int x0 = 0; x0 < w; ++x0) {
            if (label[size_t(y0) * w + x0] || g.constScanLine(y0)[x0] <= thr) continue;
            ++cur; int size = 0;
            stack.assign(1, y0 * w + x0); label[size_t(y0) * w + x0] = cur;
            while (!stack.empty()) {
                const int idx = stack.back(); stack.pop_back(); ++size;
                const int x = idx % w, y = idx / w;
                const int nb[4][2] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
                for (auto& n : nb) {
                    if (n[0] < 0 || n[1] < 0 || n[0] >= w || n[1] >= h) continue;
                    const size_t ni = size_t(n[1]) * w + n[0];
                    if (label[ni] || g.constScanLine(n[1])[n[0]] <= thr) continue;
                    label[ni] = cur; stack.push_back(int(ni));
                }
            }
            if (size > bestSize) { bestSize = size; bestLabel = cur; }
        }
    if (bestSize < total * 0.15 || bestSize > total * 0.97) return whole;   // нет явного листа на тёмном фоне
    // крайние точки по диагоналям
    QPointF tl, tr, br, bl; double mTL = 1e9, mBR = -1e9, mTR = -1e9, mBL = 1e9;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (label[size_t(y) * w + x] != bestLabel) continue;
            const double a = x + y, b = x - y;
            if (a < mTL) { mTL = a; tl = {double(x), double(y)}; }
            if (a > mBR) { mBR = a; br = {double(x + 1), double(y + 1)}; }
            if (b > mTR) { mTR = b; tr = {double(x + 1), double(y)}; }
            if (b < mBL) { mBL = b; bl = {double(x), double(y + 1)}; }
        }
    if (found) *found = true;
    const double k = 1.0 / s;
    return QPolygonF({tl * k, tr * k, br * k, bl * k});
}

QImage correctPerspective(const QImage& photo, const QPolygonF& quad, QSize outSize) {
    if (photo.isNull() || quad.size() < 4) return photo;
    auto dist = [](QPointF a, QPointF b) { return std::hypot(a.x() - b.x(), a.y() - b.y()); };
    if (!outSize.isValid() || outSize.isEmpty()) {
        outSize = QSize(std::max(1, int(std::lround((dist(quad[0], quad[1]) + dist(quad[3], quad[2])) / 2))),
                        std::max(1, int(std::lround((dist(quad[0], quad[3]) + dist(quad[1], quad[2])) / 2))));
    }
    // чуть сжимаем рамку внутрь: на самом краю листа всегда тёмная кайма от фона
    QPolygonF inner = quad.mid(0, 4);
    {
        const QPointF c = (inner[0] + inner[1] + inner[2] + inner[3]) / 4.0;
        for (QPointF& pt : inner) pt = c + (pt - c) * 0.985;
    }
    QPolygonF dst({QPointF(0, 0), QPointF(outSize.width(), 0), QPointF(outSize.width(), outSize.height()), QPointF(0, outSize.height())});
    QTransform t;
    if (!QTransform::quadToQuad(inner, dst, t)) return photo;
    QImage out(outSize, QImage::Format_RGB32);
    out.fill(Qt::white);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setTransform(t);
    p.drawImage(0, 0, photo);
    return out;
}

// ------------------------------------------------------------------ извлечение
double autoSensitivity(const QImage& photo) {
    if (photo.isNull()) return 0.15;
    const QImage rgb = toRgb32(photo.width() > 800 || photo.height() > 800 ? photo.scaled(800, 800, Qt::KeepAspectRatio, Qt::SmoothTransformation) : photo);
    const PaperMap pm = estimatePaper(rgb, true);
    int hist[101] = {0}; int n = 0;
    for (int y = 0; y < rgb.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        for (int x = 0; x < rgb.width(); ++x) {
            float px[3] = {float(qRed(line[x])), float(qGreen(line[x])), float(qBlue(line[x]))}, pp[3];
            pm.sample(x, y, pp);
            const double ink = inkAmount(px, pp, Options::Lines);
            if (ink > 0.04) { ++hist[std::clamp(int(ink * 100), 0, 100)]; ++n; }   // шум бумаги (<4%) в расчёт не берём
        }
    }
    if (n < 20) return 0.15;
    // метод Оцу по гистограмме штрихов
    double sumAll = 0; for (int i = 0; i <= 100; ++i) sumAll += i * double(hist[i]);
    double wB = 0, sumB = 0, best = -1; int thr = 20;
    for (int t = 0; t <= 100; ++t) {
        wB += hist[t]; if (wB == 0) continue;
        const double wF = n - wB; if (wF == 0) break;
        sumB += t * double(hist[t]);
        const double mB = sumB / wB, mF = (sumAll - sumB) / wF, var = wB * wF * (mB - mF) * (mB - mF);
        if (var > best) { best = var; thr = t; }
    }
    return std::clamp(thr / 100.0 * 0.6, 0.06, 0.35);
}

QImage extract(const QImage& photoIn, const Options& opt) {
    if (photoIn.isNull()) return {};
    QImage photo = photoIn;
    if (opt.maxSize > 0 && std::max(photo.width(), photo.height()) > opt.maxSize)
        photo = photo.scaled(opt.maxSize, opt.maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QImage rgb = toRgb32(photo);
    const int w = rgb.width(), h = rgb.height();
    const PaperMap pm = estimatePaper(rgb, opt.flattenLight);
    const double cutoff = std::clamp(opt.sensitivity > 0 ? opt.sensitivity : autoSensitivity(rgb), 0.02, 0.6);
    const double soft = clamp01(opt.softness);
    const double e0 = cutoff * (1.0 - 0.9 * soft), e1 = cutoff * (1.0 + 0.9 * soft) + 1e-3;

    std::vector<float> alpha(size_t(w) * h);
    QImage out(w, h, QImage::Format_ARGB32);
    for (int y = 0; y < h; ++y) {
        const QRgb* in = reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        QRgb* o = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float px[3] = {float(qRed(in[x])), float(qGreen(in[x])), float(qBlue(in[x]))};
            float pp[3]; pm.sample(x, y, pp);
            const double a = smoothstep(e0, e1, inkAmount(px, pp, opt.mode));
            alpha[size_t(y) * w + x] = float(a);
            if (opt.mode == Options::Lines) {
                o[x] = qRgba(opt.lineColor.red(), opt.lineColor.green(), opt.lineColor.blue(), int(std::lround(a * 255)));
            } else {
                // убираем цвет бумаги: делим на оценку бумаги, затем снимаем влияние прозрачности (цвет «на белом» → чистый цвет)
                double c[3];
                for (int k = 0; k < 3; ++k) c[k] = clamp01(px[k] / std::max(1.0f, pp[k]));
                if (a > 0.003) for (int k = 0; k < 3; ++k) c[k] = clamp01(1.0 - (1.0 - c[k]) / a);
                o[x] = qRgba(int(std::lround(c[0] * 255)), int(std::lround(c[1] * 255)), int(std::lround(c[2] * 255)), int(std::lround(a * 255)));
            }
        }
    }
    // убрать пятнышки: связные области с alpha>0.5 меньше minSpeck пикселей
    if (opt.minSpeck > 0) {
        std::vector<char> seen(alpha.size(), 0);
        std::vector<int> stack, comp;
        for (int y0 = 0; y0 < h; ++y0)
            for (int x0 = 0; x0 < w; ++x0) {
                const size_t i0 = size_t(y0) * w + x0;
                if (seen[i0] || alpha[i0] <= 0.5f) continue;
                comp.clear(); stack.assign(1, int(i0)); seen[i0] = 1;
                while (!stack.empty()) {
                    const int idx = stack.back(); stack.pop_back(); comp.push_back(idx);
                    const int x = idx % w, y = idx / w;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            if (!dx && !dy) continue;
                            const int nx = x + dx, ny = y + dy;
                            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                            const size_t ni = size_t(ny) * w + nx;
                            if (seen[ni] || alpha[ni] <= 0.5f) continue;
                            seen[ni] = 1; stack.push_back(int(ni));
                        }
                }
                if (int(comp.size()) < opt.minSpeck) {
                    for (int idx : comp) {
                        const int x = idx % w, y = idx / w;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx) {
                                const int nx = x + dx, ny = y + dy;
                                if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                                reinterpret_cast<QRgb*>(out.scanLine(ny))[nx] = 0;   // и ореол вокруг пятнышка
                                alpha[size_t(ny) * w + nx] = 0;
                            }
                    }
                }
            }
    }
    return out.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

}  // namespace nexus::paper

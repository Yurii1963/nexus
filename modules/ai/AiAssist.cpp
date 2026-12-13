#include "modules/ai/AiAssist.h"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <vector>

#include "modules/paper/PaperImport.h"

namespace nexus::ai {

namespace {
QImage toArgb(const QImage& s) { return s.convertToFormat(QImage::Format_ARGB32); }
inline double dist(QRgb a, int r, int g, int b) {
    const double dr = qRed(a) - r, dg = qGreen(a) - g, db = qBlue(a) - b;
    return std::sqrt(dr * dr + dg * dg + db * db);
}
}  // namespace

QImage removeBackground(const QImage& srcIn, int tolerance, int feather) {
    if (srcIn.isNull()) return {};
    QImage img = toArgb(srcIn);
    const int w = img.width(), h = img.height();
    tolerance = std::clamp(tolerance, 0, 100);
    feather = std::clamp(feather, 0, 4);

    // цвет фона: медиана по пикселям рамки (учитываем только непрозрачные)
    std::vector<int> rs, gs, bs;
    auto sample = [&](int x, int y) {
        const QRgb c = img.pixel(x, y);
        if (qAlpha(c) < 128) return;
        rs.push_back(qRed(c)); gs.push_back(qGreen(c)); bs.push_back(qBlue(c));
    };
    for (int x = 0; x < w; ++x) { sample(x, 0); sample(x, h - 1); }
    for (int y = 0; y < h; ++y) { sample(0, y); sample(w - 1, y); }
    int br = 255, bg = 255, bb = 255;
    if (!rs.empty()) {
        auto med = [](std::vector<int>& v) { std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); return v[v.size() / 2]; };
        br = med(rs); bg = med(gs); bb = med(bs);
    }
    const double tol = tolerance * 4.42;  // 100 ≈ вся шкала расстояния RGB (~441)

    std::vector<uint8_t> bgMask(size_t(w) * h, 0);
    std::deque<int> q;
    auto isBg = [&](int x, int y) {
        const QRgb c = img.pixel(x, y);
        return qAlpha(c) < 128 || dist(c, br, bg, bb) <= tol;
    };
    auto push = [&](int x, int y) {
        const size_t i = size_t(y) * w + x;
        if (bgMask[i] || !isBg(x, y)) return;
        bgMask[i] = 1; q.push_back(int(i));
    };
    for (int x = 0; x < w; ++x) { push(x, 0); push(x, h - 1); }
    for (int y = 0; y < h; ++y) { push(0, y); push(w - 1, y); }
    while (!q.empty()) {
        const int i = q.front(); q.pop_front();
        const int x = i % w, y = i / w;
        if (x > 0) push(x - 1, y);
        if (x + 1 < w) push(x + 1, y);
        if (y > 0) push(x, y - 1);
        if (y + 1 < h) push(x, y + 1);
    }

    // сглаживание края: альфа = доля «не фоновых» соседей в окне
    std::vector<float> alpha(bgMask.size());
    for (size_t i = 0; i < bgMask.size(); ++i) alpha[i] = bgMask[i] ? 0.f : 1.f;
    if (feather > 0) {
        std::vector<float> tmp(alpha.size());
        for (int pass = 0; pass < feather; ++pass) {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    float s = 0; int n = 0;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int xx = x + dx, yy = y + dy;
                            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                            s += alpha[size_t(yy) * w + xx]; ++n;
                        }
                    tmp[size_t(y) * w + x] = s / n;
                }
            // пиксели, не касающиеся фона, остаются полностью непрозрачными
            for (size_t i = 0; i < alpha.size(); ++i) alpha[i] = alpha[i] >= 1.f && tmp[i] > 0.999f ? 1.f : tmp[i];
        }
    }
    for (int y = 0; y < h; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const float a = alpha[size_t(y) * w + x];
            row[x] = qRgba(qRed(row[x]), qGreen(row[x]), qBlue(row[x]), int(qAlpha(row[x]) * a + 0.5f));
        }
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage cleanLineArt(const QImage& src, const QColor& lineColor, double sensitivity, int minSpeck) {
    if (src.isNull()) return {};
    // кладём на белое — после этого штрихом считается всё тёмное; существующая прозрачность = бумага
    QImage flat(src.size(), QImage::Format_ARGB32_Premultiplied);
    flat.fill(Qt::white);
    { QPainter p(&flat); p.drawImage(0, 0, src); }
    paper::Options o;
    o.mode = paper::Options::Lines;
    o.lineColor = lineColor;
    o.sensitivity = sensitivity;
    o.minSpeck = minSpeck;
    o.softness = 0.4;
    o.flattenLight = false;
    return paper::extract(flat, o);
}

QImage colorizeLineArt(const QImage& linesIn, const QVector<QRgb>& palette, int gapClose) {
    if (linesIn.isNull()) return {};
    const QImage lines = toArgb(linesIn);
    const int w = lines.width(), h = lines.height();
    gapClose = std::clamp(gapClose, 0, 8);
    const size_t N = size_t(w) * h;

    // маска линий: заметная альфа (для непрозрачных картинок — тёмные пиксели)
    bool anyTransparent = false;
    for (int y = 0; y < h && !anyTransparent; ++y)
        for (int x = 0; x < w; ++x) if (qAlpha(lines.pixel(x, y)) < 250) { anyTransparent = true; break; }
    std::vector<uint8_t> line(N, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const QRgb c = lines.pixel(x, y);
            line[size_t(y) * w + x] = anyTransparent ? (qAlpha(c) >= 110) : (qGray(c) < 140);
        }

    // закрываем щели: расширяем линии на gapClose/2 (+1), метки считаем по расширенной маске
    std::vector<uint8_t> wide = line;
    const int grow = (gapClose + 1) / 2;
    for (int it = 0; it < grow; ++it) {
        std::vector<uint8_t> next = wide;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                if (wide[size_t(y) * w + x]) continue;
                if ((x > 0 && wide[size_t(y) * w + x - 1]) || (x + 1 < w && wide[size_t(y) * w + x + 1]) ||
                    (y > 0 && wide[size_t(y - 1) * w + x]) || (y + 1 < h && wide[size_t(y + 1) * w + x]))
                    next[size_t(y) * w + x] = 1;
            }
        wide.swap(next);
    }

    // компоненты свободных областей
    std::vector<int> label(N, -1);
    std::vector<int> area;
    std::vector<uint8_t> touchesBorder;
    int count = 0;
    for (int y0 = 0; y0 < h; ++y0)
        for (int x0 = 0; x0 < w; ++x0) {
            const size_t s = size_t(y0) * w + x0;
            if (wide[s] || label[s] >= 0) continue;
            std::deque<int> q{int(s)};
            label[s] = count;
            int a = 0; bool border = false;
            while (!q.empty()) {
                const int i = q.front(); q.pop_front();
                ++a;
                const int x = i % w, y = i / w;
                if (x == 0 || y == 0 || x == w - 1 || y == h - 1) border = true;
                auto go = [&](int xx, int yy) {
                    const size_t j = size_t(yy) * w + xx;
                    if (wide[j] || label[j] >= 0) return;
                    label[j] = count; q.push_back(int(j));
                };
                if (x > 0) go(x - 1, y);
                if (x + 1 < w) go(x + 1, y);
                if (y > 0) go(x, y - 1);
                if (y + 1 < h) go(x, y + 1);
            }
            area.push_back(a); touchesBorder.push_back(border); ++count;
        }

    // внешние области — прозрачные; остальные красим по кругу палитры (крупные первыми)
    QVector<QRgb> pal = palette;
    if (pal.isEmpty()) pal = {qRgb(240, 200, 160)};
    std::vector<int> order;
    for (int i = 0; i < count; ++i) if (!touchesBorder[i]) order.push_back(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return area[a] > area[b]; });
    std::vector<int> colorOf(count, -1);
    for (size_t k = 0; k < order.size(); ++k) colorOf[order[k]] = int(k % pal.size());

    // метки растекаются под линии и в щели (мультиисточниковый обход), внешние остаются без цвета
    std::deque<int> q;
    for (size_t i = 0; i < N; ++i) if (label[i] >= 0) q.push_back(int(i));
    while (!q.empty()) {
        const int i = q.front(); q.pop_front();
        const int x = i % w, y = i / w;
        auto spread = [&](int xx, int yy) {
            const size_t j = size_t(yy) * w + xx;
            if (label[j] >= 0) return;
            label[j] = label[i]; q.push_back(int(j));
        };
        if (x > 0) spread(x - 1, y);
        if (x + 1 < w) spread(x + 1, y);
        if (y > 0) spread(x, y - 1);
        if (y + 1 < h) spread(x, y + 1);
    }
    // но растекание не должно красить «снаружи» линий: пиксели внешних меток остаются прозрачными
    QImage out(w, h, QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    for (int y = 0; y < h; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const int l = label[size_t(y) * w + x];
            if (l < 0 || colorOf[l] < 0) continue;
            const QRgb c = pal[colorOf[l]];
            row[x] = qRgba(qRed(c), qGreen(c), qBlue(c), 255);
        }
    }
    return out.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

}  // namespace nexus::ai

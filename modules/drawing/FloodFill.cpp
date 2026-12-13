#include "modules/drawing/FloodFill.h"

#include <QPainter>
#include <cstdlib>
#include <vector>

namespace nexus {

QImage selectionMask(const QSize& size, const QPainterPath& path) {
    QImage m(size, QImage::Format_Grayscale8);
    m.fill(0);
    QPainter p(&m);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillPath(path, Qt::white);
    return m;
}

QRect floodFill(QImage& dst, const QPoint& seed, const QColor& color, int tol, const QImage* mask) {
    const int w = dst.width(), h = dst.height();
    if (seed.x() < 0 || seed.y() < 0 || seed.x() >= w || seed.y() >= h) return {};
    if (mask && mask->constScanLine(seed.y())[seed.x()] == 0) return {};

    const QImage src = dst.convertToFormat(QImage::Format_ARGB32);
    const QRgb target = reinterpret_cast<const QRgb*>(src.constScanLine(seed.y()))[seed.x()];
    auto match = [&](QRgb c) {
        return std::abs(qRed(c) - qRed(target)) <= tol && std::abs(qGreen(c) - qGreen(target)) <= tol &&
               std::abs(qBlue(c) - qBlue(target)) <= tol && std::abs(qAlpha(c) - qAlpha(target)) <= tol;
    };
    auto allowed = [&](int x, int y) { return !mask || mask->constScanLine(y)[x] != 0; };

    std::vector<uchar> filled(size_t(w) * h, 0);
    std::vector<QPoint> stack;
    stack.push_back(seed);
    const QRgb fillPremul = qPremultiply(color.rgba());
    int minX = w, minY = h, maxX = -1, maxY = -1;

    while (!stack.empty()) {
        QPoint pt = stack.back();
        stack.pop_back();
        const int y = pt.y();
        const QRgb* row = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        uchar* fr = &filled[size_t(y) * w];
        if (fr[pt.x()] || !match(row[pt.x()]) || !allowed(pt.x(), y)) continue;
        int xl = pt.x(), xr = pt.x();
        while (xl > 0 && !fr[xl - 1] && match(row[xl - 1]) && allowed(xl - 1, y)) --xl;
        while (xr < w - 1 && !fr[xr + 1] && match(row[xr + 1]) && allowed(xr + 1, y)) ++xr;
        QRgb* out = reinterpret_cast<QRgb*>(dst.scanLine(y));
        for (int x = xl; x <= xr; ++x) { fr[x] = 1; out[x] = fillPremul; }
        minX = std::min(minX, xl); maxX = std::max(maxX, xr);
        minY = std::min(minY, y); maxY = std::max(maxY, y);
        for (int ny : {y - 1, y + 1}) {
            if (ny < 0 || ny >= h) continue;
            const QRgb* nrow = reinterpret_cast<const QRgb*>(src.constScanLine(ny));
            const uchar* nf = &filled[size_t(ny) * w];
            bool inSpan = false;
            for (int x = xl; x <= xr; ++x) {
                const bool ok = !nf[x] && match(nrow[x]) && allowed(x, ny);
                if (ok && !inSpan) { stack.emplace_back(x, ny); inSpan = true; }
                else if (!ok) inSpan = false;
            }
        }
    }
    if (maxX < 0) return {};
    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}

}  // namespace nexus

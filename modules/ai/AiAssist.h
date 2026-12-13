#pragma once
#include <QColor>
#include <QImage>
#include <QVector>

namespace nexus::ai {

// ВАЖНО: это обычные алгоритмы обработки изображений, а не нейросеть.
// Они работают полностью офлайн, без интернета и ключей.

/// Убирает однотонный фон: цвет фона берётся по краям картинки, затем заливкой от краёв
/// стираются все пиксели, похожие на него (tolerance 0..100). Внутренние области
/// того же цвета (например, белые глаза) сохраняются. feather — сглаживание края в пикселях (0..4).
QImage removeBackground(const QImage& src, int tolerance = 25, int feather = 1);

/// Чистит набросок: убирает фон/серость, пятнышки и делает штрихи однородного цвета.
/// sensitivity < 0 — подобрать автоматически.
QImage cleanLineArt(const QImage& src, const QColor& lineColor = Qt::black, double sensitivity = -1, int minSpeck = 6);

/// Раскрашивает замкнутые области контура цветами палитры. Возвращает слой с заливкой
/// (контур в него не входит — кладите под слой с линиями). gapClose — закрыть щели в линиях до N пикселей.
/// Внешняя область (касающаяся края картинки) остаётся прозрачной.
QImage colorizeLineArt(const QImage& lines, const QVector<QRgb>& palette, int gapClose = 2);

}  // namespace nexus::ai

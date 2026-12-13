#pragma once
#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPoint>
#include <QRect>

namespace nexus {

QRect floodFill(QImage& dst, const QPoint& seed, const QColor& color, int tolerance, const QImage* mask);
QImage selectionMask(const QSize& size, const QPainterPath& path);

}  // namespace nexus

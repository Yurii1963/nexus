#pragma once
#include <QColor>
#include <QImage>

#include "core/document/Document.h"

namespace nexus::compositor {

QImage transparentImage(const QSize& size);
void renderRegion(const DocData& d, int frame, QImage& target, const QRect& region);
QImage renderFrame(const DocData& d, int frame);
QImage flatten(const QImage& img, const QColor& background);
QImage renderTinted(const DocData& d, int frame, const QColor& tint);
QColor samplePixel(const DocData& d, int frame, const QPoint& p);

}  // namespace nexus::compositor

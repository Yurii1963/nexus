#include "core/canvas/ViewTransform.h"

#include <QtMath>
#include <algorithm>
#include <cmath>

namespace nexus {

void ViewTransform::setZoom(double z) { zoom_ = std::clamp(z, kMinZoom, kMaxZoom); }

void ViewTransform::setRotation(double deg) {
    rotation_ = std::fmod(deg, 360.0);
    if (rotation_ < 0) rotation_ += 360.0;
}

QTransform ViewTransform::imageToView() const {
    QTransform t;
    t.translate(view_.width() / 2.0 + pan_.x(), view_.height() / 2.0 + pan_.y());
    t.rotate(rotation_);
    t.scale(zoom_, zoom_);
    t.translate(-image_.width() / 2.0, -image_.height() / 2.0);
    return t;
}

QPointF ViewTransform::toView(const QPointF& i) const { return imageToView().map(i); }

QPointF ViewTransform::toImage(const QPointF& v) const {
    bool ok = false;
    QTransform inv = imageToView().inverted(&ok);
    return ok ? inv.map(v) : QPointF();
}

void ViewTransform::zoomAt(const QPointF& viewPoint, double factor) {
    const QPointF img = toImage(viewPoint);
    setZoom(zoom_ * factor);
    pan_ += viewPoint - toView(img);
}

void ViewTransform::fit(double margin) {
    const double a = qDegreesToRadians(rotation_);
    const double w = std::abs(image_.width() * std::cos(a)) + std::abs(image_.height() * std::sin(a));
    const double h = std::abs(image_.width() * std::sin(a)) + std::abs(image_.height() * std::cos(a));
    const double zx = (view_.width() - 2 * margin) / std::max(1.0, w);
    const double zy = (view_.height() - 2 * margin) / std::max(1.0, h);
    setZoom(std::min(zx, zy));
    pan_ = QPointF(0, 0);
}

void ViewTransform::actualSize() {
    setZoom(1.0);
    pan_ = QPointF(0, 0);
}

}  // namespace nexus

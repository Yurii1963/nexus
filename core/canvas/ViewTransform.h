#pragma once
#include <QPointF>
#include <QSizeF>
#include <QTransform>

namespace nexus {

class ViewTransform {
public:
    static constexpr double kMinZoom = 0.02;
    static constexpr double kMaxZoom = 64.0;

    void setViewSize(const QSizeF& s) { view_ = s; }
    void setImageSize(const QSizeF& s) { image_ = s; }
    QSizeF viewSize() const { return view_; }
    QSizeF imageSize() const { return image_; }

    double zoom() const { return zoom_; }
    double rotation() const { return rotation_; }
    QPointF pan() const { return pan_; }

    void setZoom(double z);
    void setRotation(double deg);
    void setPan(const QPointF& p) { pan_ = p; }
    void panBy(const QPointF& d) { pan_ += d; }
    void rotateBy(double deg) { setRotation(rotation_ + deg); }
    void zoomAt(const QPointF& viewPoint, double factor);
    void fit(double margin = 24.0);
    void actualSize();

    QTransform imageToView() const;
    QPointF toImage(const QPointF& v) const;
    QPointF toView(const QPointF& i) const;

private:
    QSizeF view_{800, 600};
    QSizeF image_{1, 1};
    double zoom_ = 1.0;
    double rotation_ = 0.0;
    QPointF pan_{0, 0};
};

}  // namespace nexus

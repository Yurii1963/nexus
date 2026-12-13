#pragma once
#include <QImage>
#include <QRect>
#include <QString>

#include "core/document/Document.h"

namespace nexus {

class CelEdit {
public:
    bool begin(Document* doc, int frame, int layerId);
    bool active() const { return doc_ != nullptr; }
    int frame() const { return frame_; }
    int layerId() const { return layerId_; }
    QImage& image();
    const QImage& base() const { return base_; }
    void touch(const QRect& r);
    void restoreRect(const QRect& r);
    bool commit(const QString& text);
    void cancel();
private:
    Document* doc_ = nullptr;
    int frame_ = 0, layerId_ = 0;
    QImage base_;
    QRect dirty_;
};

}  // namespace nexus

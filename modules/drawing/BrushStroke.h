#pragma once
#include <QImage>
#include <QPointF>

#include "core/application/EditorContext.h"
#include "core/commands/CelEdit.h"

namespace nexus {

class BrushStroke {
public:
    enum class Mode { Paint, Erase };
    BrushStroke(EditorContext& ctx, Mode mode, bool pixelPerfect);

    bool begin(const QPointF& p);
    void lineTo(const QPointF& p);
    bool end();
    void cancel();

    static QImage makeTip(const BrushSettings& s, const QColor& color, bool pixelPerfect);

private:
    void stampSegment(const QPointF& a, const QPointF& b);
    void stamp(const QPointF& c);
    void flush();

    EditorContext& ctx_;
    Mode mode_;
    bool pixel_;
    CelEdit edit_;
    QImage stroke_, tip_;
    QRect pending_;
    QPointF raw_, smoothed_, last_;
    double carry_ = 0;
    double spacing_ = 1;
};

}  // namespace nexus

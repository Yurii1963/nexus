#pragma once
#include "core/application/Tool.h"
#include "modules/transforms/FloatingEdit.h"

namespace nexus {

class MoveTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("move"); }
    QString name() const override { return QStringLiteral("Перемещение"); }
    Qt::CursorShape cursorShape() const override { return Qt::SizeAllCursor; }
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
private:
    FloatingEdit fe_;
    QPointF start_;
    bool dragging_ = false;
};

class TransformTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("transform"); }
    QString name() const override { return QStringLiteral("Трансформация"); }
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
    void paintOverlay(QPainter& p, const ViewTransform& v) override;
private:
    enum class Mode { None, Move, Scale, Rotate };
    QRectF currentBox() const;
    int hitHandle(const QRectF& box, const QPointF& pos) const;
    static QPointF handlePos(const QRectF& box, int h);
    QTransform transformFor(const ToolEvent& e) const;

    FloatingEdit fe_;
    Mode mode_ = Mode::None;
    int handle_ = -1;
    QRectF box_;
    QPointF start_;
    mutable QRect cachedBounds_;
    mutable int cacheKey_ = -1;
    mutable int cacheFrame_ = -1, cacheLayer_ = -1;
    QTransform lastT_;
};

}  // namespace nexus

#pragma once
#include <memory>

#include "core/application/Tool.h"
#include "core/commands/CelEdit.h"
#include "modules/drawing/BrushStroke.h"

namespace nexus {

class StrokeTool : public Tool {
    Q_OBJECT
public:
    enum class Kind { Brush, Pencil, Eraser };
    StrokeTool(EditorContext& ctx, Kind kind) : Tool(ctx), kind_(kind) {}
    QString id() const override;
    QString name() const override;
    int options() const override;
    bool showsBrushCursor() const override { return true; }
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
private:
    Kind kind_;
    std::unique_ptr<BrushStroke> stroke_;
    QPointF lastPoint_;
    bool hasLast_ = false;
};

class FillTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("fill"); }
    QString name() const override { return QStringLiteral("Заливка"); }
    int options() const override { return OptTolerance | OptOpacity; }
    void press(const ToolEvent& e) override;
};

class GradientTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("gradient"); }
    QString name() const override { return QStringLiteral("Градиент"); }
    int options() const override { return OptGradient | OptOpacity; }
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
    void paintOverlay(QPainter& p, const ViewTransform& v) override;
private:
    void render(const QPointF& to);
    CelEdit edit_;
    QPointF start_, cur_;
    bool dragging_ = false;
};

class EyedropperTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("eyedropper"); }
    QString name() const override { return QStringLiteral("Пипетка"); }
    void press(const ToolEvent& e) override { pick(e); }
    void move(const ToolEvent& e) override { if (e.buttons != Qt::NoButton) pick(e); }
private:
    void pick(const ToolEvent& e);
};

class ShapeTool : public Tool {
    Q_OBJECT
public:
    enum class Shape { Line, Rect, Ellipse };
    ShapeTool(EditorContext& ctx, Shape s) : Tool(ctx), shape_(s) {}
    QString id() const override;
    QString name() const override;
    int options() const override;
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
private:
    void render(const QPointF& to, Qt::KeyboardModifiers mods);
    Shape shape_;
    CelEdit edit_;
    QPointF start_;
    QRect lastRect_;
    bool dragging_ = false;
};

}  // namespace nexus

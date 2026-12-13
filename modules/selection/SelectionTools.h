#pragma once
#include <QPolygonF>

#include "core/application/Tool.h"

namespace nexus {

class RectSelectTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("selrect"); }
    QString name() const override { return QStringLiteral("Прямоугольное выделение"); }
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
protected:
    QPainterPath shape(const QPointF& a, const QPointF& b, bool constrain) const;
    QPainterPath combine(const QPainterPath& next) const;
    QPainterPath original_;
    QPointF start_;
    Qt::KeyboardModifiers mods_ = Qt::NoModifier;
    bool dragging_ = false;
    bool moved_ = false;
};

class FreehandSelectTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("sellasso"); }
    QString name() const override { return QStringLiteral("Свободное выделение"); }
    void press(const ToolEvent& e) override;
    void move(const ToolEvent& e) override;
    void release(const ToolEvent& e) override;
    void cancel() override;
private:
    QPainterPath build() const;
    QPainterPath original_;
    QPolygonF points_;
    Qt::KeyboardModifiers mods_ = Qt::NoModifier;
    bool dragging_ = false;
};

}  // namespace nexus

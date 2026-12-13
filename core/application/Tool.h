#pragma once
#include <QKeySequence>
#include <QObject>
#include <QPainter>
#include <functional>
#include <memory>

#include "core/application/EditorContext.h"
#include "core/canvas/ViewTransform.h"

namespace nexus {

struct ToolEvent {
    QPointF pos;
    Qt::MouseButton button = Qt::NoButton;
    Qt::MouseButtons buttons = Qt::NoButton;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;
};

enum ToolOption {
    OptBrushSize = 1 << 0,
    OptHardness = 1 << 1,
    OptOpacity = 1 << 2,
    OptFlow = 1 << 3,
    OptSmoothing = 1 << 4,
    OptTip = 1 << 5,
    OptTolerance = 1 << 6,
    OptShapeFill = 1 << 7,
    OptAntialias = 1 << 8,
    OptGradient = 1 << 9,
};

class Tool : public QObject {
    Q_OBJECT
public:
    explicit Tool(EditorContext& ctx) : ctx_(ctx) {}
    ~Tool() override = default;

    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString iconName() const { return id(); }
    virtual int options() const { return 0; }
    virtual bool showsBrushCursor() const { return false; }
    virtual Qt::CursorShape cursorShape() const { return Qt::CrossCursor; }

    virtual void activate() {}
    virtual void deactivate() { cancel(); }
    virtual void press(const ToolEvent&) {}
    virtual void move(const ToolEvent&) {}
    virtual void release(const ToolEvent&) {}
    virtual void cancel() {}
    virtual void paintOverlay(QPainter&, const ViewTransform&) {}

    void setView(const ViewTransform* v) { view_ = v; }

signals:
    void message(const QString& text);
    void overlayChanged();

protected:
    bool canEditCurrentLayer();

    EditorContext& ctx_;
    const ViewTransform* view_ = nullptr;
};

struct ToolDescriptor {
    QString id;
    QString name;
    QString iconName;
    QKeySequence shortcut;
    std::function<std::unique_ptr<Tool>(EditorContext&)> factory;
};

}  // namespace nexus

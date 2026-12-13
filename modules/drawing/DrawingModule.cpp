#include "modules/drawing/DrawingModule.h"

#include "modules/drawing/DrawingTools.h"

namespace nexus {
namespace {
template <class T, class... A>
ToolDescriptor desc(const QString& id, const QString& name, const QString& key, A... args) {
    ToolDescriptor d;
    d.id = id;
    d.name = name;
    d.iconName = id;
    d.shortcut = QKeySequence(key);
    d.factory = [=](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<T>(c, args...); };
    return d;
}
template <class T>
ToolDescriptor descNoArgs(const QString& id, const QString& name, const QString& key) {
    ToolDescriptor d;
    d.id = id;
    d.name = name;
    d.iconName = id;
    d.shortcut = QKeySequence(key);
    d.factory = [](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<T>(c); };
    return d;
}

class DrawingModule : public IModule {
public:
    QString id() const override { return QStringLiteral("drawing"); }
    QString name() const override { return QStringLiteral("Рисование"); }
    bool isRequired() const override { return true; }
    QList<ToolDescriptor> tools() const override {
        using K = StrokeTool::Kind;
        using S = ShapeTool::Shape;
        return {
            desc<StrokeTool>("brush", "Кисть", "B", K::Brush),
            desc<StrokeTool>("pencil", "Карандаш", "P", K::Pencil),
            desc<StrokeTool>("eraser", "Ластик", "E", K::Eraser),
            descNoArgs<FillTool>("fill", "Заливка", "F"),
            descNoArgs<GradientTool>("gradient", "Градиент", "G"),
            descNoArgs<EyedropperTool>("eyedropper", "Пипетка", "I"),
            desc<ShapeTool>("line", "Линия", "L", S::Line),
            desc<ShapeTool>("rect", "Прямоугольник", "U", S::Rect),
            desc<ShapeTool>("ellipse", "Эллипс", "O", S::Ellipse),
        };
    }
};
}  // namespace

std::unique_ptr<IModule> createDrawingModule() { return std::make_unique<DrawingModule>(); }

}  // namespace nexus

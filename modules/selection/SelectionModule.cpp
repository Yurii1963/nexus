#include "modules/selection/SelectionModule.h"

#include "modules/selection/SelectionTools.h"

namespace nexus {
namespace {
class SelectionModule : public IModule {
public:
    QString id() const override { return QStringLiteral("selection"); }
    QString name() const override { return QStringLiteral("Выделение"); }
    QList<ToolDescriptor> tools() const override {
        ToolDescriptor a, b;
        a.id = a.iconName = QStringLiteral("selrect");
        a.name = QStringLiteral("Прямоугольное выделение");
        a.shortcut = QKeySequence(QStringLiteral("M"));
        a.factory = [](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<RectSelectTool>(c); };
        b.id = b.iconName = QStringLiteral("sellasso");
        b.name = QStringLiteral("Свободное выделение");
        b.shortcut = QKeySequence(QStringLiteral("Q"));
        b.factory = [](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<FreehandSelectTool>(c); };
        return {a, b};
    }
};
}  // namespace
std::unique_ptr<IModule> createSelectionModule() { return std::make_unique<SelectionModule>(); }
}  // namespace nexus

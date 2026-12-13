#include "modules/transforms/TransformsModule.h"

#include "modules/transforms/TransformTools.h"

namespace nexus {
namespace {
class TransformsModule : public IModule {
public:
    QString id() const override { return QStringLiteral("transforms"); }
    QString name() const override { return QStringLiteral("Перемещение и трансформация"); }
    QList<ToolDescriptor> tools() const override {
        ToolDescriptor a, b;
        a.id = a.iconName = QStringLiteral("move");
        a.name = QStringLiteral("Перемещение");
        a.shortcut = QKeySequence(QStringLiteral("V"));
        a.factory = [](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<MoveTool>(c); };
        b.id = b.iconName = QStringLiteral("transform");
        b.name = QStringLiteral("Трансформация");
        b.shortcut = QKeySequence(QStringLiteral("T"));
        b.factory = [](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<TransformTool>(c); };
        return {a, b};
    }
};
}  // namespace
std::unique_ptr<IModule> createTransformsModule() { return std::make_unique<TransformsModule>(); }
}  // namespace nexus

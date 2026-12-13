#include "modules/text/TextModule.h"

#include "modules/text/TextTool.h"

namespace nexus {
namespace {
class TextModule : public IModule {
public:
    QString id() const override { return QStringLiteral("text"); }
    QString name() const override { return QStringLiteral("Текст"); }
    QList<ToolDescriptor> tools() const override {
        ToolDescriptor t;
        t.id = t.iconName = QStringLiteral("text");
        t.name = QStringLiteral("Текст");
        t.shortcut = QKeySequence(QStringLiteral("X"));
        t.factory = [](EditorContext& c) -> std::unique_ptr<Tool> { return std::make_unique<TextTool>(c); };
        return {t};
    }
};
}  // namespace
std::unique_ptr<IModule> createTextModule() { return std::make_unique<TextModule>(); }
}  // namespace nexus

// Пример стороннего плагина NEXUS Studio: инструмент «Звезда» (клик — рисует звезду основным цветом).
// Показывает минимальный Plugin API: INexusPlugin → IModule → ToolDescriptor → Tool.
#include <QObject>
#include <QPainter>
#include <QPolygonF>
#include <cmath>

#include "core/application/Tool.h"
#include "core/commands/CelEdit.h"
#include "core/plugin_system/ModuleManager.h"

namespace {

class StarTool : public nexus::Tool {
public:
    using nexus::Tool::Tool;
    QString id() const override { return QStringLiteral("example_star"); }
    QString name() const override { return QStringLiteral("Звезда (плагин)"); }
    QString iconName() const override { return QStringLiteral("plugin_star"); }
    int options() const override { return nexus::OptBrushSize | nexus::OptOpacity; }
    void press(const nexus::ToolEvent& e) override {
        if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
        nexus::Document* d = ctx_.document();
        nexus::CelEdit ed;
        if (!ed.begin(d, d->currentFrame(), d->currentLayerId())) return;
        const double R = qMax(3, ctx_.brush.size * 2), r = R * 0.45;
        QPolygonF star;
        for (int i = 0; i < 10; ++i) {
            const double a = -M_PI / 2 + i * M_PI / 5, rad = (i % 2 == 0) ? R : r;
            star << QPointF(e.pos.x() + std::cos(a) * rad, e.pos.y() + std::sin(a) * rad);
        }
        {
            QPainter p(&ed.image());
            p.setRenderHint(QPainter::Antialiasing, true);
            if (ctx_.hasSelection()) p.setClipPath(ctx_.selection());
            p.setOpacity(ctx_.brush.opacity / 100.0);
            p.setPen(Qt::NoPen);
            p.setBrush(ctx_.foreground());
            p.drawPolygon(star);
        }
        ed.touch(star.boundingRect().toAlignedRect().adjusted(-2, -2, 2, 2));
        ed.commit(name());
    }
};

class StarModule : public nexus::IModule {
public:
    QString id() const override { return QStringLiteral("example.star"); }
    QString name() const override { return QStringLiteral("Пример: звезда"); }
    QList<nexus::ToolDescriptor> tools() const override {
        nexus::ToolDescriptor d;
        d.id = QStringLiteral("example_star");
        d.name = QStringLiteral("Звезда (плагин)");
        d.iconName = QStringLiteral("plugin_star");
        d.factory = [](nexus::EditorContext& c) -> std::unique_ptr<nexus::Tool> { return std::make_unique<StarTool>(c); };
        return {d};
    }
};

}  // namespace

class StarPlugin : public QObject, public nexus::INexusPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID NexusPlugin_iid FILE "plugin.json")
    Q_INTERFACES(nexus::INexusPlugin)
public:
    nexus::IModule* createModule() override { return new StarModule; }
};

#include "StarPlugin.moc"

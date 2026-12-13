#include "core/plugin_system/ModuleManager.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QPluginLoader>
#include <QSettings>

#include "modules/drawing/DrawingModule.h"
#include "modules/selection/SelectionModule.h"
#include "modules/text/TextModule.h"
#include "modules/transforms/TransformsModule.h"

namespace nexus {

void ModuleManager::registerModule(std::unique_ptr<IModule> m) {
    for (const auto& e : modules_) if (e->id() == m->id()) return;  // повторная регистрация игнорируется
    modules_.push_back(std::move(m));
}

bool ModuleManager::isEnabled(const QString& id) const {
    for (const auto& m : modules_)
        if (m->id() == id && m->isRequired()) return true;
    return QSettings().value(QStringLiteral("modules/%1/enabled").arg(id), true).toBool();
}

void ModuleManager::setEnabled(const QString& id, bool enabled) {
    QSettings().setValue(QStringLiteral("modules/%1/enabled").arg(id), enabled);
}

QList<ToolDescriptor> ModuleManager::enabledTools() const {
    QList<ToolDescriptor> out;
    for (const auto& m : modules_)
        if (isEnabled(m->id())) out += m->tools();
    return out;
}

QString ModuleManager::fileSha256(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return {};
    return QString::fromLatin1(h.result().toHex());
}

bool ModuleManager::isTrusted(const QString& sha) {
    return QSettings().value(QStringLiteral("plugins/trusted")).toStringList().contains(sha);
}

void ModuleManager::setTrusted(const QString& sha, bool trusted) {
    QSettings s;
    QStringList l = s.value(QStringLiteral("plugins/trusted")).toStringList();
    l.removeAll(sha);
    if (trusted) l << sha;
    s.setValue(QStringLiteral("plugins/trusted"), l);
}

QList<PluginCandidate> ModuleManager::scanPlugins(const QString& dir) {
    QList<PluginCandidate> out;
    const QStringList filters = {"*.dll", "*.so", "*.dylib"};
    for (const QFileInfo& fi : QDir(dir).entryInfoList(filters, QDir::Files)) {
        PluginCandidate c;
        c.path = fi.absoluteFilePath();
        c.sha256 = fileSha256(c.path);
        c.trusted = !c.sha256.isEmpty() && isTrusted(c.sha256);
        if (!c.trusted) {
            c.state = QStringLiteral("Не доверенный — не загружен");
            out << c;
            continue;
        }
        auto* loader = new QPluginLoader(c.path);
        QObject* obj = loader->instance();
        auto* plugin = obj ? qobject_cast<INexusPlugin*>(obj) : nullptr;
        if (!plugin) {
            c.state = QStringLiteral("Ошибка: %1").arg(loader->errorString());
            delete loader;
        } else {
            std::unique_ptr<IModule> m(plugin->createModule());
            if (m) { registerModule(std::move(m)); c.state = QStringLiteral("Загружен"); }
            else c.state = QStringLiteral("Ошибка: плагин не создал модуль");
            pluginObjects_.push_back(obj);  // загрузчик намеренно живёт до конца работы
        }
        out << c;
    }
    return out;
}

void registerBuiltinModules(ModuleManager& mm) {
    mm.registerModule(createDrawingModule());
    mm.registerModule(createSelectionModule());
    mm.registerModule(createTransformsModule());
    mm.registerModule(createTextModule());
}

}  // namespace nexus

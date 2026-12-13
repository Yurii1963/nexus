#pragma once
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>
#include <vector>

#include "core/application/Tool.h"

namespace nexus {

/// Единый интерфейс подключаемого модуля (встроенного или сторонней библиотеки).
class IModule {
public:
    virtual ~IModule() = default;
    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString version() const { return QStringLiteral("1.0"); }
    virtual bool isRequired() const { return false; }
    virtual QList<ToolDescriptor> tools() const = 0;
};

/// Интерфейс для сторонних плагинов (Qt-плагин: библиотека в папке plugins/).
class INexusPlugin {
public:
    virtual ~INexusPlugin() = default;
    virtual IModule* createModule() = 0;  // владение переходит вызывающему
};

}  // namespace nexus

#define NexusPlugin_iid "org.nexusstudio.INexusPlugin/1.0"
Q_DECLARE_INTERFACE(nexus::INexusPlugin, NexusPlugin_iid)

namespace nexus {

struct PluginCandidate {
    QString path;
    QString sha256;
    bool trusted = false;   // пользователь явно разрешил именно этот файл (по SHA-256)
    QString state;          // Загружен / Не доверенный / Ошибка: ...
};

class ModuleManager {
public:
    void registerModule(std::unique_ptr<IModule> m);
    const std::vector<std::unique_ptr<IModule>>& modules() const { return modules_; }

    bool isEnabled(const QString& moduleId) const;
    void setEnabled(const QString& moduleId, bool enabled);

    QList<ToolDescriptor> enabledTools() const;

    // ---- сторонние плагины: безопасная загрузка ----
    /// Сканирует каталог, загружает ТОЛЬКО файлы, чей SHA-256 есть в списке доверенных.
    QList<PluginCandidate> scanPlugins(const QString& dir);
    static bool isTrusted(const QString& sha256);
    static void setTrusted(const QString& sha256, bool trusted);
    static QString fileSha256(const QString& path);

private:
    std::vector<std::unique_ptr<IModule>> modules_;
    std::vector<QObject*> pluginObjects_;
};

void registerBuiltinModules(ModuleManager& mm);

}  // namespace nexus

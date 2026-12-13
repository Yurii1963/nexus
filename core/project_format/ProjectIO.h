#pragma once
#include <QString>
#include <QStringList>
#include <memory>

#include "core/document/Document.h"

namespace nexus::project {

constexpr quint32 kFormatVersion = 2;   // 2: группы, маски, ключи анимации (файлы версии 1 по-прежнему открываются)

struct LoadReport {
    QStringList warnings;
    bool recovered = false;
    quint32 fileVersion = 0;
};

/// "NEXUSPRJ" | u32 версия | u32 размер манифеста | SHA-256(манифест) | JSON-манифест | PNG-блоки.
/// Запись атомарная (QSaveFile).
bool save(const QString& path, const DocData& data, QString* error);
std::unique_ptr<Document> load(const QString& path, LoadReport* report, QString* error);

}  // namespace nexus::project

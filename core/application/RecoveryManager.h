#pragma once
#include <QLockFile>
#include <QMutex>
#include <QString>
#include <memory>

#include "core/document/Document.h"

namespace nexus {

class RecoveryManager {
public:
    explicit RecoveryManager(const QString& dir = QString());
    /// Портативный режим: если задано, автосохранение хранится здесь, а не в профиле пользователя.
    static QString& portableDir();
    bool begin();
    bool hasRecovery() const { return crashed_; }
    QString autosavePath() const;
    QString originalPathOfRecovery() const;
    bool write(const DocData& data, const QString& originalPath, QString* error = nullptr);
    void discard();
    void endSession();
private:
    QString dir_;
    std::unique_ptr<QLockFile> lock_;
    QMutex mutex_;
    bool crashed_ = false;
};

}  // namespace nexus

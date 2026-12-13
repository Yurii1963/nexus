#include "core/application/RecoveryManager.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QStandardPaths>

#include "core/project_format/ProjectIO.h"

namespace nexus {

RecoveryManager::RecoveryManager(const QString& dir) {
    dir_ = !dir.isEmpty() ? dir : (!portableDir().isEmpty() ? portableDir() : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/autosave");
    QDir().mkpath(dir_);
}

QString& RecoveryManager::portableDir() { static QString d; return d; }

QString RecoveryManager::autosavePath() const { return QDir(dir_).filePath("autosave.nexus"); }

bool RecoveryManager::begin() {
    lock_ = std::make_unique<QLockFile>(QDir(dir_).filePath("session.lock"));
    lock_->setStaleLockTime(0);
    if (!lock_->tryLock(100)) {
        lock_.reset();
        return false;
    }
    crashed_ = QFile::exists(autosavePath());
    return crashed_;
}

QString RecoveryManager::originalPathOfRecovery() const {
    QFile f(QDir(dir_).filePath("autosave.json"));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object().value("original").toString();
}

bool RecoveryManager::write(const DocData& data, const QString& originalPath, QString* error) {
    if (!lock_) return false;
    QMutexLocker lk(&mutex_);
    if (!project::save(autosavePath(), data, error)) return false;
    QFile meta(QDir(dir_).filePath("autosave.json"));
    if (meta.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QJsonObject o;
        o["original"] = originalPath;
        meta.write(QJsonDocument(o).toJson());
    }
    return true;
}

void RecoveryManager::discard() {
    QMutexLocker lk(&mutex_);
    QFile::remove(autosavePath());
    QFile::remove(QDir(dir_).filePath("autosave.json"));
    crashed_ = false;
}

void RecoveryManager::endSession() {
    if (lock_) lock_->unlock();
    lock_.reset();
}

}  // namespace nexus

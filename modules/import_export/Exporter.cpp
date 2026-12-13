#include "modules/import_export/Exporter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>

#include "core/rendering/Compositor.h"
#include "modules/import_export/GifWriter.h"

namespace nexus::exporter {

QStringList supportedImageSuffixes() { return {"png", "jpg", "jpeg", "webp", "bmp"}; }

bool exportImage(const DocData& d, int frame, const QString& path, const QColor& bg, QString* error) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    QImage img = compositor::renderFrame(d, frame);
    const bool needsFlatten = suffix == "jpg" || suffix == "jpeg" || suffix == "bmp";
    if (needsFlatten) img = compositor::flatten(img, bg);
    QImageWriter w(path);
    if (suffix == "jpg" || suffix == "jpeg") w.setQuality(95);
    if (suffix == "webp") w.setQuality(100);
    if (!w.write(img.convertToFormat(needsFlatten ? QImage::Format_RGB32 : QImage::Format_ARGB32))) {
        if (error) *error = QStringLiteral("Не удалось сохранить «%1»: %2").arg(QFileInfo(path).fileName(), w.errorString());
        return false;
    }
    return true;
}

bool exportPngSequence(const DocData& d, const QString& dir, const QString& baseName, const Progress& progress, QString* error) {
    QDir().mkpath(dir);
    const int n = d.frames.size();
    const int digits = qMax(4, QString::number(n).size());
    for (int i = 0; i < n; ++i) {
        if (progress && !progress(i, n)) { if (error) *error = QStringLiteral("Отменено"); return false; }
        const QString name = QStringLiteral("%1_%2.png").arg(baseName).arg(i + 1, digits, 10, QLatin1Char('0'));
        QImage img = compositor::renderFrame(d, i).convertToFormat(QImage::Format_ARGB32);
        if (!img.save(QDir(dir).filePath(name), "PNG")) {
            if (error) *error = QStringLiteral("Не удалось записать %1").arg(name);
            return false;
        }
    }
    if (progress) progress(n, n);
    return true;
}

bool exportGif(const DocData& d, const QString& path, const GifOptions& opt, const Progress& progress, QString* error) {
    GifWriter gif;
    if (!gif.open(path, d.width, d.height, opt.loop, error)) return false;
    const int n = d.frames.size();
    for (int i = 0; i < n; ++i) {
        if (progress && !progress(i, n)) { gif.abort(); if (error) *error = QStringLiteral("Отменено"); return false; }
        QImage img = compositor::renderFrame(d, i);
        if (!opt.transparency) img = compositor::flatten(img, opt.background);
        const int delay = int(qRound(100.0 * d.frames[i].duration / d.fps));
        if (!gif.addFrame(img, delay, opt.transparency)) {
            gif.abort();
            if (error) *error = QStringLiteral("Ошибка записи GIF (кадр %1)").arg(i + 1);
            return false;
        }
    }
    if (!gif.close(error)) return false;
    if (progress) progress(n, n);
    return true;
}

QString findFfmpeg() {
#ifdef Q_OS_WIN
    const QString exe = QStringLiteral("ffmpeg.exe");
#else
    const QString exe = QStringLiteral("ffmpeg");
#endif
    const QString local = QDir(QCoreApplication::applicationDirPath()).filePath(exe);
    if (QFileInfo::exists(local)) return local;
    const QString local2 = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("ffmpeg/") + exe);
    if (QFileInfo::exists(local2)) return local2;
    return QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
}

bool exportMp4(const DocData& d, const QString& path, const QColor& bg, const Progress& progress, QString* error,
               const QString& ffmpegIn) {
    const QString ffmpeg = ffmpegIn.isEmpty() ? findFfmpeg() : ffmpegIn;
    if (ffmpeg.isEmpty()) {
        if (error) *error = QStringLiteral("FFmpeg не найден. Положите ffmpeg.exe рядом с программой или добавьте его в PATH.");
        return false;
    }
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(ffmpeg, {"-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba",
                     "-s", QStringLiteral("%1x%2").arg(d.width).arg(d.height),
                     "-r", QString::number(d.fps), "-i", "-",
                     "-vf", "pad=ceil(iw/2)*2:ceil(ih/2)*2", "-c:v", "libx264", "-pix_fmt", "yuv420p",
                     "-movflags", "+faststart", path});
    if (!p.waitForStarted(5000)) {
        if (error) *error = QStringLiteral("Не удалось запустить FFmpeg: %1").arg(p.errorString());
        return false;
    }
    const int n = d.frames.size();
    QByteArray log;
    for (int i = 0; i < n; ++i) {
        if (progress && !progress(i, n)) { p.kill(); p.waitForFinished(2000); if (error) *error = QStringLiteral("Отменено"); return false; }
        QImage img = compositor::flatten(compositor::renderFrame(d, i), bg).convertToFormat(QImage::Format_RGBA8888);
        QByteArray raw(reinterpret_cast<const char*>(img.constBits()), qsizetype(img.sizeInBytes()));
        for (int t = 0; t < d.frames[i].duration; ++t) {
            if (p.write(raw) != raw.size()) { log += p.readAll(); goto failed; }
            while (p.bytesToWrite() > 0) {
                if (!p.waitForBytesWritten(10000)) goto failed;
                log += p.readAll();
            }
            log += p.readAll();
        }
    }
    p.closeWriteChannel();
    if (!p.waitForFinished(-1) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) goto failed;
    if (progress) progress(n, n);
    return true;
failed:
    log += p.readAll();
    if (error) *error = QStringLiteral("FFmpeg завершился с ошибкой:\n%1").arg(QString::fromLocal8Bit(log).trimmed());
    p.kill();
    return false;
}

QImage importImage(const QString& path, QString* error) {
    QImageReader r(path);
    r.setAutoTransform(true);
    QImage img = r.read();
    if (img.isNull()) {
        if (error) *error = QStringLiteral("Не удалось прочитать изображение: %1").arg(r.errorString());
        return {};
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage buildSpriteSheet(const DocData& d, int columns, int padding) {
    const int n = d.frames.size();
    if (columns <= 0) columns = int(std::ceil(std::sqrt(double(n))));
    columns = qBound(1, columns, n);
    padding = qMax(0, padding);
    const int rows = (n + columns - 1) / columns;
    QImage sheet(columns * d.width + (columns + 1) * padding, rows * d.height + (rows + 1) * padding,
                 QImage::Format_ARGB32_Premultiplied);
    sheet.fill(Qt::transparent);
    QPainter p(&sheet);
    for (int i = 0; i < n; ++i) {
        const int cx = i % columns, cy = i / columns;
        p.drawImage(padding + cx * (d.width + padding), padding + cy * (d.height + padding), compositor::renderFrame(d, i));
    }
    return sheet;
}

bool exportSpriteSheet(const DocData& d, const QString& pngPath, int columns, int padding, QString* error) {
    if (columns <= 0) columns = int(std::ceil(std::sqrt(double(d.frames.size()))));
    columns = qBound(1, columns, int(d.frames.size()));
    const QImage sheet = buildSpriteSheet(d, columns, padding);
    if (!sheet.convertToFormat(QImage::Format_ARGB32).save(pngPath, "PNG")) {
        if (error) *error = QStringLiteral("Не удалось сохранить спрайт-лист");
        return false;
    }
    // описание раскадровки рядом с картинкой
    QJsonArray fr;
    for (int i = 0; i < d.frames.size(); ++i) {
        const int cx = i % columns, cy = i / columns;
        QJsonObject o;
        o["x"] = padding + cx * (d.width + padding);
        o["y"] = padding + cy * (d.height + padding);
        o["w"] = d.width; o["h"] = d.height;
        o["durationMs"] = int(std::lround(1000.0 * d.frames[i].duration / d.fps));
        fr.append(o);
    }
    QJsonObject root;
    root["image"] = QFileInfo(pngPath).fileName();
    root["frames"] = fr;
    QSaveFile f(QFileInfo(pngPath).dir().filePath(QFileInfo(pngPath).completeBaseName() + ".json"));
    if (!f.open(QIODevice::WriteOnly)) { if (error) *error = f.errorString(); return false; }
    f.write(QJsonDocument(root).toJson());
    if (!f.commit()) { if (error) *error = f.errorString(); return false; }
    return true;
}

}  // namespace nexus::exporter

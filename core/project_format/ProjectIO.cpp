#include "core/project_format/ProjectIO.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

namespace nexus::project {

namespace {
constexpr char kMagic[8] = {'N', 'E', 'X', 'U', 'S', 'P', 'R', 'J'};
constexpr int kHeaderSize = 8 + 4 + 4 + 32;
constexpr quint32 kMaxManifest = 64u * 1024 * 1024;

bool isFullyOpaque(const QImage& img) {
    if (img.isNull()) return true;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(row[x]) != 255) return false;
    }
    return true;
}

bool isTransparent(const QImage& img) {
    if (img.isNull()) return true;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(row[x])) return false;
    }
    return true;
}

void putU32(QByteArray& b, quint32 v) {
    for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 0xFF));
}
quint32 getU32(const char* p) {
    quint32 v = 0;
    for (int i = 0; i < 4; ++i) v |= quint32(uchar(p[i])) << (8 * i);
    return v;
}
QString hex(const QByteArray& b) { return QString::fromLatin1(b.toHex()); }
}  // namespace

bool save(const QString& path, const DocData& d, QString* error) {
    auto fail = [&](const QString& m) { if (error) *error = m; return false; };

    QByteArray blobs;
    QJsonArray frames;
    for (const Frame& f : d.frames) {
        QJsonArray cels;
        for (const LayerInfo& L : d.layers) {
          for (int pass = 0; pass < 2; ++pass) {                       // 0 — пиксели слоя, 1 — маска слоя
            const bool isMask = pass == 1;
            if (isMask && !L.hasMask) continue;
            if (!isMask && L.isGroup) continue;
            const QImage img = f.cels.value(isMask ? maskKey(L.id) : L.id);
            if (isMask ? (img.isNull() || isFullyOpaque(img)) : isTransparent(img)) continue;   // пустая маска = «всё открыто» хранится как отсутствие
            QByteArray png;
            QBuffer buf(&png);
            buf.open(QIODevice::WriteOnly);
            if (!img.convertToFormat(QImage::Format_RGBA8888).save(&buf, "PNG"))
                return fail(QStringLiteral("Не удалось закодировать слой «%1»").arg(L.name));
            QJsonObject c;
            c["layer"] = L.id;
            if (isMask) c["mask"] = true;
            c["offset"] = double(blobs.size());
            c["size"] = png.size();
            c["sha256"] = hex(QCryptographicHash::hash(png, QCryptographicHash::Sha256));
            cels.append(c);
            blobs.append(png);
          }
        }
        QJsonObject fo;
        fo["duration"] = f.duration;
        if (!f.clip.isEmpty()) { fo["clip"] = f.clip; fo["clipLoop"] = f.clipLoop; }
        fo["cels"] = cels;
        QJsonArray keys;
        for (const LayerInfo& L : d.layers) {
            auto it = f.keys.constFind(L.id);
            if (it == f.keys.constEnd()) continue;
            QJsonObject k;
            k["layer"] = L.id; k["x"] = it->x; k["y"] = it->y; k["scale"] = it->scale; k["rotation"] = it->rotation; k["opacity"] = it->opacity;
            keys.append(k);
        }
        if (!keys.isEmpty()) fo["keys"] = keys;
        frames.append(fo);
    }
    QJsonArray layers;
    for (const LayerInfo& L : d.layers) {
        QJsonObject o;
        o["id"] = L.id;
        o["name"] = L.name;
        o["visible"] = L.visible;
        o["locked"] = L.locked;
        o["opacity"] = L.opacity;
        o["blend"] = blendModeKey(L.blend);
        if (L.isGroup) o["group"] = true;
        if (L.parentId) o["parent"] = L.parentId;
        if (L.collapsed) o["collapsed"] = true;
        if (L.hasMask) { o["mask"] = true; o["maskEnabled"] = L.maskEnabled; }
        layers.append(o);
    }
    QJsonObject root;
    root["app"] = QStringLiteral("NEXUS Studio");
    root["appVersion"] = QStringLiteral(NEXUS_VERSION);
    root["formatVersion"] = int(kFormatVersion);
    root["width"] = d.width;
    root["height"] = d.height;
    root["fps"] = d.fps;
    root["nextLayerId"] = d.nextLayerId;
    root["currentFrame"] = d.currentFrame;
    root["currentLayer"] = d.currentLayerId;
    if (d.pivotX >= 0) root["pivotX"] = d.pivotX;
    if (d.pivotY >= 0) root["pivotY"] = d.pivotY;
    root["layers"] = layers;
    root["frames"] = frames;
    root["blobBytes"] = double(blobs.size());
    const QByteArray manifest = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QByteArray header(kMagic, 8);
    putU32(header, kFormatVersion);
    putU32(header, quint32(manifest.size()));
    header.append(QCryptographicHash::hash(manifest, QCryptographicHash::Sha256));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return fail(QStringLiteral("Не удалось открыть файл для записи: %1").arg(file.errorString()));
    if (file.write(header) != header.size() || file.write(manifest) != manifest.size() || file.write(blobs) != blobs.size())
        return fail(QStringLiteral("Ошибка записи: %1").arg(file.errorString()));
    if (!file.commit()) return fail(QStringLiteral("Не удалось завершить запись: %1").arg(file.errorString()));
    return true;
}

std::unique_ptr<Document> load(const QString& path, LoadReport* reportOut, QString* error) {
    LoadReport localReport;
    LoadReport& report = reportOut ? *reportOut : localReport;
    report = LoadReport();
    auto fail = [&](const QString& m) -> std::unique_ptr<Document> { if (error) *error = m; return nullptr; };

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return fail(QStringLiteral("Не удалось открыть файл: %1").arg(f.errorString()));
    const QByteArray all = f.readAll();
    if (all.size() < kHeaderSize || memcmp(all.constData(), kMagic, 8) != 0)
        return fail(QStringLiteral("Это не проект NEXUS Studio (неверная сигнатура файла)."));
    const quint32 version = getU32(all.constData() + 8);
    report.fileVersion = version;
    if (version == 0 || version > kFormatVersion)
        return fail(QStringLiteral("Проект создан более новой версией программы (формат %1). Обновите NEXUS Studio.").arg(version));
    const quint32 msize = getU32(all.constData() + 12);
    if (msize == 0 || msize > kMaxManifest || qint64(kHeaderSize) + msize > all.size())
        return fail(QStringLiteral("Файл проекта повреждён: некорректный размер описания проекта."));
    const QByteArray manifest = all.mid(kHeaderSize, int(msize));
    const QByteArray expect = all.mid(16, 32);
    if (QCryptographicHash::hash(manifest, QCryptographicHash::Sha256) != expect)
        return fail(QStringLiteral("Файл проекта повреждён: не совпадает контрольная сумма описания проекта."));

    QJsonParseError pe;
    const QJsonDocument jd = QJsonDocument::fromJson(manifest, &pe);
    if (pe.error != QJsonParseError::NoError || !jd.isObject())
        return fail(QStringLiteral("Файл проекта повреждён: описание проекта нечитаемо."));
    const QJsonObject root = jd.object();

    DocData d;
    d.width = root["width"].toInt();
    d.height = root["height"].toInt();
    if (d.width < 1 || d.height < 1 || d.width > Document::kMaxSide || d.height > Document::kMaxSide)
        return fail(QStringLiteral("Файл проекта повреждён: недопустимый размер холста."));
    d.fps = qBound(1, root["fps"].toInt(12), 120);
    d.nextLayerId = qMax(1, root["nextLayerId"].toInt(1));
    d.currentFrame = root["currentFrame"].toInt();
    d.currentLayerId = root["currentLayer"].toInt();
    d.pivotX = root["pivotX"].toDouble(-1);
    d.pivotY = root["pivotY"].toDouble(-1);

    const QJsonArray layers = root["layers"].toArray();
    if (layers.isEmpty() || layers.size() > 1000) return fail(QStringLiteral("Файл проекта повреждён: некорректный список слоёв."));
    QSet<int> ids;
    for (const QJsonValue& v : layers) {
        const QJsonObject o = v.toObject();
        LayerInfo L;
        L.id = o["id"].toInt(-1);
        if (L.id < 0 || ids.contains(L.id)) return fail(QStringLiteral("Файл проекта повреждён: повторяющийся идентификатор слоя."));
        ids.insert(L.id);
        L.name = o["name"].toString();
        L.visible = o["visible"].toBool(true);
        L.locked = o["locked"].toBool(false);
        L.opacity = qBound(0.0, o["opacity"].toDouble(1.0), 1.0);
        L.blend = blendModeFromKey(o["blend"].toString());
        L.isGroup = o["group"].toBool(false);
        L.parentId = o["parent"].toInt(0);
        L.collapsed = o["collapsed"].toBool(false);
        L.hasMask = o["mask"].toBool(false);
        L.maskEnabled = o["maskEnabled"].toBool(true);
        d.nextLayerId = qMax(d.nextLayerId, L.id + 1);
        d.layers.append(L);
    }

    // родитель должен существовать, быть группой и не образовывать цикл — иначе слой переносится в корень
    for (LayerInfo& L : d.layers) {
        if (!L.parentId) continue;
        bool ok = ids.contains(L.parentId) && L.parentId != L.id;
        int p = L.parentId;
        for (int guard = 0; ok && p && guard < 64; ++guard) {
            const LayerInfo* P = nullptr;
            for (const LayerInfo& X : d.layers) if (X.id == p) { P = &X; break; }
            if (!P || !P->isGroup) { ok = false; break; }
            if (P->id == L.id) { ok = false; break; }
            p = P->parentId;
            if (guard == 63 && p) ok = false;
        }
        if (!ok) { L.parentId = 0; report.warnings << QStringLiteral("Слой «%1»: некорректная группа — перенесён в корень").arg(L.name); }
    }

    const QJsonArray frames = root["frames"].toArray();
    if (frames.isEmpty() || frames.size() > 20000) return fail(QStringLiteral("Файл проекта повреждён: некорректный список кадров."));
    const qint64 blobStart = qint64(kHeaderSize) + msize;
    const qint64 blobLen = all.size() - blobStart;
    int fi = 0;
    for (const QJsonValue& fv : frames) {
        const QJsonObject fo = fv.toObject();
        Frame fr;
        fr.duration = qBound(1, fo["duration"].toInt(1), 1000);
        fr.clip = fo["clip"].toString();
        fr.clipLoop = fo["clipLoop"].toBool(true);
        for (const QJsonValue& cv : fo["cels"].toArray()) {
            const QJsonObject co = cv.toObject();
            const int lid = co["layer"].toInt(-1);
            const qint64 off = qint64(co["offset"].toDouble(-1));
            const qint64 size = qint64(co["size"].toDouble(-1));
            const bool isMask = co["mask"].toBool(false);
            const QString where = QStringLiteral("кадр %1, %2 %3").arg(fi + 1).arg(isMask ? QStringLiteral("маска слоя") : QStringLiteral("слой")).arg(lid);
            if (!ids.contains(lid)) { report.warnings << QStringLiteral("Лишние данные (%1) пропущены").arg(where); continue; }
            if (off < 0 || size <= 0 || off + size > blobLen) {
                report.warnings << QStringLiteral("Данные не найдены в файле (%1)").arg(where);
                report.recovered = true;
                continue;
            }
            const QByteArray png = all.mid(int(blobStart + off), int(size));
            if (hex(QCryptographicHash::hash(png, QCryptographicHash::Sha256)) != co["sha256"].toString()) {
                report.warnings << QStringLiteral("Контрольная сумма не совпала (%1) — заменено пустым").arg(where);
                report.recovered = true;
                continue;
            }
            QImage img;
            if (!img.loadFromData(png, "PNG") || img.size() != QSize(d.width, d.height)) {
                report.warnings << QStringLiteral("Изображение повреждено (%1) — слой заменён пустым").arg(where);
                report.recovered = true;
                continue;
            }
            fr.cels.insert(isMask ? maskKey(lid) : lid, img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
        }
        for (const QJsonValue& kv : fo["keys"].toArray()) {
            const QJsonObject ko = kv.toObject();
            const int lid = ko["layer"].toInt(-1);
            if (!ids.contains(lid)) continue;
            Keyframe k;
            k.x = ko["x"].toDouble(0); k.y = ko["y"].toDouble(0);
            k.scale = qBound(0.01, ko["scale"].toDouble(1), 100.0);
            k.rotation = ko["rotation"].toDouble(0);
            k.opacity = qBound(0.0, ko["opacity"].toDouble(1), 1.0);
            fr.keys.insert(lid, k);
        }
        d.frames.append(fr);
        ++fi;
    }
    d.currentFrame = qBound(0, d.currentFrame, d.frames.size() - 1);
    return std::make_unique<Document>(d);
}

}  // namespace nexus::project

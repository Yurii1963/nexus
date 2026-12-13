#include "modules/game_export/GameExport.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QSaveFile>
#include <cmath>

#include "core/rendering/Compositor.h"

namespace nexus::gameexport {

QVector<Clip> clipsOf(const DocData& d) {
    QVector<Clip> out;
    for (int i = 0; i < d.frames.size(); ++i) {
        const QString name = d.frames[i].clip.isEmpty() ? QStringLiteral("anim") : d.frames[i].clip;
        if (!out.isEmpty() && out.last().name == name && out.last().to == i - 1) { out.last().to = i; continue; }
        Clip c; c.name = name; c.from = c.to = i; c.loop = d.frames[i].clipLoop;
        out.append(c);
    }
    // одинаковые имена у несмежных участков делаем уникальными (движкам нужны разные имена клипов)
    QHash<QString, int> seen;
    for (Clip& c : out) {
        const int n = ++seen[c.name];
        if (n > 1) c.name += QStringLiteral("_%1").arg(n);
    }
    return out;
}

QRect contentBounds(const DocData& d) {
    QRect all;
    for (int i = 0; i < d.frames.size(); ++i) {
        const QImage img = compositor::renderFrame(d, i);
        int minX = img.width(), minY = img.height(), maxX = -1, maxY = -1;
        for (int y = 0; y < img.height(); ++y) {
            const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
            for (int x = 0; x < img.width(); ++x)
                if (qAlpha(row[x])) { minX = qMin(minX, x); maxX = qMax(maxX, x); minY = qMin(minY, y); maxY = qMax(maxY, y); }
        }
        if (maxX >= 0) all = all.united(QRect(minX, minY, maxX - minX + 1, maxY - minY + 1));
    }
    return all;
}

namespace {

bool writeFile(const QString& path, const QByteArray& data, QString* error) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        if (error) *error = QStringLiteral("Не удалось записать %1: %2").arg(QDir::toNativeSeparators(path), f.errorString());
        return false;
    }
    return true;
}

QString safeName(QString n) {
    n = n.trimmed();
    for (QChar& c : n) if (!(c.isLetterOrNumber() || c == '_' || c == '-')) c = '_';
    return n.isEmpty() ? QStringLiteral("sprite") : n;
}

int durMs(const DocData& d, int i) { return int(std::lround(1000.0 * d.frames[i].duration / d.fps)); }

QByteArray godotTres(const DocData& d, const Options& o, const QVector<Clip>& clips, const QVector<QRect>& cells, const QString& pngName) {
    QString res = o.godotResDir;
    if (!res.endsWith('/')) res += '/';
    QString out;
    const int n = d.frames.size();
    out += QStringLiteral("[gd_resource type=\"SpriteFrames\" load_steps=%1 format=3]\n\n").arg(n + 2);
    out += QStringLiteral("[ext_resource type=\"Texture2D\" path=\"%1%2\" id=\"1_sheet\"]\n\n").arg(res, pngName);
    for (int i = 0; i < n; ++i)
        out += QStringLiteral("[sub_resource type=\"AtlasTexture\" id=\"AtlasTexture_%1\"]\natlas = ExtResource(\"1_sheet\")\nregion = Rect2(%2, %3, %4, %5)\n\n")
                   .arg(i).arg(cells[i].x()).arg(cells[i].y()).arg(cells[i].width()).arg(cells[i].height());
    out += QStringLiteral("[resource]\nanimations = [");
    for (int c = 0; c < clips.size(); ++c) {
        const Clip& cl = clips[c];
        out += c ? QStringLiteral(", {\n") : QStringLiteral("{\n");
        out += QStringLiteral("\"frames\": [");
        // у Godot длительность кадра — множитель относительно скорости клипа (speed = FPS проекта)
        for (int i = cl.from; i <= cl.to; ++i) {
            if (i > cl.from) out += QStringLiteral(", ");
            out += QStringLiteral("{\n\"duration\": %1,\n\"texture\": SubResource(\"AtlasTexture_%2\")\n}").arg(d.frames[i].duration).arg(i);
        }
        out += QStringLiteral("],\n\"loop\": %1,\n\"name\": &\"%2\",\n\"speed\": %3\n}").arg(cl.loop ? "true" : "false", cl.name).arg(d.fps);
    }
    out += QStringLiteral("]\n");
    return out.toUtf8();
}

const char* kUnityScript = R"CS(// NEXUS Studio → Unity: импорт спрайт-листа (создаёт спрайты, клипы и Animator Controller).
// Использование: положите .png, .json и этот скрипт в Assets (скрипт — в папку Editor),
// выделите .json в окне Project и выберите Assets → NEXUS → Импорт спрайт-листа.
#if UNITY_EDITOR
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.Animations;
using UnityEngine;

public static class NexusSheetImporter
{
    [Serializable] class V2 { public float x; public float y; }
    [Serializable] class FrameData { public int index; public int x; public int y; public int w; public int h; public int durationMs; public string clip; }
    [Serializable] class ClipData { public string name; public int from; public int to; public bool loop; }
    [Serializable] class SheetData
    {
        public string image; public int sheetWidth; public int sheetHeight; public int fps; public int pixelsPerUnit;
        public V2 pivot; public FrameData[] frames; public ClipData[] clips;
    }

    [MenuItem("Assets/NEXUS/Импорт спрайт-листа")]
    static void Import()
    {
        var jsonAsset = Selection.activeObject as TextAsset;
        if (jsonAsset == null) { EditorUtility.DisplayDialog("NEXUS", "Выделите .json файл, экспортированный из NEXUS Studio.", "OK"); return; }
        var data = JsonUtility.FromJson<SheetData>(jsonAsset.text);
        string dir = Path.GetDirectoryName(AssetDatabase.GetAssetPath(jsonAsset)).Replace('\\', '/');
        string baseName = Path.GetFileNameWithoutExtension(data.image);
        string pngPath = dir + "/" + data.image;

        var importer = AssetImporter.GetAtPath(pngPath) as TextureImporter;
        if (importer == null) { EditorUtility.DisplayDialog("NEXUS", "Не найден " + pngPath, "OK"); return; }
        importer.textureType = TextureImporterType.Sprite;
        importer.spriteImportMode = SpriteImportMode.Multiple;
        importer.filterMode = FilterMode.Point;
        importer.textureCompression = TextureImporterCompression.Uncompressed;
        importer.spritePixelsPerUnit = data.pixelsPerUnit > 0 ? data.pixelsPerUnit : 16;

        var metas = new List<SpriteMetaData>();
        foreach (var f in data.frames)
        {
            metas.Add(new SpriteMetaData
            {
                name = baseName + "_" + f.index,
                rect = new Rect(f.x, data.sheetHeight - f.y - f.h, f.w, f.h),
                alignment = (int)SpriteAlignment.Custom,
                pivot = new Vector2(data.pivot.x / f.w, 1f - data.pivot.y / f.h)
            });
        }
#pragma warning disable 618
        importer.spritesheet = metas.ToArray();
#pragma warning restore 618
        importer.SaveAndReimport();

        var sprites = AssetDatabase.LoadAllAssetsAtPath(pngPath).OfType<Sprite>().ToDictionary(s => s.name, s => s);
        var controller = AnimatorController.CreateAnimatorControllerAtPath(dir + "/" + baseName + ".controller");
        foreach (var c in data.clips)
        {
            var clip = new AnimationClip { frameRate = data.fps, name = c.name };
            var keys = new List<ObjectReferenceKeyframe>();
            float t = 0f;
            for (int i = c.from; i <= c.to; i++)
            {
                keys.Add(new ObjectReferenceKeyframe { time = t, value = sprites[baseName + "_" + i] });
                t += data.frames[i].durationMs / 1000f;
            }
            keys.Add(new ObjectReferenceKeyframe { time = t, value = sprites[baseName + "_" + c.to] });
            var binding = EditorCurveBinding.PPtrCurve("", typeof(SpriteRenderer), "m_Sprite");
            AnimationUtility.SetObjectReferenceCurve(clip, binding, keys.ToArray());
            var settings = AnimationUtility.GetAnimationClipSettings(clip);
            settings.loopTime = c.loop;
            AnimationUtility.SetAnimationClipSettings(clip, settings);
            AssetDatabase.CreateAsset(clip, dir + "/" + baseName + "_" + c.name + ".anim");
            controller.AddMotion(clip);
        }
        AssetDatabase.SaveAssets();
        AssetDatabase.Refresh();
        Debug.Log("NEXUS: импортировано кадров " + data.frames.Length + ", клипов " + data.clips.Length);
    }
}
#endif
)CS";

}  // namespace

bool exportForGame(const DocData& d, const QString& dirPath, const Options& optIn, QString* error, QStringList* written) {
    auto fail = [&](const QString& m) { if (error) *error = m; return false; };
    if (d.frames.isEmpty()) return fail(QStringLiteral("В документе нет кадров"));
    Options o = optIn;
    o.baseName = safeName(o.baseName);
    o.scale = qBound(1, o.scale, 16);
    o.padding = qBound(0, o.padding, 64);
    QDir dir(dirPath);
    if (!dir.exists() && !QDir().mkpath(dirPath)) return fail(QStringLiteral("Не удалось создать папку %1").arg(dirPath));

    QRect crop(0, 0, d.width, d.height);
    if (o.trim) {
        const QRect b = contentBounds(d);
        if (!b.isEmpty()) crop = b;
    }
    const int n = d.frames.size();
    int columns = o.columns > 0 ? o.columns : int(std::ceil(std::sqrt(double(n))));
    columns = qBound(1, columns, n);
    const int rows = (n + columns - 1) / columns;
    const int cw = crop.width() * o.scale, ch = crop.height() * o.scale, pad = o.padding * o.scale;
    QImage sheet(columns * cw + (columns + 1) * pad, rows * ch + (rows + 1) * pad, QImage::Format_ARGB32_Premultiplied);
    sheet.fill(Qt::transparent);
    QVector<QRect> cells;
    {
        QPainter p(&sheet);
        for (int i = 0; i < n; ++i) {
            QImage fr = compositor::renderFrame(d, i).copy(crop);
            if (o.scale > 1) fr = fr.scaled(fr.size() * o.scale, Qt::IgnoreAspectRatio, Qt::FastTransformation);   // без сглаживания
            const int x = pad + (i % columns) * (cw + pad), y = pad + (i / columns) * (ch + pad);
            p.drawImage(x, y, fr);
            cells.append(QRect(x, y, cw, ch));
        }
    }
    const QString pngName = o.baseName + ".png";
    if (!sheet.convertToFormat(QImage::Format_ARGB32).save(dir.filePath(pngName), "PNG")) return fail(QStringLiteral("Не удалось сохранить %1").arg(pngName));
    if (written) written->append(dir.filePath(pngName));

    const QPointF pv = d.effectivePivot();
    const QPointF pivot((pv.x() - crop.x()) * o.scale, (pv.y() - crop.y()) * o.scale);   // от левого верхнего угла ячейки, px
    const QVector<Clip> clips = clipsOf(d);

    QJsonArray fr;
    for (int i = 0; i < n; ++i) {
        QJsonObject f;
        f["index"] = i; f["x"] = cells[i].x(); f["y"] = cells[i].y(); f["w"] = cells[i].width(); f["h"] = cells[i].height();
        f["durationMs"] = durMs(d, i);
        f["clip"] = [&] { for (const Clip& c : clips) if (i >= c.from && i <= c.to) return c.name; return QString(); }();
        fr.append(f);
    }
    QJsonArray cl;
    for (const Clip& c : clips) {
        QJsonObject o2; o2["name"] = c.name; o2["from"] = c.from; o2["to"] = c.to; o2["loop"] = c.loop;
        int ms = 0; for (int i = c.from; i <= c.to; ++i) ms += durMs(d, i);
        o2["durationMs"] = ms;
        cl.append(o2);
    }
    QJsonObject root;
    root["generator"] = QStringLiteral("NEXUS Studio");
    root["image"] = pngName;
    root["sheetWidth"] = sheet.width(); root["sheetHeight"] = sheet.height();
    root["cellWidth"] = cw; root["cellHeight"] = ch;
    root["fps"] = d.fps;
    root["scale"] = o.scale;
    root["pixelsPerUnit"] = o.pixelsPerUnit;
    QJsonObject pj; pj["x"] = pivot.x(); pj["y"] = pivot.y();          // от левого верхнего угла ячейки
    root["pivot"] = pj;
    QJsonObject pn; pn["x"] = pivot.x() / cw; pn["y"] = 1.0 - pivot.y() / ch;   // нормализованный, Y вверх (как в Unity)
    root["pivotNormalized"] = pn;
    root["frames"] = fr;
    root["clips"] = cl;
    const QString jsonName = o.baseName + ".json";
    if (!writeFile(dir.filePath(jsonName), QJsonDocument(root).toJson(), error)) return false;
    if (written) written->append(dir.filePath(jsonName));

    if (o.target == Target::Godot) {
        const QString tres = o.baseName + ".tres";
        if (!writeFile(dir.filePath(tres), godotTres(d, o, clips, cells, pngName), error)) return false;
        if (written) written->append(dir.filePath(tres));
    } else if (o.target == Target::Unity) {
        const QString cs = QStringLiteral("NexusSheetImporter.cs");
        if (!writeFile(dir.filePath(cs), QByteArray(kUnityScript), error)) return false;
        if (written) written->append(dir.filePath(cs));
    }
    return true;
}

}  // namespace nexus::gameexport

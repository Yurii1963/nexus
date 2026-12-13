#include <QtTest>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QTemporaryDir>
#include "core/commands/Commands.h"
#include "core/project_format/ProjectIO.h"
#include "modules/game_export/GameExport.h"

using namespace nexus;

static Document* makeWalk(int w = 32, int h = 32, int frames = 6) {
    auto* d = new Document(w, h);
    const int L = d->currentLayerId();
    for (int i = 1; i < frames; ++i) edit::addFrame(*d, false);
    for (int i = 0; i < frames; ++i) {
        QImage& img = d->celRef(i, L);
        QPainter p(&img); p.fillRect(QRect(10 + i, 8, 6, 20), QColor(200, 40 + i * 20, 40));   // «персонаж» смещается и меняется
    }
    return d;
}
static QString slurp(const QString& p) { QFile f(p); f.open(QIODevice::ReadOnly); return QString::fromUtf8(f.readAll()); }

class TstGame : public QObject {
    Q_OBJECT
private slots:
    void clipsFromFrames() {
        std::unique_ptr<Document> d(makeWalk());
        edit::setClip(*d, 0, 1, "idle", true);
        edit::setClip(*d, 2, 5, "run", true);
        edit::setClip(*d, 4, 5, "attack", false);                 // перекрывает конец run
        auto c = gameexport::clipsOf(d->data());
        QCOMPARE(c.size(), 3);
        QCOMPARE(c[0].name, QString("idle")); QCOMPARE(c[0].to, 1);
        QCOMPARE(c[1].name, QString("run"));  QCOMPARE(c[1].from, 2); QCOMPARE(c[1].to, 3);
        QCOMPARE(c[2].name, QString("attack")); QVERIFY(!c[2].loop);
        d->undoStack()->undo();
        QCOMPARE(gameexport::clipsOf(d->data()).size(), 2);
        // несмежные клипы с одним именем получают разные имена
        edit::setClip(*d, 2, 2, "idle", true);
        const auto c2 = gameexport::clipsOf(d->data());
        QSet<QString> names; for (auto& x : c2) names.insert(x.name);
        QCOMPARE(names.size(), c2.size());
    }
    void exportGenericTrimsAndKeepsPivot() {
        QTemporaryDir tmp;
        std::unique_ptr<Document> d(makeWalk());
        edit::setClip(*d, 0, 5, "walk", true);
        edit::setPivot(*d, 16, 28);
        gameexport::Options o; o.baseName = "hero"; o.padding = 2; o.trim = true; o.columns = 3;
        QString err; QStringList files;
        QVERIFY2(gameexport::exportForGame(d->data(), tmp.path(), o, &err, &files), qPrintable(err));
        QVERIFY(QFile::exists(tmp.filePath("hero.png")) && QFile::exists(tmp.filePath("hero.json")));
        const QJsonObject j = QJsonDocument::fromJson(slurp(tmp.filePath("hero.json")).toUtf8()).object();
        // общая рамка: x 10..20 (6 + сдвиг до 5), y 8..27 → 11×20
        QCOMPARE(j["cellWidth"].toInt(), 11); QCOMPARE(j["cellHeight"].toInt(), 20);
        QCOMPARE(j["pivot"].toObject()["x"].toDouble(), 6.0);     // 16 - 10
        QCOMPARE(j["pivot"].toObject()["y"].toDouble(), 20.0);    // 28 - 8
        QCOMPARE(j["frames"].toArray().size(), 6);
        QCOMPARE(j["clips"].toArray().size(), 1);
        QCOMPARE(j["clips"].toArray()[0].toObject()["name"].toString(), QString("walk"));
        QCOMPARE(j["frames"].toArray()[0].toObject()["durationMs"].toInt(), 83);   // 1 тик при 12 FPS
        // кадр в листе действительно лежит по указанным координатам
        const QImage sheet(tmp.filePath("hero.png"));
        QCOMPARE(sheet.width(), j["sheetWidth"].toInt());
        const auto f3 = j["frames"].toArray()[3].toObject();
        QVERIFY(qAlpha(sheet.convertToFormat(QImage::Format_ARGB32).pixel(f3["x"].toInt() + 5, f3["y"].toInt() + 5)) > 0);
        QCOMPARE(qAlpha(sheet.convertToFormat(QImage::Format_ARGB32).pixel(0, 0)), 0);     // зазор прозрачный
    }
    void pixelScalingIsNearest() {
        QTemporaryDir tmp;
        std::unique_ptr<Document> d(makeWalk(8, 8, 1));
        QImage& img = d->celRef(0, d->currentLayerId()); img.fill(Qt::transparent);
        img.setPixel(1, 1, qRgb(255, 0, 0)); img.setPixel(2, 1, qRgb(0, 0, 255));
        gameexport::Options o; o.baseName = "px"; o.scale = 4; o.padding = 0; o.trim = true;
        QVERIFY(gameexport::exportForGame(d->data(), tmp.path(), o, nullptr));
        const QImage s = QImage(tmp.filePath("px.png")).convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(s.size(), QSize(8, 4));                                         // два пикселя ×4 = 8×4
        QCOMPARE(s.pixel(0, 0), qRgb(255, 0, 0)); QCOMPARE(s.pixel(3, 3), qRgb(255, 0, 0));
        QCOMPARE(s.pixel(4, 0), qRgb(0, 0, 255)); QCOMPARE(s.pixel(7, 3), qRgb(0, 0, 255));   // резкие границы, без смешивания
    }
    void godotResourceIsWellFormed() {
        QTemporaryDir tmp;
        std::unique_ptr<Document> d(makeWalk());
        edit::setClip(*d, 0, 2, "idle", true); edit::setClip(*d, 3, 5, "hit", false);
        gameexport::Options o; o.target = gameexport::Target::Godot; o.baseName = "hero"; o.godotResDir = "res://sprites";
        QVERIFY(gameexport::exportForGame(d->data(), tmp.path(), o, nullptr));
        const QString t = slurp(tmp.filePath("hero.tres"));
        QVERIFY(t.startsWith("[gd_resource type=\"SpriteFrames\" load_steps=8 format=3]"));
        QVERIFY(t.contains("path=\"res://sprites/hero.png\""));
        QCOMPARE(t.count("[sub_resource type=\"AtlasTexture\""), 6);
        QVERIFY(t.contains("\"name\": &\"idle\"") && t.contains("\"name\": &\"hit\""));
        QVERIFY(t.contains("\"loop\": false"));
        QVERIFY(t.contains("\"speed\": 12"));
        // каждая ссылка на SubResource имеет объявленный ресурс
        QRegularExpression re("SubResource\\(\"(AtlasTexture_\\d+)\"\\)");
        auto it = re.globalMatch(t); int refs = 0;
        while (it.hasNext()) { ++refs; QVERIFY(t.contains("id=\"" + it.next().captured(1) + "\"")); }
        QCOMPARE(refs, 6);
    }
    void unityFilesWritten() {
        QTemporaryDir tmp;
        std::unique_ptr<Document> d(makeWalk());
        gameexport::Options o; o.target = gameexport::Target::Unity; o.baseName = "hero";
        QStringList files;
        QVERIFY(gameexport::exportForGame(d->data(), tmp.path(), o, nullptr, &files));
        QVERIFY(QFile::exists(tmp.filePath("NexusSheetImporter.cs")));
        QVERIFY(slurp(tmp.filePath("NexusSheetImporter.cs")).contains("AnimatorController"));
        QCOMPARE(files.size(), 3);
    }
    void flipAndSliceImport() {
        std::unique_ptr<Document> d(makeWalk(20, 10, 2));
        const int L = d->currentLayerId();
        QVERIFY(edit::flipLayer(*d, L, true, true));
        QCOMPARE(qAlpha(d->cel(0, L).convertToFormat(QImage::Format_ARGB32).pixel(20 - 1 - 12, 9)), 255);   // колонка x=10..15 → 4..9
        d->undoStack()->undo();
        QCOMPARE(qAlpha(d->cel(0, L).convertToFormat(QImage::Format_ARGB32).pixel(12, 9)), 255);
        // нарезка листа 3×1 → три кадра
        Document e(10, 10);
        QImage sheet(30, 10, QImage::Format_ARGB32); sheet.fill(Qt::transparent);
        for (int i = 0; i < 3; ++i) for (int y = 0; y < 10; ++y) for (int x = 0; x < 10; ++x) sheet.setPixel(i * 10 + x, y, qRgb(80 * i, 0, 0) | 0xFF000000);
        QCOMPARE(edit::importSpriteSheet(e, sheet, 3, 1), 3);
        QCOMPARE(e.frameCount(), 3);                                                    // пустой первый кадр заменён, а не добавлен
        QCOMPARE(qRed(e.cel(2, e.currentLayerId()).convertToFormat(QImage::Format_ARGB32).pixel(5, 5)), 160);
        e.undoStack()->undo();
        QCOMPARE(e.frameCount(), 1);
    }
    void clipsAndPivotSurviveProjectSave() {
        QTemporaryDir tmp;
        std::unique_ptr<Document> d(makeWalk());
        edit::setClip(*d, 0, 2, "idle", true); edit::setClip(*d, 3, 5, "hit", false); edit::setPivot(*d, 12, 30);
        QVERIFY(project::save(tmp.filePath("p.nexus"), d->data(), nullptr));
        auto d2 = project::load(tmp.filePath("p.nexus"), nullptr, nullptr);
        QVERIFY(d2);
        QCOMPARE(d2->frame(4).clip, QString("hit")); QVERIFY(!d2->frame(4).clipLoop);
        QCOMPARE(d2->data().effectivePivot(), QPointF(12, 30));
        Document plain(40, 20);
        QCOMPARE(plain.data().effectivePivot(), QPointF(20, 20));                      // по умолчанию — низ по центру
    }
};
QTEST_MAIN(TstGame)
#include "tst_game.moc"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QTemporaryDir>
#include "core/commands/CelEdit.h"
#include "core/commands/Commands.h"
#include "modules/animation/Playback.h"
#include "modules/import_export/Exporter.h"

using namespace nexus;

static void paint(Document& d, int f, int l, QRect r, QColor c) {
    CelEdit e; e.begin(&d, f, l); { QPainter p(&e.image()); p.fillRect(r, c); } e.touch(r); e.commit("t");
}
static std::unique_ptr<Document> anim(int w = 48, int h = 32) {
    auto d = std::make_unique<Document>(w, h);
    int l = d->currentLayerId();
    paint(*d, 0, l, QRect(0, 0, 16, 16), Qt::red);
    edit::addFrame(*d, false); paint(*d, 1, l, QRect(16, 0, 16, 16), Qt::green);
    edit::addFrame(*d, false); paint(*d, 2, l, QRect(32, 0, 16, 16), Qt::blue);
    edit::setFrameDuration(*d, 2, 4);
    edit::setFps(*d, 10);
    return d;
}
static void noise(QImage& im) {
    quint32 s = 12345;
    for (int y = 0; y < im.height(); ++y) { QRgb* row = reinterpret_cast<QRgb*>(im.scanLine(y));
        for (int x = 0; x < im.width(); ++x) { s = s * 1664525u + 1013904223u; row[x] = 0xFF000000u | (s >> 8); } }
}

class TstExport : public QObject {
    Q_OBJECT
private slots:
    void gifRoundTrip() {
        QTemporaryDir tmp; auto d = anim(); QString err; QString p = tmp.filePath("a.gif");
        QVERIFY2(exporter::exportGif(d->data(), p, {}, nullptr, &err), qPrintable(err));
        QFile f(p); f.open(QIODevice::ReadOnly); QByteArray all = f.readAll(); QCOMPARE(all.left(6), QByteArray("GIF89a"));
        QVERIFY(all.contains("NETSCAPE2.0")); QCOMPARE(all.right(1), QByteArray("\x3B", 1));
        QImageReader r(p); QVERIFY(r.canRead());
        QCOMPARE(r.imageCount(), 3);
        QCOMPARE(r.size(), QSize(48, 32));
        QImage f0 = r.read().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(f0.pixel(4, 4), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f0.pixel(40, 25)), 0);
        QImage f1 = r.read().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(f1.pixel(20, 4), qRgb(0, 255, 0));
        QImage f2 = r.read().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(f2.pixel(36, 4), qRgb(0, 0, 255));
        QImageReader r2(p); r2.read(); QCOMPARE(r2.nextImageDelay(), 100);
    }
    void gifManyColorsGradient() {
        QTemporaryDir tmp; Document d(128, 64); QString err;
        { CelEdit e; e.begin(&d, 0, d.currentLayerId());
          { QPainter p(&e.image()); QLinearGradient g(0, 0, 128, 64); g.setColorAt(0, Qt::red); g.setColorAt(0.5, Qt::yellow); g.setColorAt(1, Qt::blue);
            p.fillRect(0, 0, 128, 64, g); }
          e.touch(d.rect()); e.commit("g"); }
        edit::addFrame(d, true);
        exporter::GifOptions o; o.transparency = false;
        QString p = tmp.filePath("g.gif");
        QVERIFY2(exporter::exportGif(d.data(), p, o, nullptr, &err), qPrintable(err));
        QImageReader r(p); QCOMPARE(r.imageCount(), 2);
        QImage a = r.read().convertToFormat(QImage::Format_ARGB32);
        QImage orig = d.cel(0, d.currentLayerId()).convertToFormat(QImage::Format_ARGB32);
        long diff = 0; for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) {
            QRgb u = a.pixel(x, y), v = orig.pixel(x, y); diff += qAbs(qRed(u) - qRed(v)) + qAbs(qGreen(u) - qGreen(v)) + qAbs(qBlue(u) - qBlue(v)); }
        QVERIFY2(diff / (128.0 * 64 * 3) < 12.0, qPrintable(QString::number(diff / (128.0 * 64 * 3))));
    }
    void gifLargeFrameLzwTableOverflow() {
        QTemporaryDir tmp; Document d(300, 300); QString err;
        { CelEdit e; e.begin(&d, 0, d.currentLayerId()); noise(e.image()); e.touch(d.rect()); e.commit("n"); }
        exporter::GifOptions o; o.transparency = false;
        QString p = tmp.filePath("n.gif");
        QVERIFY2(exporter::exportGif(d.data(), p, o, nullptr, &err), qPrintable(err));
        QImageReader r(p); QImage a = r.read(); QVERIFY2(!a.isNull(), qPrintable(r.errorString()));
        QCOMPARE(a.size(), QSize(300, 300));
    }
    void pngSequence() {
        QTemporaryDir tmp; auto d = anim(); QString err;
        QVERIFY2(exporter::exportPngSequence(d->data(), tmp.path(), "anim", nullptr, &err), qPrintable(err));
        QStringList files = QDir(tmp.path()).entryList({"anim_*.png"}, QDir::Files, QDir::Name);
        QCOMPARE(files.size(), 3); QCOMPARE(files[0], QString("anim_0001.png"));
        QImage i1(QDir(tmp.path()).filePath(files[1])); QCOMPARE(i1.pixel(20, 4), qRgb(0, 255, 0));
    }
    void exportCancelAndProgress() {
        QTemporaryDir tmp; auto d = anim(); QString err; int calls = 0;
        bool ok = exporter::exportGif(d->data(), tmp.filePath("c.gif"), {}, [&](int, int) { return ++calls < 2; }, &err);
        QVERIFY(!ok); QVERIFY(!QFile::exists(tmp.filePath("c.gif")));
    }
    void imageFormats() {
        QTemporaryDir tmp; auto d = anim(); QString err;
        for (QString ext : {"png", "jpg", "bmp", "webp"}) {
            if (!QImageWriter::supportedImageFormats().contains(ext.toLatin1())) { qWarning("пропуск %s: нет плагина", qPrintable(ext)); continue; }
            QString p = tmp.filePath("i." + ext);
            QVERIFY2(exporter::exportImage(d->data(), 0, p, Qt::white, &err), qPrintable(err));
            QImage back; QVERIFY(back.load(p)); QCOMPARE(back.size(), QSize(48, 32));
        }
        QImage png(tmp.filePath("i.png")); QCOMPARE(qAlpha(png.convertToFormat(QImage::Format_ARGB32).pixel(40, 30)), 0);
        QImage jpg(tmp.filePath("i.jpg")); QVERIFY(qGray(jpg.pixel(40, 30)) > 240);
        QImage src(20, 10, QImage::Format_ARGB32); src.fill(Qt::red); src.save(tmp.filePath("imp.png"));
        QImage imp = exporter::importImage(tmp.filePath("imp.png"), &err); QCOMPARE(imp.size(), QSize(20, 10));
        QVERIFY(exporter::importImage(tmp.filePath("nope.png"), &err).isNull());
    }
    void spriteSheetLayout() {
        QTemporaryDir tmp; auto d = anim(); QString err;
        QImage s = exporter::buildSpriteSheet(d->data(), 2, 2);   // 3 кадра, 2 столбца → 2 строки
        QCOMPARE(s.size(), QSize(2 * 48 + 3 * 2, 2 * 32 + 3 * 2));
        QCOMPARE(s.convertToFormat(QImage::Format_ARGB32).pixel(2 + 4, 2 + 4), qRgb(255, 0, 0));          // кадр 1
        QCOMPARE(s.convertToFormat(QImage::Format_ARGB32).pixel(2 + 48 + 2 + 20, 2 + 4), qRgb(0, 255, 0)); // кадр 2
        QVERIFY2(exporter::exportSpriteSheet(d->data(), tmp.filePath("sheet.png"), 2, 2, &err), qPrintable(err));
        QVERIFY(QFile::exists(tmp.filePath("sheet.json")));
    }
    void mp4WhenFfmpegAvailable() {
        QString ff = exporter::findFfmpeg();
        if (ff.isEmpty()) QSKIP("FFmpeg не найден");
        QTemporaryDir tmp; auto d = anim(47, 31); QString err;
        QString p = tmp.filePath("a.mp4");
        QVERIFY2(exporter::exportMp4(d->data(), p, Qt::white, nullptr, &err), qPrintable(err));
        QVERIFY(QFileInfo(p).size() > 500);
        QVERIFY(!exporter::exportMp4(d->data(), p, Qt::white, nullptr, &err, "/nonexistent/ffmpeg"));
    }
    void playbackAdvancesByDuration() {
        Document d(8, 8); edit::addFrame(d, false); edit::addFrame(d, false); d.setCurrentFrame(0);
        edit::setFps(d, 50);
        Playback pb; pb.setDocument(&d); pb.setLoop(false);
        QVector<int> seen;
        connect(&d, &Document::currentFrameChanged, [&](int f) { seen << f; });
        pb.play(); QCOMPARE(pb.state(), Playback::State::Playing);
        QTRY_COMPARE_WITH_TIMEOUT(pb.state(), Playback::State::Stopped, 1500);
        QCOMPARE(seen, (QVector<int>{1, 2}));
        pb.setLoop(true); d.setCurrentFrame(0); seen.clear();
        pb.play(); QTest::qWait(200); pb.pause(); QVERIFY(seen.size() >= 4);
        QCOMPARE(pb.state(), Playback::State::Paused);
        int cur = d.currentFrame(); QTest::qWait(100); QCOMPARE(d.currentFrame(), cur);
        d.setCurrentFrame(1); pb.stop(); QCOMPARE(pb.state(), Playback::State::Stopped);
    }
};
QTEST_MAIN(TstExport)
#include "tst_export.moc"

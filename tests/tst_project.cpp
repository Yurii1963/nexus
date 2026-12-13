#include <QtTest>
#include <QFile>
#include <QTemporaryDir>
#include <QPainter>
#include "core/application/RecoveryManager.h"
#include "core/commands/CelEdit.h"
#include "core/commands/Commands.h"
#include "core/project_format/ProjectIO.h"

using namespace nexus;

static void paint(Document& d, int f, int l, QRect r, QColor c) {
    CelEdit e; e.begin(&d, f, l); { QPainter p(&e.image()); p.fillRect(r, c); } e.touch(r); e.commit("t");
}
static std::unique_ptr<Document> sample() {
    auto d = std::make_unique<Document>(40, 30);
    int l0 = d->currentLayerId();
    int l1 = edit::addLayer(*d, "Верхний");
    paint(*d, 0, l0, QRect(0, 0, 20, 20), Qt::red);
    edit::addFrame(*d, false);
    paint(*d, 1, l1, QRect(5, 5, 10, 10), Qt::blue);
    LayerInfo li = *d->layerById(l1); li.opacity = 0.5; li.blend = BlendMode::Multiply; li.locked = true; li.name = "Тест — слой";
    edit::setLayerProps(*d, li, "p");
    edit::setFrameDuration(*d, 1, 3);
    edit::setFps(*d, 24);
    return d;
}

class TstProject : public QObject {
    Q_OBJECT
private slots:
    void roundTrip() {
        QTemporaryDir tmp; QString path = tmp.filePath("a.nexus");
        auto d = sample(); QString err;
        QVERIFY2(project::save(path, d->data(), &err), qPrintable(err));
        project::LoadReport rep;
        auto r = project::load(path, &rep, &err);
        QVERIFY2(r, qPrintable(err)); QVERIFY(!rep.recovered);
        QCOMPARE(r->size(), d->size()); QCOMPARE(r->fps(), 24);
        QCOMPARE(r->layerCount(), 2); QCOMPARE(r->frameCount(), 2);
        QCOMPARE(r->frame(1).duration, 3);
        const LayerInfo& L = r->layer(1);
        QCOMPARE(L.name, QString("Тест — слой")); QCOMPARE(L.blend, BlendMode::Multiply);
        QVERIFY(L.locked); QVERIFY(qAbs(L.opacity - 0.5) < 1e-9);
        for (int f = 0; f < 2; ++f)
            for (int i = 0; i < 2; ++i) {
                QImage a = d->cel(f, d->layer(i).id), b = r->cel(f, r->layer(i).id);
                QCOMPARE(a.isNull(), b.isNull());
                if (!a.isNull()) QCOMPARE(a.convertToFormat(QImage::Format_ARGB32), b.convertToFormat(QImage::Format_ARGB32));
            }
    }
    void garbageAndTruncatedFilesAreRejected() {
        QTemporaryDir tmp; QString err;
        QFile g(tmp.filePath("g.nexus")); g.open(QIODevice::WriteOnly); g.write("hello world, not a project"); g.close();
        QVERIFY(!project::load(g.fileName(), nullptr, &err)); QVERIFY(!err.isEmpty());
        QVERIFY(!project::load(tmp.filePath("missing.nexus"), nullptr, &err));
        auto d = sample(); QString p = tmp.filePath("t.nexus"); QVERIFY(project::save(p, d->data(), &err));
        QFile f(p); f.open(QIODevice::ReadOnly); QByteArray all = f.readAll(); f.close();
        for (int cut : {10, 40, 100}) {
            QFile t(tmp.filePath("cut.nexus")); t.open(QIODevice::WriteOnly); t.write(all.left(cut)); t.close();
            QVERIFY2(!project::load(t.fileName(), nullptr, &err), "truncated");
        }
    }
    void corruptedBlobIsRecoveredPartially() {
        QTemporaryDir tmp; QString err;
        auto d = sample(); QString p = tmp.filePath("c.nexus"); QVERIFY(project::save(p, d->data(), &err));
        QFile f(p); f.open(QIODevice::ReadWrite); QByteArray all = f.readAll();
        all[all.size() - 20] = char(all[all.size() - 20] ^ 0x55);
        f.seek(0); f.write(all); f.close();
        project::LoadReport rep; auto r = project::load(p, &rep, &err);
        QVERIFY2(r, qPrintable(err)); QVERIFY(rep.recovered); QVERIFY(!rep.warnings.isEmpty());
        QVERIFY(!r->cel(0, r->layer(0).id).isNull());
    }
    void corruptedManifestIsFatal() {
        QTemporaryDir tmp; QString err;
        auto d = sample(); QString p = tmp.filePath("m.nexus"); QVERIFY(project::save(p, d->data(), &err));
        QFile f(p); f.open(QIODevice::ReadWrite); QByteArray all = f.readAll();
        all[60] = char(all[60] ^ 0x20); f.seek(0); f.write(all); f.close();
        QVERIFY(!project::load(p, nullptr, &err));
        QVERIFY(err.contains("контрольная") || err.contains("повреждён"));
    }
    void newerFormatVersionIsRefused() {
        QTemporaryDir tmp; QString err;
        auto d = sample(); QString p = tmp.filePath("v.nexus"); QVERIFY(project::save(p, d->data(), &err));
        QFile f(p); f.open(QIODevice::ReadWrite); QByteArray all = f.readAll(); all[8] = char(99); f.seek(0); f.write(all); f.close();
        QVERIFY(!project::load(p, nullptr, &err)); QVERIFY(err.contains("новой"));
    }
    void saveIsAtomicOverExistingFile() {
        QTemporaryDir tmp; QString err; QString p = tmp.filePath("x.nexus");
        auto d = sample(); QVERIFY(project::save(p, d->data(), &err));
        QVERIFY(!project::save(tmp.filePath("no/such/dir/x.nexus"), d->data(), &err));
        QVERIFY(project::load(p, nullptr, &err));
    }
    void autosaveAndRecovery() {
        QTemporaryDir tmp;
        { RecoveryManager rm(tmp.path()); QVERIFY(!rm.begin());
          auto d = sample(); QVERIFY(rm.write(d->data(), "/tmp/orig.nexus"));
          rm.endSession(); }
        { RecoveryManager rm(tmp.path()); QVERIFY(rm.begin());
          QCOMPARE(rm.originalPathOfRecovery(), QString("/tmp/orig.nexus"));
          QString err; auto r = project::load(rm.autosavePath(), nullptr, &err); QVERIFY2(r, qPrintable(err));
          QCOMPARE(r->layerCount(), 2);
          rm.discard(); rm.endSession(); }
        { RecoveryManager rm(tmp.path()); QVERIFY(!rm.begin()); rm.endSession(); }
    }
};
QTEST_MAIN(TstProject)
#include "tst_project.moc"

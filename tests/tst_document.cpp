#include <QtTest>
#include <QPainter>
#include "core/commands/CelEdit.h"
#include "core/commands/Commands.h"
#include "core/document/Document.h"
#include "core/rendering/Compositor.h"

using namespace nexus;

static void paintRect(Document& d, int frame, int layer, QRect r, QColor c) {
    CelEdit e;
    QVERIFY(e.begin(&d, frame, layer));
    { QPainter p(&e.image()); p.fillRect(r, c); }
    e.touch(r);
    QVERIFY(e.commit("test"));
}
static QRgb px(Document& d, int f, int layer, int x, int y) {
    QImage i = d.cel(f, layer);
    return i.isNull() ? 0 : i.pixel(x, y);
}

class TstDocument : public QObject {
    Q_OBJECT
private slots:
    void newDocumentHasOneLayerAndFrame() {
        Document d(64, 48);
        QCOMPARE(d.layerCount(), 1); QCOMPARE(d.frameCount(), 1);
        QCOMPARE(d.size(), QSize(64, 48));
    }
    void layerOperationsUndoRedo() {
        Document d(32, 32);
        int base = d.currentLayerId();
        int a = edit::addLayer(d, "A");
        QCOMPARE(d.layerCount(), 2); QCOMPARE(d.currentLayerId(), a);
        d.undoStack()->undo();
        QCOMPARE(d.layerCount(), 1); QCOMPARE(d.currentLayerId(), base);
        d.undoStack()->redo();
        QCOMPARE(d.layerCount(), 2); QCOMPARE(d.layer(1).name, QString("A"));
    }
    void paintingOneLayerDoesNotTouchOthers() {
        Document d(32, 32);
        int l0 = d.currentLayerId();
        int l1 = edit::addLayer(d, "B");
        paintRect(d, 0, l0, QRect(0, 0, 10, 10), Qt::red);
        paintRect(d, 0, l1, QRect(5, 5, 10, 10), Qt::blue);
        QCOMPARE(px(d, 0, l0, 2, 2), qRgb(255, 0, 0));
        QCOMPARE(px(d, 0, l0, 12, 12), 0u);
        QCOMPARE(px(d, 0, l1, 2, 2), 0u);
        QCOMPARE(px(d, 0, l1, 12, 12), qRgb(0, 0, 255));
        d.undoStack()->undo();
        QCOMPARE(px(d, 0, l0, 2, 2), qRgb(255, 0, 0));
        QCOMPARE(px(d, 0, l1, 12, 12), 0u);
    }
    void removeLayerUndoRestoresPixelsInAllFrames() {
        Document d(16, 16);
        int l0 = d.currentLayerId();
        int l1 = edit::addLayer(d, "X");
        edit::addFrame(d, false);
        paintRect(d, 0, l1, QRect(0, 0, 4, 4), Qt::green);
        paintRect(d, 1, l1, QRect(8, 8, 4, 4), Qt::yellow);
        QVERIFY(edit::removeLayer(d, l1));
        QCOMPARE(d.layerCount(), 1);
        QCOMPARE(d.currentLayerId(), l0);
        d.undoStack()->undo();
        QCOMPARE(d.layerCount(), 2);
        QCOMPARE(px(d, 0, l1, 1, 1), qRgb(0, 255, 0));
        QCOMPARE(px(d, 1, l1, 9, 9), qRgb(255, 255, 0));
    }
    void lastLayerCannotBeRemoved() {
        Document d(8, 8);
        QVERIFY(!edit::removeLayer(d, d.currentLayerId()));
    }
    void duplicateLayerCopiesAllFramesIndependently() {
        Document d(16, 16);
        int l0 = d.currentLayerId();
        paintRect(d, 0, l0, QRect(0, 0, 8, 8), Qt::red);
        int dup = edit::duplicateLayer(d, l0);
        QVERIFY(dup > 0);
        QCOMPARE(px(d, 0, dup, 1, 1), qRgb(255, 0, 0));
        paintRect(d, 0, dup, QRect(0, 0, 8, 8), Qt::blue);
        QCOMPARE(px(d, 0, l0, 1, 1), qRgb(255, 0, 0));
    }
    void moveLayerReordersAndUndoes() {
        Document d(8, 8);
        int a = d.currentLayerId(); int b = edit::addLayer(d, "B");
        QVERIFY(edit::moveLayer(d, b, -1));
        QCOMPARE(d.layer(0).id, b); QCOMPARE(d.layer(1).id, a);
        d.undoStack()->undo();
        QCOMPARE(d.layer(0).id, a);
        QVERIFY(!edit::moveLayer(d, b, 1));
    }
    void layerPropertiesAreUndoable() {
        Document d(8, 8);
        LayerInfo li = d.layer(0); li.visible = false; li.opacity = 0.5; li.blend = BlendMode::Multiply;
        edit::setLayerProps(d, li, "props");
        QVERIFY(!d.layer(0).visible); QCOMPARE(d.layer(0).blend, BlendMode::Multiply);
        d.undoStack()->undo();
        QVERIFY(d.layer(0).visible); QCOMPARE(d.layer(0).blend, BlendMode::Normal);
    }
    void framesAreIndependentAndSwitchingKeepsData() {
        Document d(16, 16);
        int l = d.currentLayerId();
        paintRect(d, 0, l, QRect(0, 0, 8, 8), Qt::red);
        edit::addFrame(d, true);
        QCOMPARE(d.frameCount(), 2); QCOMPARE(d.currentFrame(), 1);
        QCOMPARE(px(d, 1, l, 1, 1), qRgb(255, 0, 0));
        paintRect(d, 1, l, QRect(0, 0, 8, 8), Qt::blue);
        QCOMPARE(px(d, 0, l, 1, 1), qRgb(255, 0, 0));
        for (int i = 0; i < 10; ++i) d.setCurrentFrame(i % 2);
        QCOMPARE(px(d, 0, l, 1, 1), qRgb(255, 0, 0));
        QCOMPARE(px(d, 1, l, 1, 1), qRgb(0, 0, 255));
    }
    void blankFrameIsEmpty() {
        Document d(16, 16);
        paintRect(d, 0, d.currentLayerId(), QRect(0, 0, 8, 8), Qt::red);
        edit::addFrame(d, false);
        QCOMPARE(px(d, 1, d.currentLayerId(), 1, 1), 0u);
    }
    void removeMoveDurationFrameUndo() {
        Document d(8, 8);
        int l = d.currentLayerId();
        paintRect(d, 0, l, QRect(0, 0, 8, 8), Qt::red);
        edit::addFrame(d, false); paintRect(d, 1, l, QRect(0, 0, 8, 8), Qt::green);
        edit::addFrame(d, false); paintRect(d, 2, l, QRect(0, 0, 8, 8), Qt::blue);
        QVERIFY(edit::moveFrame(d, 2, 0));
        QCOMPARE(px(d, 0, l, 0, 0), qRgb(0, 0, 255));
        d.undoStack()->undo();
        QCOMPARE(px(d, 2, l, 0, 0), qRgb(0, 0, 255));
        edit::setFrameDuration(d, 1, 5); QCOMPARE(d.frame(1).duration, 5);
        d.undoStack()->undo(); QCOMPARE(d.frame(1).duration, 1);
        QVERIFY(edit::removeFrame(d, 1));
        QCOMPARE(d.frameCount(), 2);
        d.undoStack()->undo();
        QCOMPARE(d.frameCount(), 3);
        QCOMPARE(px(d, 1, l, 0, 0), qRgb(0, 255, 0));
    }
    void duplicateFrameCopiesContent() {
        Document d(8, 8);
        int l = d.currentLayerId();
        paintRect(d, 0, l, QRect(0, 0, 4, 4), Qt::red);
        QCOMPARE(edit::duplicateFrame(d, 0), 1);
        QCOMPARE(px(d, 1, l, 1, 1), qRgb(255, 0, 0));
        paintRect(d, 1, l, QRect(0, 0, 4, 4), Qt::blue);
        QCOMPARE(px(d, 0, l, 1, 1), qRgb(255, 0, 0));
    }
    void lastFrameCannotBeRemoved() {
        Document d(8, 8);
        QVERIFY(!edit::removeFrame(d, 0));
    }
    void compositorHonoursVisibilityAndOpacity() {
        Document d(8, 8);
        int a = d.currentLayerId();
        int b = edit::addLayer(d, "B");
        paintRect(d, 0, a, QRect(0, 0, 8, 8), Qt::red);
        paintRect(d, 0, b, QRect(0, 0, 8, 8), Qt::blue);
        QImage out = compositor::renderFrame(d.data(), 0);
        QCOMPARE(out.convertToFormat(QImage::Format_ARGB32).pixel(1, 1), qRgb(0, 0, 255));
        LayerInfo li = *d.layerById(b); li.visible = false; edit::setLayerProps(d, li, "hide");
        out = compositor::renderFrame(d.data(), 0);
        QCOMPARE(out.convertToFormat(QImage::Format_ARGB32).pixel(1, 1), qRgb(255, 0, 0));
        li.visible = true; li.opacity = 0.5; edit::setLayerProps(d, li, "op");
        QColor c = compositor::samplePixel(d.data(), 0, QPoint(1, 1));
        QVERIFY(qAbs(c.red() - 128) <= 2 && qAbs(c.blue() - 128) <= 2);
    }
    void clearLayerWithSelection() {
        Document d(16, 16);
        int l = d.currentLayerId();
        paintRect(d, 0, l, QRect(0, 0, 16, 16), Qt::red);
        QPainterPath sel; sel.addRect(0, 0, 8, 8);
        edit::clearLayer(d, sel);
        QCOMPARE(px(d, 0, l, 2, 2), 0u);
        QCOMPARE(px(d, 0, l, 12, 12), qRgb(255, 0, 0));
        d.undoStack()->undo();
        QCOMPARE(px(d, 0, l, 2, 2), qRgb(255, 0, 0));
    }
    void importImageBecomesUndoableLayer() {
        Document d(20, 20);
        QImage im(10, 10, QImage::Format_ARGB32_Premultiplied); im.fill(Qt::red);
        int id = edit::addLayerWithImage(d, "imp", im);
        QCOMPARE(d.layerCount(), 2);
        QCOMPARE(px(d, 0, id, 10, 10), qRgb(255, 0, 0));
        QCOMPARE(px(d, 0, id, 1, 1), 0u);
        d.undoStack()->undo();
        QCOMPARE(d.layerCount(), 1);
    }
};
QTEST_MAIN(TstDocument)
#include "tst_document.moc"

#include <QtTest>
#include <QPainter>
#include <QTemporaryDir>
#include "core/commands/CelEdit.h"
#include "core/commands/Commands.h"
#include "core/project_format/ProjectIO.h"
#include "core/rendering/Compositor.h"

using namespace nexus;

static void fillRect(Document& d, int frame, int layer, QRect r, QColor c) {
    QImage& img = d.celRef(frame, layer);
    QPainter p(&img); p.setCompositionMode(QPainter::CompositionMode_Source); p.fillRect(r, c);
}
static QRgb at(Document& d, int frame, int x, int y) {
    return compositor::renderFrame(d.data(), frame).convertToFormat(QImage::Format_ARGB32).pixel(x, y);
}

class TstLayers : public QObject {
    Q_OBJECT
private slots:
    void groupOpacityAppliesToWholeGroup() {
        Document d(40, 40);
        const int a = d.currentLayerId();
        fillRect(d, 0, a, QRect(0, 0, 20, 40), Qt::red);
        const int b = edit::addLayer(d);
        fillRect(d, 0, b, QRect(20, 0, 20, 40), Qt::blue);
        d.setCurrentLayerId(a);
        const int g = edit::addGroup(d, true);                 // группа вокруг слоя a
        QVERIFY(edit::setParent(d, b, g));                     // и слой b тоже
        LayerInfo gi = *d.layerById(g); gi.opacity = 0.5; edit::setLayerProps(d, gi, "t");
        // красный и синий — каждый наполовину прозрачен, а не «слои внутри друг сквозь друга»
        QVERIFY(qAbs(qAlpha(at(d, 0, 10, 10)) - 128) <= 1);
        QVERIFY(qAbs(qAlpha(at(d, 0, 30, 10)) - 128) <= 1);
        gi.visible = false; edit::setLayerProps(d, gi, "t");
        QCOMPARE(qAlpha(at(d, 0, 10, 10)), 0);                  // скрытая группа скрывает всех детей
    }
    void groupRules() {
        Document d(10, 10);
        const int a = d.currentLayerId();
        const int g1 = edit::addGroup(d, false);
        const int g2 = edit::addGroup(d, false);
        QVERIFY(edit::setParent(d, g2, g1));
        QVERIFY2(!edit::setParent(d, g1, g2), "группа не может стать потомком своего потомка");
        QVERIFY(!edit::setParent(d, g1, g1));
        QVERIFY(!edit::setParent(d, a, a));                      // не группа
        // удаление группы выносит детей наверх, undo возвращает
        QVERIFY(edit::setParent(d, a, g2));
        QVERIFY(edit::removeLayer(d, g2));
        QCOMPARE(d.layerById(a)->parentId, g1);
        d.undoStack()->undo();
        QCOMPARE(d.layerById(a)->parentId, g2);
        QVERIFY(d.layerById(g2) != nullptr);
    }
    void duplicateGroupCopiesSubtree() {
        Document d(20, 20);
        const int a = d.currentLayerId();
        fillRect(d, 0, a, QRect(2, 2, 6, 6), Qt::red);
        const int g = edit::addGroup(d, true);                    // a внутри g
        QCOMPARE(d.layerById(a)->parentId, g);
        const int before = d.layerCount();
        const int g2 = edit::duplicateLayer(d, g);
        QVERIFY(g2 > 0 && g2 != g);
        QCOMPARE(d.layerCount(), before + 2);                     // группа + ребёнок
        QVERIFY(d.layerById(g2)->isGroup);
        int child = 0;
        for (int i = 0; i < d.layerCount(); ++i) if (d.layer(i).parentId == g2) child = d.layer(i).id;
        QVERIFY(child > 0 && child != a);
        QCOMPARE(qAlpha(d.cel(0, child).pixel(4, 4)), 255);       // рисунок скопирован
        QCOMPARE(d.layerById(a)->parentId, g);                    // оригинал не тронут
        d.undoStack()->undo();                                    // одна отмена убирает всё
        QCOMPARE(d.layerCount(), before);
    }
    void maskHidesAndUndoRestores() {
        Document d(40, 40);
        const int L = d.currentLayerId();
        fillRect(d, 0, L, d.rect(), Qt::green);
        QCOMPARE(qAlpha(at(d, 0, 5, 5)), 255);
        QPainterPath sel; sel.addRect(QRectF(0, 0, 20, 40));
        QVERIFY(edit::addMask(d, L, sel));
        QVERIFY(d.editingMask());
        QCOMPARE(qAlpha(at(d, 0, 5, 5)), 255);                   // выделенная область открыта
        QCOMPARE(qAlpha(at(d, 0, 30, 5)), 0);                    // остальное скрыто
        // рисование по маске обычным инструментом (цель — маска): «ластик» скрывает, кисть открывает
        CelEdit ed; QVERIFY(ed.begin(&d, 0, d.paintTargetId()));
        { QPainter p(&ed.image()); p.setCompositionMode(QPainter::CompositionMode_DestinationOut); p.fillRect(QRect(0, 0, 10, 10), Qt::black); }
        ed.touch(QRect(0, 0, 10, 10)); QVERIFY(ed.commit("маска"));
        QCOMPARE(qAlpha(at(d, 0, 5, 5)), 0);
        QCOMPARE(qAlpha(at(d, 0, 15, 15)), 255);
        // пиксели самого слоя маской не портятся
        QCOMPARE(qAlpha(d.cel(0, L).convertToFormat(QImage::Format_ARGB32).pixel(30, 5)), 255);
        d.undoStack()->undo();                                   // откат штриха
        QCOMPARE(qAlpha(at(d, 0, 5, 5)), 255);
        d.undoStack()->undo();                                   // откат добавления маски
        QVERIFY(!d.layerById(L)->hasMask);
        QCOMPARE(qAlpha(at(d, 0, 30, 5)), 255);
        d.undoStack()->redo();
        QVERIFY(d.layerById(L)->hasMask);
        QCOMPARE(qAlpha(at(d, 0, 30, 5)), 0);
    }
    void applyMaskBakesIntoPixels() {
        Document d(20, 20);
        const int L = d.currentLayerId();
        fillRect(d, 0, L, d.rect(), Qt::red);
        QPainterPath sel; sel.addRect(QRectF(0, 0, 10, 20));
        edit::addMask(d, L, sel);
        QVERIFY(edit::removeMask(d, L, true));
        QVERIFY(!d.layerById(L)->hasMask);
        QCOMPARE(qAlpha(d.cel(0, L).convertToFormat(QImage::Format_ARGB32).pixel(15, 5)), 0);
        QCOMPARE(qAlpha(d.cel(0, L).convertToFormat(QImage::Format_ARGB32).pixel(5, 5)), 255);
        d.undoStack()->undo();
        QVERIFY(d.layerById(L)->hasMask);
        QCOMPARE(qAlpha(d.cel(0, L).convertToFormat(QImage::Format_ARGB32).pixel(15, 5)), 255);
    }
    void keyframesInterpolateMoveAndFade() {
        Document d(100, 40);
        const int L = d.currentLayerId();
        fillRect(d, 0, L, QRect(0, 15, 10, 10), Qt::red);
        for (int i = 0; i < 4; ++i) edit::addFrame(d, true);      // 5 кадров, во всех квадрат слева
        Keyframe k0; k0.x = 0;  k0.opacity = 1.0;
        Keyframe k4; k4.x = 80; k4.opacity = 0.0;
        edit::setKey(d, L, 0, k0);
        edit::setKey(d, L, 4, k4);
        QCOMPARE(qAlpha(at(d, 0, 5, 20)), 255);
        // кадр 2 — ровно середина: смещение 40 px, прозрачность 50%
        QCOMPARE(qAlpha(at(d, 2, 5, 20)), 0);
        const QRgb mid = at(d, 2, 45, 20);
        QVERIFY2(qAbs(qAlpha(mid) - 128) <= 3, qPrintable(QString::number(qAlpha(mid))));
        QCOMPARE(qAlpha(at(d, 4, 85, 20)), 0);                     // последний ключ: полностью прозрачен
        // undo ключа
        d.undoStack()->undo();
        QCOMPARE(qAlpha(at(d, 4, 85, 20)), 0);
        QVERIFY(!d.frame(4).keys.contains(L));
        QCOMPARE(qAlpha(at(d, 4, 5, 20)), 255);                    // без второго ключа слой на месте
    }
    void keysTravelWithFrames() {
        Document d(40, 40);
        const int L = d.currentLayerId();
        edit::addFrame(d, true);
        Keyframe k; k.x = 10; edit::setKey(d, L, 1, k);
        edit::duplicateFrame(d, 1);
        QVERIFY(d.frame(2).keys.contains(L));
        edit::moveFrame(d, 1, 0);
        QVERIFY(d.frame(0).keys.contains(L));
        QVERIFY(!d.frame(1).keys.contains(L) || d.frame(2).keys.contains(L));
        QVERIFY(edit::removeKey(d, L, 0));
        QVERIFY(!d.frame(0).keys.contains(L));
    }
    void projectRoundTripKeepsGroupsMasksAndKeys() {
        QTemporaryDir tmp; const QString path = tmp.filePath("p.nexus");
        int g, a, b;
        {
            Document d(30, 30);
            a = d.currentLayerId();
            fillRect(d, 0, a, d.rect(), Qt::red);
            b = edit::addLayer(d); fillRect(d, 0, b, QRect(0, 0, 15, 30), Qt::blue);
            g = edit::addGroup(d, false);
            QVERIFY(edit::setParent(d, a, g));
            QPainterPath sel; sel.addRect(QRectF(0, 0, 10, 30));
            QVERIFY(edit::addMask(d, a, sel));
            edit::addFrame(d, true);
            Keyframe k; k.x = 7; k.y = 3; k.scale = 1.5; k.rotation = 20; k.opacity = 0.4;
            edit::setKey(d, a, 1, k);
            LayerInfo gi = *d.layerById(g); gi.collapsed = true; gi.opacity = 0.8; edit::setLayerProps(d, gi, "t");
            QString err; QVERIFY2(project::save(path, d.data(), &err), qPrintable(err));
        }
        project::LoadReport rep; QString err;
        auto d2 = project::load(path, &rep, &err);
        QVERIFY2(d2, qPrintable(err));
        QVERIFY(rep.warnings.isEmpty());
        QVERIFY(d2->layerById(g)->isGroup && d2->layerById(g)->collapsed);
        QCOMPARE(d2->layerById(a)->parentId, g);
        QVERIFY(d2->layerById(a)->hasMask);
        QCOMPARE(qAlpha(compositor::renderFrame(d2->data(), 0).convertToFormat(QImage::Format_ARGB32).pixel(25, 25)), 0);   // маска сохранилась
        const Keyframe k = d2->frame(1).keys.value(a);
        QCOMPARE(k.x, 7.0); QCOMPARE(k.scale, 1.5); QCOMPARE(k.rotation, 20.0); QVERIFY(qAbs(k.opacity - 0.4) < 1e-9);
        QVERIFY(!d2->frame(0).keys.contains(a));
    }
    void brokenGroupReferenceIsRepaired() {
        QTemporaryDir tmp; const QString path = tmp.filePath("p.nexus");
        Document d(10, 10);
        const int a = d.currentLayerId();
        const int b = edit::addLayer(d);
        DocData data = d.data();
        for (auto& L : data.layers) if (L.id == a) L.parentId = b;   // b — не группа
        QVERIFY(project::save(path, data, nullptr));
        project::LoadReport rep; auto d2 = project::load(path, &rep, nullptr);
        QVERIFY(d2);
        QCOMPARE(d2->layerById(a)->parentId, 0);
        QVERIFY(!rep.warnings.isEmpty());
    }
};
QTEST_MAIN(TstLayers)
#include "tst_layers.moc"

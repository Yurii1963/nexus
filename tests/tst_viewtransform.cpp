#include <QtTest>
#include "core/canvas/ViewTransform.h"

using namespace nexus;

class TstViewTransform : public QObject {
    Q_OBJECT
private slots:
    void roundTripAtAnyZoomAndRotation_data() {
        QTest::addColumn<double>("zoom");
        QTest::addColumn<double>("rot");
        for (double z : {0.05, 0.5, 1.0, 3.7, 32.0})
            for (double r : {0.0, 15.0, 90.0, 213.0})
                QTest::newRow(qPrintable(QString("z%1_r%2").arg(z).arg(r))) << z << r;
    }
    void roundTripAtAnyZoomAndRotation() {
        QFETCH(double, zoom); QFETCH(double, rot);
        ViewTransform v; v.setViewSize({1024, 768}); v.setImageSize({640, 480});
        v.setZoom(zoom); v.setRotation(rot); v.setPan({33, -17});
        for (QPointF p : {QPointF(0, 0), QPointF(10.5, 20.25), QPointF(639, 479)}) {
            QPointF back = v.toImage(v.toView(p));
            QVERIFY(qAbs(back.x() - p.x()) < 1e-6 && qAbs(back.y() - p.y()) < 1e-6);
        }
    }
    void zoomKeepsPointUnderCursor() {
        ViewTransform v; v.setViewSize({800, 600}); v.setImageSize({500, 400}); v.setRotation(30);
        QPointF cursor(321, 123);
        QPointF before = v.toImage(cursor);
        v.zoomAt(cursor, 2.5);
        QPointF after = v.toImage(cursor);
        QVERIFY(qAbs(before.x() - after.x()) < 1e-6 && qAbs(before.y() - after.y()) < 1e-6);
    }
    void drawingCoordinatesIndependentOfWindowSize() {
        ViewTransform v; v.setImageSize({100, 100}); v.setZoom(4);
        v.setViewSize({400, 400});
        QCOMPARE(v.toImage({200, 200}), QPointF(50, 50));
        v.setViewSize({1000, 700});
        QCOMPARE(v.toImage({500, 350}), QPointF(50, 50));
    }
    void zoomIsClamped() {
        ViewTransform v; v.setZoom(1e9); QCOMPARE(v.zoom(), ViewTransform::kMaxZoom);
        v.setZoom(0); QCOMPARE(v.zoom(), ViewTransform::kMinZoom);
    }
    void fitFitsRotatedImage() {
        ViewTransform v; v.setViewSize({800, 600}); v.setImageSize({1000, 200}); v.setRotation(90);
        v.fit(0);
        QPointF a = v.toView({0, 0}), b = v.toView({1000, 200});
        QVERIFY(qAbs(a.y() - b.y()) <= 600.0 + 1e-6);
    }
};
QTEST_APPLESS_MAIN(TstViewTransform)
#include "tst_viewtransform.moc"

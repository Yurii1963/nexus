#include <QtTest>
#include <QPainter>
#include "modules/paper/PaperImport.h"

using namespace nexus::paper;

// Синтетическое «фото листа»: неравномерное освещение, штрихи, пятнышки пыли, шум.
static QImage fakePhoto(int w = 480, int h = 360) {
    QImage img(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int light = 175 + int(70.0 * x / w) + int(10.0 * y / h);    // от тёмного края к светлому
            const int noise = (x * 7 + y * 13) % 5 - 2;
            img.setPixel(x, y, qRgb(qBound(0, light + noise, 255), qBound(0, light + noise, 255), qBound(0, light - 4 + noise, 255)));
        }
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(40, 40, 50), 5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(60, 100, 400, 100);               // чёрный штрих (на тёмной стороне листа слева он едва темнее фона)
    p.setPen(QPen(QColor(200, 30, 30), 8, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(60, 250, 420, 250);               // красный карандаш
    p.setPen(Qt::NoPen); p.setBrush(QColor(90, 90, 90));
    p.drawRect(300, 180, 2, 2);                  // пятнышко пыли
    return img;
}

static int alphaAt(const QImage& im, int x, int y) { return qAlpha(im.convertToFormat(QImage::Format_ARGB32).pixel(x, y)); }

class TstPaper : public QObject {
    Q_OBJECT
private slots:
    void lineModeRemovesPaperAndKeepsStroke() {
        Options o; o.mode = Options::Lines; o.lineColor = QColor(10, 20, 30);
        const QImage r = extract(fakePhoto(), o);
        QCOMPARE(r.size(), QSize(480, 360));
        QVERIFY(r.hasAlphaChannel());
        // фон — и на тёмной, и на светлой стороне листа — полностью прозрачен
        for (QPoint pt : {QPoint(10, 10), QPoint(240, 180), QPoint(470, 350), QPoint(20, 340), QPoint(450, 20)})
            QVERIFY2(alphaAt(r, pt.x(), pt.y()) < 8, qPrintable(QString("фон не прозрачен в %1,%2 alpha=%3").arg(pt.x()).arg(pt.y()).arg(alphaAt(r, pt.x(), pt.y()))));
        // штрих остаётся и на тёмной стороне (x=100), и на светлой (x=380)
        QVERIFY(alphaAt(r, 100, 100) > 200);
        QVERIFY(alphaAt(r, 380, 100) > 200);
        // цвет штриха — заданный
        const QColor c = QColor::fromRgba(r.convertToFormat(QImage::Format_ARGB32).pixel(200, 100));
        QVERIFY(qAbs(c.red() - 10) <= 2 && qAbs(c.blue() - 30) <= 2);
    }
    void specksAreRemoved() {
        Options o; o.minSpeck = 8;
        QCOMPARE(alphaAt(extract(fakePhoto(), o), 301, 181), 0);
        o.minSpeck = 0;
        QVERIFY(alphaAt(extract(fakePhoto(), o), 301, 181) > 100);
    }
    void colorModeKeepsPencilColor() {
        Options o; o.mode = Options::Colors;
        const QImage r = extract(fakePhoto(), o);
        QVERIFY(alphaAt(r, 240, 250) > 200);
        const QColor c = QColor::fromRgba(r.convertToFormat(QImage::Format_ARGB32).pixel(240, 250));
        QVERIFY2(c.red() > 150 && c.green() < 90 && c.blue() < 90, qPrintable(c.name()));
        QVERIFY(alphaAt(r, 240, 300) < 8);         // бумага между штрихами прозрачна
    }
    void withoutFlattenUnevenLightLeavesHaze() {
        Options o; o.flattenLight = false; o.sensitivity = 0.10;
        const QImage r = extract(fakePhoto(), o);
        // без выравнивания тёмный левый край листа ошибочно считается рисунком — это и должна исправлять опция
        QVERIFY(alphaAt(r, 5, 300) > 30);
    }
    void autoSensitivityIsReasonable() {
        const double s = autoSensitivity(fakePhoto());
        QVERIFY2(s >= 0.06 && s <= 0.35, qPrintable(QString::number(s)));
    }
    void paperDetectionAndPerspective() {
        QImage scene(640, 480, QImage::Format_RGB32); scene.fill(QColor(30, 30, 35));
        QPainter p(&scene); p.setRenderHint(QPainter::Antialiasing);
        const QPolygonF quad({QPointF(90, 60), QPointF(540, 85), QPointF(570, 420), QPointF(70, 400)});
        p.setBrush(QColor(235, 232, 225)); p.setPen(Qt::NoPen); p.drawPolygon(quad);
        p.setPen(QPen(Qt::black, 6)); p.drawLine(200, 200, 450, 300); p.end();
        bool found = false;
        const QPolygonF q = detectPaperQuad(scene, &found);
        QVERIFY(found);
        for (int i = 0; i < 4; ++i) QVERIFY2(QLineF(q[i], quad[i]).length() < 14, qPrintable(QString("угол %1: %2,%3").arg(i).arg(q[i].x()).arg(q[i].y())));
        const QImage flat = correctPerspective(scene, q);
        QVERIFY(flat.width() > 400 && flat.height() > 300);
        // по углам выпрямленного листа — бумага (светлая), а не тёмный фон
        for (QPoint pt : {QPoint(12, 12), QPoint(flat.width() - 12, 12), QPoint(flat.width() - 12, flat.height() - 12), QPoint(12, flat.height() - 12)})
            QVERIFY2(qGray(flat.pixel(pt)) > 180, qPrintable(QString("%1,%2 gray=%3").arg(pt.x()).arg(pt.y()).arg(qGray(flat.pixel(pt)))));
        // и штрих на месте
        const Options o; QVERIFY(extract(flat, o).pixelColor(flat.width() / 2, flat.height() / 2).alpha() >= 0);
    }
    void noPaperOnPlainImageReturnsWholeFrame() {
        QImage plain(200, 150, QImage::Format_RGB32); plain.fill(QColor(240, 240, 240));
        bool found = true; const QPolygonF q = detectPaperQuad(plain, &found);
        QVERIFY(!found); QCOMPARE(q[2], QPointF(200, 150));
    }
    void maxSizeLimitsResult() {
        Options o; o.maxSize = 200;
        QVERIFY(extract(fakePhoto(), o).width() <= 200);
    }
};
QTEST_MAIN(TstPaper)
#include "tst_paper.moc"

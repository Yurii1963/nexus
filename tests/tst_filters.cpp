#include <QtTest>
#include <QPainter>
#include "core/commands/CelEdit.h"
#include "core/commands/Commands.h"
#include "modules/filters/Filters.h"

using namespace nexus;
using namespace nexus::filters;

static QImage solid(QColor c, int w = 8, int h = 8) {
    QImage im(w, h, QImage::Format_ARGB32_Premultiplied); im.fill(c); return im;
}
static QRgb px(const QImage& i, int x = 1, int y = 1) { return i.convertToFormat(QImage::Format_ARGB32).pixel(x, y); }

class TstFilters : public QObject {
    Q_OBJECT
private slots:
    void invertAndGrayscale() {
        QCOMPARE(px(apply(solid(QColor(10, 20, 30)), Kind::Invert, {})), qRgb(245, 235, 225));
        QRgb g = px(apply(solid(Qt::red), Kind::Grayscale, {}));
        QCOMPARE(qRed(g), qGreen(g)); QCOMPARE(qGreen(g), qBlue(g));
    }
    void brightnessContrast() {
        QVERIFY(qRed(px(apply(solid(QColor(100, 100, 100)), Kind::Brightness, {50}))) > 200);
        QVERIFY(qRed(px(apply(solid(QColor(100, 100, 100)), Kind::Brightness, {-50}))) < 20);
        QVERIFY(qRed(px(apply(solid(QColor(200, 200, 200)), Kind::Contrast, {60}))) > 200);
        QVERIFY(qRed(px(apply(solid(QColor(60, 60, 60)), Kind::Contrast, {60}))) < 60);
    }
    void hueAndSaturation() {
        QRgb r = px(apply(solid(Qt::red), Kind::Hue, {120}));
        QVERIFY(qGreen(r) > 240 && qRed(r) < 15);
        QRgb d = px(apply(solid(QColor(200, 100, 100)), Kind::Saturation, {-100}));
        QVERIFY(qAbs(qRed(d) - qGreen(d)) <= 2);
    }
    void levelsAndColorBalance() {
        QRgb l = px(apply(solid(QColor(128, 128, 128)), Kind::Levels, {128, 255, 100}));
        QVERIFY(qRed(l) <= 1);
        QRgb c = px(apply(solid(QColor(100, 100, 100)), Kind::ColorBalance, {50, 0, 0}));
        QVERIFY(qRed(c) > 150 && qGreen(c) == 100);
    }
    void blurSpreadsAndSharpenKeepsFlat() {
        QImage im = solid(Qt::transparent, 21, 21);
        im.setPixelColor(10, 10, Qt::white);
        QImage b = apply(im, Kind::Blur, {3});
        QVERIFY(qAlpha(b.pixel(10, 10)) < 255); QVERIFY(qAlpha(b.pixel(11, 10)) > 0);
        QCOMPARE(px(apply(solid(QColor(90, 90, 90), 16, 16), Kind::Sharpen, {100}), 8, 8), qRgb(90, 90, 90));
    }
    void transparentPixelsStayTransparent() {
        QImage t = solid(Qt::transparent);
        for (Kind k : {Kind::Invert, Kind::Brightness, Kind::Hue, Kind::Blur})
            QCOMPARE(qAlpha(apply(t, k, {50, 0, 0}).pixel(2, 2)), 0);
    }
    void quantizeUsesOnlyPaletteColors() {
        QImage im = solid(QColor(200, 30, 40), 4, 4); im.setPixelColor(1, 1, QColor(10, 10, 220));
        QVector<QRgb> pal = {qRgb(255, 0, 0), qRgb(0, 0, 255), qRgb(0, 0, 0)};
        QImage q = quantizeToPalette(im, pal);
        QCOMPARE(px(q, 0, 0), qRgb(255, 0, 0)); QCOMPARE(px(q, 1, 1), qRgb(0, 0, 255));
        QCOMPARE(qAlpha(quantizeToPalette(solid(Qt::transparent), pal).pixel(0, 0)), 0);
    }
    void applyToLayerRespectsSelectionAndUndo() {
        Document d(16, 16); int l = d.currentLayerId();
        { CelEdit e; e.begin(&d, 0, l); { QPainter p(&e.image()); p.fillRect(0, 0, 16, 16, Qt::red); } e.touch(d.rect()); e.commit("t"); }
        QPainterPath sel; sel.addRect(0, 0, 8, 16);
        QVERIFY(applyToCurrentLayer(d, sel, Kind::Invert, {}));
        QCOMPARE(px(d.cel(0, l), 2, 2), qRgb(0, 255, 255));
        QCOMPARE(px(d.cel(0, l), 12, 2), qRgb(255, 0, 0));
        d.undoStack()->undo();
        QCOMPARE(px(d.cel(0, l), 2, 2), qRgb(255, 0, 0));
        LayerInfo li = d.layer(0); li.locked = true; edit::setLayerProps(d, li, "x");
        QVERIFY(!applyToCurrentLayer(d, {}, Kind::Invert, {}));
    }
};
QTEST_MAIN(TstFilters)
#include "tst_filters.moc"

#include <QtTest>
#include <memory>
#include "core/application/EditorContext.h"
#include "core/commands/Commands.h"
#include "core/plugin_system/ModuleManager.h"
#include "modules/drawing/DrawingTools.h"
#include "modules/drawing/FloodFill.h"
#include "modules/selection/SelectionTools.h"
#include "modules/transforms/TransformTools.h"

using namespace nexus;

namespace {
ToolEvent ev(double x, double y, Qt::MouseButton b = Qt::LeftButton, Qt::KeyboardModifiers m = {}) {
    ToolEvent e; e.pos = {x, y}; e.button = b; e.buttons = b; e.modifiers = m; return e;
}
void drag(Tool& t, QPointF a, QPointF b, Qt::KeyboardModifiers m = {}) {
    t.press(ev(a.x(), a.y(), Qt::LeftButton, m));
    const int steps = 8;
    for (int i = 1; i < steps; ++i) { QPointF p = a + (b - a) * (double(i) / steps); t.move(ev(p.x(), p.y(), Qt::LeftButton, m)); }
    t.release(ev(b.x(), b.y(), Qt::NoButton, m));
}
struct Fixture {
    EditorContext ctx; std::unique_ptr<Document> doc;
    Fixture(int w = 64, int h = 64) { doc = std::make_unique<Document>(w, h); ctx.setDocument(doc.get()); ctx.brush.size = 6; ctx.brush.hardness = 100; }
    QImage cel() { return doc->cel(doc->currentFrame(), doc->currentLayerId()).convertToFormat(QImage::Format_ARGB32); }
    QRgb px(int x, int y) { return cel().pixel(x, y); }
};
}  // namespace

class TstDrawing : public QObject {
    Q_OBJECT
private slots:
    void brushPaintsAlongLineAndUndoes() {
        Fixture f; f.ctx.setForeground(Qt::red);
        StrokeTool t(f.ctx, StrokeTool::Kind::Brush);
        drag(t, {10, 32}, {50, 32});
        for (int x : {12, 30, 48}) QCOMPARE(f.px(x, 32), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f.px(30, 10)), 0);
        f.doc->undoStack()->undo();
        QCOMPARE(qAlpha(f.px(30, 32)), 0);
        f.doc->undoStack()->redo();
        QCOMPARE(f.px(30, 32), qRgb(255, 0, 0));
    }
    void singleClickMakesDot() {
        Fixture f; f.ctx.setForeground(Qt::blue);
        StrokeTool t(f.ctx, StrokeTool::Kind::Brush);
        t.press(ev(20, 20)); t.release(ev(20, 20));
        QCOMPARE(f.px(20, 20), qRgb(0, 0, 255));
        QCOMPARE(f.doc->undoStack()->count(), 1);
    }
    void opacityCapsWholeStroke() {
        Fixture f; f.ctx.setForeground(Qt::black); f.ctx.brush.opacity = 50;
        StrokeTool t(f.ctx, StrokeTool::Kind::Brush);
        drag(t, {10, 32}, {50, 32});
        int a = qAlpha(f.px(20, 32));
        QVERIFY2(qAbs(a - 128) <= 3, qPrintable(QString::number(a)));
    }
    void pencilIsPixelPerfect() {
        Fixture f; f.ctx.setForeground(Qt::red); f.ctx.brush.size = 1;
        StrokeTool t(f.ctx, StrokeTool::Kind::Pencil);
        t.press(ev(10.4, 10.7)); t.release(ev(10.4, 10.7));
        QCOMPARE(f.px(10, 10), qRgb(255, 0, 0));
        int painted = 0;
        for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) if (qAlpha(f.px(x, y))) ++painted;
        QCOMPARE(painted, 1);
    }
    void eraserRemovesPixels() {
        Fixture f; f.ctx.setForeground(Qt::red);
        StrokeTool b(f.ctx, StrokeTool::Kind::Brush), e(f.ctx, StrokeTool::Kind::Eraser);
        drag(b, {10, 32}, {50, 32});
        f.ctx.brush.size = 12;
        drag(e, {20, 32}, {30, 32});
        QCOMPARE(qAlpha(f.px(25, 32)), 0);
        QCOMPARE(f.px(45, 32), qRgb(255, 0, 0));
    }
    void selectionClipsPainting() {
        Fixture f; f.ctx.setForeground(Qt::red); f.ctx.brush.size = 10;
        QPainterPath sel; sel.addRect(0, 0, 32, 64); f.ctx.setSelection(sel);
        StrokeTool t(f.ctx, StrokeTool::Kind::Brush);
        drag(t, {10, 32}, {54, 32});
        QCOMPARE(f.px(20, 32), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f.px(45, 32)), 0);
    }
    void lockedAndHiddenLayersAreNotEdited() {
        Fixture f; f.ctx.setForeground(Qt::red);
        StrokeTool t(f.ctx, StrokeTool::Kind::Brush);
        LayerInfo li = f.doc->layer(0); li.locked = true; edit::setLayerProps(*f.doc, li, "lock");
        int n = f.doc->undoStack()->count();
        drag(t, {10, 10}, {40, 40});
        QCOMPARE(f.doc->undoStack()->count(), n);
        li.locked = false; li.visible = false; edit::setLayerProps(*f.doc, li, "hide");
        n = f.doc->undoStack()->count();
        drag(t, {10, 10}, {40, 40});
        QCOMPARE(f.doc->undoStack()->count(), n);
    }
    void strokeGoesToCurrentFrameAndLayerOnly() {
        Fixture f; f.ctx.setForeground(Qt::red);
        int l0 = f.doc->currentLayerId();
        edit::addFrame(*f.doc, false);
        StrokeTool t(f.ctx, StrokeTool::Kind::Brush);
        drag(t, {10, 10}, {30, 10});
        QVERIFY(f.doc->cel(0, l0).isNull() || qAlpha(f.doc->cel(0, l0).pixel(20, 10)) == 0);
        QCOMPARE(f.doc->cel(1, l0).convertToFormat(QImage::Format_ARGB32).pixel(20, 10), qRgb(255, 0, 0));
    }
    void fillRespectsBoundariesAndTolerance() {
        Fixture f; f.ctx.setForeground(Qt::black); f.ctx.brush.size = 2;
        ShapeTool r(f.ctx, ShapeTool::Shape::Rect); f.ctx.antialias = false;
        drag(r, {10, 10}, {40, 40});
        f.ctx.setForeground(Qt::green);
        FillTool fill(f.ctx); f.ctx.tolerance = 0;
        fill.press(ev(25, 25));
        QCOMPARE(f.px(25, 25), qRgb(0, 255, 0));
        QCOMPARE(qAlpha(f.px(5, 5)), 0);
        QCOMPARE(f.px(10, 25), qRgb(0, 0, 0));
        f.doc->undoStack()->undo();
        QCOMPARE(qAlpha(f.px(25, 25)), 0);
    }
    void fillInsideSelectionOnly() {
        Fixture f; f.ctx.setForeground(Qt::red);
        QPainterPath sel; sel.addRect(0, 0, 20, 64); f.ctx.setSelection(sel);
        FillTool fill(f.ctx);
        fill.press(ev(5, 5));
        QCOMPARE(f.px(5, 5), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f.px(40, 40)), 0);
    }
    void gradientInterpolates() {
        Fixture f(100, 10); f.ctx.setForeground(Qt::black); f.ctx.setBackground(Qt::white);
        f.ctx.brush.opacity = 100;
        GradientTool g(f.ctx);
        drag(g, {0, 5}, {99, 5});
        QVERIFY(qRed(f.px(2, 5)) < 20);
        QVERIFY(qRed(f.px(97, 5)) > 235);
        int mid = qRed(f.px(50, 5));
        QVERIFY(mid > 100 && mid < 160);
    }
    void shapesDrawOutline() {
        Fixture f; f.ctx.setForeground(Qt::red); f.ctx.brush.size = 2; f.ctx.antialias = false;
        ShapeTool e(f.ctx, ShapeTool::Shape::Ellipse);
        drag(e, {10, 10}, {50, 50});
        QCOMPARE(f.px(30, 10), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f.px(30, 30)), 0);
        ShapeTool l(f.ctx, ShapeTool::Shape::Line);
        drag(l, {0, 60}, {60, 60});
        QCOMPARE(f.px(30, 60), qRgb(255, 0, 0));
    }
    void eyedropperPicksCompositeColor() {
        Fixture f; f.ctx.setForeground(Qt::red);
        StrokeTool b(f.ctx, StrokeTool::Kind::Brush); drag(b, {10, 10}, {30, 10});
        f.ctx.setForeground(Qt::white);
        EyedropperTool pip(f.ctx); pip.press(ev(20, 10));
        QCOMPARE(f.ctx.foreground().rgb(), qRgb(255, 0, 0));
    }
    void rectSelectionAddAndSubtract() {
        Fixture f;
        RectSelectTool s(f.ctx);
        drag(s, {5, 5}, {25, 25});
        QVERIFY(f.ctx.selection().contains(QPointF(10, 10)));
        drag(s, {40, 40}, {60, 60}, Qt::ShiftModifier);
        QVERIFY(f.ctx.selection().contains(QPointF(10, 10)) && f.ctx.selection().contains(QPointF(50, 50)));
        drag(s, {0, 0}, {15, 15}, Qt::AltModifier);
        QVERIFY(!f.ctx.selection().contains(QPointF(10, 10)) && f.ctx.selection().contains(QPointF(20, 20)));
        s.press(ev(30, 30)); s.release(ev(30, 30));
        QVERIFY(!f.ctx.hasSelection());
    }
    void freehandSelection() {
        Fixture f;
        FreehandSelectTool s(f.ctx);
        s.press(ev(10, 10)); s.move(ev(50, 10)); s.move(ev(50, 50)); s.move(ev(10, 50)); s.release(ev(10, 49));
        QVERIFY(f.ctx.selection().contains(QPointF(30, 30)));
        QVERIFY(!f.ctx.selection().contains(QPointF(60, 60)));
    }
    void moveToolShiftsContentAndUndoes() {
        Fixture f; f.ctx.setForeground(Qt::red);
        ShapeTool r(f.ctx, ShapeTool::Shape::Rect); f.ctx.fillShapes = true; f.ctx.setBackground(Qt::red); f.ctx.antialias = false;
        drag(r, {10, 10}, {20, 20});
        MoveTool m(f.ctx);
        drag(m, {15, 15}, {35, 25});
        QCOMPARE(f.px(35, 25), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f.px(15, 15)), 0);
        f.doc->undoStack()->undo();
        QCOMPARE(f.px(15, 15), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(f.px(35, 25)), 0);
    }
    void moveToolMovesOnlySelection() {
        Fixture f; f.ctx.setForeground(Qt::red);
        FillTool fill(f.ctx); fill.press(ev(1, 1));
        QPainterPath sel; sel.addRect(0, 0, 16, 16); f.ctx.setSelection(sel);
        MoveTool m(f.ctx);
        drag(m, {5, 5}, {37, 37});
        QCOMPARE(qAlpha(f.px(5, 5)), 0);
        QCOMPARE(f.px(40, 40), qRgb(255, 0, 0));
        QVERIFY(f.ctx.selection().contains(QPointF(40, 40)));
    }
    void transformScalesAboutAnchor() {
        Fixture f; f.ctx.setForeground(Qt::red);
        ShapeTool r(f.ctx, ShapeTool::Shape::Rect); f.ctx.fillShapes = true; f.ctx.setBackground(Qt::red); f.ctx.antialias = false;
        drag(r, {10, 10}, {20, 20});
        ViewTransform v; v.setImageSize({64, 64}); v.setZoom(1);
        TransformTool t(f.ctx); t.setView(&v);
        drag(t, {20, 20}, {30, 30});
        QVERIFY(qAlpha(f.px(28, 28)) > 200);
        QCOMPARE(qAlpha(f.px(33, 33)), 0);
        f.doc->undoStack()->undo();
        QCOMPARE(qAlpha(f.px(28, 28)), 0);
    }
    void brushTipsAreGenerated() {
        BrushSettings s; s.size = 21;
        for (auto tip : {BrushTip::Round, BrushTip::Square, BrushTip::Diamond}) {
            s.tip = tip; QImage t = BrushStroke::makeTip(s, Qt::black, false);
            QCOMPARE(t.size(), QSize(21, 21));
            QVERIFY(qAlpha(t.pixel(10, 10)) == 255);
        }
        s.tip = BrushTip::Round; s.hardness = 0;
        QImage soft = BrushStroke::makeTip(s, Qt::black, false);
        QVERIFY(qAlpha(soft.pixel(10, 10)) > qAlpha(soft.pixel(3, 10)));
        QImage custom(8, 8, QImage::Format_ARGB32); custom.fill(Qt::black);
        s.tip = BrushTip::Custom; s.customTip = custom;
        QVERIFY(qAlpha(BrushStroke::makeTip(s, Qt::red, false).pixel(10, 10)) > 250);
    }
    void moduleManagerRegistersTools() {
        ModuleManager mm; registerBuiltinModules(mm);
        QStringList ids; for (auto& d : mm.enabledTools()) ids << d.id;
        for (QString id : {"brush", "pencil", "eraser", "fill", "gradient", "eyedropper", "line", "rect", "ellipse",
                           "selrect", "sellasso", "move", "transform"})
            QVERIFY2(ids.contains(id), qPrintable(id));
    }
    void untrustedPluginsAreNotLoaded() {
        QTemporaryDir dir; QFile f(dir.filePath("evil.so")); f.open(QIODevice::WriteOnly); f.write("not a real plugin"); f.close();
        ModuleManager mm;
        auto r = mm.scanPlugins(dir.path());
        QCOMPARE(r.size(), 1);
        QVERIFY(!r[0].trusted);
        QVERIFY(r[0].state.contains("не загружен"));
        QCOMPARE(mm.modules().size(), size_t(0));
    }
};
QTEST_MAIN(TstDrawing)
#include "tst_drawing.moc"

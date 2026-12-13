#include <QtTest>
#include "modules/paper/PaperImport.h"
#include <QSettings>
#include <QTemporaryDir>
#include "core/commands/Commands.h"
#include "core/rendering/Compositor.h"
#include "modules/game_export/GameExport.h"
#include "ui/main_window/MainWindow.h"
#include "ui/main_window/Theme.h"

using namespace nexus;
using namespace nexus::ui;

namespace {
void strokeOnCanvas(CanvasWidget* c, QPointF imgA, QPointF imgB) {
    const QPoint a = c->view().toView(imgA).toPoint(), b = c->view().toView(imgB).toPoint();
    QTest::mousePress(c, Qt::LeftButton, {}, a);
    for (int i = 1; i <= 8; ++i) QTest::mouseMove(c, a + (b - a) * i / 8);
    QTest::mouseRelease(c, Qt::LeftButton, {}, b);
}
QRgb px(Document* d, int f, int l, int x, int y) {
    QImage i = d->cel(f, l);
    return i.isNull() ? 0 : i.convertToFormat(QImage::Format_ARGB32).pixel(x, y);
}
}  // namespace

class TstUi : public QObject {
    Q_OBJECT
    QTemporaryDir tmp_;
    std::unique_ptr<MainWindow> w_;
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("NexusStudioTest");
        QCoreApplication::setApplicationName("tst_ui");
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, tmp_.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp_.path());
        QSettings().clear();
        { QFile f(QStringLiteral(NEXUS_SOURCE_DIR "/assets/themes/dark.qss"));
          nexus::ui::applyDarkTheme(*qobject_cast<QApplication*>(QCoreApplication::instance()), f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString()); }
        w_ = std::make_unique<MainWindow>(tmp_.filePath("recovery"));
        w_->resize(1400, 850);
        w_->show();
        QVERIFY(QTest::qWaitForWindowExposed(w_.get()));
        w_->newDocument(200, 150, 10, false);
        QTest::qWait(50);
    }
    void toolsAreRegistered() {
        for (QString id : {"brush", "pencil", "eraser", "fill", "gradient", "eyedropper", "line", "rect", "ellipse", "selrect", "sellasso", "move", "transform"})
            QVERIFY2(w_->toolById(id), qPrintable(id));
    }
    void drawingThroughRealMouseEventsHitsRightPixels() {
        w_->selectTool("brush");
        w_->context().setForeground(Qt::red);
        w_->context().brush.size = 8; w_->context().brush.hardness = 100;
        strokeOnCanvas(w_->canvas(), {30, 40}, {120, 40});
        Document* d = w_->document();
        const int L = d->currentLayerId();
        QCOMPARE(px(d, 0, L, 75, 40), qRgb(255, 0, 0));
        QCOMPARE(qAlpha(px(d, 0, L, 75, 70)), 0);
    }
    void coordinatesAreCorrectAtAnyZoomPanRotation() {
        w_->selectTool("pencil");
        w_->context().setForeground(Qt::blue);
        w_->context().brush.size = 1;
        auto* c = w_->canvas();
        for (double rot : {0.0, 90.0, 37.0}) for (double zoom : {0.5, 3.0}) {
            c->view().setRotation(rot); c->view().setZoom(zoom); c->view().setPan({17, -9});
            Document* d = w_->document(); const int L = d->currentLayerId();
            const QPoint target(60 + int(rot) % 40, 100);
            const QPoint v = c->view().toView(QPointF(target) + QPointF(0.5, 0.5)).toPoint();
            QTest::mouseClick(c, Qt::LeftButton, {}, v);
            QPoint hit = target;
            bool found = false;
            for (int dy = -2; dy <= 2 && !found; ++dy) for (int dx = -2; dx <= 2; ++dx)
                if (qAlpha(px(d, 0, L, target.x() + dx, target.y() + dy)) && qBlue(px(d, 0, L, target.x() + dx, target.y() + dy)) == 255) { found = true; hit = {dx, dy}; break; }
            QVERIFY2(found, qPrintable(QString("rot=%1 zoom=%2").arg(rot).arg(zoom)));
        }
        c->resetRotation(); c->zoomFit();
    }
    void windowResizeDoesNotMoveDrawing() {
        w_->selectTool("pencil");
        auto* c = w_->canvas();
        c->zoomFit();
        w_->context().setForeground(Qt::green);
        const QPointF img(150.5, 20.5);
        w_->resize(1000, 700); QTest::qWait(30);
        QTest::mouseClick(c, Qt::LeftButton, {}, c->view().toView(img).toPoint());
        Document* d = w_->document();
        QCOMPARE(px(d, 0, d->currentLayerId(), 150, 20), qRgb(0, 255, 0));
        w_->resize(1400, 850); QTest::qWait(30);
    }
    void undoRedoThroughActions() {
        Document* d = w_->document();
        const int n = d->undoStack()->index();
        w_->actionById("undo")->trigger();
        QCOMPARE(d->undoStack()->index(), n - 1);
        w_->actionById("redo")->trigger();
        QCOMPARE(d->undoStack()->index(), n);
    }
    void layersWorkAndAreIndependent() {
        Document* d = w_->document();
        const int l0 = d->currentLayerId();
        w_->actionById("newlayer")->trigger();
        QCOMPARE(d->layerCount(), 2);
        const int l1 = d->currentLayerId(); QVERIFY(l1 != l0);
        w_->selectTool("brush");
        w_->context().brush.size = 8;
        w_->context().setForeground(Qt::yellow);
        strokeOnCanvas(w_->canvas(), {20, 100}, {90, 100});
        QCOMPARE(px(d, 0, l1, 50, 100), qRgb(255, 255, 0));
        QCOMPARE(qAlpha(px(d, 0, l0, 50, 100)), 0);            // нижний слой не тронут
        QCOMPARE(px(d, 0, l0, 75, 40), qRgb(255, 0, 0));        // его прежнее содержимое цело
        w_->actionById("duplayer")->trigger();
        QCOMPARE(d->layerCount(), 3);
        w_->actionById("layerdown")->trigger();
        w_->actionById("dellayer")->trigger();
        QCOMPARE(d->layerCount(), 2);
        w_->actionById("undo")->trigger();
        QCOMPARE(d->layerCount(), 3);
    }
    void animationWorkflowFromSpec() {
        Document* d = w_->document();
        w_->selectTool("brush");
        w_->context().brush.size = 8;
        w_->context().setForeground(Qt::black);
        strokeOnCanvas(w_->canvas(), {10, 10}, {40, 10});       // рисуем первый кадр
        const int L = d->currentLayerId();
        QCOMPARE(px(d, 0, L, 25, 10), qRgb(0, 0, 0));
        w_->actionById("addframe")->trigger();                  // «плюс» — следующий кадр
        QCOMPARE(d->frameCount(), 2); QCOMPARE(d->currentFrame(), 1);
        QCOMPARE(qAlpha(px(d, 1, L, 25, 10)), 0);               // чистый кадр
        strokeOnCanvas(w_->canvas(), {10, 30}, {40, 30});       // продолжаем рисовать
        QCOMPARE(px(d, 1, L, 25, 30), qRgb(0, 0, 0));
        QCOMPARE(qAlpha(px(d, 0, L, 25, 30)), 0);
        w_->actionById("prevframe")->trigger();                 // вернулись — рисунок кадра 1 на месте
        QCOMPARE(d->currentFrame(), 0);
        QCOMPARE(px(d, 0, L, 25, 10), qRgb(0, 0, 0));
        w_->actionById("dupframe")->trigger();
        QCOMPARE(d->frameCount(), 3);
        w_->actionById("frameright")->trigger();
        QCOMPARE(d->currentFrame(), 2);
        w_->actionById("delframe")->trigger();
        QCOMPARE(d->frameCount(), 2);
        w_->actionById("undo")->trigger();
        QCOMPARE(d->frameCount(), 3);
        w_->actionById("redo")->trigger();
        // воспроизведение
        edit::setFps(*d, 60);
        d->setCurrentFrame(0);
        w_->playback().setLoop(false);
        w_->actionById("play")->trigger();
        QCOMPARE(w_->playback().state(), Playback::State::Playing);
        QTRY_COMPARE_WITH_TIMEOUT(w_->playback().state(), Playback::State::Stopped, 2000);
        QCOMPARE(d->currentFrame(), 1);
        edit::setFps(*d, 10);
    }
    void onionSkinToggles() {
        w_->canvas()->setOnionSkin(true, 1, 1);
        w_->grab();   // отрисовка с onion skin не падает
        w_->canvas()->setOnionSkin(false, 1, 1);
    }
    void saveAndReopenProject() {
        Document* d = w_->document();
        const int frames = d->frameCount(), layers = d->layerCount();
        const QString p = tmp_.filePath("proj.nexus");
        w_->saveToPath(p);
        QVERIFY(w_->waitForBackgroundTasks());
        QVERIFY(QFile::exists(p));
        QVERIFY(!w_->isModified());
        w_->newDocument(10, 10, 12, false);
        QVERIFY(w_->openPath(p));
        QVERIFY(w_->waitForBackgroundTasks());
        Document* r = w_->document();
        QCOMPARE(r->size(), QSize(200, 150));
        QCOMPARE(r->frameCount(), frames); QCOMPARE(r->layerCount(), layers);
        QCOMPARE(w_->currentPath(), p);
        bool anyPaint = false;
        for (int l = 0; l < r->layerCount(); ++l) if (!r->cel(0, r->layer(l).id).isNull()) anyPaint = true;
        QVERIFY(anyPaint);
    }
    void filtersFromMenuApplyAndUndo() {
        Document* d = w_->document();
        d->setCurrentFrame(0);
        // выбрать слой с красной линией
        int target = -1;
        for (int i = 0; i < d->layerCount(); ++i) if (qAlpha(px(d, 0, d->layer(i).id, 75, 40)) && qRed(px(d, 0, d->layer(i).id, 75, 40)) == 255) target = d->layer(i).id;
        QVERIFY(target >= 0);
        d->setCurrentLayerId(target);
        w_->applyFilter(5);  // Инверсия (индекс в списке фильтров)
        QCOMPARE(px(d, 0, target, 75, 40), qRgb(0, 255, 255));
        w_->actionById("undo")->trigger();
        QCOMPARE(px(d, 0, target, 75, 40), qRgb(255, 0, 0));
    }
    void importPaperDrawingBecomesTransparentLayer() {
        Document* d = w_->document();
        // «фото»: серый лист с неравномерным светом и тёмный штрих
        QImage photo(600, 450, QImage::Format_RGB32);
        for (int y = 0; y < photo.height(); ++y)
            for (int x = 0; x < photo.width(); ++x) { const int l = 185 + 60 * x / photo.width(); photo.setPixel(x, y, qRgb(l, l, l - 3)); }
        { QPainter p(&photo); p.setPen(QPen(QColor(30, 30, 40), 10, Qt::SolidLine, Qt::RoundCap)); p.drawLine(100, 225, 500, 225); }
        const int before = d->layerCount();
        paper::Options o; o.mode = paper::Options::Lines; o.lineColor = Qt::black;
        w_->importPaperPhoto(photo, o, false, {}, true);
        QVERIFY(w_->waitForBackgroundTasks());
        QCOMPARE(d->layerCount(), before + 1);
        const int id = d->currentLayerId();
        const QImage cel = d->cel(d->currentFrame(), id);
        QVERIFY(!cel.isNull());
        QCOMPARE(qAlpha(cel.pixel(5, 5)), 0);                                  // фон листа прозрачен
        QVERIFY(qAlpha(cel.pixel(cel.width() / 2, cel.height() / 2)) > 200);   // штрих остался
        w_->actionById("undo")->trigger();                                      // и откатывается одним шагом
        QCOMPARE(d->layerCount(), before);
    }
    void textToolDrawsTextWithUndo() {
        w_->newDocument(200, 100, 12, false);
        Document* d = w_->document();
        w_->context().askText = [](TextSettings& t) { t.text = "Hi"; t.pixelSize = 40; t.bold = true; return true; };
        w_->context().setForeground(Qt::red);
        w_->context().brush.opacity = 100;
        w_->selectTool("text");
        w_->canvas()->zoomFit();
        const QPoint p = w_->canvas()->view().toView(QPointF(20, 20)).toPoint();
        QTest::mouseClick(w_->canvas(), Qt::LeftButton, {}, p);
        const QImage cel = d->cel(0, d->currentLayerId()).convertToFormat(QImage::Format_ARGB32);
        int red = 0;
        for (int y = 15; y < 80; ++y) for (int x = 15; x < 100; ++x) if (qAlpha(cel.pixel(x, y)) > 200 && qRed(cel.pixel(x, y)) > 200 && qGreen(cel.pixel(x, y)) < 60) ++red;
        QVERIFY2(red > 100, qPrintable(QString("красных пикселей текста: %1").arg(red)));
        QCOMPARE(qAlpha(cel.pixel(190, 90)), 0);                    // вдали от текста пусто
        w_->actionById("undo")->trigger();
        QVERIFY(d->cel(0, d->currentLayerId()).isNull() || qAlpha(d->cel(0, d->currentLayerId()).convertToFormat(QImage::Format_ARGB32).pixel(25, 35)) == 0);
    }
    void groupsAndMasksThroughTheUi() {
        w_->newDocument(200, 100, 12, false);
        Document* d = w_->document();
        w_->context().brush.size = 8;
        w_->context().brush.opacity = 100;
        w_->context().setForeground(Qt::blue);
        w_->selectTool("brush");
        w_->canvas()->zoomFit();
        const int layer = d->currentLayerId();
        strokeOnCanvas(w_->canvas(), {20, 50}, {180, 50});
        QCOMPARE(qAlpha(px(d, 0, layer, 100, 50)), 255);
        // группа вокруг слоя + маска, затем ластик по маске скрывает кусок штриха
        const int grp = edit::addGroup(*d, true);
        QVERIFY(d->layerById(grp)->isGroup);
        QCOMPARE(d->layerById(layer)->parentId, grp);
        QCOMPARE(d->currentLayerId(), layer);
        QVERIFY(edit::addMask(*d, layer));
        QVERIFY(d->editingMask());
        w_->selectTool("eraser");
        w_->context().brush.size = 20;
        strokeOnCanvas(w_->canvas(), {90, 50}, {110, 50});
        const QImage shown = compositor::renderFrame(d->data(), 0).convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(qAlpha(shown.pixel(100, 50)), 0);                  // участок скрыт маской
        QVERIFY(qAlpha(shown.pixel(40, 50)) > 200);                 // остальное видно
        QCOMPARE(qAlpha(px(d, 0, layer, 100, 50)), 255);            // пиксели слоя целы — маска обратима
        QVERIFY(edit::removeMask(*d, layer, false));
        QCOMPARE(qAlpha(compositor::renderFrame(d->data(), 0).convertToFormat(QImage::Format_ARGB32).pixel(100, 50)), 255);
    }
    void aiColorizeFromTheMenu() {
        w_->newDocument(40, 40, 10, false);
        Document* d = w_->document();
        const int lineLayer = d->currentLayerId();
        { QImage& img = d->celRef(0, lineLayer); QPainter p(&img); p.setPen(QPen(Qt::black, 2)); p.drawRect(8, 8, 24, 24); }
        const int before = d->layerCount();
        w_->actionById("aicolor")->trigger();
        QCOMPARE(d->layerCount(), before + 1);
        const QString nm = d->layerById(d->currentLayerId())->name;
        QCOMPARE(nm, QString("Заливка"));
        QVERIFY(d->layerIndexById(d->currentLayerId()) < d->layerIndexById(lineLayer));   // заливка под линиями
        QCOMPARE(qAlpha(d->cel(0, d->currentLayerId()).pixel(20, 20)), 255);
        QVERIFY(d->undoStack()->canUndo());
    }
    void gameWorkflowFromTheMenus() {
        w_->newDocument(32, 32, 10, false, true);                      // заготовка персонажа
        Document* d = w_->document();
        QCOMPARE(d->layerCount(), 4);
        QCOMPARE(d->layerById(d->currentLayerId())->name, QString("Тело"));
        w_->context().brush.size = 6; w_->context().brush.opacity = 100; w_->context().setForeground(Qt::red);
        w_->selectTool("brush"); w_->canvas()->zoomFit();
        strokeOnCanvas(w_->canvas(), {10, 16}, {20, 16});
        w_->actionById("addframe")->trigger();
        strokeOnCanvas(w_->canvas(), {10, 20}, {20, 20});
        edit::setClip(*d, 0, 0, "idle", true); edit::setClip(*d, 1, 1, "run", true);
        edit::setPivot(*d, 16, 30);
        const QString out = tmp_.filePath("game");
        gameexport::Options o; o.target = gameexport::Target::Godot; o.baseName = "hero";
        QString err; QVERIFY2(gameexport::exportForGame(d->data(), out, o, &err), qPrintable(err));
        QVERIFY(QFileInfo::exists(out + "/hero.tres") && QFileInfo::exists(out + "/hero.png"));
        // проект с клипами и точкой привязки переживает сохранение
        w_->saveToPath(tmp_.filePath("hero.nexus"));
        QVERIFY(w_->waitForBackgroundTasks());
        QVERIFY(w_->openPath(tmp_.filePath("hero.nexus")));
        QVERIFY(w_->waitForBackgroundTasks());
        QCOMPARE(w_->document()->frame(1).clip, QString("run"));
        QCOMPARE(w_->document()->data().effectivePivot(), QPointF(16, 30));
        w_->actionById("showpivot")->setChecked(true);
        w_->canvas()->setPivotVisible(true);
        QTest::qWait(20);
        QVERIFY(w_->grab().save("/tmp/nexus_game.png"));
    }
    void screenshot() {
        w_->canvas()->zoomFit();
        w_->actionById("grid")->setChecked(true);
        QTest::qWait(50);
        QVERIFY(w_->grab().save("/tmp/nexus_ui.png"));
        w_->actionById("grid")->setChecked(false);
    }
    void closeWithoutPromptWhenClean() {
        w_->saveToPath(tmp_.filePath("proj.nexus"));
        QVERIFY(w_->waitForBackgroundTasks());
        QVERIFY(w_->close());
    }
};
QTEST_MAIN(TstUi)
#include "tst_ui.moc"

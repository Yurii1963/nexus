#include "ui/main_window/MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QInputDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPointer>
#include <QProgressDialog>
#include <QSettings>
#include <QStatusBar>
#include <QStandardPaths>
#include <QToolBar>
#include <QUrl>
#include <QtConcurrent>

#include "core/commands/Commands.h"
#include "core/project_format/ProjectIO.h"
#include "modules/filters/Filters.h"
#include "ui/dialogs/Dialogs.h"
#include "ui/dialogs/GameDialogs.h"
#include "ui/dialogs/TextDialog.h"
#include "ui/dialogs/AiDialogs.h"
#include "modules/ai/AiAssist.h"
#include <QInputDialog>
#include "ui/panels/KeyframePanel.h"
#include "ui/dialogs/PaperImportDialog.h"
#include "ui/toolbars/IconFactory.h"

namespace nexus::ui {

namespace {
const QString kProjectFilter = QStringLiteral("Проекты NEXUS (*.nexus)");
QString imageFilter() { return QStringLiteral("Изображения (*.png *.jpg *.jpeg *.webp *.bmp)"); }
bool isImagePath(const QString& p) { return exporter::supportedImageSuffixes().contains(QFileInfo(p).suffix().toLower()); }
}  // namespace

MainWindow::MainWindow(const QString& recoveryDir) : recovery_(recoveryDir) {
    setWindowIcon(icon("app"));
    setAcceptDrops(true);
    setDockNestingEnabled(true);
    resize(1440, 900);

    canvas_ = new CanvasWidget(ctx_);
    setCentralWidget(canvas_);

    ctx_.askText = [this](TextSettings& t) {
        TextDialog dlg(t, this);
        if (dlg.exec() != QDialog::Accepted) return false;
        t = dlg.settings();
        return true;
    };
    buildActions();
    buildDocks();
    buildToolbars();
    buildMenus();
    buildStatusBar();

    // модули и инструменты
    registerBuiltinModules(modules_);
    modules_.scanPlugins(QDir(QCoreApplication::applicationDirPath()).filePath("plugins"));
    loadTools();

    connect(&ctx_, &EditorContext::selectionChanged, this, [this] { updateStatus(); });
    connect(&ctx_, &EditorContext::documentChanged, this, [this] { updateStatus(); });
    connect(&ctx_, &EditorContext::colorsChanged, this, [this] { /* цвет — часть состояния редактора */ });
    connect(canvas_, &CanvasWidget::cursorImagePos, this, [this](const QPointF& p, bool inside) {
        coordLabel_->setText(inside ? QStringLiteral("X: %1  Y: %2").arg(int(std::floor(p.x()))).arg(int(std::floor(p.y()))) : QStringLiteral("—"));
    });
    connect(canvas_, &CanvasWidget::viewChanged, this, [this] { updateStatus(); });
    connect(timeline_, &TimelinePanel::onionChanged, canvas_, &CanvasWidget::setOnionSkin);
    connect(&pb_, &Playback::stateChanged, this, [this](Playback::State s) {
        canvas_->setInputEnabled(s != Playback::State::Playing);
        if (auto* a = actions_.value("play")) a->setIcon(icon(s == Playback::State::Playing ? "pause" : "play"));
    });
    connect(&ctx_, &EditorContext::settingsChanged, this, [] {});

    defaultState_ = saveState();
    restoreSettings();

    autosaveTimer_.setInterval(60 * 1000);
    connect(&autosaveTimer_, &QTimer::timeout, this, [this] { autosave(); });
    autosaveTimer_.start();

    updateTitle();
    QTimer::singleShot(0, this, [this] { checkRecovery(); });
}

MainWindow::~MainWindow() {
    canvas_->setTool(nullptr);
    waitForBackgroundTasks(5000);
}

// ================================================================= actions
QAction* MainWindow::makeAction(const QString& id, const QString& text, const QString& iconName, const QKeySequence& sc,
                                const std::function<void()>& slot, bool checkable) {
    auto* a = new QAction(text, this);
    if (!iconName.isEmpty()) a->setIcon(icon(iconName));
    if (!sc.isEmpty()) a->setShortcut(sc);
    a->setCheckable(checkable);
    a->setToolTip(sc.isEmpty() ? text : QStringLiteral("%1 (%2)").arg(text, sc.toString(QKeySequence::NativeText)));
    if (checkable) connect(a, &QAction::toggled, this, [slot](bool) { slot(); });
    else connect(a, &QAction::triggered, this, [slot](bool) { slot(); });
    actions_.insert(id, a);
    addAction(a);  // шорткаты работают даже когда меню не показано
    return a;
}

void MainWindow::buildActions() {
    using K = QKeySequence;
    makeAction("new", "Новый…", "new", K::New, [this] { doNew(); });
    makeAction("open", "Открыть…", "open", K::Open, [this] { doOpen(); });
    makeAction("save", "Сохранить", "save", K::Save, [this] { doSave(); });
    makeAction("saveas", "Сохранить как…", "save", K("Ctrl+Shift+S"), [this] { doSaveAs(); });
    makeAction("importpaper", "Импорт рисунка с бумаги (фото → прозрачный слой)…", "paper", K("Ctrl+Shift+I"), [this] { doImportPaper(); });
    makeAction("aibg", "Убрать фон у слоя (алгоритм)…", "filter", QKeySequence(), [this] { doAiRemoveBg(); });
    makeAction("aiclean", "Почистить набросок: линии без фона и пятен…", "filter", QKeySequence(), [this] { doAiCleanLines(); });
    makeAction("aicolor", "Раскрасить контур цветами палитры…", "filter", QKeySequence(), [this] { doAiColorize(); });
    makeAction("aigen", "Сгенерировать картинку по описанию (онлайн)…", "film", K("Ctrl+Alt+G"), [this] { doAiGenerate(); });
    makeAction("import", "Импорт изображения как слой…", "import", K("Ctrl+I"), [this] { doImport(); });
    makeAction("exportimg", "Экспорт кадра (PNG, JPG, WEBP, BMP)…", "export", K("Ctrl+E"), [this] { doExportImage(); });
    makeAction("exportgif", "Экспорт GIF…", "export", K("Ctrl+Shift+E"), [this] { doExportGif(); });
    makeAction("exportseq", "Экспорт последовательности PNG…", "export", QKeySequence(), [this] { doExportPngSequence(); });
    makeAction("exportmp4", "Экспорт MP4 (нужен FFmpeg)…", "export", QKeySequence(), [this] { doExportMp4(); });
    makeAction("exportsheet", "Экспорт спрайт-листа…", "sheet", QKeySequence(), [this] { doExportSpriteSheet(); });
    makeAction("gameexport", "Экспорт для игры (Unity, Godot, JSON)…", "sheet", K("Ctrl+Alt+E"), [this] { doGameExport(); });
    makeAction("importsheet", "Импорт спрайт-листа (нарезать на кадры)…", "import", QKeySequence(), [this] { doImportSheet(); });
    makeAction("clips", "Клипы анимации (idle, run, attack…)…", "film", QKeySequence(), [this] { doClips(); });
    makeAction("pivot", "Точка привязки (pivot)…", "key", QKeySequence(), [this] { doPivot(); });
    makeAction("showpivot", "Показывать точку привязки", "", QKeySequence(), [this] { canvas_->setPivotVisible(actions_["showpivot"]->isChecked()); }, true);
    makeAction("flipx", "Отразить слой по горизонтали (все кадры)", "", QKeySequence(), [this] { doFlip(true, true); });
    makeAction("flipy", "Отразить слой по вертикали (все кадры)", "", QKeySequence(), [this] { doFlip(false, true); });
    makeAction("flipx1", "Отразить слой по горизонтали (текущий кадр)", "", QKeySequence(), [this] { doFlip(true, false); });
    makeAction("quit", "Выход", "", K("Ctrl+Q"), [this] { close(); });

    makeAction("clear", "Очистить слой / выделение", "trash", K::Delete, [this] { if (requireDocument()) edit::clearLayer(*doc_, ctx_.selection()); });
    makeAction("selectall", "Выделить всё", "selrect", K::SelectAll, [this] {
        if (!requireDocument()) return;
        QPainterPath p; p.addRect(doc_->rect()); ctx_.setSelection(p); });
    makeAction("deselect", "Снять выделение", "", K("Ctrl+D"), [this] { ctx_.clearSelection(); });
    makeAction("invsel", "Инвертировать выделение", "", K("Ctrl+Shift+I"), [this] { invertSelection(); });
    makeAction("swapcolors", "Поменять цвета местами", "rotate", K("X"), [this] { ctx_.swapColors(); });
    makeAction("sizeup", "Увеличить кисть", "", K("]"), [this] { options_->bumpSize(+1); });
    makeAction("sizedown", "Уменьшить кисть", "", K("["), [this] { options_->bumpSize(-1); });

    makeAction("zoomin", "Увеличить", "zoomin", K("Ctrl+="), [this] { canvas_->zoomIn(); });
    makeAction("zoomout", "Уменьшить", "zoomout", K("Ctrl+-"), [this] { canvas_->zoomOut(); });
    makeAction("zoomfit", "Вписать в окно", "fit", K("Ctrl+0"), [this] { canvas_->zoomFit(); });
    makeAction("zoom100", "Масштаб 100%", "", K("Ctrl+1"), [this] { canvas_->zoomActual(); });
    makeAction("rotl", "Повернуть холст влево (15°)", "rotate", K("Ctrl+Left"), [this] { canvas_->rotateBy(-15); });
    makeAction("rotr", "Повернуть холст вправо (15°)", "rotate", K("Ctrl+Right"), [this] { canvas_->rotateBy(15); });
    makeAction("rot0", "Сбросить поворот", "", K("Ctrl+Shift+0"), [this] { canvas_->resetRotation(); });
    makeAction("grid", "Сетка", "grid", K("Ctrl+G"), [this] { canvas_->setGridVisible(actions_["grid"]->isChecked()); }, true);
    makeAction("gridsize", "Шаг сетки…", "", QKeySequence(), [this] {
        bool ok = false;
        const int v = QInputDialog::getInt(this, "Шаг сетки", "Шаг сетки (px):", canvas_->gridStep(), 1, 2048, 1, &ok);
        if (ok) { canvas_->setGridStep(v); actions_["grid"]->setChecked(true); } });
    makeAction("pixelgrid", "Пиксельная сетка (при зуме ≥ 600%)", "grid", K("Ctrl+Shift+G"), [this] { canvas_->setPixelGridVisible(actions_["pixelgrid"]->isChecked()); }, true);
    makeAction("border", "Границы холста", "", QKeySequence(), [this] { canvas_->setBorderVisible(actions_["border"]->isChecked()); }, true);
    actions_["border"]->setChecked(true);
    makeAction("resetlayout", "Сбросить расположение панелей", "", QKeySequence(), [this] {
        restoreState(defaultState_);
        for (QDockWidget* d : findChildren<QDockWidget*>()) d->show(); });

    makeAction("newlayer", "Новый слой", "plus", K("Ctrl+Shift+N"), [this] { if (requireDocument()) edit::addLayer(*doc_); });
    makeAction("duplayer", "Дублировать слой", "copy", K("Ctrl+J"), [this] { if (requireDocument()) edit::duplicateLayer(*doc_, doc_->currentLayerId()); });
    makeAction("dellayer", "Удалить слой", "trash", QKeySequence(), [this] { if (requireDocument()) edit::removeLayer(*doc_, doc_->currentLayerId()); });
    makeAction("layerup", "Слой выше", "up", K("Ctrl+]"), [this] { if (requireDocument()) edit::moveLayer(*doc_, doc_->currentLayerId(), +1); });
    makeAction("layerdown", "Слой ниже", "down", K("Ctrl+["), [this] { if (requireDocument()) edit::moveLayer(*doc_, doc_->currentLayerId(), -1); });
    makeAction("renamelayer", "Переименовать слой…", "", K("F2"), [this] {
        if (!requireDocument()) return;
        LayerInfo li = *doc_->layerById(doc_->currentLayerId());
        bool ok = false;
        const QString n = QInputDialog::getText(this, "Переименовать слой", "Имя слоя:", QLineEdit::Normal, li.name, &ok).trimmed();
        if (ok && !n.isEmpty()) { li.name = n; edit::setLayerProps(*doc_, li, "Переименовать слой"); } });

    makeAction("play", "Воспроизведение / пауза", "play", K("Return"), [this] { if (doc_) pb_.togglePlay(); });
    makeAction("stop", "Остановить", "stop", QKeySequence(), [this] { pb_.stop(); });
    makeAction("nextframe", "Следующий кадр", "next", K("."), [this] { pb_.nextFrame(); });
    makeAction("prevframe", "Предыдущий кадр", "prev", K(","), [this] { pb_.previousFrame(); });
    makeAction("addframe", "Новый кадр", "frameadd", K("Ctrl+Return"), [this] { if (requireDocument()) timeline_->addFrame(); });
    makeAction("dupframe", "Дублировать кадр", "copy", K("Ctrl+Shift+D"), [this] { if (requireDocument()) timeline_->duplicateFrame(); });
    makeAction("delframe", "Удалить кадр", "trash", K("Ctrl+Shift+Delete"), [this] { if (requireDocument()) timeline_->deleteFrame(); });
    makeAction("frameleft", "Сдвинуть кадр влево", "left", QKeySequence(), [this] { if (requireDocument()) timeline_->moveFrame(-1); });
    makeAction("frameright", "Сдвинуть кадр вправо", "right", QKeySequence(), [this] { if (requireDocument()) timeline_->moveFrame(+1); });

    makeAction("palette", "Привести слой к палитре", "filter", QKeySequence(), [this] { applyPalette(); });
    makeAction("modules", "Модули и плагины…", "module", QKeySequence(), [this] {
        ModulesDialog dlg(modules_, QDir(QCoreApplication::applicationDirPath()).filePath("plugins"), this);
        dlg.exec();
        if (dlg.changed()) QMessageBox::information(this, "Модули", "Изменения вступят в силу после перезапуска программы."); });
    makeAction("about", "О программе", "", QKeySequence(), [this] { about(); });
}

void MainWindow::buildMenus() {
    auto* mb = menuBar();
    auto* file = mb->addMenu("&Файл");
    for (auto id : {"new", "open", "save", "saveas"}) file->addAction(actions_[id]);
    file->addSeparator();
    file->addAction(actions_["import"]);
    file->addAction(actions_["importpaper"]);
    file->addAction(actions_["importsheet"]);
    auto* exp = file->addMenu(icon("export"), "Экспорт");
    for (auto id : {"exportimg", "exportgif", "exportseq", "exportmp4", "exportsheet", "gameexport"}) exp->addAction(actions_[id]);
    connect(exp, &QMenu::aboutToShow, this, [this] {
        const bool ff = !exporter::findFfmpeg().isEmpty();
        actions_["exportmp4"]->setEnabled(ff);
        actions_["exportmp4"]->setToolTip(ff ? "Экспорт MP4" : "FFmpeg не найден: положите ffmpeg.exe рядом с программой или добавьте в PATH"); });
    file->addSeparator();
    file->addAction(actions_["quit"]);

    auto* ed = mb->addMenu("&Правка");
    auto* undo = undoGroup_.createUndoAction(this, "Отменить ");
    auto* redo = undoGroup_.createRedoAction(this, "Повторить ");
    undo->setIcon(icon("undo")); redo->setIcon(icon("redo"));
    undo->setShortcut(QKeySequence::Undo); redo->setShortcut(QKeySequence::Redo);
    actions_.insert("undo", undo); actions_.insert("redo", redo);
    addAction(undo); addAction(redo);
    ed->addAction(undo); ed->addAction(redo);
    ed->addSeparator();
    for (auto id : {"clear", "selectall", "deselect", "invsel"}) ed->addAction(actions_[id]);
    ed->addSeparator();
    ed->addAction(actions_["swapcolors"]);

    auto* view = mb->addMenu("&Вид");
    for (auto id : {"zoomin", "zoomout", "zoomfit", "zoom100"}) view->addAction(actions_[id]);
    view->addSeparator();
    for (auto id : {"rotl", "rotr", "rot0"}) view->addAction(actions_[id]);
    view->addSeparator();
    for (auto id : {"grid", "gridsize", "pixelgrid", "border", "showpivot"}) view->addAction(actions_[id]);
    view->addSeparator();
    auto* panels = view->addMenu("Панели");
    for (QDockWidget* d : findChildren<QDockWidget*>()) panels->addAction(d->toggleViewAction());
    view->addAction(actions_["resetlayout"]);

    auto* layer = mb->addMenu("&Слой");
    for (auto id : {"newlayer", "duplayer", "dellayer", "renamelayer", "layerup", "layerdown"}) layer->addAction(actions_[id]);
    layer->addSeparator();
    for (auto id : {"flipx", "flipy", "flipx1"}) layer->addAction(actions_[id]);

    auto* flt = mb->addMenu("Ф&ильтры");
    int idx = 0;
    for (const auto& f : filters::allFilters()) {
        auto* a = flt->addAction(icon("filter"), f.name + (f.param1.isEmpty() ? QString() : QStringLiteral("…")));
        const int k = idx++;
        connect(a, &QAction::triggered, this, [this, k] { applyFilter(k); });
        if (f.kind == filters::Kind::Saturation || f.kind == filters::Kind::Sharpen) flt->addSeparator();
    }

    auto* anim = mb->addMenu("&Анимация");
    for (auto id : {"play", "stop", "prevframe", "nextframe"}) anim->addAction(actions_[id]);
    anim->addSeparator();
    for (auto id : {"addframe", "dupframe", "delframe", "frameleft", "frameright"}) anim->addAction(actions_[id]);
    anim->addSeparator();
    for (auto id : {"clips", "pivot", "importsheet", "gameexport"}) anim->addAction(actions_[id]);

    auto* aim = mb->addMenu("&ИИ-помощь");
    for (auto id : {"aibg", "aiclean", "aicolor"}) aim->addAction(actions_[id]);
    aim->addSeparator();
    aim->addAction(actions_["aigen"]);

    auto* pix = mb->addMenu("&Пиксель-арт");
    pix->addAction(actions_["pixelgrid"]);
    pix->addAction(actions_["palette"]);
    pix->addAction(actions_["exportsheet"]);

    auto* set = mb->addMenu("&Настройки");
    set->addAction(actions_["modules"]);
    auto* help = mb->addMenu("&Справка");
    help->addAction(actions_["about"]);
}

void MainWindow::buildToolbars() {
    auto* main = addToolBar("Главная");
    main->setObjectName("toolbar_main");
    main->setIconSize(QSize(20, 20));
    for (auto id : {"new", "open", "save", "importpaper"}) main->addAction(actions_[id]);
    main->addSeparator();
    main->addAction(actions_["undo"]);
    main->addAction(actions_["redo"]);
    main->addSeparator();
    for (auto id : {"zoomin", "zoomout", "zoomfit", "rotl", "grid"}) main->addAction(actions_[id]);
    main->addSeparator();
    for (auto id : {"exportimg", "exportgif"}) main->addAction(actions_[id]);

    toolBar_ = new QToolBar("Инструменты");
    toolBar_->setObjectName("toolbar_tools");
    toolBar_->setIconSize(QSize(24, 24));
    toolBar_->setOrientation(Qt::Vertical);
    addToolBar(Qt::LeftToolBarArea, toolBar_);
}

void MainWindow::buildDocks() {
    auto addDock = [this](const QString& title, const QString& name, QWidget* w, Qt::DockWidgetArea area) {
        auto* d = new QDockWidget(title, this);
        d->setObjectName(name);
        d->setWidget(w);
        addDockWidget(area, d);
        return d;
    };
    options_ = new ToolOptionsPanel(ctx_);
    colors_ = new ColorPanel(ctx_);
    layers_ = new LayersPanel(ctx_);
    preview_ = new PreviewPanel(ctx_);
    timeline_ = new TimelinePanel(ctx_, pb_);

    auto* dOpt = addDock("Свойства инструмента", "dock_options", options_, Qt::RightDockWidgetArea);
    auto* dCol = addDock("Цвет и палитра", "dock_colors", colors_, Qt::RightDockWidgetArea);
    auto* dLay = addDock("Слои", "dock_layers", layers_, Qt::RightDockWidgetArea);
    auto* dPre = addDock("Просмотр", "dock_preview", preview_, Qt::RightDockWidgetArea);
    keyframes_ = new KeyframePanel(ctx_);
    auto* dKey = addDock("Ключи анимации", "dock_keys", keyframes_, Qt::RightDockWidgetArea);
    auto* dTim = addDock("Timeline", "dock_timeline", timeline_, Qt::BottomDockWidgetArea);
    Q_UNUSED(dOpt); Q_UNUSED(dTim);
    splitDockWidget(dOpt, dCol, Qt::Vertical);
    splitDockWidget(dCol, dLay, Qt::Vertical);
    tabifyDockWidget(dCol, dPre);
    tabifyDockWidget(dPre, dKey);
    dCol->raise();
    resizeDocks({dOpt, dCol, dLay}, {170, 220, 400}, Qt::Vertical);
    resizeDocks({dOpt}, {300}, Qt::Horizontal);
}

void MainWindow::buildStatusBar() {
    coordLabel_ = new QLabel("—");  coordLabel_->setMinimumWidth(110);
    zoomLabel_ = new QLabel;        zoomLabel_->setMinimumWidth(120);
    docLabel_ = new QLabel;
    selLabel_ = new QLabel;
    statusBar()->addPermanentWidget(selLabel_);
    statusBar()->addPermanentWidget(docLabel_);
    statusBar()->addPermanentWidget(zoomLabel_);
    statusBar()->addPermanentWidget(coordLabel_);
    statusBar()->showMessage("Готово", 3000);
}

void MainWindow::updateStatus() {
    const auto& v = canvas_->view();
    zoomLabel_->setText(QStringLiteral("Масштаб %1%%2").arg(int(std::lround(v.zoom() * 100))).arg(v.rotation() != 0 ? QStringLiteral("  ∠%1°").arg(int(std::lround(v.rotation()))) : QString()));
    docLabel_->setText(doc_ ? QStringLiteral("%1 × %2 px  ·  %3 кадр.  ·  %4 fps").arg(doc_->width()).arg(doc_->height()).arg(doc_->frameCount()).arg(doc_->fps()) : QString());
    if (ctx_.hasSelection()) {
        const QRect r = ctx_.selection().boundingRect().toAlignedRect();
        selLabel_->setText(QStringLiteral("Выделение %1 × %2").arg(r.width()).arg(r.height()));
    } else selLabel_->clear();
}

// ================================================================= tools
void MainWindow::loadTools() {
    toolGroup_ = new QActionGroup(this);
    toolGroup_->setExclusive(true);
    for (const auto& m : modules_.modules()) {
        if (!modules_.isEnabled(m->id())) continue;
        const auto descs = m->tools();
        if (descs.isEmpty()) continue;
        if (!toolBar_->actions().isEmpty()) toolBar_->addSeparator();
        for (const ToolDescriptor& d : descs) {
            std::unique_ptr<Tool> t = d.factory(ctx_);
            Tool* raw = t.get();
            connect(raw, &Tool::message, this, [this](const QString& s) { statusBar()->showMessage(s, 4000); });
            auto* a = new QAction(d.name, this);
            const QIcon ic = icon(d.iconName);
            if (!ic.isNull()) a->setIcon(ic);
            a->setCheckable(true);
            a->setShortcut(d.shortcut);
            a->setToolTip(d.shortcut.isEmpty() ? d.name : QStringLiteral("%1 (%2)").arg(d.name, d.shortcut.toString()));
            toolGroup_->addAction(a);
            toolBar_->addAction(a);
            addAction(a);
            connect(a, &QAction::triggered, this, [this, raw] { setActiveTool(raw); });
            toolActions_.insert(d.id, a);
            toolsById_.insert(d.id, raw);
            tools_.push_back(std::move(t));
        }
    }
    selectTool(toolsById_.contains("brush") ? "brush" : (tools_.empty() ? QString() : tools_.front()->id()));
}

Tool* MainWindow::toolById(const QString& id) const { return toolsById_.value(id, nullptr); }

void MainWindow::selectTool(const QString& id) {
    if (QAction* a = toolActions_.value(id)) { a->setChecked(true); setActiveTool(toolsById_.value(id)); }
}

void MainWindow::setActiveTool(Tool* t) {
    canvas_->setTool(t);
    options_->setTool(t);
    if (t) statusBar()->showMessage(t->name(), 2000);
}

// ================================================================= document
bool MainWindow::requireDocument() {
    if (doc_) return true;
    statusBar()->showMessage("Сначала создайте или откройте документ (Ctrl+N / Ctrl+O)", 4000);
    return false;
}

bool MainWindow::isModified() const { return doc_ && (!doc_->undoStack()->isClean() || forceDirty_); }

QString MainWindow::baseName() const { return path_.isEmpty() ? QStringLiteral("Без имени") : QFileInfo(path_).completeBaseName(); }

void MainWindow::updateTitle() {
    setWindowTitle(doc_ ? QStringLiteral("%1[*] — NEXUS Studio").arg(baseName()) : QStringLiteral("NEXUS Studio"));
    setWindowModified(isModified());
}

void MainWindow::setDocument(std::unique_ptr<Document> d, const QString& path, bool dirty) {
    pb_.stop();
    if (canvas_->tool()) canvas_->tool()->cancel();
    if (doc_) undoGroup_.removeStack(doc_->undoStack());
    pb_.setDocument(nullptr);
    std::unique_ptr<Document> old = std::move(doc_);
    doc_ = std::move(d);
    path_ = path;
    forceDirty_ = dirty;
    if (doc_) {
        undoGroup_.addStack(doc_->undoStack());
        undoGroup_.setActiveStack(doc_->undoStack());
        doc_->undoStack()->setClean();
        connect(doc_->undoStack(), &QUndoStack::cleanChanged, this, [this] { updateTitle(); });
        connect(doc_->undoStack(), &QUndoStack::indexChanged, this, [this] { updateTitle(); });
        connect(doc_.get(), &Document::framesChanged, this, [this] { updateStatus(); });
        connect(doc_.get(), &Document::fpsChanged, this, [this] { updateStatus(); });
    }
    ctx_.setDocument(doc_.get());   // панели и холст переключаются на новый документ
    pb_.setDocument(doc_.get());
    old.reset();
    lastAutosaveIndex_ = -1;
    updateTitle();
    updateStatus();
    canvas_->zoomFit();
}

void MainWindow::newDocument(int w, int h, int fps, bool white, bool characterLayers) {
    auto d = std::make_unique<Document>(w, h);
    d->setFps(fps);
    if (characterLayers) {
        // заготовка персонажа: база снизу, контур сверху; текущий слой — база
        const int base = d->currentLayerId();
        d->setLayerInfo([&] { LayerInfo l = *d->layerById(base); l.name = QStringLiteral("Тело"); return l; }());
        int idx = 1;
        for (const char* nm : {"Тень", "Одежда", "Контур"}) {
            LayerInfo l; l.id = d->allocateLayerId(); l.name = QString::fromUtf8(nm);
            if (idx == 1) l.blend = BlendMode::Multiply;
            d->insertLayer(idx++, l);
        }
        d->setCurrentLayerId(base);
    }
    if (white) d->celRef(0, d->currentLayerId()).fill(Qt::white);
    setDocument(std::move(d), QString(), false);
}

bool MainWindow::maybeSave() {
    if (!isModified()) return true;
    const auto r = QMessageBox::question(this, "Несохранённые изменения",
                                         QStringLiteral("Сохранить изменения в «%1»?").arg(baseName()),
                                         QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Save) return doSave() && !isModified();
    return true;
}

void MainWindow::doNew() {
    if (!maybeSave()) return;
    NewDocumentDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;
    newDocument(dlg.docWidth(), dlg.docHeight(), dlg.fps(), dlg.whiteBackground(), dlg.characterLayers());
}

void MainWindow::doOpen() {
    if (!maybeSave()) return;
    const QString p = QFileDialog::getOpenFileName(this, "Открыть", lastDir_, kProjectFilter + ";;" + imageFilter() + ";;Все файлы (*)");
    if (!p.isEmpty()) openPath(p);
}

bool MainWindow::openPath(const QString& path) {
    lastDir_ = QFileInfo(path).absolutePath();
    if (isImagePath(path)) {
        QString err;
        const QImage img = exporter::importImage(path, &err);
        if (img.isNull()) { QMessageBox::critical(this, "Открыть изображение", err); return false; }
        auto d = std::make_unique<Document>(qMin(img.width(), Document::kMaxSide), qMin(img.height(), Document::kMaxSide));
        d->celRef(0, d->currentLayerId()) = img.copy(0, 0, d->width(), d->height());
        setDocument(std::move(d), QString(), true);
        statusBar()->showMessage("Изображение открыто как новый документ — сохраните его как проект .nexus", 6000);
        return true;
    }
    auto holder = std::make_shared<std::unique_ptr<Document>>();
    auto report = std::make_shared<project::LoadReport>();
    runTask(QStringLiteral("Открытие проекта…"),
            [path, holder, report](const exporter::Progress&, QString* err) {
                *holder = project::load(path, report.get(), err);
                return bool(*holder);
            },
            [this, path, holder, report] {
                // Документ создан в рабочем потоке — переносим владение в GUI-поток
                std::unique_ptr<Document> d = std::move(*holder);
                d->moveToThread(thread());
                setDocument(std::move(d), path, report->recovered);
                if (report->recovered) {
                    QMessageBox::warning(this, "Проект открыт частично",
                                         "Часть данных проекта повреждена и заменена пустыми слоями:\n\n• " + report->warnings.join("\n• ") +
                                             "\n\nСохраните проект под новым именем, чтобы не потерять уцелевшее.");
                }
                statusBar()->showMessage("Проект открыт", 3000);
            });
    return true;
}

bool MainWindow::doSave() {
    if (!requireDocument()) return false;
    if (path_.isEmpty()) return doSaveAs();
    saveToPath(path_);
    return waitForBackgroundTasks() ;
}

bool MainWindow::doSaveAs() {
    if (!requireDocument()) return false;
    QString p = QFileDialog::getSaveFileName(this, "Сохранить проект", QDir(lastDir_.isEmpty() ? QDir::homePath() : lastDir_).filePath(baseName() + ".nexus"), kProjectFilter);
    if (p.isEmpty()) return false;
    if (QFileInfo(p).suffix().toLower() != "nexus") p += ".nexus";
    saveToPath(p);
    return waitForBackgroundTasks();
}

void MainWindow::saveToPath(const QString& path) {
    if (!doc_) return;
    lastDir_ = QFileInfo(path).absolutePath();
    const DocData snap = doc_->snapshot();
    runTask(QStringLiteral("Сохранение проекта…"),
            [snap, path](const exporter::Progress&, QString* err) { return project::save(path, snap, err); },
            [this, path] {
                path_ = path;
                forceDirty_ = false;
                if (doc_) doc_->undoStack()->setClean();
                recovery_.discard();
                updateTitle();
                statusBar()->showMessage("Сохранено: " + QDir::toNativeSeparators(path), 4000);
            });
}

void MainWindow::doImport() {
    if (!requireDocument()) return;
    const QString p = QFileDialog::getOpenFileName(this, "Импорт изображения", lastDir_, imageFilter());
    if (p.isEmpty()) return;
    QString err;
    const QImage img = exporter::importImage(p, &err);
    if (img.isNull()) { QMessageBox::critical(this, "Импорт", err); return; }
    edit::addLayerWithImage(*doc_, QFileInfo(p).completeBaseName(), img);
    lastDir_ = QFileInfo(p).absolutePath();
    statusBar()->showMessage("Изображение добавлено новым слоем. Двигайте его инструментами «Перемещение» и «Трансформация».", 6000);
}

void MainWindow::doImportPaper() {
    if (!requireDocument()) return;
    const QString p = QFileDialog::getOpenFileName(this, "Фото или скан рисунка на бумаге", lastDir_, imageFilter());
    if (p.isEmpty()) return;
    QString err;
    const QImage photo = exporter::importImage(p, &err);
    if (photo.isNull()) { QMessageBox::critical(this, "Импорт с бумаги", err); return; }
    lastDir_ = QFileInfo(p).absolutePath();
    PaperImportDialog dlg(photo, doc_->size(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    importPaperPhoto(photo, dlg.options(), dlg.straighten(), dlg.quad(), dlg.fitToCanvas());
}

void MainWindow::importPaperPhoto(const QImage& photo, const paper::Options& optIn, bool straighten, const QPolygonF& quad, bool fit) {
    if (!requireDocument()) return;
    auto result = std::make_shared<QImage>();
    const QSize docSize = doc_->size();
    const QString name = "Рисунок с бумаги";
    paper::Options opt = optIn;
    opt.maxSize = std::clamp(std::max(docSize.width(), docSize.height()) * 2, 1024, 4096);
    runTask("Обработка рисунка…", [=](const exporter::Progress&, QString* err) {
        QImage src = straighten ? paper::correctPerspective(photo, quad) : photo;
        QImage out = paper::extract(src, opt);
        if (out.isNull()) { if (err) *err = "Не удалось обработать изображение"; return false; }
        if (fit) out = out.scaled(docSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        *result = out;
        return true; },
        [this, result, name] {
            edit::addLayerWithImage(*doc_, name, *result);
            statusBar()->showMessage("Рисунок добавлен новым слоем с прозрачным фоном. Двигайте его инструментами «Перемещение» и «Трансформация».", 7000); });
}

// ---------------------------------------------------------------- помощь с рисунком (алгоритмы) и генерация
bool MainWindow::currentCelForAi(QImage* out) {
    if (!requireDocument()) return false;
    const LayerInfo* L = doc_->layerById(doc_->currentLayerId());
    if (!L || L->isGroup) { statusBar()->showMessage("Выберите обычный слой с рисунком", 5000); return false; }
    *out = doc_->cel(doc_->currentFrame(), doc_->currentLayerId());
    if (out->isNull()) { statusBar()->showMessage("На этом слое в текущем кадре пусто", 5000); return false; }
    return true;
}

void MainWindow::doAiRemoveBg() {
    QImage src;
    if (!currentCelForAi(&src)) return;
    bool ok = false;
    const int tol = QInputDialog::getInt(this, "Убрать фон", "Допуск по цвету фона (0–100).\nЦвет фона берётся по краям картинки; больше — удаляется больше похожих оттенков.", 25, 0, 100, 1, &ok);
    if (!ok) return;
    const QImage r = ai::removeBackground(src, tol, 1);
    edit::addLayerWithImage(*doc_, doc_->layerById(doc_->currentLayerId()) ? doc_->layerById(doc_->currentLayerId())->name + " (без фона)" : "Без фона", r);
    statusBar()->showMessage("Готово: результат — новый слой, исходный не тронут. Это алгоритм, не нейросеть: однотонный фон работает хорошо, сложный — нет.", 9000);
}

void MainWindow::doAiCleanLines() {
    QImage src;
    if (!currentCelForAi(&src)) return;
    const QImage r = ai::cleanLineArt(src, ctx_.foreground(), -1, 6);
    edit::addLayerWithImage(*doc_, "Чистые линии", r);
    statusBar()->showMessage("Готово: линии цветом переднего плана на новом слое. Это алгоритм, не нейросеть.", 8000);
}

void MainWindow::doAiColorize() {
    QImage src;
    if (!currentCelForAi(&src)) return;
    const auto pal = colors_->palette();
    const QImage r = ai::colorizeLineArt(src, pal, 3);
    const int id = edit::addLayerWithImage(*doc_, "Заливка", r);
    edit::moveLayer(*doc_, id, -1);   // под слой с линиями
    statusBar()->showMessage("Закрытые области залиты цветами палитры по кругу (крупные первыми) — слой «Заливка» под контуром. Это алгоритм, а не умная раскраска: цвета не «угадываются».", 10000);
}

void MainWindow::doAiGenerate() {
    if (!requireDocument()) return;
    pb_.pause();
    ui::AiGenerateDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted || dlg.result().isNull()) return;
    edit::addLayerWithImage(*doc_, "Сгенерировано", dlg.result());
    statusBar()->showMessage("Картинка добавлена новым слоем. Проверьте права на использование — они зависят от сервиса.", 8000);
}

// ---------------------------------------------------------------- export
void MainWindow::doExportImage() {
    if (!requireDocument()) return;
    QString selected;
    QString p = QFileDialog::getSaveFileName(this, "Экспорт кадра", QDir(lastDir_.isEmpty() ? QDir::homePath() : lastDir_).filePath(baseName() + ".png"),
                                             "PNG (*.png);;JPEG (*.jpg *.jpeg);;WEBP (*.webp);;BMP (*.bmp)", &selected);
    if (p.isEmpty()) return;
    if (!exporter::supportedImageSuffixes().contains(QFileInfo(p).suffix().toLower())) p += ".png";
    lastDir_ = QFileInfo(p).absolutePath();
    const DocData snap = doc_->snapshot();
    const int frame = doc_->currentFrame();
    runTask("Экспорт изображения…", [snap, frame, p](const exporter::Progress&, QString* err) { return exporter::exportImage(snap, frame, p, Qt::white, err); },
            [this, p] { statusBar()->showMessage("Экспортировано: " + QDir::toNativeSeparators(p), 4000); });
}

void MainWindow::doExportGif() {
    if (!requireDocument()) return;
    GifOptionsDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString p = QFileDialog::getSaveFileName(this, "Экспорт GIF", QDir(lastDir_.isEmpty() ? QDir::homePath() : lastDir_).filePath(baseName() + ".gif"), "GIF (*.gif)");
    if (p.isEmpty()) return;
    if (QFileInfo(p).suffix().toLower() != "gif") p += ".gif";
    lastDir_ = QFileInfo(p).absolutePath();
    const DocData snap = doc_->snapshot();
    const auto opt = dlg.options();
    runTask("Экспорт GIF…", [snap, p, opt](const exporter::Progress& pr, QString* err) { return exporter::exportGif(snap, p, opt, pr, err); },
            [this, p] { statusBar()->showMessage("GIF сохранён: " + QDir::toNativeSeparators(p), 5000); });
}

void MainWindow::doExportPngSequence() {
    if (!requireDocument()) return;
    const QString dir = QFileDialog::getExistingDirectory(this, "Папка для PNG-последовательности", lastDir_);
    if (dir.isEmpty()) return;
    lastDir_ = dir;
    const DocData snap = doc_->snapshot();
    const QString base = baseName();
    runTask("Экспорт PNG-последовательности…", [snap, dir, base](const exporter::Progress& pr, QString* err) { return exporter::exportPngSequence(snap, dir, base, pr, err); },
            [this, dir] { statusBar()->showMessage("Кадры сохранены в " + QDir::toNativeSeparators(dir), 5000); });
}

void MainWindow::doExportMp4() {
    if (!requireDocument()) return;
    if (exporter::findFfmpeg().isEmpty()) {
        QMessageBox::information(this, "Экспорт MP4", "FFmpeg не найден.\nПоложите ffmpeg.exe в папку с программой (или в подпапку ffmpeg) либо добавьте его в PATH.");
        return;
    }
    QString p = QFileDialog::getSaveFileName(this, "Экспорт MP4", QDir(lastDir_.isEmpty() ? QDir::homePath() : lastDir_).filePath(baseName() + ".mp4"), "MP4 (*.mp4)");
    if (p.isEmpty()) return;
    if (QFileInfo(p).suffix().toLower() != "mp4") p += ".mp4";
    lastDir_ = QFileInfo(p).absolutePath();
    const DocData snap = doc_->snapshot();
    runTask("Экспорт MP4…", [snap, p](const exporter::Progress& pr, QString* err) { return exporter::exportMp4(snap, p, Qt::white, pr, err); },
            [this, p] { statusBar()->showMessage("MP4 сохранён: " + QDir::toNativeSeparators(p), 5000); });
}

void MainWindow::doExportSpriteSheet() {
    if (!requireDocument()) return;
    SpriteSheetDialog dlg(doc_->frameCount(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString p = QFileDialog::getSaveFileName(this, "Спрайт-лист", QDir(lastDir_.isEmpty() ? QDir::homePath() : lastDir_).filePath(baseName() + "_sheet.png"), "PNG (*.png)");
    if (p.isEmpty()) return;
    if (QFileInfo(p).suffix().toLower() != "png") p += ".png";
    lastDir_ = QFileInfo(p).absolutePath();
    const DocData snap = doc_->snapshot();
    const int cols = dlg.columns(), pad = dlg.padding();
    runTask("Создание спрайт-листа…", [snap, p, cols, pad](const exporter::Progress&, QString* err) { return exporter::exportSpriteSheet(snap, p, cols, pad, err); },
            [this, p] { statusBar()->showMessage("Спрайт-лист и .json сохранены: " + QDir::toNativeSeparators(p), 5000); });
}

void MainWindow::doGameExport() {
    if (!requireDocument()) return;
    pb_.pause();
    GameExportDialog dlg(doc_->data(), baseName(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    const QString dir = QFileDialog::getExistingDirectory(this, "Папка для файлов игры", lastDir_.isEmpty() ? QDir::homePath() : lastDir_);
    if (dir.isEmpty()) return;
    lastDir_ = dir;
    const DocData snap = doc_->snapshot();
    const auto opt = dlg.options();
    auto files = std::make_shared<QStringList>();
    runTask("Экспорт для игры…", [snap, dir, opt, files](const exporter::Progress&, QString* err) { return gameexport::exportForGame(snap, dir, opt, err, files.get()); },
            [this, dir, files] {
                QStringList names; for (const QString& f : *files) names << QFileInfo(f).fileName();
                statusBar()->showMessage("Готово: " + names.join(", ") + " → " + QDir::toNativeSeparators(dir), 9000); });
}

void MainWindow::doImportSheet() {
    if (!requireDocument()) return;
    const QString p = QFileDialog::getOpenFileName(this, "Спрайт-лист (картинка с кадрами в сетке)", lastDir_, imageFilter());
    if (p.isEmpty()) return;
    QString err;
    const QImage img = exporter::importImage(p, &err);
    if (img.isNull()) { QMessageBox::critical(this, "Импорт спрайт-листа", err); return; }
    lastDir_ = QFileInfo(p).absolutePath();
    SliceDialog dlg(img, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const int n = edit::importSpriteSheet(*doc_, img, dlg.columns(), dlg.rows());
    statusBar()->showMessage(n ? QStringLiteral("Добавлено кадров: %1 (кадры вставлены по центру холста текущего слоя)").arg(n) : QStringLiteral("Нарезка не удалась"), 7000);
}

void MainWindow::doClips() {
    if (!requireDocument()) return;
    ClipsDialog dlg(doc_.get(), this);
    dlg.exec();
}

void MainWindow::doPivot() {
    if (!requireDocument()) return;
    PivotDialog dlg(doc_->data(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    if (dlg.isDefault()) edit::setPivot(*doc_, -1, -1); else edit::setPivot(*doc_, dlg.pivot().x(), dlg.pivot().y());
    actions_["showpivot"]->setChecked(true);
    canvas_->setPivotVisible(true);
}

void MainWindow::doFlip(bool horizontal, bool allFrames) {
    if (!requireDocument()) return;
    if (!edit::flipLayer(*doc_, doc_->currentLayerId(), horizontal, allFrames))
        statusBar()->showMessage("Нечего отражать: слой пустой, заблокирован или это группа", 4000);
}

// ---------------------------------------------------------------- edit helpers
void MainWindow::applyFilter(int idx) {
    if (!requireDocument()) return;
    const LayerInfo* L = doc_->layerById(doc_->currentLayerId());
    if (!L || L->locked) { statusBar()->showMessage("Слой заблокирован", 4000); return; }
    if (!L->visible) { statusBar()->showMessage("Слой скрыт — включите видимость", 4000); return; }
    const auto& fi = filters::allFilters().at(idx);
    if (fi.param1.isEmpty()) { filters::applyToCurrentLayer(*doc_, ctx_.selection(), fi.kind, {}); return; }
    pb_.pause();
    FilterDialog dlg(ctx_, fi.kind, this);
    dlg.exec();
}

void MainWindow::applyPalette() {
    if (!requireDocument()) return;
    if (!filters::applyPaletteToCurrentLayer(*doc_, ctx_.selection(), colors_->palette()))
        statusBar()->showMessage("Не удалось применить палитру (слой заблокирован или палитра пуста)", 4000);
}

void MainWindow::invertSelection() {
    if (!requireDocument()) return;
    QPainterPath all; all.addRect(doc_->rect());
    ctx_.setSelection(ctx_.hasSelection() ? all.subtracted(ctx_.selection()) : all);
}

void MainWindow::about() {
    QMessageBox::about(this, "О программе NEXUS Studio",
        QStringLiteral("<h3>NEXUS Studio %1</h3>"
                       "<p>Модульный растровый редактор с покадровой анимацией.</p>"
                       "<p><b>Реализовано:</b> кисть, карандаш, ластик, заливка, градиент, пипетка, линия/прямоугольник/эллипс, "
                       "прямоугольное и свободное выделение, перемещение и трансформация, слои (прозрачность, режимы наложения, блокировка), группы слоёв, маски слоёв, растровый текст, "
                       "импорт рисунка с бумаги, анимация слоёв ключами (смещение, масштаб, поворот, прозрачность), "
                       "покадровая анимация с Onion Skin, экспорт GIF / PNG-последовательность / MP4, спрайт-лист, фильтры, формат .nexus "
                       "с проверкой целостности, автосохранение и восстановление.</p>"
                       "<p><b>Пока не реализовано:</b> корректирующие слои (фильтры применяются к пикселям слоя), дублирование групп. «ИИ-помощь» офлайн — алгоритмы, не нейросеть; генерация по описанию — внешний онлайн-сервис с вашим ключом.</p>"
                       "<p>Qt %2</p>").arg(QStringLiteral(NEXUS_VERSION), QString::fromLatin1(qVersion())));
}

// ================================================================= background tasks
void MainWindow::runTask(const QString& title, Work work, std::function<void()> onSuccess) {
    if (busy_) { statusBar()->showMessage("Дождитесь завершения текущей операции", 3000); return; }
    busy_ = true;
    ++pendingTasks_;
    struct Result { bool ok = false; QString err; bool cancelled = false; };
    auto* dlg = new QProgressDialog(title, "Отмена", 0, 0, this);
    dlg->setWindowTitle("NEXUS Studio");
    dlg->setWindowModality(Qt::ApplicationModal);
    dlg->setMinimumDuration(300);
    dlg->setAutoClose(false);
    dlg->setAutoReset(false);
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    connect(dlg, &QProgressDialog::canceled, this, [cancel] { cancel->store(true); });
    QPointer<QProgressDialog> pd(dlg);

    auto* watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher, pd, cancel, onSuccess = std::move(onSuccess)] {
        const Result r = watcher->result();
        watcher->deleteLater();
        if (pd) { pd->disconnect(); pd->close(); pd->deleteLater(); }   // close() испускает canceled() — отключаем заранее
        busy_ = false;
        --pendingTasks_;
        if (r.cancelled) { statusBar()->showMessage("Операция отменена", 3000); return; }
        if (!r.ok) { QMessageBox::critical(this, "Ошибка", r.err.isEmpty() ? QStringLiteral("Операция не выполнена.") : r.err); return; }
        if (onSuccess) onSuccess();
    });
    watcher->setFuture(QtConcurrent::run([work = std::move(work), cancel, pd]() -> Result {
        Result r;
        exporter::Progress prog = [cancel, pd](int done, int total) {
            if (cancel->load()) return false;
            QMetaObject::invokeMethod(qApp, [pd, done, total] { if (pd) { pd->setMaximum(total); pd->setValue(done); } }, Qt::QueuedConnection);
            return true;
        };
        r.ok = work(prog, &r.err);
        r.cancelled = !r.ok && cancel->load();
        return r;
    }));
}

bool MainWindow::waitForBackgroundTasks(int timeoutMs) {
    QElapsedTimer t;
    t.start();
    while (pendingTasks_ > 0 && t.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(2);
    }
    return pendingTasks_ == 0;
}

// ================================================================= autosave / recovery
void MainWindow::autosave() {
    if (!doc_ || !isModified() || autosaving_.load()) return;
    const int idx = doc_->undoStack()->index();
    if (idx == lastAutosaveIndex_ && !forceDirty_) return;
    lastAutosaveIndex_ = idx;
    autosaving_ = true;
    const DocData snap = doc_->snapshot();
    const QString orig = path_;
    QtConcurrent::run([this, snap, orig] {
        QString err;
        if (!recovery_.write(snap, orig, &err)) qWarning("Автосохранение не удалось: %s", qPrintable(err));
        autosaving_ = false;
    });
}

void MainWindow::checkRecovery() {
    if (!recovery_.begin()) return;
    const QString orig = recovery_.originalPathOfRecovery();
    const auto r = QMessageBox::question(this, "Восстановление",
                                         "Прошлый сеанс завершился аварийно, найдена автосохранённая копия работы" +
                                             (orig.isEmpty() ? QString() : QStringLiteral(" («%1»)").arg(QFileInfo(orig).fileName())) + ".\nВосстановить её?",
                                         QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (r == QMessageBox::Yes) {
        project::LoadReport rep;
        QString err;
        auto d = project::load(recovery_.autosavePath(), &rep, &err);
        if (!d) { QMessageBox::critical(this, "Восстановление", "Не удалось прочитать копию: " + err); recovery_.discard(); return; }
        setDocument(std::move(d), orig, true);
        statusBar()->showMessage("Работа восстановлена. Сохраните проект.", 8000);
    } else recovery_.discard();
}

// ================================================================= settings / events
void MainWindow::saveSettings() {
    QSettings s;
    s.setValue("window/geometry", saveGeometry());
    s.setValue("window/state", saveState());
    s.setValue("window/lastDir", lastDir_);
}

void MainWindow::restoreSettings() {
    QSettings s;
    restoreGeometry(s.value("window/geometry").toByteArray());
    restoreState(s.value("window/state").toByteArray());
    lastDir_ = s.value("window/lastDir", QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
}

void MainWindow::closeEvent(QCloseEvent* e) {
    pb_.pause();
    if (!waitForBackgroundTasks() || !maybeSave()) { e->ignore(); return; }
    saveSettings();
    autosaveTimer_.stop();
    while (autosaving_.load()) QThread::msleep(5);
    recovery_.discard();
    recovery_.endSession();
    e->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    for (const QUrl& u : e->mimeData()->urls()) {
        const QString p = u.toLocalFile();
        if (p.isEmpty()) continue;
        if (p.endsWith(".nexus", Qt::CaseInsensitive)) { if (maybeSave()) openPath(p); return; }
        if (isImagePath(p)) {
            if (doc_) { QString err; const QImage img = exporter::importImage(p, &err); if (!img.isNull()) edit::addLayerWithImage(*doc_, QFileInfo(p).completeBaseName(), img); }
            else if (maybeSave()) openPath(p);
            return;
        }
    }
}

}  // namespace nexus::ui

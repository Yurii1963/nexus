#pragma once
#include <QActionGroup>
#include <QLabel>
#include <QMainWindow>
#include <QTimer>
#include <QUndoGroup>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "core/application/EditorContext.h"
#include "core/application/RecoveryManager.h"
#include "modules/paper/PaperImport.h"
#include "core/plugin_system/ModuleManager.h"
#include "modules/animation/Playback.h"
#include "modules/import_export/Exporter.h"
#include "ui/canvas/CanvasWidget.h"
#include "ui/panels/ColorPanel.h"
#include "ui/panels/LayersPanel.h"
#include "ui/panels/PreviewPanel.h"
#include "ui/panels/ToolOptionsPanel.h"
#include "ui/timeline/TimelinePanel.h"

namespace nexus::ui {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QString& recoveryDir = QString());
    ~MainWindow() override;

    // Доступ для автотестов интерфейса
    Document* document() const { return doc_.get(); }
    EditorContext& context() { return ctx_; }
    CanvasWidget* canvas() { return canvas_; }
    TimelinePanel* timeline() { return timeline_; }
    Playback& playback() { return pb_; }
    QAction* actionById(const QString& id) const { return actions_.value(id); }
    Tool* toolById(const QString& id) const;
    void selectTool(const QString& id);
    void newDocument(int w, int h, int fps, bool whiteBackground, bool characterLayers = false);
    bool openPath(const QString& path);          // .nexus или изображение
    void saveToPath(const QString& path);
    bool isModified() const;
    QString currentPath() const { return path_; }
    bool waitForBackgroundTasks(int timeoutMs = 20000);
    /// Рисунок с бумаги: (выпрямить) → убрать фон → добавить новым слоем. Работает в фоне.
    void importPaperPhoto(const QImage& photo, const paper::Options& opt, bool straighten, const QPolygonF& quad, bool fit);
    void applyFilter(int index);   // индекс в filters::allFilters()

protected:
    void closeEvent(QCloseEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    using Work = std::function<bool(const exporter::Progress&, QString*)>;

    // построение интерфейса
    QAction* makeAction(const QString& id, const QString& text, const QString& iconName, const QKeySequence& shortcut,
                        const std::function<void()>& slot, bool checkable = false);
    void buildActions();
    void buildMenus();
    void buildToolbars();
    void buildDocks();
    void buildStatusBar();
    void loadTools();
    void saveSettings();
    void restoreSettings();

    // документ
    void setDocument(std::unique_ptr<Document> d, const QString& path, bool dirty);
    void updateTitle();
    bool maybeSave();
    void doNew();
    void doOpen();
    bool doSave();
    bool doSaveAs();
    void doImport();
    void doImportPaper();
    void doAiRemoveBg();
    void doAiCleanLines();
    void doAiColorize();
    void doAiGenerate();
    bool currentCelForAi(QImage* out);
    void doGameExport();
    void doImportSheet();
    void doClips();
    void doPivot();
    void doFlip(bool horizontal, bool allFrames);
    void doExportImage();
    void doExportGif();
    void doExportPngSequence();
    void doExportMp4();
    void doExportSpriteSheet();
    void applyPalette();
    void invertSelection();
    void about();
    void autosave();
    void checkRecovery();
    void setActiveTool(Tool* t);
    void runTask(const QString& title, Work work, std::function<void()> onSuccess = {});
    bool requireDocument();
    QString baseName() const;
    void updateStatus();

    EditorContext ctx_;
    ModuleManager modules_;
    std::unique_ptr<Document> doc_;
    QString path_;
    bool forceDirty_ = false;
    Playback pb_;
    QUndoGroup undoGroup_;
    RecoveryManager recovery_;
    QTimer autosaveTimer_;
    int lastAutosaveIndex_ = -1;
    std::atomic<bool> autosaving_{false};
    bool busy_ = false;
    int pendingTasks_ = 0;

    CanvasWidget* canvas_ = nullptr;
    ToolOptionsPanel* options_ = nullptr;
    ColorPanel* colors_ = nullptr;
    LayersPanel* layers_ = nullptr;
    class KeyframePanel* keyframes_ = nullptr;
    PreviewPanel* preview_ = nullptr;
    TimelinePanel* timeline_ = nullptr;
    QByteArray defaultState_;

    std::vector<std::unique_ptr<Tool>> tools_;
    QHash<QString, Tool*> toolsById_;
    QHash<QString, QAction*> toolActions_;
    QHash<QString, QAction*> actions_;
    QActionGroup* toolGroup_ = nullptr;
    QToolBar* toolBar_ = nullptr;

    QLabel *coordLabel_, *zoomLabel_, *docLabel_, *selLabel_;
    QString lastDir_;
};

}  // namespace nexus::ui

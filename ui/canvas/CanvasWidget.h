#pragma once
#include <QImage>
#include <QTimer>
#include <QWidget>

#include "core/application/EditorContext.h"
#include "core/application/Tool.h"
#include "core/canvas/ViewTransform.h"

namespace nexus::ui {

/// Холст: показывает составное изображение текущего кадра, onion skin, сетку, выделение;
/// пересчитывает координаты окна → изображения и передаёт события активному инструменту.
class CanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit CanvasWidget(EditorContext& ctx, QWidget* parent = nullptr);

    void setTool(Tool* t);
    Tool* tool() const { return tool_; }
    ViewTransform& view() { return view_; }
    const ViewTransform& view() const { return view_; }

    // настройки отображения
    void setGridVisible(bool v) { grid_ = v; update(); }
    bool gridVisible() const { return grid_; }
    void setGridStep(int s) { gridStep_ = qMax(1, s); update(); }
    int gridStep() const { return gridStep_; }
    void setPixelGridVisible(bool v) { pixelGrid_ = v; update(); }
    bool pixelGridVisible() const { return pixelGrid_; }
    void setPivotVisible(bool on) { pivot_ = on; update(); }
    void setBorderVisible(bool v) { border_ = v; update(); }
    bool borderVisible() const { return border_; }
    void setOnionSkin(bool on, int before, int after);
    bool onionEnabled() const { return onion_; }
    void setInputEnabled(bool e) { inputEnabled_ = e; }  // выключается во время воспроизведения

public slots:
    void zoomIn();
    void zoomOut();
    void zoomFit();
    void zoomActual();
    void rotateBy(double deg);
    void resetRotation();

signals:
    void cursorImagePos(const QPointF& imagePos, bool inside);
    void viewChanged();

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void keyReleaseEvent(QKeyEvent*) override;
    void leaveEvent(QEvent*) override;
    void enterEvent(QEnterEvent*) override;

private:
    void onDocumentChanged();
    void invalidateAll();
    void invalidateOnion() { onionDirty_ = true; update(); }
    void rebuildComposite();
    void rebuildOnion();
    void onCelChanged(int frame, int layerId, const QRect& r);
    ToolEvent makeEvent(QMouseEvent* e, Qt::MouseButton button) const;
    void updateCursor();
    QRectF visibleImageRect() const;
    void drawGrid(QPainter& p, double step, const QColor& color);

    EditorContext& ctx_;
    Tool* tool_ = nullptr;
    ViewTransform view_;
    QImage composite_, onionBefore_, onionAfter_;
    bool compositeDirty_ = true, onionDirty_ = true;
    bool grid_ = false, pixelGrid_ = false, border_ = true;
    int gridStep_ = 16;
    bool onion_ = false;
    int onionBeforeN_ = 1, onionAfterN_ = 1;
    bool inputEnabled_ = true;
    bool firstShow_ = true;
    QBrush checker_;
    QTimer antsTimer_;
    int antsPhase_ = 0;
    int lastUndoIndex_ = -1;

    // взаимодействие
    bool spaceDown_ = false, panning_ = false, toolActive_ = false;
    Qt::MouseButton toolButton_ = Qt::NoButton;
    QPointF lastMouse_, mousePos_;
    bool mouseInside_ = false;
    bool pivot_ = false;
    QMetaObject::Connection cCel_, cLayers_, cProps_, cFrame_, cFrames_, cStack_, cKeys_, cPivot_;
};

}  // namespace nexus::ui

#pragma once
#include <QComboBox>
#include <QListWidget>
#include <QSlider>
#include <QToolButton>
#include <QTimer>
#include <QWidget>

#include "core/application/EditorContext.h"

namespace nexus::ui {

class LayersPanel : public QWidget {
    Q_OBJECT
public:
    explicit LayersPanel(EditorContext& ctx, QWidget* parent = nullptr);

private:
    void onDocumentChanged();
    void rebuild();
    void refreshStates();
    void syncControls();
    void refreshThumbs();
    Document* doc() const { return ctx_.document(); }
    int currentId() const;
    void toggleVisible(int id);
    void toggleLock(int id);
    void rename(int id);
    void showMenu(const QPoint& globalPos);
    void appendRows(int parentId, int depth);

    EditorContext& ctx_;
    QListWidget* list_;
    QSlider* opacity_;
    QToolButton* maskEditBtn_ = nullptr;
    QComboBox* blend_;
    QTimer thumbTimer_;
    bool updating_ = false;
    LayerInfo dragStart_;
    bool dragging_ = false;
    QVector<int> shownIds_;
    QVector<QMetaObject::Connection> conns_;
};

}  // namespace nexus::ui

#pragma once
#include <QCheckBox>
#include <QLabel>
#include <QListWidget>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QWidget>

#include "core/application/EditorContext.h"
#include "modules/animation/Playback.h"

namespace nexus::ui {

/// Панель Timeline (покадровая анимация): список кадров с миниатюрами, управление воспроизведением,
/// добавление/удаление/дублирование/перемещение кадров, длительность, FPS, зацикливание, Onion Skin.
class TimelinePanel : public QWidget {
    Q_OBJECT
public:
    TimelinePanel(EditorContext& ctx, Playback& playback, QWidget* parent = nullptr);

    // действия, которые вызываются и из меню
    void addFrame();
    void duplicateFrame();
    void deleteFrame();
    void moveFrame(int delta);

signals:
    void onionChanged(bool on, int before, int after);

private:
    void onDocumentChanged();
    void rebuild();
    void refreshThumbs();
    void syncControls();
    void updateEnabled();
    Document* doc() const { return ctx_.document(); }

    EditorContext& ctx_;
    Playback& pb_;
    QListWidget* list_;
    QSpinBox *fps_, *duration_, *onionBefore_, *onionAfter_;
    QCheckBox *copyPrev_, *loop_, *onion_;
    QToolButton *play_, *stop_;
    QLabel* info_;
    QTimer thumbTimer_;
    bool updating_ = false;
    QVector<QMetaObject::Connection> conns_;
};

}  // namespace nexus::ui

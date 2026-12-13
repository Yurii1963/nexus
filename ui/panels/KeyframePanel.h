#pragma once
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QWidget>

#include "core/application/EditorContext.h"

namespace nexus::ui {

/// Анимация слоя ключами: смещение, масштаб, поворот и прозрачность. Между ключами значения плавно меняются.
class KeyframePanel : public QWidget {
    Q_OBJECT
public:
    explicit KeyframePanel(EditorContext& ctx, QWidget* parent = nullptr);
private:
    void onDocumentChanged();
    void refresh();
    void commit();
    Keyframe valuesFromControls() const;
    EditorContext& ctx_;
    QLabel* title_;
    QDoubleSpinBox *x_, *y_, *scale_, *rot_, *opacity_;
    QPushButton *set_, *del_;
    QListWidget* list_;
    bool updating_ = false;
    QVector<QMetaObject::Connection> conns_;
};

}  // namespace nexus::ui

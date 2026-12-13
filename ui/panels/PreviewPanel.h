#pragma once
#include <QImage>
#include <QTimer>
#include <QWidget>

#include "core/application/EditorContext.h"

namespace nexus::ui {

/// Предварительный просмотр анимации: чистый кадр без сетки и подсказок, вписан в панель.
class PreviewPanel : public QWidget {
    Q_OBJECT
public:
    explicit PreviewPanel(EditorContext& ctx, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    void onDocumentChanged();
    EditorContext& ctx_;
    QImage frame_;
    bool dirty_ = true;
    QTimer throttle_;
    QVector<QMetaObject::Connection> conns_;
};

}  // namespace nexus::ui

#pragma once
#include <QImage>
#include <QPainterPath>
#include <QTransform>

#include "core/application/EditorContext.h"
#include "core/commands/CelEdit.h"

namespace nexus {

QRect contentBounds(const QImage& img);

class FloatingEdit {
public:
    bool begin(EditorContext& ctx);
    bool active() const { return edit_.active(); }
    QRect sourceRect() const { return src_; }
    void apply(const QTransform& t);
    bool commit(const QString& text);
    void cancel();
private:
    EditorContext* ctx_ = nullptr;
    CelEdit edit_;
    QImage lifted_, hole_;
    QRect src_, drawn_;
    QPainterPath origSel_;
    bool hadSel_ = false;
};

}  // namespace nexus

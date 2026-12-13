#include "core/application/EditorContext.h"

namespace nexus {

void EditorContext::setDocument(Document* d) {
    if (d == doc_) return;
    doc_ = d;
    selection_ = QPainterPath();
    emit documentChanged(d);
    emit selectionChanged();
}

void EditorContext::setForeground(const QColor& c) {
    if (c == fg_) return;
    fg_ = c;
    emit colorsChanged();
}

void EditorContext::setBackground(const QColor& c) {
    if (c == bg_) return;
    bg_ = c;
    emit colorsChanged();
}

void EditorContext::swapColors() {
    std::swap(fg_, bg_);
    emit colorsChanged();
}

void EditorContext::setSelection(const QPainterPath& p) {
    selection_ = p;
    emit selectionChanged();
}

}  // namespace nexus

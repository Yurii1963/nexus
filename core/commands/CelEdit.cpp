#include "core/commands/CelEdit.h"

#include <QPainter>

#include "core/commands/Commands.h"

namespace nexus {

bool CelEdit::begin(Document* doc, int frame, int layerId) {
    if (!doc || frame < 0 || frame >= doc->frameCount() || doc->layerIndexById(layerId < 0 ? -layerId : layerId) < 0) return false;
    doc_ = doc;
    frame_ = frame;
    layerId_ = layerId;
    base_ = doc->celRef(frame, layerId);
    dirty_ = QRect();
    return true;
}

QImage& CelEdit::image() { return doc_->celRef(frame_, layerId_); }

void CelEdit::touch(const QRect& r) {
    const QRect c = r.intersected(doc_->rect());
    if (c.isEmpty()) return;
    dirty_ = dirty_.isNull() ? c : dirty_.united(c);
    doc_->notifyCelChanged(frame_, layerId_, c);
}

void CelEdit::restoreRect(const QRect& r) {
    const QRect c = r.intersected(doc_->rect());
    if (c.isEmpty()) return;
    QPainter p(&image());
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawImage(c.topLeft(), base_, c);
}

bool CelEdit::commit(const QString& text) {
    if (!doc_) return false;
    Document* doc = doc_;
    doc_ = nullptr;
    const QRect r = dirty_.intersected(doc->rect());
    if (r.isEmpty()) return false;
    const QImage after = doc->celRef(frame_, layerId_).copy(r);
    const QImage before = base_.copy(r);
    if (before == after) return false;
    doc->undoStack()->push(new PaintCommand(doc, frame_, layerId_, r, before, after, text));
    return true;
}

void CelEdit::cancel() {
    if (!doc_) return;
    if (!dirty_.isEmpty()) {
        restoreRect(dirty_);
        doc_->notifyCelChanged(frame_, layerId_, dirty_);
    }
    doc_ = nullptr;
}

}  // namespace nexus

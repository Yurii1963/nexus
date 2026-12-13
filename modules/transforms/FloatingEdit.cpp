#include "modules/transforms/FloatingEdit.h"

#include <QPainter>
#include <algorithm>

namespace nexus {

QRect contentBounds(const QImage& img) {
    if (img.isNull()) return {};
    int minX = img.width(), minY = img.height(), maxX = -1, maxY = -1;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(row[x]) != 0) {
                minX = std::min(minX, x); maxX = std::max(maxX, x);
                minY = std::min(minY, y); maxY = std::max(maxY, y);
            }
        }
    }
    if (maxX < 0) return {};
    return QRect(QPoint(minX, minY), QPoint(maxX, maxY));
}

bool FloatingEdit::begin(EditorContext& ctx) {
    ctx_ = &ctx;
    Document* doc = ctx.document();
    if (!doc || !edit_.begin(doc, doc->currentFrame(), doc->currentLayerId())) return false;
    hadSel_ = ctx.hasSelection();
    origSel_ = ctx.selection();
    const QImage& base = edit_.base();
    src_ = hadSel_ ? origSel_.boundingRect().toAlignedRect().intersected(doc->rect()) : contentBounds(base);
    if (src_.isEmpty()) { edit_.cancel(); return false; }

    lifted_ = base.copy(src_);
    hole_ = base;
    hole_.detach();
    if (hadSel_) {
        QImage mask(src_.size(), QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::transparent);
        {
            QPainter mp(&mask);
            mp.setRenderHint(QPainter::Antialiasing, true);
            mp.translate(-src_.topLeft());
            mp.fillPath(origSel_, Qt::white);
        }
        QPainter lp(&lifted_);
        lp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        lp.drawImage(0, 0, mask);
        lp.end();
        QPainter hp(&hole_);
        hp.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        hp.drawImage(src_.topLeft(), mask);
    } else {
        QPainter hp(&hole_);
        hp.setCompositionMode(QPainter::CompositionMode_Source);
        hp.fillRect(src_, Qt::transparent);
    }
    drawn_ = QRect();
    return true;
}

void FloatingEdit::apply(const QTransform& t) {
    if (!edit_.active()) return;
    Document* doc = ctx_->document();
    const QRect now = t.mapRect(QRectF(src_)).toAlignedRect().adjusted(-2, -2, 2, 2).intersected(doc->rect());
    QRect area = src_.united(now);
    if (!drawn_.isNull()) area = area.united(drawn_);
    area = area.intersected(doc->rect());
    {
        QImage& cel = edit_.image();
        QPainter p(&cel);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(area.topLeft(), hole_, area);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.setClipRect(area);
        const bool plain = t.type() <= QTransform::TxTranslate &&
                           qFuzzyCompare(t.dx() + 1.0, std::round(t.dx()) + 1.0) &&
                           qFuzzyCompare(t.dy() + 1.0, std::round(t.dy()) + 1.0);
        p.setRenderHint(QPainter::SmoothPixmapTransform, !plain);
        p.setRenderHint(QPainter::Antialiasing, !plain);
        p.setTransform(t);
        p.drawImage(src_.topLeft(), lifted_);
    }
    edit_.touch(area);
    drawn_ = now;
    if (hadSel_) ctx_->setSelection(t.map(origSel_));
}

bool FloatingEdit::commit(const QString& text) { return edit_.commit(text); }

void FloatingEdit::cancel() {
    if (!edit_.active()) return;
    edit_.cancel();
    if (hadSel_) ctx_->setSelection(origSel_);
}

}  // namespace nexus

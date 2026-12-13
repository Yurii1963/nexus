#include "modules/text/TextTool.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>

#include "core/commands/CelEdit.h"

namespace nexus {

QRect drawTextInto(QImage& img, const QPointF& topLeft, const TextSettings& t, const QColor& color, int opacityPercent, bool antialias) {
    QFont f(t.family);
    f.setPixelSize(qMax(1, t.pixelSize));
    f.setBold(t.bold);
    f.setItalic(t.italic);
    f.setStyleStrategy(antialias ? QFont::PreferAntialias : QFont::NoAntialias);
    const QFontMetricsF fm(f);
    const QRectF box = fm.boundingRect(QRectF(0, 0, 1e5, 1e5), Qt::AlignLeft | Qt::AlignTop, t.text).translated(topLeft);
    QPainter p(&img);
    p.setRenderHint(QPainter::TextAntialiasing, antialias);
    p.setRenderHint(QPainter::Antialiasing, antialias);
    p.setOpacity(qBound(0, opacityPercent, 100) / 100.0);
    p.setFont(f);
    p.setPen(color);
    p.drawText(QRectF(topLeft, QSizeF(1e5, 1e5)), Qt::AlignLeft | Qt::AlignTop, t.text);
    return box.toAlignedRect().adjusted(-3, -3, 3, 3);
}

void TextTool::press(const ToolEvent& e) {
    if (e.button != Qt::LeftButton || !canEditCurrentLayer()) return;
    if (!ctx_.askText) { emit message(QStringLiteral("Ввод текста недоступен")); return; }
    TextSettings t = ctx_.text;
    if (!ctx_.askText(t) || t.text.trimmed().isEmpty()) return;
    ctx_.text = t;
    Document* d = ctx_.document();
    CelEdit ed;
    if (!ed.begin(d, d->currentFrame(), d->paintTargetId())) return;
    QImage& img = ed.image();
    QImage layer(img.size(), QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    const QRect r = drawTextInto(layer, e.pos, t, ctx_.foreground(), ctx_.brush.opacity, ctx_.antialias);
    {
        QPainter p(&img);
        if (ctx_.hasSelection()) p.setClipPath(ctx_.selection());
        p.drawImage(0, 0, layer);
    }
    ed.touch(r);
    if (!ed.commit(QStringLiteral("Текст"))) emit message(QStringLiteral("Текст за пределами холста"));
}

}  // namespace nexus

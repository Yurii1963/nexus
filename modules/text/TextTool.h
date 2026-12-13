#pragma once
#include "core/application/Tool.h"

namespace nexus {

/// Растровый текст: клик → диалог → текст рисуется на текущем слое основным цветом (потом это обычные пиксели).
class TextTool : public Tool {
    Q_OBJECT
public:
    using Tool::Tool;
    QString id() const override { return QStringLiteral("text"); }
    QString name() const override { return QStringLiteral("Текст"); }
    Qt::CursorShape cursorShape() const override { return Qt::IBeamCursor; }
    int options() const override { return OptOpacity | OptAntialias; }
    void press(const ToolEvent& e) override;
};

/// Рисует текст в изображение; возвращает затронутый прямоугольник.
QRect drawTextInto(QImage& img, const QPointF& topLeft, const TextSettings& t, const QColor& color, int opacityPercent, bool antialias);

}  // namespace nexus

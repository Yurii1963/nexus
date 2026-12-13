#pragma once
#include <QColor>
#include <QImage>
#include <QObject>
#include <QPainterPath>
#include <functional>

#include "core/document/Document.h"

namespace nexus {

enum class BrushTip { Round, Square, Diamond, Custom };
enum class GradientKind { Linear, Radial };
enum class GradientColors { ForegroundToBackground, ForegroundToTransparent };

struct BrushSettings {
    int size = 12;
    int hardness = 80;
    int opacity = 100;
    int flow = 100;
    int smoothing = 0;
    BrushTip tip = BrushTip::Round;
    QImage customTip;
};

struct TextSettings {
    QString text;
    QString family = QStringLiteral("Arial");
    int pixelSize = 32;
    bool bold = false;
    bool italic = false;
};

class EditorContext : public QObject {
    Q_OBJECT
public:
    explicit EditorContext(QObject* parent = nullptr) : QObject(parent) {}

    Document* document() const { return doc_; }
    void setDocument(Document* d);

    QColor foreground() const { return fg_; }
    QColor background() const { return bg_; }
    void setForeground(const QColor& c);
    void setBackground(const QColor& c);
    void swapColors();

    BrushSettings brush;
    TextSettings text;
    /// Диалог ввода текста (задаётся интерфейсом). Возвращает false при отмене.
    std::function<bool(TextSettings&)> askText;
    int tolerance = 32;
    bool fillShapes = false;
    bool antialias = true;
    GradientKind gradientKind = GradientKind::Linear;
    GradientColors gradientColors = GradientColors::ForegroundToBackground;
    void settingsModified() { emit settingsChanged(); }

    const QPainterPath& selection() const { return selection_; }
    bool hasSelection() const { return !selection_.isEmpty(); }
    void setSelection(const QPainterPath& p);
    void clearSelection() { setSelection(QPainterPath()); }

signals:
    void documentChanged(nexus::Document* doc);
    void colorsChanged();
    void settingsChanged();
    void selectionChanged();

private:
    Document* doc_ = nullptr;
    QColor fg_{0, 0, 0};
    QColor bg_{255, 255, 255};
    QPainterPath selection_;
};

}  // namespace nexus

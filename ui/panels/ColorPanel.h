#pragma once
#include <QColor>
#include <QLineEdit>
#include <QSlider>
#include <QWidget>

#include "core/application/EditorContext.h"

namespace nexus::ui {

class SwatchGrid;

/// Основной/фоновый цвет, RGB-ползунки, HEX и редактируемая палитра (хранится в настройках).
/// Палитра используется и для «ограниченной палитры» пиксель-арта.
class ColorPanel : public QWidget {
    Q_OBJECT
public:
    explicit ColorPanel(EditorContext& ctx, QWidget* parent = nullptr);
    QVector<QRgb> palette() const { return palette_; }
    void setPalette(const QVector<QRgb>& p);

signals:
    void paletteChanged();

private:
    void syncFromContext();
    void applyRgb();
    void editColor(bool foreground);
    void loadPalette();
    void savePalette();
    void importPalette();
    void exportPalette();

    EditorContext& ctx_;
    QWidget *fgSwatch_, *bgSwatch_;
    QSlider *r_, *g_, *b_;
    QLineEdit* hex_;
    SwatchGrid* grid_;
    QVector<QRgb> palette_;
    bool syncing_ = false;
    friend class SwatchGrid;
};

}  // namespace nexus::ui

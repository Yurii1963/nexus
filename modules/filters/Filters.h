#pragma once
#include <QImage>
#include <QPainterPath>
#include <QString>
#include <QVariantMap>

#include "core/document/Document.h"

namespace nexus::filters {

enum class Kind { Brightness, Contrast, Hue, Saturation, Grayscale, Invert, Blur, Sharpen, Levels, ColorBalance };

struct FilterInfo {
    Kind kind;
    QString key;
    QString name;
    QString param1;  // подпись первого параметра ("" — нет параметров)
    int min1 = 0, max1 = 0, def1 = 0;
    QString param2, param3;  // для Levels / ColorBalance
    int min2 = 0, max2 = 0, def2 = 0;
    int min3 = 0, max3 = 0, def3 = 0;
};

const QVector<FilterInfo>& allFilters();
const FilterInfo& info(Kind k);

struct Params { int a = 0, b = 0, c = 0; };

/// Применяет фильтр к ARGB32_Premultiplied-изображению (работает с непремультиплицированным цветом).
QImage apply(const QImage& src, Kind kind, const Params& p);

/// Недеструктивно к другим слоям: применяет фильтр к текущему слою/кадру (внутри выделения), одна команда отмены.
bool applyToCurrentLayer(Document& doc, const QPainterPath& selection, Kind kind, const Params& p);

/// Пиксель-арт: привести цвета к ограниченной палитре (ближайший цвет по RGB; альфа сохраняется).
QImage quantizeToPalette(const QImage& src, const QVector<QRgb>& palette);
bool applyPaletteToCurrentLayer(Document& doc, const QPainterPath& selection, const QVector<QRgb>& palette);

}  // namespace nexus::filters

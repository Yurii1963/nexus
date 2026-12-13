#pragma once
#include <QColor>
#include <QImage>
#include <QPolygonF>

namespace nexus::paper {

/// Превращает фото рисунка на бумаге в прозрачное изображение без фона.
/// Не зависит от Qt Widgets — работает в фоновом потоке и в тестах.
struct Options {
    enum Mode { Lines, Colors };
    Mode mode = Lines;            ///< Lines — штрихи одним цветом; Colors — сохранить цвета карандашей/красок
    QColor lineColor = Qt::black; ///< цвет штрихов в режиме Lines
    double sensitivity = -1;      ///< 0.02..0.6 порог «что считать штрихом»; <0 — подобрать автоматически
    double softness = 0.5;        ///< 0..1 мягкость края (0 — резкий, 1 — плавный)
    int minSpeck = 6;             ///< убрать пятнышки меньше N пикселей (0 — не убирать)
    bool flattenLight = true;     ///< выровнять неравномерное освещение листа
    int maxSize = 0;              ///< ограничить длинную сторону результата (0 — без ограничения)
};

/// Находит лист на фото: четыре угла (верх-лево, верх-право, низ-право, низ-лево) в пикселях фото.
/// Если лист найти не удалось, возвращает рамку всего изображения.
QPolygonF detectPaperQuad(const QImage& photo, bool* found = nullptr);

/// Выпрямляет лист по четырём углам (перспектива). outSize — размер результата; если пуст, берётся по длинам сторон.
QImage correctPerspective(const QImage& photo, const QPolygonF& quad, QSize outSize = {});

/// Порог чувствительности, подобранный автоматически (метод Оцу по «тёмности» штрихов).
double autoSensitivity(const QImage& photo);

/// Главная функция: фото листа → ARGB32_Premultiplied с прозрачным фоном.
QImage extract(const QImage& photo, const Options& opt = {});

}  // namespace nexus::paper

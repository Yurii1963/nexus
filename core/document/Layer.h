#pragma once
#include <QHash>
#include <QMap>
#include <QImage>
#include <QPainter>
#include <QString>
#include <QVector>

namespace nexus {

enum class BlendMode {
    Normal, Multiply, Screen, Overlay, Darken, Lighten,
    ColorDodge, ColorBurn, HardLight, SoftLight, Difference, Exclusion, Plus
};

QPainter::CompositionMode compositionModeFor(BlendMode m);
QString blendModeName(BlendMode m);
QString blendModeKey(BlendMode m);
BlendMode blendModeFromKey(const QString& key);
const QVector<BlendMode>& allBlendModes();

/// Ключ анимации слоя: смещение, масштаб, поворот вокруг центра холста и прозрачность на кадре.
struct Keyframe {
    double x = 0, y = 0;       ///< смещение в пикселях
    double scale = 1.0;        ///< 1.0 = 100%
    double rotation = 0;       ///< градусы
    double opacity = 1.0;      ///< множитель прозрачности слоя
    bool operator==(const Keyframe& o) const {
        return qFuzzyCompare(x + 1, o.x + 1) && qFuzzyCompare(y + 1, o.y + 1) && qFuzzyCompare(scale + 1, o.scale + 1) &&
               qFuzzyCompare(rotation + 1000, o.rotation + 1000) && qFuzzyCompare(opacity + 1, o.opacity + 1);
    }
};

struct LayerInfo {
    int id = 0;
    QString name;
    bool visible = true;
    bool locked = false;
    double opacity = 1.0;
    BlendMode blend = BlendMode::Normal;
    bool isGroup = false;      ///< группа: своих пикселей нет, объединяет дочерние слои
    int parentId = 0;          ///< id группы-родителя (0 — корень)
    bool collapsed = false;    ///< только для панели: группа свёрнута
    bool hasMask = false;      ///< у слоя есть маска (хранится как изображение с ключом maskKey(id))
    bool maskEnabled = true;   ///< маска применяется

    bool operator==(const LayerInfo& o) const {
        return id == o.id && name == o.name && visible == o.visible && locked == o.locked &&
               qFuzzyCompare(opacity + 1.0, o.opacity + 1.0) && blend == o.blend && isGroup == o.isGroup &&
               parentId == o.parentId && collapsed == o.collapsed && hasMask == o.hasMask && maskEnabled == o.maskEnabled;
    }
    bool operator!=(const LayerInfo& o) const { return !(*this == o); }
};

/// Ключ, под которым в Frame::cels хранится маска слоя (ключи слоёв всегда положительные).
inline int maskKey(int layerId) { return -layerId; }

/// Значения анимации слоя на кадре: линейная интерполяция между соседними ключами; до первого и после последнего — удержание.
Keyframe evaluateKeys(const QMap<int, Keyframe>& keys, int frame);

struct Frame {
    int duration = 1;
    QHash<int, QImage> cels;  // layerId -> ARGB32_Premultiplied; ключ -layerId — маска слоя
    QString clip;               // имя клипа анимации (idle, run…); соседние кадры с одним именем образуют клип
    bool clipLoop = true;       // клип зациклен
    QHash<int, Keyframe> keys;  // layerId -> ключ анимации на этом кадре (ключ «едет» вместе с кадром)
};

}  // namespace nexus

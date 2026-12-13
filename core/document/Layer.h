#pragma once
#include <QHash>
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

struct LayerInfo {
    int id = 0;
    QString name;
    bool visible = true;
    bool locked = false;
    double opacity = 1.0;
    BlendMode blend = BlendMode::Normal;

    bool operator==(const LayerInfo& o) const {
        return id == o.id && name == o.name && visible == o.visible && locked == o.locked &&
               qFuzzyCompare(opacity + 1.0, o.opacity + 1.0) && blend == o.blend;
    }
    bool operator!=(const LayerInfo& o) const { return !(*this == o); }
};

struct Frame {
    int duration = 1;
    QHash<int, QImage> cels;  // layerId -> ARGB32_Premultiplied
};

}  // namespace nexus

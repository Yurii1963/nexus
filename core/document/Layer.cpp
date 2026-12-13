#include "core/document/Layer.h"

namespace nexus {

namespace {
struct Entry { BlendMode mode; const char* key; const char* name; QPainter::CompositionMode cm; };
const Entry kEntries[] = {
    {BlendMode::Normal,     "normal",     "Обычный",       QPainter::CompositionMode_SourceOver},
    {BlendMode::Multiply,   "multiply",   "Умножение",        QPainter::CompositionMode_Multiply},
    {BlendMode::Screen,     "screen",     "Осветление",      QPainter::CompositionMode_Screen},
    {BlendMode::Overlay,    "overlay",    "Перекрытие",      QPainter::CompositionMode_Overlay},
    {BlendMode::Darken,     "darken",     "Затемнение",      QPainter::CompositionMode_Darken},
    {BlendMode::Lighten,    "lighten",    "Замена светлым",  QPainter::CompositionMode_Lighten},
    {BlendMode::ColorDodge, "colordodge", "Осветление основы", QPainter::CompositionMode_ColorDodge},
    {BlendMode::ColorBurn,  "colorburn",  "Затемнение основы", QPainter::CompositionMode_ColorBurn},
    {BlendMode::HardLight,  "hardlight",  "Жёсткий свет",  QPainter::CompositionMode_HardLight},
    {BlendMode::SoftLight,  "softlight",  "Мягкий свет",    QPainter::CompositionMode_SoftLight},
    {BlendMode::Difference, "difference", "Разница",         QPainter::CompositionMode_Difference},
    {BlendMode::Exclusion,  "exclusion",  "Исключение",      QPainter::CompositionMode_Exclusion},
    {BlendMode::Plus,       "plus",       "Сложение",       QPainter::CompositionMode_Plus},
};
const Entry& entryFor(BlendMode m) {
    for (const Entry& e : kEntries) if (e.mode == m) return e;
    return kEntries[0];
}
}  // namespace

QPainter::CompositionMode compositionModeFor(BlendMode m) { return entryFor(m).cm; }
QString blendModeName(BlendMode m) { return QString::fromUtf8(entryFor(m).name); }
QString blendModeKey(BlendMode m) { return QString::fromLatin1(entryFor(m).key); }

BlendMode blendModeFromKey(const QString& key) {
    for (const Entry& e : kEntries) if (key == QLatin1String(e.key)) return e.mode;
    return BlendMode::Normal;
}

const QVector<BlendMode>& allBlendModes() {
    static const QVector<BlendMode> all = [] {
        QVector<BlendMode> v;
        for (const Entry& e : kEntries) v.append(e.mode);
        return v;
    }();
    return all;
}

}  // namespace nexus

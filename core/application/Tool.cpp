#include "core/application/Tool.h"

namespace nexus {

bool Tool::canEditCurrentLayer() {
    Document* d = ctx_.document();
    if (!d) return false;
    const LayerInfo* l = d->layerById(d->currentLayerId());
    if (!l) { emit message(QStringLiteral("Нет активного слоя")); return false; }
    if (l->isGroup) { emit message(QStringLiteral("Это группа — выберите слой внутри неё для рисования")); return false; }
    if (l->locked) { emit message(QStringLiteral("Слой заблокирован")); return false; }
    if (!l->visible) { emit message(QStringLiteral("Слой скрыт — включите видимость")); return false; }
    return true;
}

}  // namespace nexus

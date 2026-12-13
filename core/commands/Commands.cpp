#include "core/commands/Commands.h"

#include <QPainter>
#include <memory>

#include "core/commands/CelEdit.h"

namespace nexus {

PaintCommand::PaintCommand(Document* doc, int frame, int layerId, const QRect& rect,
                           const QImage& before, const QImage& after, const QString& text)
    : QUndoCommand(text), doc_(doc), frame_(frame), layerId_(layerId), rect_(rect),
      before_(before), after_(after) {}

void PaintCommand::apply(const QImage& img) {
    if (frame_ >= doc_->frameCount() || doc_->layerIndexById(layerId_ < 0 ? -layerId_ : layerId_) < 0) return;
    {
        QImage& cel = doc_->celRef(frame_, layerId_);
        QPainter p(&cel);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(rect_.topLeft(), img);
    }
    doc_->notifyCelChanged(frame_, layerId_, rect_);
}

namespace edit {

int addLayer(Document& doc, const QString& nameIn) {
    LayerInfo info;
    info.id = doc.allocateLayerId();
    info.name = nameIn.isEmpty() ? QStringLiteral("Слой %1").arg(info.id) : nameIn;
    const int index = doc.currentLayerIndex() + 1;
    const int prev = doc.currentLayerId();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Новый слой"),
        [d, info, index] { d->insertLayer(index, info); d->setCurrentLayerId(info.id); },
        [d, info, prev] {
            d->removeLayer(d->layerIndexById(info.id));
            d->setCurrentLayerId(prev);
        }));
    return info.id;
}

int addLayerWithImage(Document& doc, const QString& name, const QImage& imgIn) {
    LayerInfo info;
    info.id = doc.allocateLayerId();
    info.name = name;
    QImage canvas(doc.size(), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    {
        QPainter p(&canvas);
        QImage img = imgIn;
        if (img.width() > doc.width() || img.height() > doc.height())
            img = img.scaled(doc.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        p.drawImage((doc.width() - img.width()) / 2, (doc.height() - img.height()) / 2, img);
    }
    const int frame = doc.currentFrame();
    const int index = doc.currentLayerIndex() + 1;
    const int prev = doc.currentLayerId();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Импорт изображения"),
        [d, info, index, frame, canvas] {
            QVector<QImage> cels(d->frameCount());
            if (frame < cels.size()) cels[frame] = canvas;
            d->insertLayer(index, info, cels);
            d->setCurrentLayerId(info.id);
        },
        [d, info, prev] {
            d->removeLayer(d->layerIndexById(info.id));
            d->setCurrentLayerId(prev);
        }));
    return info.id;
}

bool removeLayer(Document& doc, int layerId) {
    if (doc.layerCount() <= 1 || doc.layerIndexById(layerId) < 0) return false;
    struct State { LayerInfo info; QVector<QImage> cels, masks; int index = 0; QVector<int> children; };
    auto st = std::make_shared<State>();
    const LayerInfo* L = doc.layerById(layerId);
    // при удалении группы её дети переходят на уровень выше (в родителя группы)
    if (L->isGroup) for (const LayerInfo& c : doc.data().layers) if (c.parentId == layerId) st->children.append(c.id);
    const int newParent = L->parentId;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        L->isGroup ? QStringLiteral("Удалить группу") : QStringLiteral("Удалить слой"),
        [d, st, layerId, newParent] {
            for (int cid : st->children) { LayerInfo c = *d->layerById(cid); c.parentId = newParent; d->setLayerInfo(c); }
            st->index = d->layerIndexById(layerId);
            st->cels = d->removeLayer(st->index, &st->info, &st->masks);
        },
        [d, st, layerId] {
            d->insertLayer(st->index, st->info, st->cels, st->masks);
            for (int cid : st->children) { LayerInfo c = *d->layerById(cid); c.parentId = layerId; d->setLayerInfo(c); }
            d->setCurrentLayerId(st->info.id);
        }));
    return true;
}

int duplicateLayer(Document& doc, int layerId) {
    const int idx0 = doc.layerIndexById(layerId);
    if (idx0 < 0) return -1;
    // поддерево: сам слой и (для группы) все потомки, в порядке снизу вверх
    QVector<int> subtree{layerId};
    if (doc.layer(idx0).isGroup) {
        bool grew = true;
        while (grew) {
            grew = false;
            for (int i = 0; i < doc.layerCount(); ++i) {
                const LayerInfo& L = doc.layer(i);
                if (!subtree.contains(L.id) && subtree.contains(L.parentId)) { subtree.append(L.id); grew = true; }
            }
        }
    }
    QVector<int> ordered;
    int lastIdx = idx0;
    for (int i = 0; i < doc.layerCount(); ++i)
        if (subtree.contains(doc.layer(i).id)) { ordered.append(doc.layer(i).id); lastIdx = std::max(lastIdx, i); }
    QMap<int, int> idMap;
    for (int id : ordered) idMap.insert(id, doc.allocateLayerId());

    const int prev = doc.currentLayerId();
    Document* d = &doc;
    const bool multi = ordered.size() > 1;
    if (multi) doc.undoStack()->beginMacro(QStringLiteral("Дублировать группу"));
    int k = 0;
    for (int id : ordered) {
        LayerInfo info = doc.layer(doc.layerIndexById(id));
        info.id = idMap.value(id);
        if (id == layerId) info.name += QStringLiteral(" (копия)");
        if (idMap.contains(info.parentId)) info.parentId = idMap.value(info.parentId);   // потомки — в копию группы
        QVector<QImage> cels, masks;
        QVector<QPair<bool, Keyframe>> keys;
        for (int f = 0; f < doc.frameCount(); ++f) {
            if (!info.isGroup) { cels.append(doc.cel(f, id)); masks.append(doc.cel(f, maskKey(id))); }
            const Frame& fr = doc.frame(f);
            keys.append({fr.keys.contains(id), fr.keys.value(id)});
        }
        const int at = lastIdx + 1 + k++;
        const int newId = info.id;
        doc.undoStack()->push(new FnCommand(
            QStringLiteral("Дублировать слой"),
            [d, info, cels, masks, keys, at] {
                d->insertLayer(at, info, cels, masks);
                d->setKeys(info.id, keys);
                d->setCurrentLayerId(info.id); },
            [d, newId, prev] {
                d->removeLayer(d->layerIndexById(newId));
                d->setCurrentLayerId(prev);
            }));
    }
    if (multi) doc.undoStack()->endMacro();
    return idMap.value(layerId);
}

bool moveLayer(Document& doc, int layerId, int delta) {
    const int from = doc.layerIndexById(layerId);
    if (from < 0 || delta == 0) return false;
    // двигаем среди «соседей» (слоёв с тем же родителем), чтобы порядок внутри групп оставался понятным
    const int parent = doc.layer(from).parentId;
    const int step = delta > 0 ? 1 : -1;
    int to = from;
    for (int n = 0; n < qAbs(delta); ++n) {
        int j = to + step;
        while (j >= 0 && j < doc.layerCount() && doc.layer(j).parentId != parent) j += step;
        if (j < 0 || j >= doc.layerCount()) break;
        to = j;
    }
    if (to == from) return false;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Переместить слой"),
        [d, from, to] { d->moveLayer(from, to); },
        [d, from, to] { d->moveLayer(to, from); }));
    return true;
}

int addGroup(Document& doc, bool wrapCurrent) {
    LayerInfo g;
    g.id = doc.allocateLayerId();
    g.isGroup = true;
    g.name = QStringLiteral("Группа %1").arg(g.id);
    const LayerInfo* cur = doc.layerById(doc.currentLayerId());
    g.parentId = cur ? cur->parentId : 0;
    const int index = doc.currentLayerIndex() + 1;
    const int prev = doc.currentLayerId();
    const bool wrap = wrapCurrent && cur && !cur->isGroup;
    Document* d = &doc;
    doc.undoStack()->beginMacro(QStringLiteral("Новая группа"));
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Новая группа"),
        [d, g, index] { d->insertLayer(index, g); d->setCurrentLayerId(g.id); },
        [d, g, prev] { d->removeLayer(d->layerIndexById(g.id)); d->setCurrentLayerId(prev); }));
    if (wrap) {
        LayerInfo c = *doc.layerById(prev);
        LayerInfo moved = c; moved.parentId = g.id;
        doc.undoStack()->push(new LayerPropsCommand(&doc, c, moved, QStringLiteral("В группу")));
        doc.setCurrentLayerId(prev);
    }
    doc.undoStack()->endMacro();
    return g.id;
}

bool setParent(Document& doc, int layerId, int groupId) {
    const LayerInfo* L = doc.layerById(layerId);
    if (!L || L->parentId == groupId) return false;
    if (groupId != 0) {
        const LayerInfo* G = doc.layerById(groupId);
        if (!G || !G->isGroup || groupId == layerId) return false;
        // нельзя поместить группу внутрь самой себя или своего потомка
        for (int p = G->parentId, guard = 0; p != 0 && guard < 64; ++guard) {
            if (p == layerId) return false;
            const LayerInfo* P = doc.layerById(p);
            if (!P) break;
            p = P->parentId;
        }
    }
    LayerInfo n = *L; n.parentId = groupId;
    doc.undoStack()->push(new LayerPropsCommand(&doc, *L, n, groupId ? QStringLiteral("В группу") : QStringLiteral("Из группы")));
    return true;
}

bool addMask(Document& doc, int layerId, const QPainterPath& sel) {
    const LayerInfo* L = doc.layerById(layerId);
    if (!L || L->hasMask) return false;
    LayerInfo before = *L, after = *L; after.hasMask = true; after.maskEnabled = true;
    QImage m;
    const int frame = doc.currentFrame();
    if (!sel.isEmpty()) {
        m = QImage(doc.size(), QImage::Format_ARGB32_Premultiplied);
        m.fill(Qt::transparent);
        QPainter p(&m);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillPath(sel, Qt::white);
    }
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Добавить маску"),
        [d, after, m, frame] {
            d->setLayerInfo(after);
            if (!m.isNull()) d->setCel(frame, maskKey(after.id), m);
            d->setEditingMask(true); },
        [d, before] {
            d->setEditingMask(false);
            d->takeMasks(before.id);
            d->setLayerInfo(before); }));
    return true;
}

bool removeMask(Document& doc, int layerId, bool apply) {
    const LayerInfo* L = doc.layerById(layerId);
    if (!L || !L->hasMask) return false;
    LayerInfo before = *L, after = *L; after.hasMask = false;
    struct State { QVector<QImage> masks, cels, newCels; };
    auto st = std::make_shared<State>();
    for (int f = 0; f < doc.frameCount(); ++f) {
        st->masks.append(doc.cel(f, maskKey(layerId)));
        st->cels.append(doc.cel(f, layerId));
        QImage nc = st->cels.last();
        if (apply && !nc.isNull() && !st->masks.last().isNull()) {
            nc = nc.copy();
            QPainter p(&nc);
            p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            p.drawImage(0, 0, st->masks.last());
        }
        st->newCels.append(nc);
    }
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        apply ? QStringLiteral("Применить маску") : QStringLiteral("Удалить маску"),
        [d, st, after] {
            d->setEditingMask(false);
            d->takeMasks(after.id);
            for (int f = 0; f < d->frameCount(); ++f) if (!st->newCels[f].isNull()) d->setCel(f, after.id, st->newCels[f]);
            d->setLayerInfo(after); },
        [d, st, before] {
            for (int f = 0; f < d->frameCount(); ++f) if (!st->cels[f].isNull()) d->setCel(f, before.id, st->cels[f]);
            d->putMasks(before.id, st->masks);
            d->setLayerInfo(before);
            d->notifyCelChanged(d->currentFrame(), before.id, d->rect()); }));
    return true;
}

void setKey(Document& doc, int layerId, int frame, const Keyframe& k) {
    if (doc.layerIndexById(layerId) < 0 || frame < 0 || frame >= doc.frameCount()) return;
    const bool had = doc.frame(frame).keys.contains(layerId);
    const Keyframe old = doc.frame(frame).keys.value(layerId);
    if (had && old == k) return;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        had ? QStringLiteral("Изменить ключ") : QStringLiteral("Добавить ключ"),
        [d, layerId, frame, k] { d->setKey(frame, layerId, &k); },
        [d, layerId, frame, had, old] { d->setKey(frame, layerId, had ? &old : nullptr); }));
}

bool removeKey(Document& doc, int layerId, int frame) {
    if (frame < 0 || frame >= doc.frameCount() || !doc.frame(frame).keys.contains(layerId)) return false;
    const Keyframe old = doc.frame(frame).keys.value(layerId);
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Удалить ключ"),
        [d, layerId, frame] { d->setKey(frame, layerId, nullptr); },
        [d, layerId, frame, old] { d->setKey(frame, layerId, &old); }));
    return true;
}

void setLayerProps(Document& doc, const LayerInfo& newInfo, const QString& text) {
    const LayerInfo* old = doc.layerById(newInfo.id);
    if (!old || *old == newInfo) return;
    doc.undoStack()->push(new LayerPropsCommand(&doc, *old, newInfo, text));
}

void pushLayerProps(Document& doc, const LayerInfo& oldInfo, const LayerInfo& newInfo, const QString& text) {
    if (oldInfo == newInfo) return;
    doc.undoStack()->push(new LayerPropsCommand(&doc, oldInfo, newInfo, text));
}

int addFrame(Document& doc, bool copyPrevious) {
    const int idx = doc.currentFrame() + 1;
    const int prev = doc.currentFrame();
    Frame f;
    f.duration = doc.frame(prev).duration;
    if (copyPrevious) f.cels = doc.frame(prev).cels;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Новый кадр"),
        [d, f, idx] { d->insertFrame(idx, f); d->setCurrentFrame(idx); },
        [d, idx, prev] { d->takeFrame(idx); d->setCurrentFrame(prev); }));
    return idx;
}

int duplicateFrame(Document& doc, int index) {
    if (index < 0 || index >= doc.frameCount()) return -1;
    const Frame f = doc.frame(index);
    const int idx = index + 1;
    const int prev = doc.currentFrame();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Дублировать кадр"),
        [d, f, idx] { d->insertFrame(idx, f); d->setCurrentFrame(idx); },
        [d, idx, prev] { d->takeFrame(idx); d->setCurrentFrame(prev); }));
    return idx;
}

bool removeFrame(Document& doc, int index) {
    if (doc.frameCount() <= 1 || index < 0 || index >= doc.frameCount()) return false;
    auto st = std::make_shared<Frame>();
    const int prev = doc.currentFrame();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Удалить кадр"),
        [d, st, index] {
            *st = d->takeFrame(index);
            d->setCurrentFrame(qMin(index, d->frameCount() - 1));
        },
        [d, st, index, prev] {
            d->insertFrame(index, *st);
            d->setCurrentFrame(qMin(prev, d->frameCount() - 1));
        }));
    return true;
}

bool moveFrame(Document& doc, int from, int to) {
    if (from < 0 || to < 0 || from >= doc.frameCount() || to >= doc.frameCount() || from == to) return false;
    const int prev = doc.currentFrame();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Переместить кадр"),
        [d, from, to] { d->moveFrame(from, to); d->setCurrentFrame(to); },
        [d, from, to, prev] { d->moveFrame(to, from); d->setCurrentFrame(prev); }));
    return true;
}

void setFrameDuration(Document& doc, int index, int ticks) {
    if (index < 0 || index >= doc.frameCount()) return;
    ticks = qBound(1, ticks, 1000);
    const int old = doc.frame(index).duration;
    if (old == ticks) return;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Длительность кадра"),
        [d, index, ticks] { d->setFrameDuration(index, ticks); },
        [d, index, old] { d->setFrameDuration(index, old); }));
}

void setFps(Document& doc, int fps) {
    fps = qBound(1, fps, 120);
    const int old = doc.fps();
    if (old == fps) return;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Частота кадров"),
        [d, fps] { d->setFps(fps); },
        [d, old] { d->setFps(old); }));
}

void setClip(Document& doc, int from, int to, const QString& name, bool loop) {
    from = qBound(0, from, doc.frameCount() - 1);
    to = qBound(from, to, doc.frameCount() - 1);
    struct Old { QString clip; bool loop; };
    auto olds = std::make_shared<QVector<Old>>();
    for (int i = from; i <= to; ++i) olds->append({doc.frame(i).clip, doc.frame(i).clipLoop});
    Document* d = &doc;
    const QString n = name.trimmed();
    doc.undoStack()->push(new FnCommand(
        n.isEmpty() ? QStringLiteral("Снять клип") : QStringLiteral("Клип «%1»").arg(n),
        [d, from, to, n, loop] { for (int i = from; i <= to; ++i) d->setFrameClip(i, n, loop); },
        [d, from, olds] { for (int i = 0; i < olds->size(); ++i) d->setFrameClip(from + i, olds->at(i).clip, olds->at(i).loop); }));
}

void setPivot(Document& doc, double x, double y) {
    const double ox = doc.data().pivotX, oy = doc.data().pivotY;
    if (qFuzzyCompare(ox + 2, x + 2) && qFuzzyCompare(oy + 2, y + 2)) return;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Точка привязки"),
        [d, x, y] { d->setPivot(x, y); },
        [d, ox, oy] { d->setPivot(ox, oy); }));
}

bool flipLayer(Document& doc, int layerId, bool horizontal, bool allFrames) {
    const LayerInfo* L = doc.layerById(layerId);
    if (!L || L->isGroup || L->locked) return false;
    const int first = allFrames ? 0 : doc.currentFrame(), last = allFrames ? doc.frameCount() - 1 : doc.currentFrame();
    bool any = false;
    doc.undoStack()->beginMacro(horizontal ? QStringLiteral("Отразить слой по горизонтали") : QStringLiteral("Отразить слой по вертикали"));
    for (int f = first; f <= last; ++f) {
        const QImage src = doc.cel(f, layerId);
        if (src.isNull()) continue;
        CelEdit ed;
        if (!ed.begin(&doc, f, layerId)) continue;
        ed.image() = src.mirrored(horizontal, !horizontal);
        ed.touch(doc.rect());
        any |= ed.commit(QStringLiteral("Отразить"));
    }
    doc.undoStack()->endMacro();
    if (!any) doc.undoStack()->undo();   // ничего не изменилось — пустая макрокоманда не нужна
    return any;
}

int importSpriteSheet(Document& doc, const QImage& sheet, int columns, int rows, bool replaceEmptyFirst) {
    if (sheet.isNull() || columns < 1 || rows < 1) return 0;
    const int cw = sheet.width() / columns, ch = sheet.height() / rows;
    if (cw < 1 || ch < 1) return 0;
    const int layerId = doc.currentLayerId();
    const LayerInfo* L = doc.layerById(layerId);
    if (!L || L->isGroup) return 0;
    const QImage src = sheet.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // каждый кадр листа кладём по центру холста (если больше холста — уменьшаем с сохранением пропорций)
    QVector<QImage> cels;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columns; ++c) {
            QImage cel(doc.size(), QImage::Format_ARGB32_Premultiplied);
            cel.fill(Qt::transparent);
            QImage piece = src.copy(c * cw, r * ch, cw, ch);
            if (piece.width() > doc.width() || piece.height() > doc.height()) piece = piece.scaled(doc.size(), Qt::KeepAspectRatio, Qt::FastTransformation);
            QPainter p(&cel);
            p.drawImage((doc.width() - piece.width()) / 2, (doc.height() - piece.height()) / 2, piece);
            cels.append(cel);
        }
    const bool replaceFirst = replaceEmptyFirst && doc.frameCount() == 1 && [&] {
        for (auto it = doc.frame(0).cels.constBegin(); it != doc.frame(0).cels.constEnd(); ++it) {
            const QImage& im = it.value();
            if (im.isNull()) continue;
            for (int y = 0; y < im.height(); ++y) {
                const QRgb* row = reinterpret_cast<const QRgb*>(im.constScanLine(y));
                for (int x = 0; x < im.width(); ++x) if (qAlpha(row[x])) return false;
            }
        }
        return true;
    }();
    const int firstNew = replaceFirst ? 0 : doc.frameCount();
    const int prevFrame = doc.currentFrame();
    const int duration = doc.frame(doc.currentFrame()).duration;
    Document* d = &doc;
    auto oldFirst = std::make_shared<Frame>(doc.frame(0));
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Импорт спрайт-листа"),
        [d, cels, layerId, replaceFirst, duration, firstNew] {
            for (int i = 0; i < cels.size(); ++i) {
                if (replaceFirst && i == 0) { d->setCel(0, layerId, cels[0]); continue; }
                Frame f; f.duration = duration; f.cels.insert(layerId, cels[i]);
                d->insertFrame(firstNew + i, f);
            }
            d->setCurrentFrame(firstNew);
        },
        [d, cels, replaceFirst, oldFirst, firstNew, prevFrame] {
            for (int i = cels.size() - 1; i >= 0; --i) {
                if (replaceFirst && i == 0) { d->insertFrame(1, *oldFirst); d->takeFrame(0); continue; }   // сначала вставляем, потом убираем — документ не бывает пустым
                d->takeFrame(firstNew + i);
            }
            d->setCurrentFrame(qMin(prevFrame, d->frameCount() - 1));
        }));
    return cels.size();
}

void clearLayer(Document& doc, const QPainterPath& selection) {
    const int layerId = doc.paintTargetId();
    const int frame = doc.currentFrame();
    CelEdit ed;
    if (!ed.begin(&doc, frame, layerId)) return;
    {
        QImage& img = ed.image();
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        if (selection.isEmpty()) p.fillRect(img.rect(), Qt::black);
        else p.fillPath(selection, Qt::black);
    }
    QRect r = selection.isEmpty() ? doc.rect() : selection.boundingRect().toAlignedRect().adjusted(-1, -1, 1, 1);
    ed.touch(r);
    ed.commit(QStringLiteral("Очистить"));
}

}  // namespace edit
}  // namespace nexus

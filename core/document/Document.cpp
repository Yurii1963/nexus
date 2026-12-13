#include "core/document/Document.h"

#include <QtGlobal>

namespace nexus {

Document::Document(int width, int height, QObject* parent) : QObject(parent), undo_(this) {
    d_.width = qBound(1, width, kMaxSide);
    d_.height = qBound(1, height, kMaxSide);
    LayerInfo l;
    l.id = d_.nextLayerId++;
    l.name = QStringLiteral("Слой 1");
    d_.layers.append(l);
    d_.frames.append(Frame{});
    d_.currentLayerId = l.id;
    undo_.setUndoLimit(200);
}

Document::Document(const DocData& data, QObject* parent) : QObject(parent), d_(data), undo_(this) {
    if (d_.frames.isEmpty()) d_.frames.append(Frame{});
    if (d_.layers.isEmpty()) {
        LayerInfo l;
        l.id = d_.nextLayerId++;
        l.name = QStringLiteral("Слой 1");
        d_.layers.append(l);
    }
    if (layerIndexById(d_.currentLayerId) < 0) d_.currentLayerId = d_.layers.last().id;
    d_.currentFrame = qBound(0, d_.currentFrame, d_.frames.size() - 1);
    undo_.setUndoLimit(200);
}

int Document::layerIndexById(int id) const {
    for (int i = 0; i < d_.layers.size(); ++i)
        if (d_.layers[i].id == id) return i;
    return -1;
}

const LayerInfo* Document::layerById(int id) const {
    int i = layerIndexById(id);
    return i < 0 ? nullptr : &d_.layers[i];
}

QImage Document::cel(int frame, int layerId) const {
    if (frame < 0 || frame >= d_.frames.size()) return {};
    return d_.frames[frame].cels.value(layerId);
}

QImage& Document::celRef(int frame, int layerId) {
    Q_ASSERT(frame >= 0 && frame < d_.frames.size());
    QImage& img = d_.frames[frame].cels[layerId];
    if (img.isNull() || img.size() != size()) {
        img = QImage(size(), QImage::Format_ARGB32_Premultiplied);
        img.fill(layerId < 0 ? Qt::white : Qt::transparent);   // новая маска полностью открыта
    }
    return img;
}

void Document::setCel(int frame, int layerId, const QImage& img) {
    if (frame < 0 || frame >= d_.frames.size()) return;
    d_.frames[frame].cels.insert(layerId, img);
    emit celChanged(frame, layerId < 0 ? -layerId : layerId, rect());
}

void Document::notifyCelChanged(int frame, int layerId, const QRect& r) {
    emit celChanged(frame, layerId < 0 ? -layerId : layerId, r);
}

void Document::setCurrentFrame(int index) {
    index = qBound(0, index, d_.frames.size() - 1);
    if (index == d_.currentFrame) return;
    d_.currentFrame = index;
    emit currentFrameChanged(index);
}

void Document::setEditingMask(bool on) {
    const LayerInfo* L = layerById(d_.currentLayerId);
    const bool want = on && L && L->hasMask;
    if (want == editingMask_) return;
    editingMask_ = want;
    emit editTargetChanged();
}

void Document::setCurrentLayerId(int id) {
    if (id == d_.currentLayerId || layerIndexById(id) < 0) return;
    if (editingMask_) { editingMask_ = false; emit editTargetChanged(); }
    d_.currentLayerId = id;
    emit currentLayerChanged(id);
}

void Document::clampCurrent() {
    int f = qBound(0, d_.currentFrame, d_.frames.size() - 1);
    if (f != d_.currentFrame) {
        d_.currentFrame = f;
        emit currentFrameChanged(f);
    }
}

void Document::insertLayer(int index, const LayerInfo& info, const QVector<QImage>& cels, const QVector<QImage>& masks) {
    index = qBound(0, index, d_.layers.size());
    d_.layers.insert(index, info);
    for (int i = 0; i < d_.frames.size() && i < cels.size(); ++i)
        if (!cels[i].isNull()) d_.frames[i].cels.insert(info.id, cels[i]);
    for (int i = 0; i < d_.frames.size() && i < masks.size(); ++i)
        if (!masks[i].isNull()) d_.frames[i].cels.insert(maskKey(info.id), masks[i]);
    emit layersChanged();
}

QVector<QImage> Document::takeMasks(int layerId) {
    QVector<QImage> m;
    for (Frame& f : d_.frames) m.append(f.cels.take(maskKey(layerId)));
    return m;
}

void Document::putMasks(int layerId, const QVector<QImage>& masks) {
    for (int i = 0; i < d_.frames.size() && i < masks.size(); ++i)
        if (!masks[i].isNull()) d_.frames[i].cels.insert(maskKey(layerId), masks[i]);
}

QVector<QImage> Document::removeLayer(int index, LayerInfo* removed, QVector<QImage>* masks) {
    Q_ASSERT(index >= 0 && index < d_.layers.size());
    LayerInfo info = d_.layers.takeAt(index);
    if (removed) *removed = info;
    QVector<QImage> taken = takeMasks(info.id);
    if (masks) *masks = taken;
    if (editingMask_ && d_.currentLayerId == info.id) { editingMask_ = false; emit editTargetChanged(); }
    QVector<QImage> cels;
    cels.reserve(d_.frames.size());
    for (Frame& f : d_.frames) cels.append(f.cels.take(info.id));
    if (d_.currentLayerId == info.id && !d_.layers.isEmpty()) {
        d_.currentLayerId = d_.layers.at(qMin(index, d_.layers.size() - 1)).id;
        emit currentLayerChanged(d_.currentLayerId);
    }
    emit layersChanged();
    return cels;
}

void Document::moveLayer(int from, int to) {
    if (from < 0 || from >= d_.layers.size() || to < 0 || to >= d_.layers.size() || from == to) return;
    d_.layers.move(from, to);
    emit layersChanged();
}

void Document::setLayerInfo(const LayerInfo& info) {
    int i = layerIndexById(info.id);
    if (i < 0) return;
    d_.layers[i] = info;
    emit layerPropertiesChanged(info.id);
}

void Document::insertFrame(int index, const Frame& f) {
    index = qBound(0, index, d_.frames.size());
    d_.frames.insert(index, f);
    emit framesChanged();
}

Frame Document::takeFrame(int index) {
    Q_ASSERT(index >= 0 && index < d_.frames.size());
    Frame f = d_.frames.takeAt(index);
    clampCurrent();
    emit framesChanged();
    return f;
}

void Document::moveFrame(int from, int to) {
    if (from < 0 || from >= d_.frames.size() || to < 0 || to >= d_.frames.size() || from == to) return;
    d_.frames.move(from, to);
    emit framesChanged();
}

void Document::setFrameDuration(int index, int ticks) {
    if (index < 0 || index >= d_.frames.size()) return;
    d_.frames[index].duration = qBound(1, ticks, 1000);
    emit framesChanged();
}

void Document::setFps(int fps) {
    fps = qBound(1, fps, 120);
    if (fps == d_.fps) return;
    d_.fps = fps;
    emit fpsChanged(fps);
}

void Document::setKey(int frame, int layerId, const Keyframe* k) {
    if (frame < 0 || frame >= d_.frames.size()) return;
    if (k) d_.frames[frame].keys.insert(layerId, *k); else d_.frames[frame].keys.remove(layerId);
    emit keysChanged();
    emit celChanged(frame, layerId, rect());
}

void Document::setKeys(int layerId, const QVector<QPair<bool, Keyframe>>& perFrame) {
    for (int i = 0; i < d_.frames.size() && i < perFrame.size(); ++i) {
        if (perFrame[i].first) d_.frames[i].keys.insert(layerId, perFrame[i].second); else d_.frames[i].keys.remove(layerId);
    }
    emit keysChanged();
}

void Document::setFrameClip(int index, const QString& clip, bool loop) {
    if (index < 0 || index >= d_.frames.size()) return;
    d_.frames[index].clip = clip;
    d_.frames[index].clipLoop = loop;
    emit framesChanged();
}

void Document::setPivot(double x, double y) {
    d_.pivotX = x; d_.pivotY = y;
    emit pivotChanged();
}

}  // namespace nexus

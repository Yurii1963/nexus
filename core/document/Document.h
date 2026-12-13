#pragma once
#include <QObject>
#include <QPainterPath>
#include <QRect>
#include <QSize>
#include <QUndoStack>

#include "core/document/Layer.h"

namespace nexus {

struct DocData {
    int width = 0;
    int height = 0;
    int fps = 12;
    QVector<LayerInfo> layers;  // індекс 0 — нижній шар
    QVector<Frame> frames;
    int nextLayerId = 1;
    int currentFrame = 0;
    int currentLayerId = 0;
    double pivotX = -1, pivotY = -1;   ///< точка привязки спрайта (px); < 0 — по умолчанию: низ по центру

    QPointF effectivePivot() const { return QPointF(pivotX >= 0 ? pivotX : width / 2.0, pivotY >= 0 ? pivotY : double(height)); }
};

class Document : public QObject {
    Q_OBJECT
public:
    static constexpr int kMaxSide = 16384;

    Document(int width, int height, QObject* parent = nullptr);
    explicit Document(const DocData& data, QObject* parent = nullptr);

    const DocData& data() const { return d_; }
    DocData snapshot() const { return d_; }

    int width() const { return d_.width; }
    int height() const { return d_.height; }
    QSize size() const { return {d_.width, d_.height}; }
    QRect rect() const { return {0, 0, d_.width, d_.height}; }
    int fps() const { return d_.fps; }

    int layerCount() const { return d_.layers.size(); }
    const LayerInfo& layer(int index) const { return d_.layers.at(index); }
    int layerIndexById(int id) const;
    const LayerInfo* layerById(int id) const;
    int frameCount() const { return d_.frames.size(); }
    const Frame& frame(int index) const { return d_.frames.at(index); }

    QImage cel(int frame, int layerId) const;
    QImage& celRef(int frame, int layerId);
    void setCel(int frame, int layerId, const QImage& img);
    void notifyCelChanged(int frame, int layerId, const QRect& r);

    /// Что сейчас рисуют инструменты: пиксели слоя или его маска (ключ cels).
    int paintTargetId() const { return editingMask_ && layerById(d_.currentLayerId) && layerById(d_.currentLayerId)->hasMask ? maskKey(d_.currentLayerId) : d_.currentLayerId; }
    bool editingMask() const { return paintTargetId() < 0; }
    void setEditingMask(bool on);

    int currentFrame() const { return d_.currentFrame; }
    int currentLayerId() const { return d_.currentLayerId; }
    int currentLayerIndex() const { return layerIndexById(d_.currentLayerId); }
    void setCurrentFrame(int index);
    void setCurrentLayerId(int id);

    QUndoStack* undoStack() { return &undo_; }

    int allocateLayerId() { return d_.nextLayerId++; }
    void insertLayer(int index, const LayerInfo& info, const QVector<QImage>& celsPerFrame = {}, const QVector<QImage>& masksPerFrame = {});
    QVector<QImage> removeLayer(int index, LayerInfo* removed = nullptr, QVector<QImage>* masks = nullptr);
    QVector<QImage> takeMasks(int layerId);                       ///< убрать маску слоя из всех кадров (для undo)
    void putMasks(int layerId, const QVector<QImage>& masks);     ///< вернуть маски
    void moveLayer(int from, int to);
    void setLayerInfo(const LayerInfo& info);
    void insertFrame(int index, const Frame& f);
    Frame takeFrame(int index);
    void moveFrame(int from, int to);
    void setFrameDuration(int index, int ticks);
    void setFps(int fps);
    void setFrameClip(int index, const QString& clip, bool loop);
    void setPivot(double x, double y);
    /// Поставить (k != nullptr) или убрать ключ анимации слоя на кадре.
    void setKey(int frame, int layerId, const Keyframe* k);
    void setKeys(int layerId, const QVector<QPair<bool, Keyframe>>& perFrame);

signals:
    void layersChanged();
    void layerPropertiesChanged(int layerId);
    void framesChanged();
    void celChanged(int frame, int layerId, const QRect& rect);
    void currentFrameChanged(int index);
    void currentLayerChanged(int layerId);
    void editTargetChanged();
    void keysChanged();
    void pivotChanged();
    void fpsChanged(int fps);

private:
    void clampCurrent();
    DocData d_;
    QUndoStack undo_;
    bool editingMask_ = false;
};

}  // namespace nexus

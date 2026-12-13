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
    if (frame_ >= doc_->frameCount() || doc_->layerIndexById(layerId_) < 0) return;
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
    struct State { LayerInfo info; QVector<QImage> cels; int index = 0; };
    auto st = std::make_shared<State>();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Удалить слой"),
        [d, st, layerId] {
            st->index = d->layerIndexById(layerId);
            st->cels = d->removeLayer(st->index, &st->info);
        },
        [d, st] {
            d->insertLayer(st->index, st->info, st->cels);
            d->setCurrentLayerId(st->info.id);
        }));
    return true;
}

int duplicateLayer(Document& doc, int layerId) {
    const int idx = doc.layerIndexById(layerId);
    if (idx < 0) return -1;
    LayerInfo info = doc.layer(idx);
    info.id = doc.allocateLayerId();
    info.name += QStringLiteral(" (копия)");
    QVector<QImage> cels;
    for (int f = 0; f < doc.frameCount(); ++f) cels.append(doc.cel(f, layerId));
    const int prev = doc.currentLayerId();
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Дублировать слой"),
        [d, info, cels, idx] { d->insertLayer(idx + 1, info, cels); d->setCurrentLayerId(info.id); },
        [d, info, prev] {
            d->removeLayer(d->layerIndexById(info.id));
            d->setCurrentLayerId(prev);
        }));
    return info.id;
}

bool moveLayer(Document& doc, int layerId, int delta) {
    const int from = doc.layerIndexById(layerId);
    const int to = from + delta;
    if (from < 0 || to < 0 || to >= doc.layerCount()) return false;
    Document* d = &doc;
    doc.undoStack()->push(new FnCommand(
        QStringLiteral("Переместить слой"),
        [d, from, to] { d->moveLayer(from, to); },
        [d, from, to] { d->moveLayer(to, from); }));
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

void clearLayer(Document& doc, const QPainterPath& selection) {
    const int layerId = doc.currentLayerId();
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

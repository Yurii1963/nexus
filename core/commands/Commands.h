#pragma once
#include <QPainterPath>
#include <QUndoCommand>
#include <functional>

#include "core/document/Document.h"

namespace nexus {

class FnCommand : public QUndoCommand {
public:
    FnCommand(const QString& text, std::function<void()> redo, std::function<void()> undo)
        : QUndoCommand(text), redo_(std::move(redo)), undo_(std::move(undo)) {}
    void redo() override { redo_(); }
    void undo() override { undo_(); }
private:
    std::function<void()> redo_, undo_;
};

class PaintCommand : public QUndoCommand {
public:
    PaintCommand(Document* doc, int frame, int layerId, const QRect& rect,
                 const QImage& before, const QImage& after, const QString& text);
    void redo() override { apply(after_); }
    void undo() override { apply(before_); }
private:
    void apply(const QImage& img);
    Document* doc_;
    int frame_, layerId_;
    QRect rect_;
    QImage before_, after_;
};

class LayerPropsCommand : public QUndoCommand {
public:
    LayerPropsCommand(Document* doc, const LayerInfo& oldInfo, const LayerInfo& newInfo, const QString& text)
        : QUndoCommand(text), doc_(doc), old_(oldInfo), new_(newInfo) {}
    void redo() override { doc_->setLayerInfo(new_); }
    void undo() override { doc_->setLayerInfo(old_); }
private:
    Document* doc_;
    LayerInfo old_, new_;
};

namespace edit {

int addLayer(Document& doc, const QString& name = QString());
/// Новая группа над текущим слоем; wrapCurrent — сразу поместить в неё текущий слой.
int addGroup(Document& doc, bool wrapCurrent);
/// Поместить слой в группу (groupId = 0 — вынести в корень). false, если нельзя (цикл, не группа).
bool setParent(Document& doc, int layerId, int groupId);
/// Маска слоя. fromSelection пуст — маска открывает всё; иначе открыта только выделенная область (в текущем кадре).
bool addMask(Document& doc, int layerId, const QPainterPath& fromSelection = QPainterPath());
/// Удалить маску; apply — сначала применить её к пикселям слоя во всех кадрах.
bool removeMask(Document& doc, int layerId, bool apply);
/// Ключ анимации слоя на кадре (создать/заменить) и его удаление.
void setKey(Document& doc, int layerId, int frame, const Keyframe& k);
bool removeKey(Document& doc, int layerId, int frame);
bool removeLayer(Document& doc, int layerId);
int duplicateLayer(Document& doc, int layerId);
bool moveLayer(Document& doc, int layerId, int delta);  // +1 — выше
void setLayerProps(Document& doc, const LayerInfo& newInfo, const QString& text);
void pushLayerProps(Document& doc, const LayerInfo& oldInfo, const LayerInfo& newInfo, const QString& text);

int addFrame(Document& doc, bool copyPrevious);
int duplicateFrame(Document& doc, int index);
bool removeFrame(Document& doc, int index);
bool moveFrame(Document& doc, int from, int to);
void setFrameDuration(Document& doc, int index, int ticks);
void setFps(Document& doc, int fps);

/// Задать клип анимации для кадров from..to (включительно); пустое имя снимает клип.
void setClip(Document& doc, int from, int to, const QString& name, bool loop);
/// Точка привязки спрайта (px). x < 0 — вернуть значение по умолчанию.
void setPivot(Document& doc, double x, double y);
/// Отразить пиксели слоя по горизонтали/вертикали (в текущем кадре или во всех).
bool flipLayer(Document& doc, int layerId, bool horizontal, bool allFrames);
/// Нарезать картинку-спрайт-лист на кадры (columns × rows) и добавить их в конец. Первый пустой кадр документа заменяется.
int importSpriteSheet(Document& doc, const QImage& sheet, int columns, int rows, bool replaceEmptyFirst = true);

void clearLayer(Document& doc, const QPainterPath& selection);
/// Вставка готового изображения (импорт) новым слоем в текущем кадре.
int addLayerWithImage(Document& doc, const QString& name, const QImage& img);

}  // namespace edit
}  // namespace nexus

#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <cmath>

#include "core/application/EditorContext.h"
#include "core/commands/CelEdit.h"
#include "core/plugin_system/ModuleManager.h"
#include "modules/filters/Filters.h"
#include "modules/import_export/Exporter.h"

namespace nexus::ui {

class NewDocumentDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewDocumentDialog(QWidget* parent = nullptr);
    int docWidth() const { return w_->value(); }
    int docHeight() const { return h_->value(); }
    int fps() const { return fps_->value(); }
    bool whiteBackground() const { return bg_->currentIndex() == 1; }
    bool characterLayers() const { return character_->isChecked(); }
private:
    QSpinBox *w_, *h_, *fps_;
    QComboBox *preset_, *bg_;
    QCheckBox* character_;
};

/// Диалог фильтра с предпросмотром на холсте. OK — одна запись в истории, Отмена — ничего не меняется.
class FilterDialog : public QDialog {
    Q_OBJECT
public:
    FilterDialog(EditorContext& ctx, filters::Kind kind, QWidget* parent = nullptr);
    ~FilterDialog() override;
    void done(int r) override;
private:
    void schedulePreview();
    void preview();
    EditorContext& ctx_;
    filters::Kind kind_;
    CelEdit edit_;
    QSlider* s_[3] = {nullptr, nullptr, nullptr};
    QTimer timer_;
    bool active_ = false;
};

class GifOptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit GifOptionsDialog(QWidget* parent = nullptr);
    exporter::GifOptions options() const;
private:
    QCheckBox *transp_, *loop_;
    QComboBox* bg_;
};

class SpriteSheetDialog : public QDialog {
    Q_OBJECT
public:
    SpriteSheetDialog(int frames, QWidget* parent = nullptr);
    int columns() const { return cols_->value(); }
    int padding() const { return pad_->value(); }
private:
    QSpinBox *cols_, *pad_;
};

/// Управление модулями и сторонними плагинами.
class ModulesDialog : public QDialog {
    Q_OBJECT
public:
    ModulesDialog(ModuleManager& mm, const QString& pluginDir, QWidget* parent = nullptr);
    bool changed() const { return changed_; }
private:
    bool changed_ = false;
};

}  // namespace nexus::ui

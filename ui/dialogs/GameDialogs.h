#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QTableWidget>

#include "core/document/Document.h"
#include "modules/game_export/GameExport.h"

namespace nexus::ui {

/// Клипы анимации персонажа: idle, run, attack… Назначаются на диапазон кадров.
class ClipsDialog : public QDialog {
    Q_OBJECT
public:
    explicit ClipsDialog(Document* doc, QWidget* parent = nullptr);
private:
    void refresh();
    Document* doc_;
    QTableWidget* table_;
    QComboBox* name_;
    QSpinBox *from_, *to_;
    QCheckBox* loop_;
};

/// Точка привязки спрайта (pivot): откуда движок считает положение персонажа.
class PivotDialog : public QDialog {
    Q_OBJECT
public:
    explicit PivotDialog(const DocData& d, QWidget* parent = nullptr);
    QPointF pivot() const { return {x_->value(), y_->value()}; }
    bool isDefault() const { return default_->isChecked(); }
private:
    QDoubleSpinBox *x_, *y_;
    QCheckBox* default_;
};

class GameExportDialog : public QDialog {
    Q_OBJECT
public:
    GameExportDialog(const DocData& d, const QString& baseName, QWidget* parent = nullptr);
    gameexport::Options options() const;
private:
    void updateInfo();
    const DocData& d_;
    QComboBox* target_;
    QLineEdit *name_, *godotDir_;
    QSpinBox *cols_, *pad_, *scale_, *ppu_;
    QCheckBox* trim_;
    QLabel* info_;
    QWidget *godotRow_, *ppuRow_;
};

/// Нарезка готового спрайт-листа на кадры.
class SliceDialog : public QDialog {
    Q_OBJECT
public:
    SliceDialog(const QImage& sheet, QWidget* parent = nullptr);
    int columns() const { return cols_->value(); }
    int rows() const { return rows_->value(); }
private:
    void updateInfo();
    QImage sheet_;
    QSpinBox *cols_, *rows_;
    QLabel* info_;
};

}  // namespace nexus::ui

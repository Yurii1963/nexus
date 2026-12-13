#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QImage>
#include <QPolygonF>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QTimer>

#include "modules/paper/PaperImport.h"

namespace nexus::ui {

/// Виджет: фото листа с четырьмя перетаскиваемыми углами.
class QuadEditWidget : public QWidget {
    Q_OBJECT
public:
    explicit QuadEditWidget(QWidget* parent = nullptr);
    void setImage(const QImage& img, const QPolygonF& quad);
    void setEditable(bool e) { editable_ = e; update(); }
    QPolygonF quad() const { return quad_; }             ///< в пикселях фото
    void setQuad(const QPolygonF& q) { quad_ = q; update(); emit quadChanged(); }
    QSize sizeHint() const override { return {560, 440}; }
signals:
    void quadChanged();
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
private:
    QRectF imageRect() const;
    QPointF toWidget(QPointF p) const;
    QPointF toImage(QPointF p) const;
    QImage img_;
    QPolygonF quad_;
    int drag_ = -1;
    bool editable_ = true;
};

/// Результат-превью на шахматке.
class ResultPreview : public QWidget {
    Q_OBJECT
public:
    explicit ResultPreview(QWidget* parent = nullptr) : QWidget(parent) { setMinimumSize(200, 200); }
    void setImage(const QImage& img) { img_ = img; update(); }
    QSize sizeHint() const override { return {560, 440}; }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QImage img_;
};

/// Диалог «Импорт рисунка с бумаги».
class PaperImportDialog : public QDialog {
    Q_OBJECT
public:
    PaperImportDialog(const QImage& photo, QSize docSize, QWidget* parent = nullptr);
    paper::Options options() const;
    bool straighten() const { return straighten_->isChecked(); }
    QPolygonF quad() const { return quadW_->quad(); }
    bool fitToCanvas() const { return fit_->isChecked(); }
    QColor lineColor() const { return lineColor_; }
private:
    void schedulePreview();
    void updatePreview();
    void pickColor();
    QImage photo_, small_;
    double smallScale_ = 1;
    QSize docSize_;
    QTabBar* tabs_;
    QuadEditWidget* quadW_;
    ResultPreview* result_;
    QComboBox* mode_;
    QPushButton* colorBtn_;
    QCheckBox *autoSens_, *flatten_, *straighten_, *fit_;
    QSlider *sens_, *soft_;
    QSpinBox* speck_;
    QColor lineColor_ = Qt::black;
    QTimer timer_;
};

}  // namespace nexus::ui

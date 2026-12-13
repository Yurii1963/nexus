#include "ui/dialogs/PaperImportDialog.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <cmath>

namespace nexus::ui {

// ---------------------------------------------------------------- QuadEditWidget
QuadEditWidget::QuadEditWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(300, 240);
    setMouseTracking(true);
}
void QuadEditWidget::setImage(const QImage& img, const QPolygonF& quad) { img_ = img; quad_ = quad; update(); }

QRectF QuadEditWidget::imageRect() const {
    if (img_.isNull()) return {};
    const QRectF avail = QRectF(rect()).adjusted(14, 14, -14, -14);
    const double s = std::min(avail.width() / img_.width(), avail.height() / img_.height());
    const QSizeF sz(img_.width() * s, img_.height() * s);
    return QRectF(avail.center().x() - sz.width() / 2, avail.center().y() - sz.height() / 2, sz.width(), sz.height());
}
QPointF QuadEditWidget::toWidget(QPointF p) const {
    const QRectF r = imageRect();
    return QPointF(r.left() + p.x() * r.width() / img_.width(), r.top() + p.y() * r.height() / img_.height());
}
QPointF QuadEditWidget::toImage(QPointF p) const {
    const QRectF r = imageRect();
    return QPointF((p.x() - r.left()) * img_.width() / r.width(), (p.y() - r.top()) * img_.height() / r.height());
}

void QuadEditWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(30, 30, 34));
    if (img_.isNull()) return;
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(imageRect(), img_);
    if (quad_.size() < 4) return;
    QPolygonF w;
    for (const QPointF& q : quad_) w << toWidget(q);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(80, 200, 255), 2));
    p.setBrush(QColor(80, 200, 255, editable_ ? 28 : 0));
    p.drawPolygon(w);
    if (!editable_) return;
    for (const QPointF& q : w) { p.setBrush(Qt::white); p.setPen(QPen(QColor(20, 120, 200), 2)); p.drawEllipse(q, 7, 7); }
}

void QuadEditWidget::mousePressEvent(QMouseEvent* e) {
    if (!editable_ || quad_.size() < 4 || e->button() != Qt::LeftButton) return;
    double best = 18; drag_ = -1;
    for (int i = 0; i < 4; ++i) {
        const double d = QLineF(toWidget(quad_[i]), e->position()).length();
        if (d < best) { best = d; drag_ = i; }
    }
}
void QuadEditWidget::mouseMoveEvent(QMouseEvent* e) {
    if (drag_ < 0) return;
    QPointF p = toImage(e->position());
    p.setX(qBound(0.0, p.x(), double(img_.width()))); p.setY(qBound(0.0, p.y(), double(img_.height())));
    quad_[drag_] = p;
    update();
    emit quadChanged();
}
void QuadEditWidget::mouseReleaseEvent(QMouseEvent*) { drag_ = -1; }

// ---------------------------------------------------------------- ResultPreview
void ResultPreview::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(30, 30, 34));
    if (img_.isNull()) return;
    const QRectF avail = QRectF(rect()).adjusted(14, 14, -14, -14);
    const double s = std::min(avail.width() / img_.width(), avail.height() / img_.height());
    const QSizeF sz(img_.width() * s, img_.height() * s);
    const QRectF r(avail.center().x() - sz.width() / 2, avail.center().y() - sz.height() / 2, sz.width(), sz.height());
    p.setClipRect(r);
    for (int y = 0; y * 10 < r.height() + 10; ++y)
        for (int x = 0; x * 10 < r.width() + 10; ++x)
            p.fillRect(QRectF(r.left() + x * 10, r.top() + y * 10, 10, 10), ((x + y) & 1) ? QColor(110, 110, 116) : QColor(150, 150, 156));
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(r, img_);
}

// ---------------------------------------------------------------- PaperImportDialog
PaperImportDialog::PaperImportDialog(const QImage& photo, QSize docSize, QWidget* parent)
    : QDialog(parent), photo_(photo), docSize_(docSize) {
    setWindowTitle("Импорт рисунка с бумаги");
    resize(980, 640);

    smallScale_ = std::min(1.0, 900.0 / std::max(photo.width(), photo.height()));
    small_ = smallScale_ < 1 ? photo.scaled(photo.size() * smallScale_, Qt::KeepAspectRatio, Qt::SmoothTransformation) : photo;

    tabs_ = new QTabBar;
    tabs_->addTab("1. Лист на фото");
    tabs_->addTab("2. Результат");
    quadW_ = new QuadEditWidget;
    result_ = new ResultPreview;
    auto* stack = new QStackedWidget;
    stack->addWidget(quadW_);
    stack->addWidget(result_);

    bool found = false;
    const QPolygonF q = paper::detectPaperQuad(small_, &found);
    quadW_->setImage(small_, q);

    mode_ = new QComboBox;
    mode_->addItems({"Линии одним цветом", "С цветами"});
    colorBtn_ = new QPushButton("Цвет линий");
    autoSens_ = new QCheckBox("Подобрать автоматически"); autoSens_->setChecked(true);
    sens_ = new QSlider(Qt::Horizontal); sens_->setRange(2, 60); sens_->setValue(int(std::lround(paper::autoSensitivity(small_) * 100))); sens_->setEnabled(false);
    soft_ = new QSlider(Qt::Horizontal); soft_->setRange(0, 100); soft_->setValue(50);
    speck_ = new QSpinBox; speck_->setRange(0, 200); speck_->setValue(6); speck_->setSuffix(" px");
    flatten_ = new QCheckBox("Выровнять освещение"); flatten_->setChecked(true);
    straighten_ = new QCheckBox("Выпрямить лист по углам"); straighten_->setChecked(found);
    fit_ = new QCheckBox("Вписать в размер холста"); fit_->setChecked(true);
    auto* auto_ = new QPushButton("Найти лист заново");

    auto* form = new QFormLayout;
    form->addRow("Тип рисунка", mode_);
    form->addRow(colorBtn_);
    form->addRow("Чувствительность", sens_);
    form->addRow(autoSens_);
    form->addRow("Мягкость края", soft_);
    form->addRow("Убрать пятнышки до", speck_);
    form->addRow(flatten_);
    form->addRow(straighten_);
    form->addRow(auto_);
    form->addRow(fit_);

    auto* hint = new QLabel(found ? "Лист найден автоматически. Если рамка легла неточно — перетащите её углы на вкладке «Лист на фото»."
                                  : "Лист на фото не найден. При необходимости включите выпрямление и поставьте углы вручную.");
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#9aa;");
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Добавить слоем");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");

    auto* right = new QVBoxLayout;
    right->addLayout(form);
    right->addWidget(hint);
    right->addStretch();
    right->addWidget(buttons);
    auto* left = new QVBoxLayout;
    left->addWidget(tabs_);
    left->addWidget(stack, 1);
    auto* main = new QHBoxLayout(this);
    main->addLayout(left, 1);
    auto* rightW = new QWidget; rightW->setLayout(right); rightW->setFixedWidth(340);
    main->addWidget(rightW);

    timer_.setSingleShot(true);
    timer_.setInterval(150);
    connect(&timer_, &QTimer::timeout, this, &PaperImportDialog::updatePreview);
    connect(tabs_, &QTabBar::currentChanged, stack, &QStackedWidget::setCurrentIndex);
    connect(tabs_, &QTabBar::currentChanged, this, [this](int) { schedulePreview(); });
    connect(quadW_, &QuadEditWidget::quadChanged, this, &PaperImportDialog::schedulePreview);
    connect(mode_, &QComboBox::currentIndexChanged, this, [this](int i) { colorBtn_->setEnabled(i == 0); schedulePreview(); });
    connect(colorBtn_, &QPushButton::clicked, this, &PaperImportDialog::pickColor);
    connect(autoSens_, &QCheckBox::toggled, this, [this](bool on) {
        sens_->setEnabled(!on);
        if (on) sens_->setValue(int(std::lround(paper::autoSensitivity(small_) * 100)));
        schedulePreview(); });
    connect(sens_, &QSlider::valueChanged, this, &PaperImportDialog::schedulePreview);
    connect(soft_, &QSlider::valueChanged, this, &PaperImportDialog::schedulePreview);
    connect(speck_, &QSpinBox::valueChanged, this, &PaperImportDialog::schedulePreview);
    connect(flatten_, &QCheckBox::toggled, this, &PaperImportDialog::schedulePreview);
    connect(straighten_, &QCheckBox::toggled, this, [this](bool on) { quadW_->setEditable(on); schedulePreview(); });
    connect(auto_, &QPushButton::clicked, this, [this] {
        quadW_->setQuad(paper::detectPaperQuad(small_));
        straighten_->setChecked(true); });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    quadW_->setEditable(straighten_->isChecked());
    tabs_->setCurrentIndex(found ? 0 : 1);
    updatePreview();
}

paper::Options PaperImportDialog::options() const {
    paper::Options o;
    o.mode = mode_->currentIndex() == 0 ? paper::Options::Lines : paper::Options::Colors;
    o.lineColor = lineColor_;
    o.sensitivity = autoSens_->isChecked() ? -1 : sens_->value() / 100.0;
    o.softness = soft_->value() / 100.0;
    o.minSpeck = speck_->value();
    o.flattenLight = flatten_->isChecked();
    return o;
}

void PaperImportDialog::pickColor() {
    const QColor c = QColorDialog::getColor(lineColor_, this, "Цвет линий");
    if (!c.isValid()) return;
    lineColor_ = c;
    colorBtn_->setStyleSheet(QString("QPushButton{border-left:18px solid %1;}").arg(c.name()));
    schedulePreview();
}

void PaperImportDialog::schedulePreview() { timer_.start(); }

void PaperImportDialog::updatePreview() {
    QImage src = small_;
    if (straighten_->isChecked()) src = paper::correctPerspective(small_, quadW_->quad());
    result_->setImage(paper::extract(src, options()));
}

}  // namespace nexus::ui

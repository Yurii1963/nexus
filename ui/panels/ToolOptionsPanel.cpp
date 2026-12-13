#include "ui/panels/ToolOptionsPanel.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace nexus::ui {

ToolOptionsPanel::ToolOptionsPanel(EditorContext& ctx, QWidget* parent) : QWidget(parent), ctx_(ctx) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(8, 8, 8, 8);
    title_ = new QLabel;
    QFont f = title_->font();
    f.setBold(true);
    title_->setFont(f);
    outer->addWidget(title_);
    form_ = new QFormLayout;
    form_->setLabelAlignment(Qt::AlignLeft);
    outer->addLayout(form_);
    outer->addStretch();

    size_ = addSlider(QStringLiteral("Размер"), OptBrushSize, 1, 500, [this] { return ctx_.brush.size; }, [this](int v) { ctx_.brush.size = v; }, " px");
    addSlider(QStringLiteral("Жёсткость"), OptHardness, 0, 100, [this] { return ctx_.brush.hardness; }, [this](int v) { ctx_.brush.hardness = v; }, "%");
    addSlider(QStringLiteral("Непрозрачность"), OptOpacity, 1, 100, [this] { return ctx_.brush.opacity; }, [this](int v) { ctx_.brush.opacity = v; }, "%");
    addSlider(QStringLiteral("Поток"), OptFlow, 1, 100, [this] { return ctx_.brush.flow; }, [this](int v) { ctx_.brush.flow = v; }, "%");
    addSlider(QStringLiteral("Сглаживание"), OptSmoothing, 0, 95, [this] { return ctx_.brush.smoothing; }, [this](int v) { ctx_.brush.smoothing = v; }, "%");
    addSlider(QStringLiteral("Допуск заливки"), OptTolerance, 0, 255, [this] { return ctx_.tolerance; }, [this](int v) { ctx_.tolerance = v; });

    // форма наконечника + собственные кисти
    {
        auto* w = new QWidget;
        auto* h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        tip_ = new QComboBox;
        tip_->addItem(QStringLiteral("Круг"), int(BrushTip::Round));
        tip_->addItem(QStringLiteral("Квадрат"), int(BrushTip::Square));
        tip_->addItem(QStringLiteral("Ромб"), int(BrushTip::Diamond));
        tip_->addItem(QStringLiteral("Своя кисть"), int(BrushTip::Custom));
        auto* load = new QPushButton(QStringLiteral("Загрузить…"));
        load->setToolTip(QStringLiteral("Загрузить изображение как форму кисти (PNG с прозрачностью или чёрно-белое)"));
        h->addWidget(tip_, 1);
        h->addWidget(load);
        auto* lbl = new QLabel(QStringLiteral("Наконечник"));
        form_->addRow(lbl, w);
        rows_.push_back({lbl, w, OptTip});
        connect(tip_, &QComboBox::activated, this, [this](int i) {
            if (syncing_) return;
            const BrushTip t = BrushTip(tip_->itemData(i).toInt());
            if (t == BrushTip::Custom && ctx_.brush.customTip.isNull()) { loadCustomTip(); return; }
            ctx_.brush.tip = t;
            ctx_.settingsModified();
        });
        connect(load, &QPushButton::clicked, this, [this] { loadCustomTip(); });
        syncers_ << [this] { tip_->setCurrentIndex(tip_->findData(int(ctx_.brush.tip))); };
    }
    // градиент
    {
        gradKind_ = new QComboBox;
        gradKind_->addItem(QStringLiteral("Линейный"), int(GradientKind::Linear));
        gradKind_->addItem(QStringLiteral("Радиальный"), int(GradientKind::Radial));
        auto* l1 = new QLabel(QStringLiteral("Тип градиента"));
        form_->addRow(l1, gradKind_);
        rows_.push_back({l1, gradKind_, OptGradient});
        gradColors_ = new QComboBox;
        gradColors_->addItem(QStringLiteral("Основной → фоновый"), int(GradientColors::ForegroundToBackground));
        gradColors_->addItem(QStringLiteral("Основной → прозрачный"), int(GradientColors::ForegroundToTransparent));
        auto* l2 = new QLabel(QStringLiteral("Цвета"));
        form_->addRow(l2, gradColors_);
        rows_.push_back({l2, gradColors_, OptGradient});
        connect(gradKind_, &QComboBox::activated, this, [this](int i) { ctx_.gradientKind = GradientKind(gradKind_->itemData(i).toInt()); ctx_.settingsModified(); });
        connect(gradColors_, &QComboBox::activated, this, [this](int i) { ctx_.gradientColors = GradientColors(gradColors_->itemData(i).toInt()); ctx_.settingsModified(); });
        syncers_ << [this] {
            gradKind_->setCurrentIndex(gradKind_->findData(int(ctx_.gradientKind)));
            gradColors_->setCurrentIndex(gradColors_->findData(int(ctx_.gradientColors)));
        };
    }
    fill_ = new QCheckBox(QStringLiteral("Заливать цветом фона"));
    aa_ = new QCheckBox(QStringLiteral("Сглаживание краёв"));
    form_->addRow(fill_);
    form_->addRow(aa_);
    rows_.push_back({nullptr, fill_, OptShapeFill});
    rows_.push_back({nullptr, aa_, OptAntialias});
    connect(fill_, &QCheckBox::toggled, this, [this](bool b) { if (!syncing_) { ctx_.fillShapes = b; ctx_.settingsModified(); } });
    connect(aa_, &QCheckBox::toggled, this, [this](bool b) { if (!syncing_) { ctx_.antialias = b; ctx_.settingsModified(); } });
    syncers_ << [this] { fill_->setChecked(ctx_.fillShapes); aa_->setChecked(ctx_.antialias); };

    connect(&ctx_, &EditorContext::settingsChanged, this, [this] { sync(); });
    setTool(nullptr);
}

QSlider* ToolOptionsPanel::addSlider(const QString& title, int flag, int min, int max, std::function<int()> get,
                                     std::function<void(int)> set, const QString& suffix) {
    auto* w = new QWidget;
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto* s = new QSlider(Qt::Horizontal);
    s->setRange(min, max);
    auto* val = new QLabel;
    val->setMinimumWidth(52);
    val->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    h->addWidget(s, 1);
    h->addWidget(val);
    auto* lbl = new QLabel(title);
    form_->addRow(lbl, w);
    rows_.push_back({lbl, w, flag});
    connect(s, &QSlider::valueChanged, this, [this, set, val, suffix](int v) {
        val->setText(QString::number(v) + suffix);
        if (syncing_) return;
        set(v);
        ctx_.settingsModified();
    });
    syncers_ << [s, get, val, suffix] { s->setValue(get()); val->setText(QString::number(get()) + suffix); };
    return s;
}

void ToolOptionsPanel::sync() {
    syncing_ = true;
    for (auto& f : syncers_) f();
    syncing_ = false;
}

void ToolOptionsPanel::setTool(Tool* t) {
    title_->setText(t ? t->name() : QStringLiteral("Нет инструмента"));
    const int flags = t ? t->options() : 0;
    for (const Row& r : rows_) {
        const bool on = flags & r.flag;
        if (r.label) r.label->setVisible(on);
        r.widget->setVisible(on);
    }
    sync();
}

void ToolOptionsPanel::bumpSize(int delta) {
    if (!size_) return;
    const int cur = ctx_.brush.size;
    const int step = cur < 10 ? 1 : (cur < 50 ? 5 : 10);
    size_->setValue(qBound(1, cur + delta * step, 500));
}

void ToolOptionsPanel::loadCustomTip() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Форма кисти"), QString(),
                                                      QStringLiteral("Изображения (*.png *.jpg *.jpeg *.bmp *.webp)"));
    if (path.isEmpty()) { sync(); return; }
    QImage img(path);
    if (img.isNull()) { QMessageBox::warning(this, QStringLiteral("Форма кисти"), QStringLiteral("Не удалось прочитать изображение.")); sync(); return; }
    ctx_.brush.customTip = img;
    ctx_.brush.tip = BrushTip::Custom;
    ctx_.settingsModified();
}

}  // namespace nexus::ui

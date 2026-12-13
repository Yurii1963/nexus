#include "ui/panels/KeyframePanel.h"

#include <QFormLayout>
#include <QVBoxLayout>

#include "core/commands/Commands.h"

namespace nexus::ui {

namespace {
QDoubleSpinBox* spin(double lo, double hi, double step, const QString& suffix, int dec = 1) {
    auto* s = new QDoubleSpinBox;
    s->setRange(lo, hi); s->setSingleStep(step); s->setSuffix(suffix); s->setDecimals(dec);
    s->setKeyboardTracking(false);
    return s;
}
}  // namespace

KeyframePanel::KeyframePanel(EditorContext& ctx, QWidget* parent) : QWidget(parent), ctx_(ctx) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(6, 6, 6, 6);
    title_ = new QLabel;
    title_->setWordWrap(true);
    v->addWidget(title_);

    x_ = spin(-20000, 20000, 1, " px");
    y_ = spin(-20000, 20000, 1, " px");
    scale_ = spin(1, 10000, 5, " %", 0);
    rot_ = spin(-3600, 3600, 5, " °");
    opacity_ = spin(0, 100, 5, " %", 0);
    auto* form = new QFormLayout;
    form->addRow("Смещение X", x_);
    form->addRow("Смещение Y", y_);
    form->addRow("Масштаб", scale_);
    form->addRow("Поворот", rot_);
    form->addRow("Прозрачность", opacity_);
    v->addLayout(form);

    set_ = new QPushButton("Поставить ключ на этом кадре");
    del_ = new QPushButton("Удалить ключ");
    v->addWidget(set_);
    v->addWidget(del_);
    v->addWidget(new QLabel("Ключи слоя (двойной клик — перейти на кадр):"));
    list_ = new QListWidget;
    v->addWidget(list_, 1);
    auto* hint = new QLabel("Поворот и масштаб — вокруг центра холста. Между ключами значения меняются плавно; до первого и после последнего ключа слой остаётся как в крайнем ключе. Рисовать на слое лучше без смещения — на кадре без ключа.");
    hint->setWordWrap(true); hint->setStyleSheet("color:#8a9;");
    v->addWidget(hint);

    for (auto* s : {x_, y_, scale_, rot_, opacity_}) connect(s, &QDoubleSpinBox::valueChanged, this, [this] { if (!updating_) commit(); });
    connect(set_, &QPushButton::clicked, this, [this] { if (ctx_.document()) commit(); });
    connect(del_, &QPushButton::clicked, this, [this] {
        Document* d = ctx_.document();
        if (d) edit::removeKey(*d, d->currentLayerId(), d->currentFrame());
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        if (ctx_.document()) ctx_.document()->setCurrentFrame(it->data(Qt::UserRole).toInt()); });
    connect(&ctx_, &EditorContext::documentChanged, this, [this] { onDocumentChanged(); });
    onDocumentChanged();
}

void KeyframePanel::onDocumentChanged() {
    for (auto& c : conns_) disconnect(c);
    conns_.clear();
    if (Document* d = ctx_.document()) {
        auto r = [this] { refresh(); };
        conns_ << connect(d, &Document::currentFrameChanged, this, r);
        conns_ << connect(d, &Document::currentLayerChanged, this, r);
        conns_ << connect(d, &Document::keysChanged, this, r);
        conns_ << connect(d, &Document::layersChanged, this, r);
        conns_ << connect(d, &Document::framesChanged, this, r);
    }
    refresh();
}

Keyframe KeyframePanel::valuesFromControls() const {
    Keyframe k;
    k.x = x_->value(); k.y = y_->value(); k.scale = scale_->value() / 100.0; k.rotation = rot_->value(); k.opacity = opacity_->value() / 100.0;
    return k;
}

void KeyframePanel::commit() {
    Document* d = ctx_.document();
    if (!d) return;
    const LayerInfo* L = d->layerById(d->currentLayerId());
    if (!L) return;
    edit::setKey(*d, L->id, d->currentFrame(), valuesFromControls());
}

void KeyframePanel::refresh() {
    Document* d = ctx_.document();
    updating_ = true;
    list_->clear();
    const LayerInfo* L = d ? d->layerById(d->currentLayerId()) : nullptr;
    const bool on = L != nullptr;
    for (QWidget* w : {static_cast<QWidget*>(x_), static_cast<QWidget*>(y_), static_cast<QWidget*>(scale_), static_cast<QWidget*>(rot_),
                       static_cast<QWidget*>(opacity_), static_cast<QWidget*>(set_)}) w->setEnabled(on);
    if (!L) { title_->setText("Нет документа"); del_->setEnabled(false); updating_ = false; return; }
    QMap<int, Keyframe> keys;
    for (int i = 0; i < d->frameCount(); ++i)
        if (d->frame(i).keys.contains(L->id)) {
            keys.insert(i, d->frame(i).keys.value(L->id));
            auto* it = new QListWidgetItem(QStringLiteral("Кадр %1").arg(i + 1), list_);
            it->setData(Qt::UserRole, i);
            if (i == d->currentFrame()) list_->setCurrentItem(it);
        }
    const bool hasHere = d->frame(d->currentFrame()).keys.contains(L->id);
    const Keyframe k = evaluateKeys(keys, d->currentFrame());
    x_->setValue(k.x); y_->setValue(k.y); scale_->setValue(k.scale * 100); rot_->setValue(k.rotation); opacity_->setValue(k.opacity * 100);
    title_->setText(QStringLiteral("<b>%1</b>, кадр %2 — %3").arg(L->name.toHtmlEscaped()).arg(d->currentFrame() + 1)
                        .arg(hasHere ? "есть ключ" : (keys.isEmpty() ? "ключей нет" : "значения между ключами")));
    del_->setEnabled(hasHere);
    updating_ = false;
}

}  // namespace nexus::ui

#include "ui/panels/LayersPanel.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/commands/Commands.h"
#include "core/rendering/Compositor.h"
#include "ui/toolbars/IconFactory.h"

namespace nexus::ui {

namespace {
QToolButton* iconButton(const QString& icon, const QString& tip, QWidget* parent = nullptr) {
    auto* b = new QToolButton(parent);
    b->setIcon(nexus::ui::icon(icon));
    b->setToolTip(tip);
    b->setAutoRaise(true);
    b->setIconSize(QSize(18, 18));
    return b;
}

class LayerRow : public QWidget {
public:
    LayerRow(int id, QWidget* parent) : QWidget(parent), id_(id) {
        auto* h = new QHBoxLayout(this);
        h->setContentsMargins(4, 2, 4, 2);
        h->setSpacing(6);
        eye = iconButton("eye", QStringLiteral("Видимость"), this);
        lock = iconButton("unlock", QStringLiteral("Блокировка"), this);
        thumb = new QLabel(this);
        thumb->setFixedSize(40, 32);
        name = new QLabel(this);
        h->addWidget(eye);
        h->addWidget(thumb);
        h->addWidget(name, 1);
        h->addWidget(lock);
    }
    int id_;
    QToolButton *eye, *lock;
    QLabel *thumb, *name;
};
}  // namespace

LayersPanel::LayersPanel(EditorContext& ctx, QWidget* parent) : QWidget(parent), ctx_(ctx) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(4, 4, 4, 4);

    auto* bl = new QHBoxLayout;
    blend_ = new QComboBox;
    for (BlendMode m : allBlendModes()) blend_->addItem(blendModeName(m), int(m));
    blend_->setToolTip(QStringLiteral("Режим наложения"));
    bl->addWidget(new QLabel(QStringLiteral("Режим:")));
    bl->addWidget(blend_, 1);
    v->addLayout(bl);

    auto* ol = new QHBoxLayout;
    opacity_ = new QSlider(Qt::Horizontal);
    opacity_->setRange(0, 100);
    opacity_->setValue(100);
    auto* opLabel = new QLabel(QStringLiteral("100%"));
    opLabel->setMinimumWidth(36);
    ol->addWidget(new QLabel(QStringLiteral("Непрозр.:")));
    ol->addWidget(opacity_, 1);
    ol->addWidget(opLabel);
    v->addLayout(ol);

    list_ = new QListWidget;
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    list_->setUniformItemSizes(true);
    v->addWidget(list_, 1);

    auto* bar = new QHBoxLayout;
    auto* add = iconButton("plus", QStringLiteral("Новый слой"));
    auto* dup = iconButton("copy", QStringLiteral("Дублировать слой"));
    auto* up = iconButton("up", QStringLiteral("Выше"));
    auto* down = iconButton("down", QStringLiteral("Ниже"));
    auto* del = iconButton("trash", QStringLiteral("Удалить слой"));
    for (auto* b : {add, dup, up, down, del}) bar->addWidget(b);
    bar->addStretch();
    v->addLayout(bar);

    connect(add, &QToolButton::clicked, this, [this] { if (doc()) edit::addLayer(*doc()); });
    connect(dup, &QToolButton::clicked, this, [this] { if (doc()) edit::duplicateLayer(*doc(), doc()->currentLayerId()); });
    connect(up, &QToolButton::clicked, this, [this] { if (doc()) edit::moveLayer(*doc(), doc()->currentLayerId(), +1); });
    connect(down, &QToolButton::clicked, this, [this] { if (doc()) edit::moveLayer(*doc(), doc()->currentLayerId(), -1); });
    connect(del, &QToolButton::clicked, this, [this] { if (doc()) edit::removeLayer(*doc(), doc()->currentLayerId()); });

    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (updating_ || !doc() || row < 0 || row >= shownIds_.size()) return;
        doc()->setCurrentLayerId(shownIds_[row]);
    });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { if (doc()) rename(doc()->currentLayerId()); });

    connect(blend_, &QComboBox::activated, this, [this](int idx) {
        if (updating_ || !doc()) return;
        LayerInfo li = *doc()->layerById(doc()->currentLayerId());
        li.blend = BlendMode(blend_->itemData(idx).toInt());
        edit::setLayerProps(*doc(), li, QStringLiteral("Режим наложения"));
    });
    connect(opacity_, &QSlider::sliderPressed, this, [this] {
        if (!doc()) return;
        dragStart_ = *doc()->layerById(doc()->currentLayerId());
        dragging_ = true;
    });
    connect(opacity_, &QSlider::valueChanged, this, [this, opLabel](int v) {
        opLabel->setText(QStringLiteral("%1%").arg(v));
        if (updating_ || !doc()) return;
        LayerInfo li = *doc()->layerById(doc()->currentLayerId());
        if (!dragging_) {  // клавиатура / клик по дорожке: одна команда
            li.opacity = v / 100.0;
            edit::setLayerProps(*doc(), li, QStringLiteral("Непрозрачность слоя"));
        } else {           // перетаскивание: показываем вживую, запишем при отпускании
            li.opacity = v / 100.0;
            doc()->setLayerInfo(li);
        }
    });
    connect(opacity_, &QSlider::sliderReleased, this, [this] {
        if (!doc() || !dragging_) return;
        dragging_ = false;
        LayerInfo now = *doc()->layerById(dragStart_.id);
        if (now == dragStart_) return;
        doc()->setLayerInfo(dragStart_);  // откатываем "живое" значение и пишем команду
        edit::setLayerProps(*doc(), now, QStringLiteral("Непрозрачность слоя"));
    });

    thumbTimer_.setSingleShot(true);
    thumbTimer_.setInterval(250);
    connect(&thumbTimer_, &QTimer::timeout, this, [this] { refreshThumbs(); });

    connect(&ctx_, &EditorContext::documentChanged, this, [this] { onDocumentChanged(); });
    onDocumentChanged();
}

int LayersPanel::currentId() const { return doc() ? doc()->currentLayerId() : -1; }

void LayersPanel::onDocumentChanged() {
    for (auto& c : conns_) disconnect(c);
    conns_.clear();
    if (Document* d = doc()) {
        conns_ << connect(d, &Document::layersChanged, this, [this] { rebuild(); });
        conns_ << connect(d, &Document::layerPropertiesChanged, this, [this] { refreshStates(); syncControls(); });
        conns_ << connect(d, &Document::currentLayerChanged, this, [this] { rebuild(); });
        conns_ << connect(d, &Document::currentFrameChanged, this, [this] { thumbTimer_.start(); });
        conns_ << connect(d, &Document::celChanged, this, [this] { thumbTimer_.start(); });
    }
    rebuild();
}

void LayersPanel::rebuild() {
    updating_ = true;
    list_->clear();
    shownIds_.clear();
    if (Document* d = doc()) {
        for (int i = d->layerCount() - 1; i >= 0; --i) {  // верхний слой — первым
            const LayerInfo& L = d->layer(i);
            auto* item = new QListWidgetItem(list_);
            item->setSizeHint(QSize(0, 40));
            auto* row = new LayerRow(L.id, list_);
            list_->setItemWidget(item, row);
            const int id = L.id;
            connect(row->eye, &QToolButton::clicked, this, [this, id] { toggleVisible(id); });
            connect(row->lock, &QToolButton::clicked, this, [this, id] { toggleLock(id); });
            shownIds_ << id;
            if (id == d->currentLayerId()) list_->setCurrentRow(shownIds_.size() - 1);
        }
    }
    updating_ = false;
    refreshStates();
    refreshThumbs();
    syncControls();
}

void LayersPanel::refreshStates() {
    Document* d = doc();
    if (!d) return;
    for (int r = 0; r < list_->count(); ++r) {
        auto* row = static_cast<LayerRow*>(list_->itemWidget(list_->item(r)));
        if (!row) continue;
        const LayerInfo* L = d->layerById(row->id_);
        if (!L) continue;
        row->name->setText(L->name);
        row->eye->setIcon(icon(L->visible ? "eye" : "eyeoff"));
        row->lock->setIcon(icon(L->locked ? "lock" : "unlock"));
        row->name->setEnabled(L->visible);
    }
}

void LayersPanel::refreshThumbs() {
    Document* d = doc();
    if (!d) return;
    for (int r = 0; r < list_->count(); ++r) {
        auto* row = static_cast<LayerRow*>(list_->itemWidget(list_->item(r)));
        if (!row) continue;
        QPixmap pm(40, 32);
        pm.fill(QColor(0x3a, 0x3d, 0x44));
        QPainter p(&pm);
        const QImage cel = d->cel(d->currentFrame(), row->id_);
        if (!cel.isNull()) {
            const QImage s = cel.scaled(40, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.drawImage((40 - s.width()) / 2, (32 - s.height()) / 2, s);
        }
        row->thumb->setPixmap(pm);
    }
}

void LayersPanel::syncControls() {
    Document* d = doc();
    updating_ = true;
    const LayerInfo* L = d ? d->layerById(d->currentLayerId()) : nullptr;
    opacity_->setEnabled(L);
    blend_->setEnabled(L);
    if (L) {
        opacity_->setValue(int(std::lround(L->opacity * 100)));
        blend_->setCurrentIndex(blend_->findData(int(L->blend)));
    }
    updating_ = false;
}

void LayersPanel::toggleVisible(int id) {
    if (!doc()) return;
    LayerInfo li = *doc()->layerById(id);
    li.visible = !li.visible;
    edit::setLayerProps(*doc(), li, li.visible ? QStringLiteral("Показать слой") : QStringLiteral("Скрыть слой"));
}
void LayersPanel::toggleLock(int id) {
    if (!doc()) return;
    LayerInfo li = *doc()->layerById(id);
    li.locked = !li.locked;
    edit::setLayerProps(*doc(), li, li.locked ? QStringLiteral("Заблокировать слой") : QStringLiteral("Разблокировать слой"));
}
void LayersPanel::rename(int id) {
    if (!doc()) return;
    LayerInfo li = *doc()->layerById(id);
    bool ok = false;
    const QString n = QInputDialog::getText(this, QStringLiteral("Переименовать слой"), QStringLiteral("Имя слоя:"), QLineEdit::Normal, li.name, &ok).trimmed();
    if (!ok || n.isEmpty() || n == li.name) return;
    li.name = n;
    edit::setLayerProps(*doc(), li, QStringLiteral("Переименовать слой"));
}

}  // namespace nexus::ui

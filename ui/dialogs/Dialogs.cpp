#include "ui/dialogs/Dialogs.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QHeaderView>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace nexus::ui {

// ---------------------------------------------------------------- NewDocument
NewDocumentDialog::NewDocumentDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Новый документ"));
    auto* f = new QFormLayout(this);
    preset_ = new QComboBox;
    struct P { const char* n; int w, h; };
    const P presets[] = {{"Свой размер", 0, 0}, {"Спрайт 32 × 32", 32, 32}, {"Спрайт 64 × 64", 64, 64}, {"Пиксель-арт 128 × 128", 128, 128},
                         {"Иконка 256 × 256", 256, 256}, {"HD 1280 × 720", 1280, 720}, {"Full HD 1920 × 1080", 1920, 1080}, {"Квадрат 1080 × 1080", 1080, 1080},
                         {"4K 3840 × 2160", 3840, 2160}};
    for (const P& p : presets) preset_->addItem(QString::fromUtf8(p.n), QSize(p.w, p.h));
    w_ = new QSpinBox; w_->setRange(1, Document::kMaxSide); w_->setValue(800); w_->setSuffix(" px");
    h_ = new QSpinBox; h_->setRange(1, Document::kMaxSide); h_->setValue(600); h_->setSuffix(" px");
    fps_ = new QSpinBox; fps_->setRange(1, 120); fps_->setValue(12);
    bg_ = new QComboBox; bg_->addItems({QStringLiteral("Прозрачный"), QStringLiteral("Белый")});
    f->addRow(QStringLiteral("Шаблон"), preset_);
    f->addRow(QStringLiteral("Ширина"), w_);
    f->addRow(QStringLiteral("Высота"), h_);
    f->addRow(QStringLiteral("Кадров в секунду"), fps_);
    f->addRow(QStringLiteral("Фон"), bg_);
    character_ = new QCheckBox(QStringLiteral("Заготовка персонажа: слои Тело, Тень, Одежда, Контур"));
    f->addRow(character_);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(preset_, &QComboBox::activated, this, [this](int i) {
        const QSize s = preset_->itemData(i).toSize();
        if (s.width() > 0) { w_->setValue(s.width()); h_->setValue(s.height()); }
    });
}

// ---------------------------------------------------------------- Filter
FilterDialog::FilterDialog(EditorContext& ctx, filters::Kind kind, QWidget* parent) : QDialog(parent), ctx_(ctx), kind_(kind) {
    const auto& fi = filters::info(kind);
    setWindowTitle(fi.name);
    setModal(true);
    auto* f = new QFormLayout(this);
    struct S { QString name; int mn, mx, df; };
    const S defs[3] = {{fi.param1, fi.min1, fi.max1, fi.def1}, {fi.param2, fi.min2, fi.max2, fi.def2}, {fi.param3, fi.min3, fi.max3, fi.def3}};
    for (int i = 0; i < 3; ++i) {
        if (defs[i].name.isEmpty()) continue;
        auto* row = new QWidget;
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        s_[i] = new QSlider(Qt::Horizontal);
        s_[i]->setRange(defs[i].mn, defs[i].mx);
        s_[i]->setValue(defs[i].df);
        s_[i]->setMinimumWidth(220);
        auto* val = new QLabel(QString::number(defs[i].df));
        val->setMinimumWidth(36);
        h->addWidget(s_[i], 1);
        h->addWidget(val);
        f->addRow(defs[i].name, row);
        connect(s_[i], &QSlider::valueChanged, this, [this, val](int v) { val->setText(QString::number(v)); schedulePreview(); });
    }
    if (!s_[0]) f->addRow(new QLabel(QStringLiteral("У этого фильтра нет параметров.")));
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    timer_.setSingleShot(true);
    timer_.setInterval(60);
    connect(&timer_, &QTimer::timeout, this, [this] { preview(); });

    Document* d = ctx_.document();
    active_ = d && edit_.begin(d, d->currentFrame(), d->currentLayerId());
    if (active_) preview();
}

FilterDialog::~FilterDialog() { if (active_) { edit_.cancel(); active_ = false; } }

void FilterDialog::schedulePreview() { timer_.start(); }

void FilterDialog::preview() {
    if (!active_) return;
    filters::Params p;
    p.a = s_[0] ? s_[0]->value() : 0;
    p.b = s_[1] ? s_[1]->value() : 0;
    p.c = s_[2] ? s_[2]->value() : 0;
    const QImage out = filters::apply(edit_.base(), kind_, p);
    Document* d = ctx_.document();
    {
        QPainter pr(&edit_.image());
        pr.setCompositionMode(QPainter::CompositionMode_Source);
        if (ctx_.hasSelection()) {
            pr.drawImage(0, 0, edit_.base());  // вне выделения — исходное
            pr.setRenderHint(QPainter::Antialiasing, true);
            pr.setClipPath(ctx_.selection());
        }
        pr.drawImage(0, 0, out);
    }
    edit_.touch(d->rect());
}

void FilterDialog::done(int r) {
    timer_.stop();
    if (active_) {
        if (r == QDialog::Accepted) { preview(); edit_.commit(filters::info(kind_).name); }
        else edit_.cancel();
        active_ = false;
    }
    QDialog::done(r);
}

// ---------------------------------------------------------------- GIF options
GifOptionsDialog::GifOptionsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Параметры GIF"));
    auto* f = new QFormLayout(this);
    transp_ = new QCheckBox(QStringLiteral("Сохранять прозрачность"));
    transp_->setChecked(true);
    loop_ = new QCheckBox(QStringLiteral("Бесконечный цикл"));
    loop_->setChecked(true);
    bg_ = new QComboBox;
    bg_->addItems({QStringLiteral("Белый"), QStringLiteral("Чёрный")});
    f->addRow(transp_);
    f->addRow(loop_);
    f->addRow(QStringLiteral("Фон (если без прозрачности)"), bg_);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(transp_, &QCheckBox::toggled, bg_, &QWidget::setDisabled);
    bg_->setEnabled(false);
}

exporter::GifOptions GifOptionsDialog::options() const {
    exporter::GifOptions o;
    o.transparency = transp_->isChecked();
    o.loop = loop_->isChecked();
    o.background = bg_->currentIndex() == 0 ? QColor(Qt::white) : QColor(Qt::black);
    return o;
}

// ---------------------------------------------------------------- Sprite sheet
SpriteSheetDialog::SpriteSheetDialog(int frames, QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Спрайт-лист"));
    auto* f = new QFormLayout(this);
    cols_ = new QSpinBox; cols_->setRange(1, qMax(1, frames)); cols_->setValue(qMax(1, int(std::ceil(std::sqrt(double(frames))))));
    pad_ = new QSpinBox; pad_->setRange(0, 64); pad_->setSuffix(" px");
    f->addRow(QStringLiteral("Столбцов (кадров: %1)").arg(frames), cols_);
    f->addRow(QStringLiteral("Отступ между кадрами"), pad_);
    f->addRow(new QLabel(QStringLiteral("Рядом сохранится .json с координатами и длительностью кадров.")));
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

// ---------------------------------------------------------------- Modules
ModulesDialog::ModulesDialog(ModuleManager& mm, const QString& pluginDir, QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Модули и плагины"));
    resize(560, 420);
    auto* v = new QVBoxLayout(this);
    v->addWidget(new QLabel(QStringLiteral("<b>Модули</b> — отключённые модули скрывают свои инструменты после перезапуска.")));
    auto* tree = new QTreeWidget;
    tree->setHeaderLabels({QStringLiteral("Модуль"), QStringLiteral("Версия"), QStringLiteral("Инструменты")});
    tree->setRootIsDecorated(false);
    for (const auto& m : mm.modules()) {
        auto* it = new QTreeWidgetItem(tree);
        it->setText(0, m->name() + (m->isRequired() ? QStringLiteral(" (обязательный)") : QString()));
        it->setText(1, m->version());
        QStringList names;
        for (const auto& t : m->tools()) names << t.name;
        it->setText(2, names.join(", "));
        it->setData(0, Qt::UserRole, m->id());
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(0, mm.isEnabled(m->id()) ? Qt::Checked : Qt::Unchecked);
        if (m->isRequired()) it->setFlags(it->flags() & ~Qt::ItemIsEnabled);
    }
    tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    v->addWidget(tree, 1);
    connect(tree, &QTreeWidget::itemChanged, this, [this, &mm](QTreeWidgetItem* it, int) {
        mm.setEnabled(it->data(0, Qt::UserRole).toString(), it->checkState(0) == Qt::Checked);
        changed_ = true;
    });

    v->addWidget(new QLabel(QStringLiteral("<b>Сторонние плагины</b> (папка: %1).<br>Плагин загружается только после вашего явного разрешения для конкретного файла; "
                                           "при замене файла разрешение сбрасывается.").arg(QDir::toNativeSeparators(pluginDir))));
    auto* pl = new QTreeWidget;
    pl->setHeaderLabels({QStringLiteral("Файл"), QStringLiteral("SHA-256"), QStringLiteral("Разрешён")});
    pl->setRootIsDecorated(false);
    const QStringList filters = {"*.dll", "*.so", "*.dylib"};
    for (const QFileInfo& fi : QDir(pluginDir).entryInfoList(filters, QDir::Files)) {
        const QString sha = ModuleManager::fileSha256(fi.absoluteFilePath());
        auto* it = new QTreeWidgetItem(pl);
        it->setText(0, fi.fileName());
        it->setText(1, sha.left(16) + "…");
        it->setToolTip(1, sha);
        it->setData(0, Qt::UserRole, sha);
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(2, ModuleManager::isTrusted(sha) ? Qt::Checked : Qt::Unchecked);
    }
    if (pl->topLevelItemCount() == 0) new QTreeWidgetItem(pl, QStringList{QStringLiteral("Плагины не найдены")});
    pl->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    v->addWidget(pl, 1);
    connect(pl, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* it, int col) {
        if (col != 2) return;
        const bool on = it->checkState(2) == Qt::Checked;
        if (on && QMessageBox::warning(this, QStringLiteral("Разрешить плагин"),
                QStringLiteral("Плагин выполняет код с правами программы. Разрешайте только файлы из доверенных источников.\n\nРазрешить «%1»?").arg(it->text(0)),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
            QSignalBlocker b(it->treeWidget());
            it->setCheckState(2, Qt::Unchecked);
            return;
        }
        ModuleManager::setTrusted(it->data(0, Qt::UserRole).toString(), on);
        changed_ = true;
    });
    v->addWidget(new QLabel(QStringLiteral("Изменения вступают в силу после перезапуска.")));
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Close);
    v->addWidget(bb);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::clicked, this, &QDialog::accept);
}

}  // namespace nexus::ui

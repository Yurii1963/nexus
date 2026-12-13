#include "ui/dialogs/GameDialogs.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QVBoxLayout>

#include "core/commands/Commands.h"

namespace nexus::ui {

// ---------------------------------------------------------------- Clips
ClipsDialog::ClipsDialog(Document* doc, QWidget* parent) : QDialog(parent), doc_(doc) {
    setWindowTitle("Клипы анимации");
    resize(520, 440);
    auto* v = new QVBoxLayout(this);
    v->addWidget(new QLabel("Клип — именованный отрезок кадров (idle, run, attack…). Игровые движки получают их как отдельные анимации.\nКадры без клипа попадают в клип «anim»."));
    table_ = new QTableWidget(0, 4);
    table_->setHorizontalHeaderLabels({"Клип", "С кадра", "По кадр", "Цикл"});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    v->addWidget(table_, 1);

    name_ = new QComboBox; name_->setEditable(true);
    name_->addItems({"idle", "walk", "run", "jump", "fall", "attack", "hurt", "death"});
    from_ = new QSpinBox; to_ = new QSpinBox;
    from_->setRange(1, qMax(1, doc->frameCount())); to_->setRange(1, qMax(1, doc->frameCount()));
    from_->setValue(doc->currentFrame() + 1); to_->setValue(doc->currentFrame() + 1);
    loop_ = new QCheckBox("Зациклить"); loop_->setChecked(true);
    auto* form = new QFormLayout;
    form->addRow("Имя клипа", name_);
    auto* range = new QHBoxLayout; range->addWidget(from_); range->addWidget(new QLabel("…")); range->addWidget(to_); range->addStretch();
    form->addRow("Кадры", range);
    form->addRow(loop_);
    v->addLayout(form);
    auto* row = new QHBoxLayout;
    auto* assign = new QPushButton("Назначить клип кадрам");
    auto* clear = new QPushButton("Снять клип с кадров");
    auto* close = new QPushButton("Закрыть");
    row->addWidget(assign); row->addWidget(clear); row->addStretch(); row->addWidget(close);
    v->addLayout(row);

    connect(assign, &QPushButton::clicked, this, [this] {
        const QString n = name_->currentText().trimmed();
        if (n.isEmpty()) return;
        edit::setClip(*doc_, qMin(from_->value(), to_->value()) - 1, qMax(from_->value(), to_->value()) - 1, n, loop_->isChecked());
        refresh(); });
    connect(clear, &QPushButton::clicked, this, [this] {
        edit::setClip(*doc_, qMin(from_->value(), to_->value()) - 1, qMax(from_->value(), to_->value()) - 1, QString(), true);
        refresh(); });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(table_, &QTableWidget::currentCellChanged, this, [this](int r) {
        if (r < 0) return;
        name_->setCurrentText(table_->item(r, 0)->text());
        from_->setValue(table_->item(r, 1)->text().toInt());
        to_->setValue(table_->item(r, 2)->text().toInt());
        loop_->setChecked(table_->item(r, 3)->text() == "да"); });
    refresh();
}

void ClipsDialog::refresh() {
    table_->setRowCount(0);
    for (const auto& c : gameexport::clipsOf(doc_->data())) {
        const int r = table_->rowCount();
        table_->insertRow(r);
        table_->setItem(r, 0, new QTableWidgetItem(c.name));
        table_->setItem(r, 1, new QTableWidgetItem(QString::number(c.from + 1)));
        table_->setItem(r, 2, new QTableWidgetItem(QString::number(c.to + 1)));
        table_->setItem(r, 3, new QTableWidgetItem(c.loop ? "да" : "нет"));
    }
}

// ---------------------------------------------------------------- Pivot
PivotDialog::PivotDialog(const DocData& d, QWidget* parent) : QDialog(parent) {
    setWindowTitle("Точка привязки (pivot)");
    auto* f = new QFormLayout(this);
    const QPointF p = d.effectivePivot();
    x_ = new QDoubleSpinBox; x_->setRange(-d.width * 2.0, d.width * 3.0); x_->setValue(p.x()); x_->setSuffix(" px");
    y_ = new QDoubleSpinBox; y_->setRange(-d.height * 2.0, d.height * 3.0); y_->setValue(p.y()); y_->setSuffix(" px");
    default_ = new QCheckBox("По умолчанию: низ по центру (ноги персонажа)");
    default_->setChecked(d.pivotX < 0);
    auto* presets = new QComboBox;
    presets->addItems({"Быстрый выбор…", "Низ по центру", "Центр", "Верх по центру", "Левый верхний угол"});
    f->addRow("Готовые положения", presets);
    f->addRow("X (от левого края)", x_);
    f->addRow("Y (от верхнего края)", y_);
    f->addRow(default_);
    f->addRow(new QLabel("Точка показывается на холсте перекрестием (Вид → Точка привязки).\nДвижок будет ставить персонажа этой точкой в нужное место."));
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const double w = d.width, h = d.height;
    connect(presets, &QComboBox::activated, this, [=](int i) {
        const QPointF v[] = {{0, 0}, {w / 2, h}, {w / 2, h / 2}, {w / 2, 0}, {0, 0}};
        if (i <= 0) return;
        x_->setValue(v[i].x()); y_->setValue(v[i].y()); default_->setChecked(i == 1); });
    connect(x_, &QDoubleSpinBox::valueChanged, this, [this] { default_->setChecked(false); });
    connect(y_, &QDoubleSpinBox::valueChanged, this, [this] { default_->setChecked(false); });
}

// ---------------------------------------------------------------- Game export
GameExportDialog::GameExportDialog(const DocData& d, const QString& baseName, QWidget* parent) : QDialog(parent), d_(d) {
    setWindowTitle("Экспорт для игры");
    auto* f = new QFormLayout(this);
    target_ = new QComboBox;
    target_->addItem("Godot 4 (SpriteFrames .tres)", int(gameexport::Target::Godot));
    target_->addItem("Unity (скрипт-импортёр .cs)", int(gameexport::Target::Unity));
    target_->addItem("Универсальный: PNG + JSON", int(gameexport::Target::Generic));
    name_ = new QLineEdit(baseName);
    cols_ = new QSpinBox; cols_->setRange(0, 256); cols_->setSpecialValueText("авто"); cols_->setValue(0);
    pad_ = new QSpinBox; pad_->setRange(0, 64); pad_->setValue(1); pad_->setSuffix(" px");
    scale_ = new QSpinBox; scale_->setRange(1, 16); scale_->setValue(1); scale_->setPrefix("×");
    trim_ = new QCheckBox("Обрезать пустые поля (общая рамка для всех кадров)"); trim_->setChecked(true);
    godotDir_ = new QLineEdit("res://"); godotDir_->setToolTip("Папка внутри проекта Godot, куда вы положите файлы");
    ppu_ = new QSpinBox; ppu_->setRange(1, 1024); ppu_->setValue(16);
    f->addRow("Движок", target_);
    f->addRow("Имя файлов", name_);
    f->addRow("Столбцов в листе", cols_);
    f->addRow("Зазор между кадрами", pad_);
    f->addRow("Увеличение (без сглаживания)", scale_);
    f->addRow(trim_);
    godotRow_ = godotDir_; ppuRow_ = ppu_;
    f->addRow("Путь в проекте Godot", godotDir_);
    f->addRow("Pixels Per Unit (Unity)", ppu_);
    info_ = new QLabel; info_->setWordWrap(true); info_->setStyleSheet("color:#9aa;");
    f->addRow(info_);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText("Выбрать папку и экспортировать…");
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto upd = [this] { updateInfo(); };
    connect(target_, &QComboBox::currentIndexChanged, this, upd);
    connect(scale_, &QSpinBox::valueChanged, this, upd);
    connect(trim_, &QCheckBox::toggled, this, upd);
    updateInfo();
}

void GameExportDialog::updateInfo() {
    const auto t = gameexport::Target(target_->currentData().toInt());
    godotDir_->setEnabled(t == gameexport::Target::Godot);
    ppu_->setEnabled(t == gameexport::Target::Unity);
    QRect b(0, 0, d_.width, d_.height);
    if (trim_->isChecked()) { const QRect c = gameexport::contentBounds(d_); if (!c.isEmpty()) b = c; }
    QString s = QStringLiteral("Кадров: %1, клипов: %2, ячейка %3×%4 px.\n").arg(d_.frames.size()).arg(gameexport::clipsOf(d_).size())
                    .arg(b.width() * scale_->value()).arg(b.height() * scale_->value());
    if (t == gameexport::Target::Godot) s += "Будут созданы .png, .json и .tres. Положите .png и .tres в указанную папку проекта Godot — клипы появятся в SpriteFrames.";
    else if (t == gameexport::Target::Unity) s += "Будут созданы .png, .json и NexusSheetImporter.cs. Скрипт — в Assets/Editor, остальное в Assets; выделите .json и выберите Assets → NEXUS → Импорт спрайт-листа.";
    else s += "Будут созданы .png (лист) и .json (кадры, клипы, точка привязки, длительности).";
    s += "\nФайлы для движков формируются по документации; в самих Unity и Godot я их не запускал.";
    info_->setText(s);
}

gameexport::Options GameExportDialog::options() const {
    gameexport::Options o;
    o.target = gameexport::Target(target_->currentData().toInt());
    o.baseName = name_->text();
    o.columns = cols_->value();
    o.padding = pad_->value();
    o.scale = scale_->value();
    o.trim = trim_->isChecked();
    o.godotResDir = godotDir_->text();
    o.pixelsPerUnit = ppu_->value();
    return o;
}

// ---------------------------------------------------------------- Slice
SliceDialog::SliceDialog(const QImage& sheet, QWidget* parent) : QDialog(parent), sheet_(sheet) {
    setWindowTitle("Нарезка спрайт-листа");
    auto* f = new QFormLayout(this);
    cols_ = new QSpinBox; cols_->setRange(1, 256); cols_->setValue(4);
    rows_ = new QSpinBox; rows_->setRange(1, 256); rows_->setValue(1);
    f->addRow("Столбцов", cols_);
    f->addRow("Строк", rows_);
    info_ = new QLabel; info_->setWordWrap(true);
    f->addRow(info_);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(cols_, &QSpinBox::valueChanged, this, [this] { updateInfo(); });
    connect(rows_, &QSpinBox::valueChanged, this, [this] { updateInfo(); });
    updateInfo();
}

void SliceDialog::updateInfo() {
    const int w = sheet_.width() / cols_->value(), h = sheet_.height() / rows_->value();
    const bool exact = sheet_.width() % cols_->value() == 0 && sheet_.height() % rows_->value() == 0;
    info_->setText(QStringLiteral("Картинка %1×%2 → кадров: %3, размер кадра %4×%5 px.%6")
                       .arg(sheet_.width()).arg(sheet_.height()).arg(cols_->value() * rows_->value()).arg(w).arg(h)
                       .arg(exact ? "" : "\nВнимание: размер не делится нацело — края будут отброшены."));
}

}  // namespace nexus::ui

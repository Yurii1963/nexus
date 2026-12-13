#include "ui/panels/ColorPanel.h"

#include <QColorDialog>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

#include "ui/toolbars/IconFactory.h"

namespace nexus::ui {

class SwatchGrid : public QWidget {
public:
    SwatchGrid(ColorPanel* owner) : QWidget(owner), owner_(owner) { setMouseTracking(true); setMinimumHeight(40); }
    QSize sizeHint() const override { return {200, rows() * cell_ + 2}; }
    QSize minimumSizeHint() const override { return {100, cell_ + 2}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { const int c = std::max(1, w / cell_); return int((owner_->palette_.size() + c - 1) / c) * cell_ + 2; }
protected:
    int rows() const { const int c = std::max(1, width() / cell_); return std::max(1, int((owner_->palette_.size() + c - 1) / c)); }
    int indexAt(const QPoint& p) const {
        const int c = std::max(1, width() / cell_);
        const int i = (p.y() / cell_) * c + p.x() / cell_;
        return (p.x() / cell_ < c && i >= 0 && i < owner_->palette_.size()) ? i : -1;
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const int c = std::max(1, width() / cell_);
        for (int i = 0; i < owner_->palette_.size(); ++i) {
            const QRect r((i % c) * cell_, (i / c) * cell_, cell_ - 1, cell_ - 1);
            p.fillRect(r, QColor::fromRgba(owner_->palette_[i]));
            p.setPen(QColor(0, 0, 0, 90));
            p.drawRect(r);
        }
    }
    void resizeEvent(QResizeEvent*) override { updateGeometry(); }
    void mousePressEvent(QMouseEvent* e) override {
        const int i = indexAt(e->pos());
        if (i < 0) return;
        const QColor c = QColor::fromRgba(owner_->palette_[i]);
        if (e->button() == Qt::LeftButton) owner_->ctx_.setForeground(c);
        else if (e->button() == Qt::RightButton) {
            QMenu m;
            auto* bg = m.addAction(QStringLiteral("Сделать фоновым"));
            auto* rm = m.addAction(QStringLiteral("Удалить из палитры"));
            QAction* a = m.exec(e->globalPosition().toPoint());
            if (a == bg) owner_->ctx_.setBackground(c);
            else if (a == rm) { auto p = owner_->palette_; p.removeAt(i); owner_->setPalette(p); }
        }
    }
private:
    ColorPanel* owner_;
    int cell_ = 18;
};

namespace {
class Swatch : public QWidget {
public:
    Swatch(std::function<QColor()> col, std::function<void()> click, QWidget* parent) : QWidget(parent), col_(std::move(col)), click_(std::move(click)) { setFixedSize(34, 34); setCursor(Qt::PointingHandCursor); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(0x55, 0x58, 0x60));
        p.fillRect(rect().adjusted(1, 1, -1, -1), col_());
        p.setPen(QColor(0, 0, 0, 160));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }
    void mousePressEvent(QMouseEvent*) override { click_(); }
private:
    std::function<QColor()> col_;
    std::function<void()> click_;
};
}  // namespace

ColorPanel::ColorPanel(EditorContext& ctx, QWidget* parent) : QWidget(parent), ctx_(ctx) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(8, 8, 8, 8);

    auto* top = new QHBoxLayout;
    fgSwatch_ = new Swatch([this] { return ctx_.foreground(); }, [this] { editColor(true); }, this);
    bgSwatch_ = new Swatch([this] { return ctx_.background(); }, [this] { editColor(false); }, this);
    fgSwatch_->setToolTip(QStringLiteral("Основной цвет (клик — выбрать)"));
    bgSwatch_->setToolTip(QStringLiteral("Фоновый цвет (клик — выбрать)"));
    auto* swap = new QToolButton;
    swap->setIcon(icon("rotate"));
    swap->setAutoRaise(true);
    swap->setToolTip(QStringLiteral("Поменять цвета местами (X)"));
    top->addWidget(fgSwatch_);
    top->addWidget(bgSwatch_);
    top->addWidget(swap);
    top->addStretch();
    hex_ = new QLineEdit;
    hex_->setMaximumWidth(86);
    hex_->setPlaceholderText("#RRGGBB");
    top->addWidget(hex_);
    v->addLayout(top);

    auto* g = new QGridLayout;
    auto mk = [&](const QString& n, QSlider*& s, int row) {
        s = new QSlider(Qt::Horizontal);
        s->setRange(0, 255);
        g->addWidget(new QLabel(n), row, 0);
        g->addWidget(s, row, 1);
    };
    mk("R", r_, 0); mk("G", g_, 1); mk("B", b_, 2);
    v->addLayout(g);

    auto* pl = new QHBoxLayout;
    pl->addWidget(new QLabel(QStringLiteral("Палитра")));
    pl->addStretch();
    auto* add = new QToolButton; add->setIcon(icon("plus")); add->setAutoRaise(true); add->setToolTip(QStringLiteral("Добавить основной цвет в палитру"));
    auto* imp = new QToolButton; imp->setIcon(icon("import")); imp->setAutoRaise(true); imp->setToolTip(QStringLiteral("Загрузить палитру (.gpl, .hex, .txt)"));
    auto* exp = new QToolButton; exp->setIcon(icon("export")); exp->setAutoRaise(true); exp->setToolTip(QStringLiteral("Сохранить палитру (.gpl)"));
    pl->addWidget(add); pl->addWidget(imp); pl->addWidget(exp);
    v->addLayout(pl);
    grid_ = new SwatchGrid(this);
    v->addWidget(grid_);
    v->addStretch();

    connect(swap, &QToolButton::clicked, &ctx_, &EditorContext::swapColors);
    connect(add, &QToolButton::clicked, this, [this] {
        if (!palette_.contains(ctx_.foreground().rgba())) { palette_.append(ctx_.foreground().rgba()); savePalette(); grid_->updateGeometry(); grid_->update(); emit paletteChanged(); }
    });
    connect(imp, &QToolButton::clicked, this, [this] { importPalette(); });
    connect(exp, &QToolButton::clicked, this, [this] { exportPalette(); });
    for (QSlider* s : {r_, g_, b_}) connect(s, &QSlider::valueChanged, this, [this] { if (!syncing_) applyRgb(); });
    connect(hex_, &QLineEdit::editingFinished, this, [this] {
        QColor c(hex_->text().trimmed());
        if (c.isValid()) ctx_.setForeground(c); else syncFromContext();
    });
    connect(&ctx_, &EditorContext::colorsChanged, this, [this] { syncFromContext(); fgSwatch_->update(); bgSwatch_->update(); });
    loadPalette();
    syncFromContext();
}

void ColorPanel::syncFromContext() {
    syncing_ = true;
    const QColor c = ctx_.foreground();
    r_->setValue(c.red()); g_->setValue(c.green()); b_->setValue(c.blue());
    if (!hex_->hasFocus()) hex_->setText(c.name().toUpper());
    syncing_ = false;
}

void ColorPanel::applyRgb() { ctx_.setForeground(QColor(r_->value(), g_->value(), b_->value())); }

void ColorPanel::editColor(bool fg) {
    const QColor c = QColorDialog::getColor(fg ? ctx_.foreground() : ctx_.background(), this,
                                            fg ? QStringLiteral("Основной цвет") : QStringLiteral("Фоновый цвет"));
    if (!c.isValid()) return;
    fg ? ctx_.setForeground(c) : ctx_.setBackground(c);
}

void ColorPanel::setPalette(const QVector<QRgb>& p) {
    palette_ = p;
    savePalette();
    grid_->updateGeometry();
    grid_->update();
    emit paletteChanged();
}

void ColorPanel::loadPalette() {
    QSettings s;
    const QStringList l = s.value("palette/colors").toStringList();
    palette_.clear();
    for (const QString& h : l) { QColor c(h); if (c.isValid()) palette_.append(c.rgba()); }
    if (palette_.isEmpty()) {  // стартовая палитра (PICO-8 + оттенки серого)
        for (const char* h : {"#000000", "#1D2B53", "#7E2553", "#008751", "#AB5236", "#5F574F", "#C2C3C7", "#FFF1E8", "#FF004D", "#FFA300", "#FFEC27",
                              "#00E436", "#29ADFF", "#83769C", "#FF77A8", "#FFCCAA", "#FFFFFF", "#808080"})
            palette_.append(QColor(h).rgba());
    }
}

void ColorPanel::savePalette() {
    QStringList l;
    for (QRgb c : palette_) l << QColor::fromRgba(c).name(QColor::HexArgb);
    QSettings().setValue("palette/colors", l);
}

void ColorPanel::importPalette() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Загрузить палитру"), QString(), QStringLiteral("Палитры (*.gpl *.hex *.txt)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) { QMessageBox::warning(this, QStringLiteral("Палитра"), f.errorString()); return; }
    QVector<QRgb> out;
    QTextStream in(&f);
    static const QRegularExpression gpl(R"(^\s*(\d{1,3})\s+(\d{1,3})\s+(\d{1,3}))");
    static const QRegularExpression hex(R"(^\s*#?([0-9A-Fa-f]{6})\b)");
    while (!in.atEnd()) {
        const QString line = in.readLine();
        auto m = gpl.match(line);
        if (m.hasMatch()) { out.append(qRgb(qMin(255, m.captured(1).toInt()), qMin(255, m.captured(2).toInt()), qMin(255, m.captured(3).toInt()))); continue; }
        m = hex.match(line);
        if (m.hasMatch()) out.append(QColor("#" + m.captured(1)).rgba());
    }
    if (out.isEmpty()) { QMessageBox::warning(this, QStringLiteral("Палитра"), QStringLiteral("В файле не найдено ни одного цвета.")); return; }
    if (out.size() > 256) out.resize(256);
    setPalette(out);
}

void ColorPanel::exportPalette() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Сохранить палитру"), QStringLiteral("palette.gpl"), QStringLiteral("GIMP palette (*.gpl)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) { QMessageBox::warning(this, QStringLiteral("Палитра"), f.errorString()); return; }
    QTextStream out(&f);
    out << "GIMP Palette\nName: NEXUS Studio\nColumns: 8\n#\n";
    for (QRgb c : palette_) out << qRed(c) << ' ' << qGreen(c) << ' ' << qBlue(c) << " Color\n";
}

}  // namespace nexus::ui

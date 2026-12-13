#include "ui/timeline/TimelinePanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

#include "core/commands/Commands.h"
#include "core/rendering/Compositor.h"
#include "ui/toolbars/IconFactory.h"

namespace nexus::ui {

namespace {
QToolButton* btn(const QString& ic, const QString& tip) {
    auto* b = new QToolButton;
    b->setIcon(icon(ic));
    b->setToolTip(tip);
    b->setAutoRaise(true);
    b->setIconSize(QSize(20, 20));
    return b;
}
}  // namespace

TimelinePanel::TimelinePanel(EditorContext& ctx, Playback& pb, QWidget* parent) : QWidget(parent), ctx_(ctx), pb_(pb) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(6, 4, 6, 4);
    v->setSpacing(4);

    auto* bar = new QHBoxLayout;
    auto* first = btn("first", QStringLiteral("К первому кадру"));
    auto* prev = btn("prev", QStringLiteral("Предыдущий кадр (,)"));
    play_ = btn("play", QStringLiteral("Воспроизведение / пауза (Enter)"));
    stop_ = btn("stop", QStringLiteral("Остановить и вернуться к исходному кадру"));
    auto* next = btn("next", QStringLiteral("Следующий кадр (.)"));
    auto* last = btn("last", QStringLiteral("К последнему кадру"));
    for (auto* b : {first, prev, play_, stop_, next, last}) bar->addWidget(b);
    loop_ = new QCheckBox(QStringLiteral("Цикл"));
    loop_->setChecked(true);
    bar->addWidget(loop_);
    bar->addSpacing(12);

    auto* add = btn("frameadd", QStringLiteral("Новый кадр после текущего"));
    auto* dup = btn("copy", QStringLiteral("Дублировать кадр"));
    auto* del = btn("trash", QStringLiteral("Удалить кадр"));
    auto* left = btn("left", QStringLiteral("Сдвинуть кадр влево"));
    auto* right = btn("right", QStringLiteral("Сдвинуть кадр вправо"));
    for (auto* b : {add, dup, del, left, right}) bar->addWidget(b);
    copyPrev_ = new QCheckBox(QStringLiteral("Копировать предыдущий"));
    copyPrev_->setToolTip(QStringLiteral("Новый кадр начинается с копии текущего (удобно для плавного движения)"));
    bar->addWidget(copyPrev_);
    bar->addSpacing(12);

    bar->addWidget(new QLabel(QStringLiteral("FPS")));
    fps_ = new QSpinBox; fps_->setRange(1, 120); fps_->setValue(12);
    bar->addWidget(fps_);
    bar->addWidget(new QLabel(QStringLiteral("Длит. кадра")));
    duration_ = new QSpinBox; duration_->setRange(1, 1000); duration_->setSuffix(QStringLiteral(" тик"));
    duration_->setToolTip(QStringLiteral("Сколько тиков (1 тик = 1/FPS секунды) показывается выбранный кадр"));
    bar->addWidget(duration_);
    bar->addSpacing(12);

    onion_ = new QCheckBox(QStringLiteral("Onion Skin"));
    onion_->setToolTip(QStringLiteral("Полупрозрачные соседние кадры: предыдущие — красным, следующие — зелёным"));
    onionBefore_ = new QSpinBox; onionBefore_->setRange(0, 5); onionBefore_->setValue(1); onionBefore_->setPrefix(QStringLiteral("◀ "));
    onionAfter_ = new QSpinBox; onionAfter_->setRange(0, 5); onionAfter_->setValue(1); onionAfter_->setSuffix(QStringLiteral(" ▶"));
    onionBefore_->setToolTip(QStringLiteral("Сколько предыдущих кадров показывать"));
    onionAfter_->setToolTip(QStringLiteral("Сколько следующих кадров показывать"));
    bar->addWidget(onion_); bar->addWidget(onionBefore_); bar->addWidget(onionAfter_);
    bar->addStretch();
    info_ = new QLabel;
    bar->addWidget(info_);
    v->addLayout(bar);

    list_ = new QListWidget;
    list_->setViewMode(QListView::IconMode);
    list_->setFlow(QListView::LeftToRight);
    list_->setWrapping(false);
    list_->setMovement(QListView::Static);
    list_->setResizeMode(QListView::Adjust);
    list_->setIconSize(QSize(72, 54));
    list_->setSpacing(4);
    list_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    list_->setMinimumHeight(100);
    v->addWidget(list_, 1);

    connect(first, &QToolButton::clicked, &pb_, &Playback::firstFrame);
    connect(prev, &QToolButton::clicked, &pb_, &Playback::previousFrame);
    connect(next, &QToolButton::clicked, &pb_, &Playback::nextFrame);
    connect(last, &QToolButton::clicked, &pb_, &Playback::lastFrame);
    connect(play_, &QToolButton::clicked, &pb_, &Playback::togglePlay);
    connect(stop_, &QToolButton::clicked, &pb_, &Playback::stop);
    connect(loop_, &QCheckBox::toggled, this, [this](bool b) { pb_.setLoop(b); });
    connect(add, &QToolButton::clicked, this, [this] { addFrame(); });
    connect(dup, &QToolButton::clicked, this, [this] { duplicateFrame(); });
    connect(del, &QToolButton::clicked, this, [this] { deleteFrame(); });
    connect(left, &QToolButton::clicked, this, [this] { moveFrame(-1); });
    connect(right, &QToolButton::clicked, this, [this] { moveFrame(+1); });
    connect(fps_, &QSpinBox::valueChanged, this, [this](int v) { if (!updating_ && doc()) edit::setFps(*doc(), v); });
    connect(duration_, &QSpinBox::valueChanged, this, [this](int v) { if (!updating_ && doc()) edit::setFrameDuration(*doc(), doc()->currentFrame(), v); });
    auto emitOnion = [this] { emit onionChanged(onion_->isChecked(), onionBefore_->value(), onionAfter_->value()); };
    connect(onion_, &QCheckBox::toggled, this, emitOnion);
    connect(onionBefore_, &QSpinBox::valueChanged, this, emitOnion);
    connect(onionAfter_, &QSpinBox::valueChanged, this, emitOnion);
    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (updating_ || !doc() || row < 0) return;
        if (pb_.isPlaying()) pb_.pause();
        doc()->setCurrentFrame(row);
    });
    connect(&pb_, &Playback::stateChanged, this, [this](Playback::State s) {
        play_->setIcon(icon(s == Playback::State::Playing ? "pause" : "play"));
        updateEnabled();
    });

    thumbTimer_.setSingleShot(true);
    thumbTimer_.setInterval(300);
    connect(&thumbTimer_, &QTimer::timeout, this, [this] { refreshThumbs(); });

    connect(&ctx_, &EditorContext::documentChanged, this, [this] { onDocumentChanged(); });
    onDocumentChanged();
}

void TimelinePanel::addFrame() {
    if (!doc()) return;
    if (pb_.isPlaying()) pb_.pause();
    edit::addFrame(*doc(), copyPrev_->isChecked());
}
void TimelinePanel::duplicateFrame() { if (doc()) { if (pb_.isPlaying()) pb_.pause(); edit::duplicateFrame(*doc(), doc()->currentFrame()); } }
void TimelinePanel::deleteFrame() { if (doc()) { if (pb_.isPlaying()) pb_.pause(); edit::removeFrame(*doc(), doc()->currentFrame()); } }
void TimelinePanel::moveFrame(int delta) {
    if (!doc()) return;
    if (pb_.isPlaying()) pb_.pause();
    edit::moveFrame(*doc(), doc()->currentFrame(), doc()->currentFrame() + delta);
}

void TimelinePanel::onDocumentChanged() {
    for (auto& c : conns_) disconnect(c);
    conns_.clear();
    if (Document* d = doc()) {
        conns_ << connect(d, &Document::framesChanged, this, [this] { rebuild(); });
        conns_ << connect(d, &Document::currentFrameChanged, this, [this] { syncControls(); });
        conns_ << connect(d, &Document::fpsChanged, this, [this] { syncControls(); });
        conns_ << connect(d, &Document::celChanged, this, [this] { thumbTimer_.start(); });
        conns_ << connect(d, &Document::layersChanged, this, [this] { thumbTimer_.start(); });
        conns_ << connect(d, &Document::layerPropertiesChanged, this, [this] { thumbTimer_.start(); });
    }
    rebuild();
}

void TimelinePanel::rebuild() {
    updating_ = true;
    list_->clear();
    if (Document* d = doc()) {
        for (int i = 0; i < d->frameCount(); ++i) {
            auto* it = new QListWidgetItem(list_);
            it->setTextAlignment(Qt::AlignHCenter);
            it->setSizeHint(QSize(84, 86));
        }
        list_->setCurrentRow(d->currentFrame());
    }
    updating_ = false;
    refreshThumbs();
    syncControls();
}

void TimelinePanel::refreshThumbs() {
    Document* d = doc();
    if (!d) return;
    for (int i = 0; i < list_->count() && i < d->frameCount(); ++i) {
        QPixmap pm(72, 54);
        pm.fill(QColor(0xee, 0xee, 0xee));
        QPainter p(&pm);
        const QImage img = compositor::renderFrame(d->data(), i);
        const QImage s = img.scaled(72, 54, Qt::KeepAspectRatio, Qt::FastTransformation);
        p.drawImage((72 - s.width()) / 2, (54 - s.height()) / 2, s);
        list_->item(i)->setIcon(QIcon(pm));
        list_->item(i)->setText((d->frame(i).clip.isEmpty() ? QStringLiteral("%1  ·  %2 т.").arg(i + 1).arg(d->frame(i).duration) : QStringLiteral("%1  ·  %2 т.\n▸ %3").arg(i + 1).arg(d->frame(i).duration).arg(d->frame(i).clip)));
    }
}

void TimelinePanel::syncControls() {
    Document* d = doc();
    updating_ = true;
    if (d) {
        fps_->setValue(d->fps());
        duration_->setValue(d->frame(d->currentFrame()).duration);
        if (list_->currentRow() != d->currentFrame()) list_->setCurrentRow(d->currentFrame());
        for (int i = 0; i < list_->count() && i < d->frameCount(); ++i)
            list_->item(i)->setText((d->frame(i).clip.isEmpty() ? QStringLiteral("%1  ·  %2 т.").arg(i + 1).arg(d->frame(i).duration) : QStringLiteral("%1  ·  %2 т.\n▸ %3").arg(i + 1).arg(d->frame(i).duration).arg(d->frame(i).clip)));
        int total = 0;
        for (int i = 0; i < d->frameCount(); ++i) total += d->frame(i).duration;
        info_->setText(QStringLiteral("Кадр %1 / %2  ·  %3 с").arg(d->currentFrame() + 1).arg(d->frameCount()).arg(double(total) / d->fps(), 0, 'f', 2));
    } else info_->clear();
    updating_ = false;
    updateEnabled();
}

void TimelinePanel::updateEnabled() { setEnabled(doc() != nullptr); }

}  // namespace nexus::ui

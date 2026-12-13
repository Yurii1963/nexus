#include "modules/animation/Playback.h"

namespace nexus {

Playback::Playback(QObject* parent) : QObject(parent) {
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &Playback::tick);
}

void Playback::setDocument(Document* d) {
    if (state_ != State::Stopped) { timer_.stop(); setState(State::Stopped); }
    doc_ = d;
}

void Playback::setState(State s) {
    if (s == state_) return;
    state_ = s;
    emit stateChanged(s);
}

void Playback::schedule() {
    if (!doc_) return;
    const int ticks = doc_->frame(doc_->currentFrame()).duration;
    timer_.start(qMax(1, int(1000.0 * ticks / doc_->fps())));
}

void Playback::play() {
    if (!doc_ || state_ == State::Playing) return;
    if (state_ == State::Stopped) startFrame_ = doc_->currentFrame();
    if (doc_->frameCount() <= 1) return;
    setState(State::Playing);
    schedule();
}

void Playback::pause() {
    if (state_ != State::Playing) return;
    timer_.stop();
    setState(State::Paused);
}

void Playback::stop() {
    if (!doc_) return;
    const bool was = state_ != State::Stopped;
    timer_.stop();
    setState(State::Stopped);
    if (was) doc_->setCurrentFrame(startFrame_);
}

void Playback::togglePlay() { isPlaying() ? pause() : play(); }

void Playback::tick() {
    if (!doc_ || state_ != State::Playing) return;
    int next = doc_->currentFrame() + 1;
    if (next >= doc_->frameCount()) {
        if (!loop_) { setState(State::Stopped); return; }
        next = 0;
    }
    doc_->setCurrentFrame(next);
    schedule();
}

void Playback::nextFrame() {
    if (!doc_) return;
    int n = doc_->currentFrame() + 1;
    doc_->setCurrentFrame(n >= doc_->frameCount() ? (loop_ ? 0 : doc_->frameCount() - 1) : n);
}
void Playback::previousFrame() {
    if (!doc_) return;
    int n = doc_->currentFrame() - 1;
    doc_->setCurrentFrame(n < 0 ? (loop_ ? doc_->frameCount() - 1 : 0) : n);
}
void Playback::firstFrame() { if (doc_) doc_->setCurrentFrame(0); }
void Playback::lastFrame() { if (doc_) doc_->setCurrentFrame(doc_->frameCount() - 1); }

}  // namespace nexus

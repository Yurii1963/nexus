#pragma once
#include <QObject>
#include <QTimer>

#include "core/document/Document.h"

namespace nexus {

class Playback : public QObject {
    Q_OBJECT
public:
    enum class State { Stopped, Playing, Paused };
    Q_ENUM(State)
    explicit Playback(QObject* parent = nullptr);

    void setDocument(Document* d);
    State state() const { return state_; }
    bool isPlaying() const { return state_ == State::Playing; }
    bool loop() const { return loop_; }
    void setLoop(bool l) { loop_ = l; }

public slots:
    void play();
    void pause();
    void stop();
    void togglePlay();
    void nextFrame();
    void previousFrame();
    void firstFrame();
    void lastFrame();

signals:
    void stateChanged(nexus::Playback::State s);

private:
    void tick();
    void schedule();
    void setState(State s);

    Document* doc_ = nullptr;
    QTimer timer_;
    State state_ = State::Stopped;
    bool loop_ = true;
    int startFrame_ = 0;
};

}  // namespace nexus

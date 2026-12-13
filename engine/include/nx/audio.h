#pragma once
#include <algorithm>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "nx/math.h"

namespace nx {

/// Звук в памяти: float [-1..1], каналы чередуются (1 или 2).
struct AudioClip {
    int sampleRate = 44100, channels = 1;
    std::vector<float> samples;
    std::size_t frames() const { return channels > 0 ? samples.size() / std::size_t(channels) : 0; }
    double seconds() const { return sampleRate > 0 ? double(frames()) / sampleRate : 0; }

    enum class Wave { Sine, Square, Triangle, Noise };
    /// Простой синтез для эффектов (прыжок, подбор монеты…) — внешних файлов не нужно.
    static std::shared_ptr<AudioClip> tone(float freqHz, float seconds, Wave w = Wave::Square, float volume = 0.4f, float slideHz = 0, int rate = 44100);
    /// WAV: PCM 8/16/24/32 бит и float32, 1–2 канала. false + сообщение при неподдерживаемом формате.
    static std::shared_ptr<AudioClip> parseWav(const std::vector<std::uint8_t>& d, std::string* err = nullptr);
    static std::shared_ptr<AudioClip> loadWav(const std::string& path, std::string* err = nullptr);
    std::vector<std::uint8_t> toWav16() const;
};

/// Микшер: любое число одновременных звуков, громкость, панорама, зацикливание, позиционный звук.
/// render() можно вызывать из потока вывода звука — внутри мьютекс.
class AudioMixer {
public:
    using Handle = int;
    explicit AudioMixer(int outRate = 44100) : rate_(outRate) {}
    Handle play(std::shared_ptr<AudioClip> clip, float volume = 1, float pan = 0, bool loop = false);
    /// 2D-позиция: громкость падает с расстоянием (до 0 на maxDist), панорама — по смещению по X.
    Handle playAt(std::shared_ptr<AudioClip> clip, Vec2 listener, Vec2 source, float maxDist, float volume = 1);
    void stop(Handle h);
    void stopAll();
    bool isPlaying(Handle h) const;
    void setMasterVolume(float v) { std::lock_guard<std::mutex> l(m_); master_ = std::clamp(v, 0.f, 2.f); }
    int voices() const { std::lock_guard<std::mutex> l(m_); return int(voices_.size()); }
    int sampleRate() const { return rate_; }
    /// Смешивает frames кадров в стерео-буфер float (L,R,L,R…). Буфер перезаписывается.
    void render(float* out, int frames);
private:
    struct Voice { Handle id; std::shared_ptr<AudioClip> clip; double pos = 0; float vol, pan; bool loop; };
    mutable std::mutex m_;
    std::vector<Voice> voices_;
    Handle next_ = 1;
    float master_ = 1;
    int rate_;
};

/// Вывод на звуковую карту (Windows: waveOut). На других системах — заглушка (start вернёт false).
class AudioOutput {
public:
    explicit AudioOutput(AudioMixer& mixer);
    ~AudioOutput();
    bool start();
    void stop();
private:
    struct Impl; std::unique_ptr<Impl> d_;
};

}  // namespace nx

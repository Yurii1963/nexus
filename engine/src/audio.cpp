#include "nx/audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "nx/image.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <thread>
#endif

namespace nx {

std::shared_ptr<AudioClip> AudioClip::tone(float f, float sec, Wave w, float vol, float slide, int rate) {
    auto c = std::make_shared<AudioClip>();
    c->sampleRate = rate; c->channels = 1;
    const int n = std::max(1, int(sec * rate));
    c->samples.resize(std::size_t(n));
    double phase = 0;
    unsigned rng = 12345;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) / n;
        const double freq = f + slide * t;
        phase += freq / rate;
        phase -= std::floor(phase);
        float s = 0;
        switch (w) {
            case Wave::Sine: s = std::sin(float(phase * 2 * kPi)); break;
            case Wave::Square: s = phase < 0.5 ? 1.f : -1.f; break;
            case Wave::Triangle: s = float(4 * std::abs(phase - 0.5) - 1); break;
            case Wave::Noise: rng = rng * 1664525u + 1013904223u; s = (rng >> 8) / float(1 << 23) - 1.f; break;
        }
        const float env = std::min(1.f, std::min(t * 40.f, (1.f - t) * 8.f));   // короткие атака/затухание — без щелчков
        c->samples[std::size_t(i)] = s * vol * env;
    }
    return c;
}

std::shared_ptr<AudioClip> AudioClip::parseWav(const std::vector<std::uint8_t>& d, std::string* err) {
    auto fail = [&](const char* m) -> std::shared_ptr<AudioClip> { if (err) *err = m; return nullptr; };
    if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) return fail("Это не WAV");
    auto u16 = [&](std::size_t p) { return unsigned(d[p] | (d[p + 1] << 8)); };
    auto u32 = [&](std::size_t p) { return std::uint32_t(d[p]) | (std::uint32_t(d[p + 1]) << 8) | (std::uint32_t(d[p + 2]) << 16) | (std::uint32_t(d[p + 3]) << 24); };
    unsigned fmt = 0, ch = 0, bits = 0; std::uint32_t rate = 0;
    std::size_t pos = 12, dataPos = 0, dataLen = 0;
    while (pos + 8 <= d.size()) {
        const std::uint32_t len = u32(pos + 4);
        if (!std::memcmp(&d[pos], "fmt ", 4) && len >= 16 && pos + 8 + 16 <= d.size()) { fmt = u16(pos + 8); ch = u16(pos + 10); rate = u32(pos + 12); bits = u16(pos + 22); }
        else if (!std::memcmp(&d[pos], "data", 4)) { dataPos = pos + 8; dataLen = std::min<std::size_t>(len, d.size() - dataPos); break; }
        pos += 8 + std::size_t(len) + (len & 1);
    }
    if (!dataPos || !ch) return fail("В WAV нет данных или формата");
    if (ch > 2) return fail("Поддерживаются только моно и стерео");
    if (rate < 4000 || rate > 192000) return fail("Неверная частота WAV");
    const bool isFloat = fmt == 3 && bits == 32;
    if (!(fmt == 1 || fmt == 0xFFFE || isFloat)) return fail("Поддерживается только несжатый PCM");
    if (!isFloat && bits != 8 && bits != 16 && bits != 24 && bits != 32) return fail("Неподдерживаемая разрядность");
    const std::size_t bytes = bits / 8, count = dataLen / bytes;
    auto c = std::make_shared<AudioClip>();
    c->sampleRate = int(rate); c->channels = int(ch);
    c->samples.resize(count - count % ch);
    for (std::size_t i = 0; i < c->samples.size(); ++i) {
        const std::uint8_t* p = &d[dataPos + i * bytes];
        float s;
        if (isFloat) { float f; std::memcpy(&f, p, 4); s = f; }
        else if (bits == 8) s = (p[0] - 128) / 128.f;
        else if (bits == 16) s = std::int16_t(p[0] | (p[1] << 8)) / 32768.f;
        else if (bits == 24) s = (std::int32_t((p[0] << 8) | (p[1] << 16) | (std::uint32_t(p[2]) << 24)) >> 8) / 8388608.f;
        else s = std::int32_t(std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24)) / 2147483648.f;
        c->samples[i] = std::clamp(s, -1.f, 1.f);
    }
    return c;
}
std::shared_ptr<AudioClip> AudioClip::loadWav(const std::string& path, std::string* err) {
    bool ok = false;
    const auto d = readFile(path, &ok);
    if (!ok) { if (err) *err = "Не удалось открыть " + path; return nullptr; }
    return parseWav(d, err);
}
std::vector<std::uint8_t> AudioClip::toWav16() const {
    std::vector<std::uint8_t> o;
    auto p32 = [&](std::uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back(std::uint8_t(v >> (8 * i))); };
    auto p16 = [&](std::uint16_t v) { o.push_back(std::uint8_t(v)); o.push_back(std::uint8_t(v >> 8)); };
    const std::uint32_t bytes = std::uint32_t(samples.size() * 2);
    o.insert(o.end(), {'R', 'I', 'F', 'F'}); p32(36 + bytes); o.insert(o.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    p32(16); p16(1); p16(std::uint16_t(channels)); p32(std::uint32_t(sampleRate)); p32(std::uint32_t(sampleRate * channels * 2)); p16(std::uint16_t(channels * 2)); p16(16);
    o.insert(o.end(), {'d', 'a', 't', 'a'}); p32(bytes);
    for (float s : samples) p16(std::uint16_t(std::int16_t(std::lround(std::clamp(s, -1.f, 1.f) * 32767.f))));
    return o;
}

// ================================================================= микшер
AudioMixer::Handle AudioMixer::play(std::shared_ptr<AudioClip> clip, float volume, float pan, bool loop) {
    if (!clip || clip->frames() == 0) return 0;
    std::lock_guard<std::mutex> l(m_);
    if (voices_.size() >= 64) voices_.erase(voices_.begin());   // не даём голосам копиться бесконечно
    const Handle h = next_++;
    voices_.push_back({h, std::move(clip), 0, std::clamp(volume, 0.f, 4.f), std::clamp(pan, -1.f, 1.f), loop});
    return h;
}
AudioMixer::Handle AudioMixer::playAt(std::shared_ptr<AudioClip> clip, Vec2 listener, Vec2 source, float maxDist, float volume) {
    const Vec2 d = source - listener;
    const float dist = d.length();
    if (maxDist <= 0 || dist >= maxDist) return 0;
    const float att = 1.f - dist / maxDist;
    return play(std::move(clip), volume * att * att, std::clamp(d.x / (maxDist * 0.5f), -1.f, 1.f), false);
}
void AudioMixer::stop(Handle h) { std::lock_guard<std::mutex> l(m_); voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [h](const Voice& v) { return v.id == h; }), voices_.end()); }
void AudioMixer::stopAll() { std::lock_guard<std::mutex> l(m_); voices_.clear(); }
bool AudioMixer::isPlaying(Handle h) const { std::lock_guard<std::mutex> l(m_); for (const auto& v : voices_) if (v.id == h) return true; return false; }

void AudioMixer::render(float* out, int frames) {
    std::fill(out, out + std::size_t(frames) * 2, 0.f);
    std::lock_guard<std::mutex> l(m_);
    for (auto& v : voices_) {
        const AudioClip& c = *v.clip;
        const double step = double(c.sampleRate) / rate_;
        const std::size_t n = c.frames();
        // равномерная панорама: L = cos, R = sin
        const float ang = (v.pan * 0.5f + 0.5f) * (kPi * 0.5f), gl = std::cos(ang) * v.vol * master_, gr = std::sin(ang) * v.vol * master_;
        for (int i = 0; i < frames; ++i) {
            if (v.pos >= double(n)) { if (!v.loop) break; v.pos = std::fmod(v.pos, double(n)); }
            const std::size_t i0 = std::size_t(v.pos), i1 = (i0 + 1 < n) ? i0 + 1 : (v.loop ? 0 : i0);
            const float f = float(v.pos - double(i0));
            float l0, r0;
            if (c.channels == 1) { l0 = r0 = c.samples[i0] * (1 - f) + c.samples[i1] * f; }
            else { l0 = c.samples[i0 * 2] * (1 - f) + c.samples[i1 * 2] * f; r0 = c.samples[i0 * 2 + 1] * (1 - f) + c.samples[i1 * 2 + 1] * f; }
            out[i * 2] += l0 * gl * (c.channels == 1 ? 1.f : 1.2f); out[i * 2 + 1] += r0 * gr * (c.channels == 1 ? 1.f : 1.2f);
            v.pos += step;
        }
    }
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return !v.loop && v.pos >= double(v.clip->frames()); }), voices_.end());
    for (std::size_t i = 0; i < std::size_t(frames) * 2; ++i) out[i] = std::clamp(out[i], -1.f, 1.f);   // защита от перегруза
}

// ================================================================= вывод
#ifdef _WIN32
struct AudioOutput::Impl {
    AudioMixer* mixer; std::atomic<bool> run{false}; std::thread th;
    void loop() {
        WAVEFORMATEX fmt{}; fmt.wFormatTag = WAVE_FORMAT_PCM; fmt.nChannels = 2; fmt.nSamplesPerSec = DWORD(mixer->sampleRate());
        fmt.wBitsPerSample = 16; fmt.nBlockAlign = 4; fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * 4;
        HWAVEOUT h = nullptr;
        if (waveOutOpen(&h, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { run = false; return; }
        constexpr int kBufs = 4, kFrames = 1024;
        std::vector<short> data[kBufs]; WAVEHDR hdr[kBufs]{};
        std::vector<float> tmp(kFrames * 2);
        for (int i = 0; i < kBufs; ++i) { data[i].assign(kFrames * 2, 0); hdr[i].lpData = reinterpret_cast<LPSTR>(data[i].data()); hdr[i].dwBufferLength = kFrames * 4; waveOutPrepareHeader(h, &hdr[i], sizeof(WAVEHDR)); hdr[i].dwFlags |= WHDR_DONE; }
        while (run) {
            bool any = false;
            for (int i = 0; i < kBufs; ++i)
                if (hdr[i].dwFlags & WHDR_DONE) {
                    mixer->render(tmp.data(), kFrames);
                    for (int k = 0; k < kFrames * 2; ++k) data[i][std::size_t(k)] = short(tmp[std::size_t(k)] * 32767.f);
                    hdr[i].dwFlags &= ~DWORD(WHDR_DONE);
                    waveOutWrite(h, &hdr[i], sizeof(WAVEHDR));
                    any = true;
                }
            if (!any) Sleep(4);
        }
        waveOutReset(h);
        for (int i = 0; i < kBufs; ++i) waveOutUnprepareHeader(h, &hdr[i], sizeof(WAVEHDR));
        waveOutClose(h);
    }
};
AudioOutput::AudioOutput(AudioMixer& m) : d_(new Impl{&m}) {}
AudioOutput::~AudioOutput() { stop(); }
bool AudioOutput::start() { if (d_->run) return true; d_->run = true; d_->th = std::thread([this] { d_->loop(); }); return true; }
void AudioOutput::stop() { if (d_->run.exchange(false) && d_->th.joinable()) d_->th.join(); else if (d_->th.joinable()) d_->th.join(); }
#else
struct AudioOutput::Impl { AudioMixer* mixer; };
AudioOutput::AudioOutput(AudioMixer& m) : d_(new Impl{&m}) {}
AudioOutput::~AudioOutput() = default;
bool AudioOutput::start() { return false; }
void AudioOutput::stop() {}
#endif

}  // namespace nx

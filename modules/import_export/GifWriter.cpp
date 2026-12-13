#include "modules/import_export/GifWriter.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace nexus {

namespace {

struct Palette {
    std::vector<uint8_t> rgb;
    std::vector<uint8_t> indices;
    int count = 0;
    int transparentIndex = -1;
};

Palette quantize(const std::vector<uint32_t>& px, bool transparency) {
    Palette pal;
    const bool anyTransparent = transparency && std::any_of(px.begin(), px.end(), [](uint32_t c) { return (c >> 24) < 128; });
    const int offset = anyTransparent ? 1 : 0;
    const int capacity = 256 - offset;
    pal.indices.resize(px.size());
    if (anyTransparent) { pal.transparentIndex = 0; pal.rgb.insert(pal.rgb.end(), {0, 0, 0}); }

    std::unordered_map<uint32_t, uint8_t> exact;
    bool exactOk = true;
    for (uint32_t c : px) {
        if (anyTransparent && (c >> 24) < 128) continue;
        const uint32_t key = c & 0x00FFFFFF;
        if (exact.find(key) == exact.end()) {
            if (int(exact.size()) >= capacity) { exactOk = false; break; }
            exact.emplace(key, uint8_t(exact.size() + offset));
        }
    }
    if (exactOk) {
        std::vector<std::array<uint8_t, 3>> cols(exact.size());
        for (auto& [key, idx] : exact) cols[idx - offset] = {uint8_t(key >> 16), uint8_t(key >> 8), uint8_t(key)};
        for (auto& c : cols) pal.rgb.insert(pal.rgb.end(), c.begin(), c.end());
        for (size_t i = 0; i < px.size(); ++i)
            pal.indices[i] = (anyTransparent && (px[i] >> 24) < 128) ? 0 : exact[px[i] & 0x00FFFFFF];
        pal.count = int(exact.size()) + offset;
        return pal;
    }

    struct Bin { uint32_t count = 0; uint64_t r = 0, g = 0, b = 0; };
    std::vector<Bin> hist(32768);
    auto binOf = [](uint32_t c) { return ((c >> 19) & 31) << 10 | ((c >> 11) & 31) << 5 | ((c >> 3) & 31); };
    for (uint32_t c : px) {
        if (anyTransparent && (c >> 24) < 128) continue;
        Bin& b = hist[binOf(c)];
        b.count++; b.r += (c >> 16) & 255; b.g += (c >> 8) & 255; b.b += c & 255;
    }
    struct Box { std::vector<int> bins; uint64_t total = 0; };
    std::vector<Box> boxes(1);
    for (int i = 0; i < 32768; ++i)
        if (hist[i].count) { boxes[0].bins.push_back(i); boxes[0].total += hist[i].count; }
    while (int(boxes.size()) < capacity) {
        int best = -1;
        uint64_t bestTotal = 0;
        for (int i = 0; i < int(boxes.size()); ++i)
            if (boxes[i].bins.size() > 1 && boxes[i].total > bestTotal) { best = i; bestTotal = boxes[i].total; }
        if (best < 0) break;
        Box& bx = boxes[best];
        int mn[3] = {31, 31, 31}, mx[3] = {0, 0, 0};
        for (int b : bx.bins) {
            const int ch[3] = {(b >> 10) & 31, (b >> 5) & 31, b & 31};
            for (int k = 0; k < 3; ++k) { mn[k] = std::min(mn[k], ch[k]); mx[k] = std::max(mx[k], ch[k]); }
        }
        int axis = 0, range = mx[0] - mn[0];
        for (int k = 1; k < 3; ++k) if (mx[k] - mn[k] > range) { range = mx[k] - mn[k]; axis = k; }
        const int shift = axis == 0 ? 10 : (axis == 1 ? 5 : 0);
        std::sort(bx.bins.begin(), bx.bins.end(), [&](int a, int b) { return ((a >> shift) & 31) < ((b >> shift) & 31); });
        uint64_t acc = 0;
        size_t cut = 1;
        for (size_t i = 0; i < bx.bins.size(); ++i) {
            acc += hist[bx.bins[i]].count;
            if (acc * 2 >= bx.total) { cut = i + 1; break; }
        }
        cut = std::clamp<size_t>(cut, 1, bx.bins.size() - 1);
        Box nb;
        nb.bins.assign(bx.bins.begin() + cut, bx.bins.end());
        bx.bins.resize(cut);
        bx.total = 0;
        for (int b : bx.bins) bx.total += hist[b].count;
        for (int b : nb.bins) nb.total += hist[b].count;
        boxes.push_back(std::move(nb));
    }
    std::vector<uint8_t> binToIdx(32768, 0);
    for (size_t i = 0; i < boxes.size(); ++i) {
        uint64_t r = 0, g = 0, b = 0, n = 0;
        for (int bin : boxes[i].bins) { r += hist[bin].r; g += hist[bin].g; b += hist[bin].b; n += hist[bin].count; binToIdx[bin] = uint8_t(i + offset); }
        n = std::max<uint64_t>(n, 1);
        pal.rgb.push_back(uint8_t(r / n)); pal.rgb.push_back(uint8_t(g / n)); pal.rgb.push_back(uint8_t(b / n));
    }
    for (size_t i = 0; i < px.size(); ++i)
        pal.indices[i] = (anyTransparent && (px[i] >> 24) < 128) ? 0 : binToIdx[binOf(px[i])];
    pal.count = int(boxes.size()) + offset;
    return pal;
}

struct BitOut {
    std::vector<uint8_t> bytes;
    uint32_t acc = 0;
    int n = 0;
    void put(uint32_t code, int size) {
        acc |= code << n;
        n += size;
        while (n >= 8) { bytes.push_back(uint8_t(acc & 255)); acc >>= 8; n -= 8; }
    }
    void flush() { if (n > 0) { bytes.push_back(uint8_t(acc & 255)); acc = 0; n = 0; } }
};

std::vector<uint8_t> lzwEncode(const std::vector<uint8_t>& idx, int minCode) {
    const int clear = 1 << minCode, eoi = clear + 1;
    BitOut out;
    int codeSize = minCode + 1;
    int next = eoi + 1;
    std::unordered_map<uint32_t, uint16_t> dict;
    dict.reserve(8192);
    out.put(clear, codeSize);
    if (idx.empty()) { out.put(eoi, codeSize); out.flush(); return out.bytes; }
    uint32_t prefix = idx[0];
    for (size_t i = 1; i < idx.size(); ++i) {
        const uint32_t k = idx[i];
        const uint32_t key = (prefix << 8) | k;
        auto it = dict.find(key);
        if (it != dict.end()) { prefix = it->second; continue; }
        out.put(prefix, codeSize);
        const int added = next++;
        dict.emplace(key, uint16_t(added));
        if (added == (1 << codeSize) && codeSize < 12) ++codeSize;
        if (added == 4095) {
            out.put(clear, codeSize);
            dict.clear();
            codeSize = minCode + 1;
            next = eoi + 1;
        }
        prefix = k;
    }
    out.put(prefix, codeSize);
    if (next == (1 << codeSize) && codeSize < 12) ++codeSize;
    out.put(eoi, codeSize);
    out.flush();
    return out.bytes;
}

void put16(QByteArray& b, int v) { b.append(char(v & 255)); b.append(char((v >> 8) & 255)); }

}  // namespace

bool GifWriter::open(const QString& path, int width, int height, bool loop, QString* error) {
    if (width < 1 || height < 1 || width > 65535 || height > 65535) {
        if (error) *error = QStringLiteral("Недопустимый размер для GIF (максимум 65535 пикселей).");
        return false;
    }
    file_.setFileName(path);
    if (!file_.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("Не удалось создать файл: %1").arg(file_.errorString());
        return false;
    }
    w_ = width; h_ = height; open_ = true;
    QByteArray hdr("GIF89a");
    put16(hdr, w_); put16(hdr, h_);
    hdr.append(char(0x70)); hdr.append(char(0)); hdr.append(char(0));
    if (loop) {
        hdr.append(char(0x21)); hdr.append(char(0xFF)); hdr.append(char(0x0B));
        hdr.append("NETSCAPE2.0");
        hdr.append(char(3)); hdr.append(char(1)); put16(hdr, 0); hdr.append(char(0));
    }
    file_.write(hdr);
    return true;
}

bool GifWriter::addFrame(const QImage& imgIn, int delayCs, bool transparency) {
    if (!open_) return false;
    QImage img = imgIn.convertToFormat(QImage::Format_ARGB32);
    if (img.size() != QSize(w_, h_)) img = img.scaled(w_, h_, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    std::vector<uint32_t> px(size_t(w_) * h_);
    for (int y = 0; y < h_; ++y) {
        const uint32_t* row = reinterpret_cast<const uint32_t*>(img.constScanLine(y));
        std::copy(row, row + w_, px.begin() + size_t(y) * w_);
    }
    Palette pal = quantize(px, transparency);
    int bits = 1;
    while ((1 << bits) < std::max(2, pal.count)) ++bits;
    const int tableSize = 1 << bits;
    pal.rgb.resize(size_t(tableSize) * 3, 0);
    const int minCode = std::max(2, bits);

    QByteArray b;
    const bool hasT = pal.transparentIndex >= 0;
    b.append(char(0x21)); b.append(char(0xF9)); b.append(char(4));
    b.append(char(((hasT ? 2 : 1) << 2) | (hasT ? 1 : 0)));
    put16(b, std::max(2, delayCs));
    b.append(char(hasT ? pal.transparentIndex : 0));
    b.append(char(0));
    b.append(char(0x2C)); put16(b, 0); put16(b, 0); put16(b, w_); put16(b, h_);
    b.append(char(0x80 | (bits - 1)));
    b.append(reinterpret_cast<const char*>(pal.rgb.data()), int(pal.rgb.size()));
    b.append(char(minCode));
    const std::vector<uint8_t> data = lzwEncode(pal.indices, minCode);
    for (size_t pos = 0; pos < data.size(); pos += 255) {
        const size_t n = std::min<size_t>(255, data.size() - pos);
        b.append(char(n));
        b.append(reinterpret_cast<const char*>(data.data() + pos), int(n));
    }
    b.append(char(0));
    return file_.write(b) == b.size();
}

bool GifWriter::close(QString* error) {
    if (!open_) return false;
    open_ = false;
    file_.write("\x3B", 1);
    if (!file_.commit()) {
        if (error) *error = QStringLiteral("Не удалось сохранить GIF: %1").arg(file_.errorString());
        return false;
    }
    return true;
}

void GifWriter::abort() {
    if (open_) { file_.cancelWriting(); open_ = false; }
}

}  // namespace nexus

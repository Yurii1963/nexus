#include "nx/image.h"

#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace nx {

Image::Image(int w_, int h_, Color fill) : w(w_), h(h_), px(std::size_t(w_ > 0 ? w_ : 0) * (h_ > 0 ? h_ : 0) * 4) {
    for (std::size_t i = 0; i + 3 < px.size(); i += 4) { px[i] = fill.r; px[i + 1] = fill.g; px[i + 2] = fill.b; px[i + 3] = fill.a; }
}
Color Image::get(int x, int y) const {
    if (x < 0 || y < 0 || x >= w || y >= h) return {};
    const auto* p = &px[(std::size_t(y) * w + x) * 4];
    return {p[0], p[1], p[2], p[3]};
}
void Image::set(int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    auto* p = &px[(std::size_t(y) * w + x) * 4];
    p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = c.a;
}
void Image::blend(int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= w || y >= h || c.a == 0) return;
    auto* p = &px[(std::size_t(y) * w + x) * 4];
    if (c.a == 255) { p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = 255; return; }
    const int sa = c.a, da = p[3];
    const int oa = sa + da * (255 - sa) / 255;
    if (oa == 0) return;
    auto mix = [&](int s, int d) { return std::uint8_t((s * sa * 255 + d * da * (255 - sa)) / (oa * 255)); };
    p[0] = mix(c.r, p[0]); p[1] = mix(c.g, p[1]); p[2] = mix(c.b, p[2]); p[3] = std::uint8_t(oa);
}

std::vector<std::uint8_t> readFile(const std::string& path, bool* ok) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { if (ok) *ok = false; return {}; }
    std::vector<std::uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (ok) *ok = true;
    return d;
}
bool writeFile(const std::string& path, const std::vector<std::uint8_t>& d) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
    return bool(f);
}

namespace {
// ---------- inflate (RFC 1951) ----------
struct Bits {
    const std::uint8_t* p; std::size_t n, pos = 0; std::uint32_t buf = 0; int cnt = 0; bool bad = false;
    int bit() {
        if (cnt == 0) { if (pos >= n) { bad = true; return 0; } buf = p[pos++]; cnt = 8; }
        const int b = buf & 1; buf >>= 1; --cnt; return b;
    }
    std::uint32_t bits(int k) { std::uint32_t v = 0; for (int i = 0; i < k; ++i) v |= std::uint32_t(bit()) << i; return v; }
};
struct Huff {
    std::array<std::uint16_t, 16> count{};
    std::array<std::uint16_t, 320> symbol{};
    void build(const std::uint8_t* len, int n) {
        count.fill(0);
        for (int i = 0; i < n; ++i) ++count[len[i]];
        count[0] = 0;
        std::array<std::uint16_t, 16> offs{};
        for (int i = 1; i < 16; ++i) offs[i] = std::uint16_t(offs[i - 1] + count[i - 1]);
        for (int i = 0; i < n; ++i) if (len[i]) symbol[offs[len[i]]++] = std::uint16_t(i);
    }
    int decode(Bits& b) const {
        int code = 0, first = 0, index = 0;
        for (int l = 1; l < 16; ++l) {
            code |= b.bit();
            const int c = count[l];
            if (code - c < first) return symbol[index + (code - first)];
            index += c; first += c; first <<= 1; code <<= 1;
            if (b.bad) return -1;
        }
        return -1;
    }
};
bool inflate(const std::uint8_t* src, std::size_t n, std::vector<std::uint8_t>& out) {
    static const std::uint16_t lbase[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const std::uint16_t lext[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const std::uint16_t dbase[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const std::uint16_t dext[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    Bits b{src, n};
    int last;
    do {
        last = b.bit();
        const int type = int(b.bits(2));
        if (b.bad) return false;
        if (type == 0) {
            b.cnt = 0;
            if (b.pos + 4 > n) return false;
            const unsigned len = src[b.pos] | (src[b.pos + 1] << 8);
            b.pos += 4;
            if (b.pos + len > n) return false;
            out.insert(out.end(), src + b.pos, src + b.pos + len);
            b.pos += len;
        } else if (type == 1 || type == 2) {
            Huff lit, dist;
            if (type == 1) {
                std::uint8_t l[288];
                for (int i = 0; i < 144; ++i) l[i] = 8;
                for (int i = 144; i < 256; ++i) l[i] = 9;
                for (int i = 256; i < 280; ++i) l[i] = 7;
                for (int i = 280; i < 288; ++i) l[i] = 8;
                lit.build(l, 288);
                std::uint8_t d[30]; for (auto& v : d) v = 5;
                dist.build(d, 30);
            } else {
                const int nlen = int(b.bits(5)) + 257, ndist = int(b.bits(5)) + 1, ncode = int(b.bits(4)) + 4;
                static const std::uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                std::uint8_t lengths[320] = {0};
                for (int i = 0; i < ncode; ++i) lengths[order[i]] = std::uint8_t(b.bits(3));
                Huff cl; cl.build(lengths, 19);
                std::uint8_t all[320] = {0};
                int idx = 0;
                while (idx < nlen + ndist) {
                    int sym = cl.decode(b);
                    if (sym < 0 || b.bad) return false;
                    if (sym < 16) all[idx++] = std::uint8_t(sym);
                    else {
                        int rep, val = 0;
                        if (sym == 16) { if (idx == 0) return false; val = all[idx - 1]; rep = 3 + int(b.bits(2)); }
                        else if (sym == 17) rep = 3 + int(b.bits(3));
                        else rep = 11 + int(b.bits(7));
                        if (idx + rep > nlen + ndist) return false;
                        while (rep--) all[idx++] = std::uint8_t(val);
                    }
                }
                lit.build(all, nlen); dist.build(all + nlen, ndist);
            }
            for (;;) {
                const int sym = lit.decode(b);
                if (sym < 0 || b.bad) return false;
                if (sym < 256) out.push_back(std::uint8_t(sym));
                else if (sym == 256) break;
                else {
                    const int s = sym - 257;
                    if (s >= 29) return false;
                    const int len = lbase[s] + int(b.bits(lext[s]));
                    const int ds = dist.decode(b);
                    if (ds < 0 || ds >= 30) return false;
                    const std::size_t d = dbase[ds] + b.bits(dext[ds]);
                    if (d > out.size()) return false;
                    for (int i = 0; i < len; ++i) out.push_back(out[out.size() - d]);
                }
            }
        } else return false;
    } while (!last);
    return true;
}

std::uint32_t crcTable(std::uint32_t i) {
    static const auto t = [] { std::array<std::uint32_t, 256> a{}; for (std::uint32_t n = 0; n < 256; ++n) { std::uint32_t c = n; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; a[n] = c; } return a; }();
    return t[i];
}
std::uint32_t crc32(const std::uint8_t* d, std::size_t n, std::uint32_t c = 0xFFFFFFFFu) {
    for (std::size_t i = 0; i < n; ++i) c = crcTable((c ^ d[i]) & 0xFF) ^ (c >> 8);
    return c;
}
std::uint32_t be32(const std::uint8_t* p) { return (std::uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
void put32(std::vector<std::uint8_t>& v, std::uint32_t x) { for (int s = 24; s >= 0; s -= 8) v.push_back(std::uint8_t(x >> s)); }
void chunk(std::vector<std::uint8_t>& o, const char* type, const std::vector<std::uint8_t>& body) {
    put32(o, std::uint32_t(body.size()));
    std::vector<std::uint8_t> tb(type, type + 4);
    tb.insert(tb.end(), body.begin(), body.end());
    o.insert(o.end(), tb.begin(), tb.end());
    put32(o, ~crc32(tb.data(), tb.size()));
}
}  // namespace

bool decodePng(const std::vector<std::uint8_t>& d, Image& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    static const std::uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (d.size() < 33 || std::memcmp(d.data(), sig, 8) != 0) return fail("Это не PNG");
    std::size_t pos = 8;
    int w = 0, h = 0, depth = 0, ctype = 0, interlace = 0;
    std::vector<std::uint8_t> idat, plte, trns;
    while (pos + 12 <= d.size()) {
        const std::uint32_t len = be32(&d[pos]);
        if (pos + 12 + std::size_t(len) > d.size()) return fail("PNG обрезан");
        const char* t = reinterpret_cast<const char*>(&d[pos + 4]);
        const std::uint8_t* body = &d[pos + 8];
        if (!std::memcmp(t, "IHDR", 4) && len >= 13) { w = int(be32(body)); h = int(be32(body + 4)); depth = body[8]; ctype = body[9]; interlace = body[12]; }
        else if (!std::memcmp(t, "PLTE", 4)) plte.assign(body, body + len);
        else if (!std::memcmp(t, "tRNS", 4)) trns.assign(body, body + len);
        else if (!std::memcmp(t, "IDAT", 4)) idat.insert(idat.end(), body, body + len);
        else if (!std::memcmp(t, "IEND", 4)) break;
        pos += 12 + len;
    }
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return fail("Неверный размер PNG");
    if (interlace) return fail("Чересстрочный PNG не поддерживается");
    if (depth != 8 && depth != 16) return fail("Поддерживаются PNG с 8 или 16 бит на канал");
    int ch;
    switch (ctype) { case 0: ch = 1; break; case 2: ch = 3; break; case 3: ch = 1; break; case 4: ch = 2; break; case 6: ch = 4; break; default: return fail("Неизвестный тип PNG"); }
    if (ctype == 3 && depth != 8) return fail("Палитровый PNG только 8 бит");
    if (idat.size() < 6) return fail("Нет данных изображения");
    std::vector<std::uint8_t> raw;
    raw.reserve(std::size_t(w) * h * ch * (depth / 8) + h);
    if (!inflate(idat.data() + 2, idat.size() - 2, raw)) return fail("Ошибка распаковки PNG");
    const int bpp = ch * (depth / 8);
    const std::size_t stride = std::size_t(w) * bpp;
    if (raw.size() < (stride + 1) * h) return fail("PNG повреждён (мало данных)");
    std::vector<std::uint8_t> img(stride * h);
    for (int y = 0; y < h; ++y) {
        const int f = raw[(stride + 1) * y];
        const std::uint8_t* in = &raw[(stride + 1) * y + 1];
        std::uint8_t* cur = &img[stride * y];
        const std::uint8_t* up = y ? &img[stride * (y - 1)] : nullptr;
        for (std::size_t i = 0; i < stride; ++i) {
            const int a = i >= std::size_t(bpp) ? cur[i - bpp] : 0, b = up ? up[i] : 0, c = (up && i >= std::size_t(bpp)) ? up[i - bpp] : 0;
            int v = in[i];
            switch (f) {
                case 0: break;
                case 1: v += a; break;
                case 2: v += b; break;
                case 3: v += (a + b) / 2; break;
                case 4: { const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c); v += (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c); break; }
                default: return fail("Неверный фильтр PNG");
            }
            cur[i] = std::uint8_t(v);
        }
    }
    out = Image(w, h);
    const int step = depth / 8;   // для 16 бит берём старший байт
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const std::uint8_t* p = &img[stride * y + std::size_t(x) * bpp];
            Color c;
            switch (ctype) {
                case 0: c = {p[0], p[0], p[0], 255}; break;
                case 2: c = {p[0], p[step], p[2 * step], 255}; break;
                case 3: { const std::size_t i = p[0]; if (i * 3 + 2 >= plte.size()) return fail("Неверная палитра"); c = {plte[i * 3], plte[i * 3 + 1], plte[i * 3 + 2], std::uint8_t(i < trns.size() ? trns[i] : 255)}; break; }
                case 4: c = {p[0], p[0], p[0], p[step]}; break;
                default: c = {p[0], p[step], p[2 * step], p[3 * step]}; break;
            }
            out.set(x, y, c);
        }
    return true;
}

bool loadPng(const std::string& path, Image& out, std::string* err) {
    bool ok = false;
    const auto d = readFile(path, &ok);
    if (!ok) { if (err) *err = "Не удалось открыть файл: " + path; return false; }
    return decodePng(d, out, err);
}

std::vector<std::uint8_t> encodePng(const Image& img) {
    std::vector<std::uint8_t> o = {137, 80, 78, 71, 13, 10, 26, 10};
    std::vector<std::uint8_t> ihdr;
    put32(ihdr, std::uint32_t(img.w)); put32(ihdr, std::uint32_t(img.h));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk(o, "IHDR", ihdr);
    std::vector<std::uint8_t> raw;
    const std::size_t stride = std::size_t(img.w) * 4;
    for (int y = 0; y < img.h; ++y) { raw.push_back(0); raw.insert(raw.end(), img.px.begin() + std::ptrdiff_t(stride * y), img.px.begin() + std::ptrdiff_t(stride * (y + 1))); }
    std::vector<std::uint8_t> z = {0x78, 0x01};
    std::uint32_t a = 1, b = 0;
    for (auto v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (std::size_t p = 0; p < raw.size() || p == 0;) {
        const std::size_t n = std::min<std::size_t>(65535, raw.size() - p);
        const bool last = p + n >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(std::uint8_t(n)); z.push_back(std::uint8_t(n >> 8));
        z.push_back(std::uint8_t(~n)); z.push_back(std::uint8_t((~n) >> 8));
        z.insert(z.end(), raw.begin() + std::ptrdiff_t(p), raw.begin() + std::ptrdiff_t(p + n));
        p += n;
        if (last) break;
    }
    put32(z, (b << 16) | a);
    chunk(o, "IDAT", z);
    chunk(o, "IEND", {});
    return o;
}
bool savePng(const std::string& path, const Image& img) { return writeFile(path, encodePng(img)); }

}  // namespace nx

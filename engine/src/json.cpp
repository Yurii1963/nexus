#include "nx/json.h"

#include <cstdlib>

namespace nx::json {
namespace {
struct P {
    const std::string& t; std::size_t i = 0; std::string err;
    bool fail(const char* m) { if (err.empty()) err = std::string(m) + " (позиция " + std::to_string(i) + ")"; return false; }
    void ws() { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) ++i; }
    static void utf8(std::string& s, unsigned c) {
        if (c < 0x80) s += char(c);
        else if (c < 0x800) { s += char(0xC0 | (c >> 6)); s += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { s += char(0xE0 | (c >> 12)); s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63)); }
        else { s += char(0xF0 | (c >> 18)); s += char(0x80 | ((c >> 12) & 63)); s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63)); }
    }
    bool hex4(unsigned& v) {
        if (i + 4 > t.size()) return fail("Обрезан \\u");
        v = 0;
        for (int k = 0; k < 4; ++k) { const char c = t[i++]; v <<= 4; if (c >= '0' && c <= '9') v |= c - '0'; else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10; else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10; else return fail("Неверный \\u"); }
        return true;
    }
    bool str(std::string& r) {
        ++i;
        while (i < t.size()) {
            const char c = t[i++];
            if (c == '"') return true;
            if (c == '\\') {
                if (i >= t.size()) break;
                const char e = t[i++];
                switch (e) {
                    case '"': r += '"'; break; case '\\': r += '\\'; break; case '/': r += '/'; break;
                    case 'b': r += '\b'; break; case 'f': r += '\f'; break; case 'n': r += '\n'; break; case 'r': r += '\r'; break; case 't': r += '\t'; break;
                    case 'u': { unsigned u; if (!hex4(u)) return false;
                        if (u >= 0xD800 && u < 0xDC00 && i + 1 < t.size() && t[i] == '\\' && t[i + 1] == 'u') { i += 2; unsigned lo; if (!hex4(lo)) return false; u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); }
                        utf8(r, u); break; }
                    default: return fail("Неверная escape-последовательность");
                }
            } else r += c;
        }
        return fail("Строка не закрыта");
    }
    bool value(Value& v, int depth) {
        if (depth > 64) return fail("Слишком глубокая вложенность");
        ws();
        if (i >= t.size()) return fail("Неожиданный конец");
        const char c = t[i];
        if (c == '{') {
            v.type = Value::Object; ++i; ws();
            if (i < t.size() && t[i] == '}') { ++i; return true; }
            for (;;) {
                ws();
                if (i >= t.size() || t[i] != '"') return fail("Ожидался ключ");
                std::string k; if (!str(k)) return false;
                ws(); if (i >= t.size() || t[i] != ':') return fail("Ожидалось ':'");
                ++i;
                if (!value(v.o[k], depth + 1)) return false;
                ws();
                if (i < t.size() && t[i] == ',') { ++i; continue; }
                if (i < t.size() && t[i] == '}') { ++i; return true; }
                return fail("Ожидалось ',' или '}'");
            }
        }
        if (c == '[') {
            v.type = Value::Array; ++i; ws();
            if (i < t.size() && t[i] == ']') { ++i; return true; }
            for (;;) {
                v.a.emplace_back();
                if (!value(v.a.back(), depth + 1)) return false;
                ws();
                if (i < t.size() && t[i] == ',') { ++i; continue; }
                if (i < t.size() && t[i] == ']') { ++i; return true; }
                return fail("Ожидалось ',' или ']'");
            }
        }
        if (c == '"') { v.type = Value::String; return str(v.s); }
        if (t.compare(i, 4, "true") == 0) { v.type = Value::Bool; v.b = true; i += 4; return true; }
        if (t.compare(i, 5, "false") == 0) { v.type = Value::Bool; v.b = false; i += 5; return true; }
        if (t.compare(i, 4, "null") == 0) { v.type = Value::Null; i += 4; return true; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            char* end = nullptr;
            v.n = std::strtod(t.c_str() + i, &end);
            const std::size_t used = std::size_t(end - (t.c_str() + i));
            if (used == 0) return fail("Неверное число");
            i += used; v.type = Value::Number; return true;
        }
        return fail("Неожиданный символ");
    }
};
}  // namespace

bool parse(const std::string& text, Value& out, std::string* err) {
    P p{text, 0, {}};
    out = Value{};
    if (!p.value(out, 0)) { if (err) *err = p.err; return false; }
    p.ws();
    if (p.i != text.size()) { if (err) *err = "Лишние данные после JSON"; return false; }
    return true;
}

}  // namespace nx::json

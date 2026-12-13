#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nx::json {

struct Value {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Value> a;
    std::map<std::string, Value> o;

    bool isObject() const { return type == Object; }
    bool isArray() const { return type == Array; }
    const Value& operator[](const std::string& k) const { static const Value nul; auto it = o.find(k); return it == o.end() ? nul : it->second; }
    const Value& operator[](std::size_t i) const { static const Value nul; return i < a.size() ? a[i] : nul; }
    bool has(const std::string& k) const { return o.count(k) > 0; }
    double num(double def = 0) const { return type == Number ? n : def; }
    int integer(int def = 0) const { return type == Number ? int(n) : def; }
    bool boolean(bool def = false) const { return type == Bool ? b : def; }
    std::string str(const std::string& def = {}) const { return type == String ? s : def; }
    std::size_t size() const { return type == Array ? a.size() : type == Object ? o.size() : 0; }
};

/// Разбор JSON (RFC 8259). Глубина вложенности ограничена. false + сообщение при ошибке.
bool parse(const std::string& text, Value& out, std::string* err = nullptr);

}  // namespace nx::json

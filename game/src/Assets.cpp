#include "Assets.h"

#include <cstdio>

namespace game {

double Balance::num(const std::string& path, double def) const {
    const json::Value* v = &root;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t dot = path.find('.', start);
        const std::string key = path.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (!v->isObject() || !v->has(key)) return def;
        v = &(*v)[key];
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return v->type == json::Value::Number ? v->n : def;
}

std::string Assets::readText(const std::string& rel, bool* ok) const {
    bool good = false;
    const auto d = readFile(dir_ + "/" + rel, &good);
    if (ok) *ok = good;
    return std::string(d.begin(), d.end());
}
bool Assets::exists(const std::string& rel) const { bool ok = false; readFile(dir_ + "/" + rel, &ok); return ok; }

bool Assets::load(const std::string& dir, std::string* err) {
    dir_ = dir;
    if (!loadFont(dir_ + "/font/font.json", font, err)) return false;
    bool ok = false;
    const std::string bal = readText("data/balance.json", &ok);
    if (ok) { std::string e; if (!json::parse(bal, balance.root, &e)) { std::fprintf(stderr, "balance.json: %s (используются значения по умолчанию)\n", e.c_str()); balance.root = json::Value{}; } }
    const std::string ch = readText("data/characters.json", &ok);
    if (ok) {
        json::Value v; std::string e;
        if (json::parse(ch, v, &e)) {
            for (const auto& kv : v.o) {
                Character c; c.name = kv.second["name"].str(kv.first);
                c.color = {std::uint8_t(kv.second["color"][0].integer(255)), std::uint8_t(kv.second["color"][1].integer(255)), std::uint8_t(kv.second["color"][2].integer(255)), 255};
                c.blip = float(kv.second["blip"].num(300));
                characters[kv.first] = c;
            }
        } else std::fprintf(stderr, "characters.json: %s\n", e.c_str());
    }
    return true;
}

std::shared_ptr<Image> Assets::image(const std::string& rel) {
    auto it = images_.find(rel);
    if (it != images_.end()) return it->second;
    auto img = std::make_shared<Image>();
    std::string err;
    if (!loadPng(dir_ + "/" + rel, *img, &err)) { std::fprintf(stderr, "Нет картинки %s (%s)\n", rel.c_str(), err.c_str()); img = nullptr; }
    images_[rel] = img;
    return img;
}
std::shared_ptr<SpriteSheet> Assets::sheet(const std::string& name) {
    auto it = sheets_.find(name);
    if (it != sheets_.end()) return it->second;
    std::string err;
    auto s = loadSpriteSheet(dir_ + "/sprites/" + name + ".json", &err);
    if (!s) std::fprintf(stderr, "Нет спрайта %s (%s)\n", name.c_str(), err.c_str());
    sheets_[name] = s;
    return s;
}
std::shared_ptr<AudioClip> Assets::sound(const std::string& rel) {
    auto it = sounds_.find(rel);
    if (it != sounds_.end()) return it->second;
    std::string err;
    auto s = AudioClip::loadWav(dir_ + "/" + rel, &err);
    sounds_[rel] = s;   // отсутствие звука — не ошибка: просто тишина
    return s;
}

std::string Assets::findDir(const std::string& argv0) {
    std::string base;
    const auto sl = argv0.find_last_of("/\\");
    if (sl != std::string::npos) base = argv0.substr(0, sl + 1);
    const std::string cands[] = {"assets", base + "assets", base + "../assets", base + "game/assets", "game/assets", base + "../game/assets", base + "../../game/assets"};
    for (const auto& c : cands) { bool ok = false; readFile(c + "/font/font.json", &ok); if (ok) return c; }
    return {};
}

}  // namespace game

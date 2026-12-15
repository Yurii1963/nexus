// Загрузка и хранение всех ресурсов: картинки, спрайты, звуки, шрифт и числа баланса.
// Всё лежит в папке assets/ рядом с игрой — меняйте файлы, перекомпилировать ничего не нужно.
#pragma once
#include "Common.h"

namespace game {

struct Character { std::string name; Color color{255, 255, 255, 255}; float blip = 300; };   // как выглядит и «звучит» говорящий

/// Числа баланса из assets/data/balance.json. num("enemies.slime.hp", 2) — значение или запасное, если в файле нет.
struct Balance {
    json::Value root;
    double num(const std::string& path, double def) const;
};

class Assets {
public:
    bool load(const std::string& dir, std::string* err);
    const std::string& dir() const { return dir_; }

    BitmapFont font;
    Balance balance;
    std::map<std::string, Character> characters;

    std::shared_ptr<Image> image(const std::string& relPath);                 // например "tiles/village.png"; nullptr, если файла нет
    std::shared_ptr<SpriteSheet> sheet(const std::string& name);              // sprites/<name>.json + .png; nullptr, если нет
    std::shared_ptr<AudioClip> sound(const std::string& relPath);             // WAV; nullptr, если файла нет
    std::string readText(const std::string& relPath, bool* ok = nullptr) const;
    bool exists(const std::string& relPath) const;

    static std::string findDir(const std::string& argv0);                     // ищет папку assets рядом с программой

private:
    std::string dir_;
    std::map<std::string, std::shared_ptr<Image>> images_;
    std::map<std::string, std::shared_ptr<SpriteSheet>> sheets_;
    std::map<std::string, std::shared_ptr<AudioClip>> sounds_;
};

}  // namespace game

// Диалоги: тексты лежат в assets/dialogs/*.txt. Формат:
//
//   [lvl01_intro]                  — имя диалога в квадратных скобках
//   Тео: Где это я?                — «Кто говорит: реплика» (кто — ключ из data/characters.json)
//   Светлик: Ой-ой-ой!
//   ? Включить маяк -> ending_light   — вариант выбора: «? текст -> имя_следующего_диалога»
//   ? Оставить туман -> ending_silence
//   @end                           — команда: показать финальные титры
//
// Пустые строки и строки с «//» в начале игнорируются.
#pragma once
#include "Assets.h"

namespace game {

struct DialogueLine { std::string speaker, text; };
struct DialogueChoice { std::string text, next; };
struct DialogueItem { bool isChoice = false; DialogueLine line; std::vector<DialogueChoice> choices; std::string command; };
using DialogueScript = std::vector<DialogueItem>;

/// Разбор файла диалогов в набор сценариев по именам.
bool parseDialogues(const std::string& text, std::map<std::string, DialogueScript>& out, std::string* err = nullptr);

class DialogueBox {
public:
    explicit DialogueBox(Assets& a) : assets_(a) {}
    void load(const std::string& text);                               // добавляет диалоги из текста
    bool has(const std::string& id) const { return scripts_.count(id) > 0; }
    bool start(const std::string& id);
    bool active() const { return active_; }
    void skip() { active_ = false; }                                   // оборвать диалог (для отладки)
    /// accept — нажали «дальше», up/down — выбор варианта. Возвращает команду (например "end"), если диалог её выполнил.
    std::string update(float dt, bool accept, bool up, bool down);
    void draw(Image& frame) const;
    std::function<void(const Character&)> onBlip;                     // «голосовой звук» на каждую букву
    std::function<void(const std::string&, int)> onLine;              // началась реплика (имя диалога, номер реплики) — сюда подключается озвучка
    std::function<void(const std::string&)> onFinished;               // диалог закончился (передаётся его имя)
    const std::string& currentId() const { return id_; }

private:
    void showItem();
    Assets& assets_;
    std::map<std::string, DialogueScript> scripts_;
    DialogueScript cur_;
    std::string id_;
    std::size_t pos_ = 0;
    bool active_ = false;
    float shown_ = 0;            // сколько символов уже напечатано
    int choice_ = 0;
    std::vector<char32_t> text_; // текущая реплика по символам
    float blipTimer_ = 0;
};

}  // namespace game

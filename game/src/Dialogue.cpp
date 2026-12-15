#include "Dialogue.h"

#include <sstream>

namespace game {

static std::string trim(const std::string& s) {
    const std::size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool parseDialogues(const std::string& text, std::map<std::string, DialogueScript>& out, std::string* err) {
    std::istringstream in(text);
    std::string line, cur;
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        const std::string t = trim(line);
        if (t.empty() || t.rfind("//", 0) == 0) continue;
        if (t.front() == '[' && t.back() == ']') {
            cur = t.substr(1, t.size() - 2);
            if (cur.empty()) { if (err) *err = "Строка " + std::to_string(n) + ": пустое имя диалога"; return false; }
            out[cur];   // создаём пустой сценарий
            continue;
        }
        if (cur.empty()) { if (err) *err = "Строка " + std::to_string(n) + ": реплика вне диалога (нужна строка [имя])"; return false; }
        DialogueScript& s = out[cur];
        if (t[0] == '@') { DialogueItem it; it.command = trim(t.substr(1)); s.push_back(it); continue; }
        if (t[0] == '?') {
            const auto arrow = t.find("->");
            DialogueChoice c;
            c.text = trim(t.substr(1, arrow == std::string::npos ? std::string::npos : arrow - 1));
            c.next = arrow == std::string::npos ? std::string() : trim(t.substr(arrow + 2));
            if (!s.empty() && s.back().isChoice) s.back().choices.push_back(c);
            else { DialogueItem it; it.isChoice = true; it.choices.push_back(c); s.push_back(it); }
            continue;
        }
        const auto colon = t.find(':');
        if (colon == std::string::npos) { if (err) *err = "Строка " + std::to_string(n) + ": ожидалось «Кто: реплика»"; return false; }
        DialogueItem it; it.line.speaker = trim(t.substr(0, colon)); it.line.text = trim(t.substr(colon + 1));
        s.push_back(it);
    }
    return true;
}

void DialogueBox::load(const std::string& text) {
    std::string err;
    if (!parseDialogues(text, scripts_, &err)) std::fprintf(stderr, "Диалоги: %s\n", err.c_str());
}

bool DialogueBox::start(const std::string& id) {
    auto it = scripts_.find(id);
    if (it == scripts_.end() || it->second.empty()) return false;
    cur_ = it->second; id_ = id; pos_ = 0; active_ = true;
    showItem();
    return true;
}

void DialogueBox::showItem() {
    shown_ = 0; choice_ = 0; blipTimer_ = 0;
    text_.clear();
    if (pos_ < cur_.size() && !cur_[pos_].isChoice && cur_[pos_].command.empty()) {
        text_ = decodeUtf8(cur_[pos_].line.text);
        int n = 0;                                            // номер реплики считаем только по репликам (без команд и выборов)
        for (std::size_t i = 0; i < pos_; ++i) if (!cur_[i].isChoice && cur_[i].command.empty()) ++n;
        if (onLine) onLine(id_, n + 1);
    }
}

std::string DialogueBox::update(float dt, bool accept, bool up, bool down) {
    if (!active_) return {};
    // команды («@end») выполняются сразу, окно для них не показывается
    if (pos_ < cur_.size() && !cur_[pos_].command.empty()) {
        const std::string cmd = cur_[pos_].command;
        ++pos_;
        if (pos_ >= cur_.size()) { active_ = false; if (onFinished) onFinished(id_); }
        else showItem();
        return cmd;
    }
    if (!active_ || pos_ >= cur_.size()) { active_ = false; return {}; }
    DialogueItem& it = cur_[pos_];
    if (it.isChoice) {
        const int n = int(it.choices.size());
        if (up) choice_ = (choice_ + n - 1) % n;
        if (down) choice_ = (choice_ + 1) % n;
        if (accept) {
            const std::string next = it.choices[std::size_t(choice_)].next;
            const std::string finishedId = id_;
            active_ = false;
            if (!next.empty() && !start(next)) { if (onFinished) onFinished(finishedId); }
            else if (next.empty() && onFinished) onFinished(finishedId);
        }
        return {};
    }
    // печатаем по буквам
    const float speed = 38.f;
    const float before = shown_;
    if (shown_ < float(text_.size())) shown_ = std::min(float(text_.size()), shown_ + speed * dt);
    if (int(shown_) != int(before) && onBlip && int(shown_) % 2 == 0 && int(shown_) > 0 && text_[std::size_t(int(shown_)) - 1] != U' ') {
        const auto ch = assets_.characters.find(it.line.speaker);
        onBlip(ch != assets_.characters.end() ? ch->second : Character{});
    }
    if (accept) {
        if (shown_ < float(text_.size())) shown_ = float(text_.size());      // первое нажатие — допечатать
        else {
            ++pos_;
            if (pos_ >= cur_.size()) { active_ = false; if (onFinished) onFinished(id_); }
            else showItem();
        }
    }
    return {};
}

void DialogueBox::draw(Image& frame) const {
    if (!active_ || pos_ >= cur_.size()) return;
    const BitmapFont& f = assets_.font;
    const int boxX = 16, boxW = kViewW - 32, boxH = 74, boxY = 34;
    fillRect(frame, boxX - 1, boxY - 1, boxW + 2, boxH + 2, {235, 215, 150, 255});
    fillRect(frame, boxX, boxY, boxW, boxH, {18, 20, 38, 235});
    const DialogueItem& it = cur_[pos_];
    if (it.isChoice) {
        int y = boxY + 10;
        for (std::size_t i = 0; i < it.choices.size(); ++i) {
            const bool sel = int(i) == choice_;
            drawText(frame, f, boxX + 14, y, std::string(sel ? "▶ " : "   ") + it.choices[i].text, sel ? Color{255, 230, 120, 255} : Color{200, 200, 215, 255}, true);
            y += f.lineHeight + 4;
        }
        return;
    }
    const auto ch = assets_.characters.find(it.line.speaker);
    const Color col = ch != assets_.characters.end() ? ch->second.color : Color{255, 255, 255, 255};
    const std::string name = ch != assets_.characters.end() ? ch->second.name : it.line.speaker;
    drawText(frame, f, boxX + 10, boxY + 6, name, col, true);
    std::vector<char32_t> part(text_.begin(), text_.begin() + std::min<std::size_t>(text_.size(), std::size_t(shown_)));
    const auto lines = wrapText(f, encodeUtf8(part), boxW - 24);
    int y = boxY + 6 + f.lineHeight + 4;
    for (const auto& l : lines) { drawText(frame, f, boxX + 12, y, l, {240, 240, 250, 255}, true); y += f.lineHeight; }
    if (shown_ >= float(text_.size())) drawText(frame, f, boxX + boxW - 18, boxY + boxH - 16, "▶", {255, 230, 120, 255});
}

}  // namespace game

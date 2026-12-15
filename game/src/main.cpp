// Точка входа: открывает окно, загружает ресурсы и запускает игровой цикл.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Game.h"

using namespace game;

int main(int argc, char** argv) {
    std::string shot, assetDir, script;
    int frames = 0, startLevel = -1, teleport = -1;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--level") && i + 1 < argc) startLevel = std::atoi(argv[++i]) - 1;
        else if (!std::strcmp(argv[i], "--x") && i + 1 < argc) teleport = std::atoi(argv[++i]);   // для проверки: поставить героя в колонку (плитки)
        else if (!std::strcmp(argv[i], "--assets") && i + 1 < argc) assetDir = argv[++i];
        else if (!std::strcmp(argv[i], "--auto")) script = "auto";
    }
    if (assetDir.empty()) assetDir = Assets::findDir(argv[0]);
    if (assetDir.empty()) { std::fprintf(stderr, "Не найдена папка assets (положите её рядом с игрой).\n"); return 1; }

    Assets assets;
    std::string err;
    if (!assets.load(assetDir, &err)) { std::fprintf(stderr, "Не удалось загрузить ресурсы: %s\n", err.c_str()); return 1; }

    AudioMixer mixer;
    AudioOutput out(mixer);
    if (shot.empty()) out.start();                 // в режиме скриншота звук не нужен

    Game game(assets, mixer);
    if (startLevel >= 0 && !game.startLevel(startLevel)) return 1;
    if (teleport >= 0) game.debugTeleport(teleport);

    AppConfig cfg;
    cfg.title = "Маяк на краю туману"; cfg.width = kViewW; cfg.height = kViewH; cfg.windowScale = 2;
    cfg.maxFrames = shot.empty() ? 0 : (frames > 0 ? frames : 180);
    const bool autoplay = !script.empty();

    runApp(cfg,
        [&](float dt, const Input& in) {
            Input effective = in;
            if (autoplay && game.state == State::Playing) {             // режим «автопилот» для проверки: бежим вправо, прыгаем, бьём
                effective.down[Key::Right] = true;
                if (int(game.time * 1.3f) != int((game.time - dt) * 1.3f)) effective.pressedNow[Key::Space] = effective.down[Key::Space] = true;
                if (int(game.time * 2.1f) != int((game.time - dt) * 2.1f)) effective.pressedNow['X'] = true;
            } else if (autoplay && (game.state == State::Dialogue)) effective.pressedNow[Key::Enter] = (int(game.time * 6) != int((game.time - dt) * 6));
            game.update(dt, effective);
            if (game.wantsQuit) std::exit(0);
        },
        [&](Image& frame) { game.draw(frame); });

    if (!shot.empty()) {
        Image frame(cfg.width, cfg.height);
        game.draw(frame);
        if (!savePng(shot, frame)) { std::fprintf(stderr, "Не удалось записать %s\n", shot.c_str()); return 1; }
        std::printf("Кадр сохранён: %s (уровень %d, состояние %d)\n", shot.c_str(), game.levelIndex + 1, int(game.state));
    }
    return 0;
}

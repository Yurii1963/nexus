#!/usr/bin/env python3
"""Генератор рівнів: збирає карту з простих команд і пише game/assets/levels/levelNN.txt.
Ви можете й просто редагувати готові .txt вручну — карта там звичайний текст.

Легенда:  . повітря   # земля   p платформа   W цегла   ^ шипи   @ старт   > вихід   F чекпоінт
          s слиз   b кажан   g привид   B бос   c іскра   L осколок   o сфера світла   h серце   1-9 персонажі
"""
import os, sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "game", "assets", "levels")

class Grid:
    def __init__(self, w, h=17):
        self.w, self.h = w, h
        self.g = [["."] * w for _ in range(h)]
    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h: self.g[y][x] = c
    def get(self, x, y): return self.g[y][x] if 0 <= x < self.w and 0 <= y < self.h else "#"
    def ground(self, x0, x1, top, ch="#"):
        for x in range(x0, x1 + 1):
            for y in range(top, self.h): self.put(x, y, ch)
    def pit(self, x0, x1):
        """Яма: убирает землю в колонках x0..x1 (герой падает и возвращается на чекпоінт)."""
        for x in range(x0, x1 + 1):
            for y in range(self.h): self.put(x, y, ".")
    def plat(self, x, y, n, ch="p"):
        for i in range(n): self.put(x + i, y, ch)
    def wall(self, x, y0, y1, ch="W"):
        for y in range(y0, y1 + 1): self.put(x, y, ch)
    def row(self, x, y, s):
        for i, c in enumerate(s): self.put(x + i, y, c)
    def coins(self, x, y, n, dx=1):
        for i in range(n): self.put(x + i * dx, y, "c")
    def top(self, x):
        """Верхняя твёрдая клетка в колонке x."""
        for y in range(self.h):
            if self.g[y][x] in "#pW": return y
        return self.h
    def text(self): return "\n".join("".join(r) for r in self.g)

def write(n, header, grid):
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, f"level{n:02d}.txt"), "w", encoding="utf8") as f:
        f.write("# Рівень %d. Шапка: параметри; після рядка --- іде карта (див. легенду у tools/make_levels.py)\n" % n)
        for k, v in header.items():
            if k == "npcs":
                for d, s in v.items(): f.write(f"npc {d}: {s}\n")
            else: f.write(f"{k}: {v}\n")
        f.write("---\n" + grid.text() + "\n")

# ------------------------------------------------------------------ рівень 1: село
def level1():
    g = Grid(130)
    g.ground(0, 129, 14)
    g.put(2, 13, "@")
    g.put(8, 13, "1"); g.put(15, 13, "2"); g.put(24, 13, "3")
    g.coins(11, 12, 4)
        # яма 1 и платформы
    g.pit(35, 38)
    g.plat(36, 11, 3); g.coins(36, 10, 3)
    g.put(33, 13, "s"); g.put(42, 13, "s")
    g.coins(44, 11, 3)
    # ступени
    g.ground(48, 51, 13); g.ground(52, 55, 12); g.ground(56, 59, 11)
    g.put(50, 12, "c"); g.put(54, 11, "c"); g.put(58, 10, "c")
    g.put(69, 13, "o")
    # яма 2
    g.pit(60, 66)
    g.plat(61, 11, 2); g.plat(64, 11, 2); g.coins(61, 10, 5)
    g.put(70, 13, "F")
    g.put(73, 13, "s"); g.put(78, 13, "s"); g.put(81, 13, "s")
    g.coins(74, 11, 6)
    # шипы
    g.row(86, 13, "^^^"); g.coins(86, 10, 3)
    g.plat(85, 11, 5)
    g.put(95, 13, "h")
    g.put(98, 12, "b")
    g.pit(100, 103)
    g.plat(100, 12, 4); g.coins(100, 11, 4)
    g.put(108, 13, "s")
    g.wall(112, 10, 13); g.wall(113, 10, 13); g.put(110, 13, "c")
    g.plat(108, 11, 3); g.put(109, 10, "c")
    g.put(118, 13, "4")
    g.put(126, 13, ">")
    write(1, {"title": "Сіль. Село біля маяка", "biome": "village", "music": "village", "dark": 0, "intro": "l1_intro", "outro": "l1_outro",
              "npcs": {"1": "villager l1_villager", "2": "- l1_sign", "3": "elder l1_elder", "4": "- l1_sign"}}, g)

# ------------------------------------------------------------------ «Бігун»: збирає рівень зі шматків
# Правила проходимості (їх же перевіряє тест tst_game_levels): сходинка вгору ≤ 3, яма ≤ 4 клітинки
# без платформ; а ширші ями мають платформи через кожні ≤ 3.
import random

class Runner:
    def __init__(self, w, h=17, gy=14, seed=1):
        self.g = Grid(w, h); self.x = 0; self.gy = gy; self.r = random.Random(seed); self.w = w; self.h = h
        self.checkpoint_gap = 0
    def col(self, x, top):
        for y in range(top, self.g.h): self.g.put(x, y, "#")
    def flat(self, n, items=""):
        """Рівна земля n клітинок. items — рядок символів, що ставляться на землю підряд з відступом."""
        for i in range(n): self.col(self.x + i, self.gy)
        if items:
            step = max(1, n // (len(items) + 1))
            for k, c in enumerate(items):
                if c != "_": self.g.put(self.x + step * (k + 1), self.gy - 1, c)
        self.x += n; self.checkpoint_gap += n
    def up(self, dh):
        self.gy -= dh
    def down(self, dh):
        self.gy += dh
    def stairs_up(self, steps, width=3):
        for _ in range(steps):
            self.up(1); self.flat(width)
    def stairs_down(self, steps, width=3):
        for _ in range(steps):
            self.down(1); self.flat(width)
    def pit(self, n, plat=True):
        """Яма шириною n. Якщо вона широка — всередині платформи-«камінці»."""
        if n > 4 and plat:
            k = 0
            while k < n:
                if k % 3 == 1 and k + 2 <= n: self.g.plat(self.x + k, self.gy - 2, 2)
                k += 1
            self.g.plat(self.x + n - 3, self.gy - 2, 2) if n > 5 else None
        self.x += n
    def spikes(self, n):
        for i in range(n): self.col(self.x + i, self.gy); self.g.put(self.x + i, self.gy - 1, "^")
        self.x += n
    def arc(self, x, n, h=3):
        for i in range(n): self.g.put(x + i, self.gy - h, "c")
    def checkpoint(self):
        self.g.put(self.x - 2, self.gy - 1, "F"); self.checkpoint_gap = 0
    def high_branch(self, n=3, ch="L"):
        """Необов'язкова гілка догори сходинками ≤ 3: на верхівці — предмет ch."""
        y = self.gy; x = self.x
        for i in range(n):
            y -= 3; self.g.plat(x + i * 3, y, 3)
        self.g.put(x + (n - 1) * 3 + 1, y - 1, ch)
        return x

def finish(rn, last_flat=6, door=True):
    rn.flat(last_flat)
    if door: rn.g.put(rn.x - 3, rn.gy - 1, ">")
    return rn.g

def arena(rn, width=34, boss="B"):
    """Арена боса: рівна земля з цегляними стінами по краях; двері виходу праворуч."""
    rn.flat(3)
    x0 = rn.x
    rn.flat(width)
    rn.g.put(x0 + width // 2, rn.gy - 1, boss)
    rn.g.put(x0 + width - 3, rn.gy - 1, ">")
    rn.flat(3)

def level_biome(n, title, biome, music, density, seed, width_units, npcs, header_extra=None, special=None, boss=None, dark=0, ground=14):
    rn = Runner(400, 17, ground, seed)
    rn.flat(8, "@_1")                       # старт; 1 — перший персонаж
    r = rn.r
    for u in range(width_units):
        kind = r.choice(["flat", "flat", "pit", "stairs", "spikes", "plat"] if density > 1 else ["flat", "pit", "stairs"])
        if kind == "flat":
            e = "".join(r.choice(["s", "c", "c", "_", "b", "g"][: (4 if density == 1 else 6 if density == 2 else 6)]) for _ in range(r.randrange(2, 4)))
            rn.flat(r.randrange(7, 11), e)
        elif kind == "pit":
            rn.pit(r.randrange(2, 5) if density < 3 else r.randrange(3, 7)); rn.flat(r.randrange(4, 7), "c_c")
        elif kind == "stairs":
            if rn.gy > 10 and r.random() < .6: rn.stairs_up(r.randrange(2, 4)); rn.flat(5, "s_c")
            elif rn.gy < 14: rn.stairs_down(r.randrange(1, 3)); rn.flat(4, "c")
            else: rn.flat(6, "s")
        elif kind == "spikes":
            rn.flat(4); rn.spikes(r.randrange(1, 3)); rn.flat(5, "c_s" if density > 1 else "c")
        else:
            rn.flat(3); rn.pit(4); rn.g.plat(rn.x - 3, rn.gy - 3, 2); rn.g.coins(rn.x - 3, rn.gy - 4, 2); rn.flat(5)
        if rn.checkpoint_gap > 40: rn.checkpoint()
        if u == width_units // 3: rn.g.put(rn.x - 4, rn.gy - 1, "o")
        if u == width_units // 2: rn.g.put(rn.x - 5, rn.gy - 1, "h")
        if u == width_units // 2 and special == "shard": rn.checkpoint(); rn.high_branch(3, "L")
        if u == (2 * width_units) // 3: rn.g.put(rn.x - 6, rn.gy - 1, "2")
    if boss: arena(rn)
    else: finish(rn)
    # обрезаем ширину по последнему занятому столбцу
    w = rn.x + 2
    g = Grid(w, 17); g.g = [row[:w] for row in rn.g.g]
    hdr = {"title": title, "biome": biome, "music": music, "dark": dark, "intro": f"l{n}_intro", "outro": f"l{n}_outro"}
    if boss: hdr["boss"] = boss
    hdr["npcs"] = npcs
    write(n, hdr, g)

def levels2_to_10():
    level_biome(2, "Ліс Шепотінь", "forest", "forest", 2, 22, 11, {"1": "hermit l2_hermit", "2": "- l2_hint"}, special="shard")
    level_biome(3, "Болото ліхтарників", "swamp", "swamp", 2, 33, 12, {"1": "villager l3_lost", "2": "- l3_sign"})
    level_biome(4, "Покинутий млин", "mill", "mill", 2, 44, 10, {"1": "- l4_sign", "2": "- l4_sign"}, boss="miller")
    level_biome(5, "Вітряні скелі", "cliffs", "cliffs", 3, 55, 13, {"1": "- l5_notes", "2": "- l5_notes"}, ground=14)
    level_biome(6, "Печера тиші", "cave", "cave", 2, 66, 12, {"1": "- l6_whisper", "2": "- l6_whisper"}, special="shard", dark=1)
    level_biome(7, "Цвинтар кораблів", "wreck", "wreck", 3, 77, 13, {"1": "- l7_sailor", "2": "- l7_sailor"})
    level_biome(8, "Дзеркальне місто", "mirror", "mirror", 3, 88, 10, {"1": "- l8_mirror", "2": "- l8_mirror"}, boss="queen")
    level9()
    level10()

def level9():
    """Вертикальний підйом: зигзаг платформ догори, кроки ≤ 3 клітинки."""
    H = 70; W = 40
    g = Grid(W, H)
    g.ground(0, W - 1, H - 3)
    r = random.Random(99)
    y = H - 6; x = 6
    g.put(3, H - 4, "@"); g.put(7, H - 4, "9")
    dirn = 1
    count = 0
    while y > 6:
        g.plat(x, y, 4)
        if count % 3 == 1: g.put(x + 1, y - 1, r.choice("sb"))
        if count % 4 == 2: g.put(x + 2, y - 1, "c")
        if count % 6 == 5: g.put(x + 1, y - 1, "F")
        if count == 10: g.put(x + 2, y - 1, "o")
        if count == 6: g.put(x + 3, y - 1, "h")
        y -= 3
        x += dirn * r.randrange(3, 5)
        if x > W - 6: x = W - 7; dirn = -1
        if x < 2: x = 2; dirn = 1
        count += 1
    g.plat(x - 2, y, 8, "p"); g.put(x + 1, y - 1, "L"); g.put(x + 4, y - 1, ">")
    g.ground(0, W - 1, H - 3)
    write(9, {"title": "Сходи маяка", "biome": "stairs", "music": "stairs", "dark": 0, "intro": "l9_intro", "outro": "l9_outro",
              "npcs": {"9": "- l9_voice"}}, g)

def level10():
    rn = Runner(120, 17, 14, 100)
    rn.flat(8, "@_1")
    rn.flat(10, "c_c"); rn.pit(3); rn.flat(8, "h_o"); rn.checkpoint()
    arena(rn, 40, "B")
    g = Grid(rn.x + 2, 17); g.g = [row[:rn.x + 2] for row in rn.g.g]
    # В последнем уровне «выхода» нет: бой завершается диалогом с выбором; дверь убираем
    for y in range(g.h):
        for x in range(g.w):
            if g.g[y][x] == ">": g.g[y][x] = "."
    g.put(g.w - 4, 13, ">")           # технический выход (скрытый за краем арены не нужен, но карта требует его для проверки)
    write(10, {"title": "Вершина маяка", "biome": "summit", "music": "summit", "dark": 0, "intro": "l10_intro", "outro": "",
               "boss": "keeper", "npcs": {"1": "- l10_intro"}}, g)

def main():
    which = set(sys.argv[1:])
    for n, fn in ((1, level1),):
        if not which or str(n) in which: fn()
    if not which or which - {"1"}: levels2_to_10()
    print("Рівні записано в", os.path.abspath(OUT))

main()

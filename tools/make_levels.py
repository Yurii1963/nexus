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

def main():
    which = set(sys.argv[1:])
    for n, fn in ((1, level1),):
        if not which or str(n) in which: fn()
    print("Рівні записано в", os.path.abspath(OUT))

main()

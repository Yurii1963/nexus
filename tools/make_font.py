#!/usr/bin/env python3
"""Делает растровый шрифт (PNG + JSON) для движка из TrueType-шрифта DejaVu Sans. Поддерживает кириллицу.
Запуск: python3 tools/make_font.py [размер] — результат в game/assets/font/. Хотите другой шрифт — подставьте свой .ttf."""
import json, sys, os
from PIL import Image, ImageDraw, ImageFont

SIZE = int(sys.argv[1]) if len(sys.argv) > 1 else 11
TTF = os.environ.get("NEXUS_FONT", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
OUT = os.path.join(os.path.dirname(__file__), "..", "game", "assets", "font")
os.makedirs(OUT, exist_ok=True)

chars = "".join(chr(c) for c in range(32, 127))
chars += "АБВГҐДЕЄЖЗИІЇЙКЛМНОПРСТУФХЦЧШЩЬЮЯабвгґдеєжзиіїйклмнопрстуфхцчшщьюя"
chars += "ЁЫЭЪёыэъ—–…«»’“”№·•▶♥★"
font = ImageFont.truetype(TTF, SIZE)
asc, desc = font.getmetrics()
cellW, cellH = SIZE + 3, asc + desc + 1
cols = 16
rows = (len(chars) + cols - 1) // cols
atlas = Image.new("RGBA", (cols * cellW, rows * cellH), (0, 0, 0, 0))
adv = []
for i, ch in enumerate(chars):
    cell = Image.new("L", (cellW, cellH), 0)
    d = ImageDraw.Draw(cell); d.fontmode = "1"      # без сглаживания — чёткие пиксели
    d.text((1, 0), ch, font=font, fill=255)
    px = cell.load()
    for y in range(cellH):
        for x in range(cellW):
            if px[x, y]: atlas.putpixel(((i % cols) * cellW + x, (i // cols) * cellH + y), (255, 255, 255, 255))
    adv.append(max(2, int(round(font.getlength(ch))) + (1 if ch != " " else 0)) if ch != " " else max(3, SIZE // 3))
atlas.save(os.path.join(OUT, "font.png"))
json.dump({"image": "font.png", "cellW": cellW, "cellH": cellH, "columns": cols, "lineHeight": cellH + 1, "chars": chars, "advance": adv},
          open(os.path.join(OUT, "font.json"), "w", encoding="utf8"), ensure_ascii=False)
print("шрифт:", len(chars), "символов, ячейка", cellW, "x", cellH)

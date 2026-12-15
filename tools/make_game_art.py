#!/usr/bin/env python3
"""Генератор графики игры «Маяк на краю тумана».
Рисует тайлсеты, параллакс-фоны и спрайты (в формате экспорта NEXUS Studio: PNG + JSON).
Запуск:  python3 tools/make_game_art.py     (нужен Pillow)
Результат лежит в game/assets/. Любой файл можно заменить своим рисунком из NEXUS Studio.
"""
import json, math, os, random, shutil, zlib
from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
A = os.path.join(ROOT, "game", "assets")
for d in ("sprites", "tiles", "backgrounds"):
    os.makedirs(os.path.join(A, d), exist_ok=True)

# ----------------------------------------------------------------- палитры биомов
# sky_top, sky_bottom, far, mid, near, grass, soil, soil2, stone, accent
BIOMES = {
 "village": ((70, 110, 170), (235, 190, 150), (90, 100, 150), (70, 90, 110), (45, 70, 70), (98, 160, 80), (112, 80, 56), (92, 64, 46), (140, 140, 160), (255, 220, 140)),
 "forest":  ((30, 50, 70), (90, 120, 110), (50, 80, 80), (35, 65, 60), (22, 50, 42), (70, 140, 90), (84, 62, 50), (66, 48, 40), (110, 120, 120), (190, 255, 200)),
 "swamp":   ((40, 50, 55), (110, 130, 100), (70, 90, 80), (52, 72, 60), (36, 56, 44), (110, 150, 70), (70, 66, 48), (56, 52, 38), (100, 110, 90), (190, 255, 120)),
 "mill":    ((60, 55, 80), (200, 150, 120), (100, 90, 110), (80, 70, 90), (54, 46, 62), (140, 150, 80), (120, 84, 60), (96, 66, 50), (160, 130, 110), (255, 200, 120)),
 "cliffs":  ((80, 130, 200), (220, 230, 245), (130, 150, 190), (100, 120, 160), (70, 90, 120), (120, 170, 100), (130, 120, 120), (104, 96, 100), (170, 175, 190), (255, 255, 255)),
 "cave":    ((10, 10, 20), (30, 30, 50), (30, 30, 52), (24, 24, 42), (16, 16, 30), (80, 100, 120), (60, 56, 70), (46, 42, 56), (90, 95, 120), (150, 220, 255)),
 "wreck":   ((30, 40, 70), (100, 110, 140), (60, 70, 100), (46, 56, 84), (30, 38, 62), (110, 130, 120), (100, 86, 76), (80, 68, 60), (130, 130, 150), (200, 180, 255)),
 "mirror":  ((50, 40, 90), (200, 170, 220), (110, 100, 160), (86, 76, 130), (60, 52, 100), (170, 190, 230), (120, 110, 150), (96, 88, 124), (190, 200, 235), (255, 230, 255)),
 "stairs":  ((26, 30, 60), (110, 120, 160), (60, 66, 100), (46, 52, 84), (32, 36, 66), (150, 160, 190), (110, 112, 140), (88, 90, 116), (160, 165, 190), (255, 240, 180)),
 "summit":  ((14, 14, 34), (70, 60, 100), (40, 36, 74), (30, 28, 58), (20, 20, 44), (150, 150, 190), (90, 86, 120), (70, 66, 96), (140, 140, 180), (255, 245, 200)),
}
rnd = random.Random(7)

def mix(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))
def sh(c, k): return tuple(max(0, min(255, int(v * k))) for v in c)

# ----------------------------------------------------------------- тайлы 16x16 (верх, земля, платформа, кирпич)
def make_tiles(name, pal):
    grass, soil, soil2, stone = pal[5], pal[6], pal[7], pal[8]
    im = Image.new("RGBA", (64, 16), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    r = random.Random(zlib.crc32(name.encode()) & 0xffff)
    def noise(x0, base, alt, n):
        d.rectangle([x0, 0, x0 + 15, 15], fill=base + (255,))
        for _ in range(n):
            d.point((x0 + r.randrange(16), r.randrange(16)), fill=alt + (255,))
    # 0: земля с травой
    noise(0, soil, soil2, 40)
    d.rectangle([0, 0, 15, 3], fill=grass + (255,)); d.rectangle([0, 4, 15, 4], fill=sh(grass, .75) + (255,))
    for x in range(0, 16, 2): d.point((x, 5 + (x // 2) % 2), fill=sh(grass, .8) + (255,))
    for _ in range(4): d.point((r.randrange(16), r.randrange(3)), fill=sh(grass, 1.2) + (255,))
    # 1: заполнение
    noise(16, soil, soil2, 50)
    for _ in range(3):
        x, y = 16 + r.randrange(12), r.randrange(12); d.rectangle([x, y, x + 2, y + 1], fill=sh(soil, 1.25) + (255,))
    # 2: платформа
    d.rectangle([32, 0, 47, 6], fill=stone + (255,)); d.rectangle([32, 0, 47, 1], fill=sh(stone, 1.2) + (255,)); d.rectangle([32, 6, 47, 6], fill=sh(stone, .6) + (255,))
    for x in (35, 41, 45): d.line([x, 2, x, 5], fill=sh(stone, .75) + (255,))
    # 3: кирпич
    d.rectangle([48, 0, 63, 15], fill=sh(stone, .85) + (255,))
    for y in (0, 5, 10, 15): d.line([48, y, 63, y], fill=sh(stone, .55) + (255,))
    for y, off in ((0, 4), (5, 10), (10, 4)): d.line([48 + off, y, 48 + off, y + 4], fill=sh(stone, .55) + (255,))
    im.save(os.path.join(A, "tiles", name + ".png"))

# ----------------------------------------------------------------- фоны 480x270
def make_bg(name, pal):
    W, H = 480, 270
    top, bot, far, mid, near = pal[0], pal[1], pal[2], pal[3], pal[4]
    r = random.Random(zlib.crc32(name.encode()) & 0xfffff)
    # слой 0: небо (непрозрачное, не движется заметно)
    sky = Image.new("RGBA", (W, H)); d = ImageDraw.Draw(sky)
    for y in range(H): d.line([0, y, W, y], fill=mix(top, bot, (y / H) ** 1.3) + (255,))
    if name in ("village", "forest", "swamp", "mill", "wreck", "mirror", "stairs", "summit", "cave"):
        for _ in range(60 if name != "cave" else 25):
            x, y = r.randrange(W), r.randrange(int(H * .55)); b = r.randrange(120, 255)
            d.point((x, y), fill=(b, b, 255, 255))
    if name != "cave":
        mx, my = 380, 60
        for i in range(14, 0, -1): d.ellipse([mx - i * 2, my - i * 2, mx + i * 2, my + i * 2], fill=mix(bot, (255, 250, 220), 1 - i / 14) + (255,))
    # у сказочного берега виден маяк, погасший
    if name in ("village", "cliffs", "stairs", "summit"):
        lx = 90
        d.polygon([(lx - 7, 200), (lx + 7, 200), (lx + 4, 90), (lx - 4, 90)], fill=sh(far, .9) + (255,))
        d.rectangle([lx - 7, 78, lx + 7, 90], fill=sh(far, .75) + (255,)); d.polygon([(lx - 8, 78), (lx + 8, 78), (lx, 66)], fill=sh(far, .7) + (255,))
    sky.save(os.path.join(A, "backgrounds", f"{name}_0.png"))

    def layer(idx, color, base, amp, kind):
        im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
        ph = r.random() * 6
        pts = [(0, H)]
        for x in range(0, W + 1, 4):
            y = base + math.sin(x / 38 + ph) * amp + math.sin(x / 15 + ph * 2) * amp * .4
            # периодичность по ширине, чтобы фон бесшовно повторялся
            y = base + math.sin(2 * math.pi * x / W * 2 + ph) * amp + math.sin(2 * math.pi * x / W * 5 + ph * 2) * amp * .35
            pts.append((x, y))
        pts.append((W, H)); d.polygon(pts, fill=color + (255,))
        for x in range(0, W, 14 if kind != "pillars" else 60):
            y = base + math.sin(2 * math.pi * x / W * 2 + ph) * amp + math.sin(2 * math.pi * x / W * 5 + ph * 2) * amp * .35
            if kind == "trees":
                h = r.randrange(26, 52); d.polygon([(x - 8, y + 4), (x + 8, y + 4), (x, y - h)], fill=color + (255,))
            elif kind == "pillars":
                h = r.randrange(40, 90); d.rectangle([x - 6, y - h, x + 6, y + 6], fill=color + (255,)); d.rectangle([x - 9, y - h - 4, x + 9, y - h], fill=color + (255,))
            elif kind == "spires":
                h = r.randrange(20, 60); d.polygon([(x - 7, y + 4), (x + 7, y + 4), (x, y - h)], fill=color + (255,))
        im.save(os.path.join(A, "backgrounds", f"{name}_{idx}.png"))
    kind = {"village": "trees", "forest": "trees", "swamp": "trees", "mill": "trees", "cliffs": "spires", "cave": "spires",
            "wreck": "spires", "mirror": "pillars", "stairs": "pillars", "summit": "spires"}[name]
    layer(1, far, 170, 22, "hills" if kind != "spires" else "spires")
    layer(2, mid, 205, 16, kind)
    # слой «ближний» поверх среднего (в игре рисуем только три файла: 0,1,2)
    mid_im = Image.open(os.path.join(A, "backgrounds", f"{name}_2.png")); d = ImageDraw.Draw(mid_im)
    # лёгкий туман у земли
    for y in range(H - 70, H):
        a = int(110 * (y - (H - 70)) / 70); d.line([0, y, W, y], fill=sh(near, 1.6) + (a,))
    mid_im.save(os.path.join(A, "backgrounds", f"{name}_2.png"))

# ----------------------------------------------------------------- спрайты
def sheet(name, frames, clips, cell=(16, 16), pivot=None, fps=8, ms=None):
    """frames: список PIL-изображений одного размера; clips: {имя: (от, до, цикл)}"""
    cw, ch = frames[0].size
    out = Image.new("RGBA", (cw * len(frames), ch), (0, 0, 0, 0))
    for i, f in enumerate(frames): out.paste(f, (i * cw, 0))
    out.save(os.path.join(A, "sprites", name + ".png"))
    pivot = pivot or (cw // 2, ch - 1)
    dur = ms or int(1000 / fps)
    j = {"generator": "make_game_art.py", "image": name + ".png", "sheetWidth": cw * len(frames), "sheetHeight": ch,
         "cellWidth": cw, "cellHeight": ch, "fps": fps, "scale": 1, "pixelsPerUnit": cw,
         "pivot": {"x": pivot[0], "y": pivot[1]},
         "frames": [{"index": i, "x": i * cw, "y": 0, "w": cw, "h": ch, "durationMs": dur} for i in range(len(frames))],
         "clips": [{"name": n, "from": a, "to": b, "loop": lp} for n, (a, b, lp) in clips.items()]}
    json.dump(j, open(os.path.join(A, "sprites", name + ".json"), "w"), indent=1, ensure_ascii=False)

def canvas(w, h): 
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0)); return im, ImageDraw.Draw(im)

def px(d, pts, c):
    for x, y in pts: d.point((x, y), fill=c + (255,))

def draw_slime(t):
    im, d = canvas(24, 20)
    sq = [0, -1, -2, -1][t]            # дыхание
    top = 8 + sq
    d.ellipse([2, top, 21, 19], fill=(96, 200, 130, 255)); d.ellipse([4, top + 1, 19, 17], fill=(120, 225, 150, 255))
    d.rectangle([2, 15, 21, 19], fill=(96, 200, 130, 255)); d.rectangle([3, 18, 20, 19], fill=(70, 150, 100, 255))
    d.ellipse([6, top + 2, 10, top + 5], fill=(220, 255, 230, 255))
    for ex in (8, 15): d.rectangle([ex, top + 6, ex + 2, top + 9], fill=(30, 40, 50, 255))
    d.point((8, top + 6), fill=(255, 255, 255, 255)); d.point((15, top + 6), fill=(255, 255, 255, 255))
    return im

def draw_bat(t):
    im, d = canvas(32, 24)
    up = [0, 5, 9, 5][t]
    c, c2 = (88, 70, 120, 255), (60, 46, 90, 255)
    d.polygon([(14, 12), (2, 12 - up), (4, 15 - up // 2), (8, 14), (11, 18)], fill=c)
    d.polygon([(18, 12), (30, 12 - up), (28, 15 - up // 2), (24, 14), (21, 18)], fill=c)
    d.ellipse([11, 8, 20, 19], fill=c2); d.polygon([(11, 9), (12, 4), (14, 8)], fill=c2); d.polygon([(20, 9), (19, 4), (17, 8)], fill=c2)
    d.rectangle([13, 12, 14, 13], fill=(255, 90, 90, 255)); d.rectangle([17, 12, 18, 13], fill=(255, 90, 90, 255))
    d.point((14, 16), fill=(255, 255, 255, 255)); d.point((17, 16), fill=(255, 255, 255, 255))
    return im

def draw_ghost(t):
    im, d = canvas(28, 32)
    w = [0, 1, 0, -1][t]
    d.ellipse([3, 2, 24, 22], fill=(200, 210, 240, 200))
    d.rectangle([3, 12, 24, 27 + w], fill=(200, 210, 240, 200))
    for i, x in enumerate(range(3, 25, 7)): d.polygon([(x, 27 + w), (x + 7, 27 + w), (x + 3, 31 + (w if i % 2 else -w))], fill=(200, 210, 240, 200))
    d.ellipse([7, 10, 12, 17], fill=(40, 40, 80, 255)); d.ellipse([15, 10, 20, 17], fill=(40, 40, 80, 255))
    d.ellipse([11, 19, 16, 23], fill=(60, 50, 100, 255))
    return im

def draw_bolt(t):
    im, d = canvas(12, 12); r = 3 + t
    d.ellipse([6 - r, 6 - r, 5 + r, 5 + r], fill=(190, 150, 255, 120)); d.ellipse([3, 3, 8, 8], fill=(225, 205, 255, 255)); d.ellipse([4, 4, 7, 7], fill=(255, 255, 255, 255))
    return im

def draw_spark(t):
    im, d = canvas(14, 14); s = [3, 4, 5, 4][t]
    d.polygon([(7, 7 - s), (7 + 2, 7), (7, 7 + s), (7 - 2, 7)], fill=(255, 224, 110, 255))
    d.polygon([(7 - s, 7), (7, 5), (7 + s, 7), (7, 9)], fill=(255, 236, 160, 255)); d.point((7, 7), fill=(255, 255, 255, 255))
    return im

def draw_shard(t):
    im, d = canvas(24, 24); g = 3 + t
    d.ellipse([12 - 8 - g // 2, 12 - 8 - g // 2, 12 + 8 + g // 2, 12 + 8 + g // 2], fill=(160, 220, 255, 60))
    d.polygon([(12, 1), (19, 10), (14, 23), (9, 23), (4, 10)], fill=(170, 225, 255, 255))
    d.polygon([(12, 1), (19, 10), (12, 12)], fill=(235, 250, 255, 255)); d.polygon([(12, 12), (14, 23), (9, 23)], fill=(110, 170, 230, 255))
    return im

def draw_orb(t):
    im, d = canvas(16, 16); g = [0, 1, 2, 1][t]
    d.ellipse([1 - g // 2, 1 - g // 2, 14 + g // 2, 14 + g // 2], fill=(140, 210, 255, 110)); d.ellipse([4, 4, 11, 11], fill=(190, 235, 255, 255)); d.ellipse([6, 6, 8, 8], fill=(255, 255, 255, 255))
    return im

def draw_heart(t):
    im, d = canvas(16, 16); b = [0, 0, 1, 0][t]
    c = (235, 70, 100, 255)
    d.ellipse([2, 3 - b, 8, 9 - b], fill=c); d.ellipse([7, 3 - b, 13, 9 - b], fill=c); d.polygon([(2, 7 - b), (13, 7 - b), (8, 14 - b)], fill=c)
    d.point((4, 5 - b), fill=(255, 190, 200, 255))
    return im

def draw_spike(t):
    im, d = canvas(16, 16)
    for x in (0, 8): d.polygon([(x, 15), (x + 4, 5), (x + 8, 15)], fill=(180, 185, 200, 255)); d.polygon([(x + 4, 5), (x + 8, 15), (x + 4, 15)], fill=(120, 125, 145, 255))
    return im

def draw_flag(on, t=0):
    im, d = canvas(16, 32)
    d.rectangle([7, 4, 8, 31], fill=(110, 90, 70, 255)); d.ellipse([5, 1, 10, 6], fill=(200, 180, 120, 255))
    w = [0, 1, 0, -1][t]
    if on:
        d.polygon([(9, 6), (9, 16), (15 + w, 11)], fill=(255, 210, 90, 255)); d.ellipse([4, 22, 11, 30], fill=(255, 190, 80, 90))
    else:
        d.polygon([(9, 6), (9, 16), (15, 11)], fill=(100, 100, 120, 255))
    return im

def draw_door(open_, t=0):
    im, d = canvas(24, 32)
    d.rectangle([2, 4, 21, 31], fill=(70, 62, 86, 255)); d.ellipse([2, 0, 21, 14], fill=(70, 62, 86, 255))
    if open_:
        d.rectangle([5, 8, 18, 31], fill=(255, 235, 170, 255)); d.ellipse([5, 3, 18, 14], fill=(255, 235, 170, 255))
        for i in range(3): d.line([12, 8, 12 + (i - 1) * 6, 31], fill=(255, 250, 220, 255))
    else:
        d.rectangle([5, 8, 18, 31], fill=(40, 34, 54, 255)); d.ellipse([5, 3, 18, 14], fill=(40, 34, 54, 255))
        d.rectangle([11, 10, 12, 31], fill=(90, 80, 110, 255)); d.ellipse([9, 18, 14, 23], fill=(190, 170, 220, 255))
    return im

def draw_firefly(t):
    im, d = canvas(16, 16); g = [0, 1, 2, 1][t]
    d.ellipse([1 - g // 2, 1 - g // 2, 14 + g // 2, 14 + g // 2], fill=(255, 235, 150, 80))
    d.ellipse([4, 3, 11, 12], fill=(255, 240, 160, 255)); d.rectangle([6, 1, 9, 3], fill=(120, 100, 70, 255)); d.rectangle([5, 12, 10, 13], fill=(120, 100, 70, 255))
    d.rectangle([6, 6, 6, 7], fill=(60, 50, 40, 255)); d.rectangle([9, 6, 9, 7], fill=(60, 50, 40, 255)); d.line([7, 9, 8, 9], fill=(60, 50, 40, 255))
    d.ellipse([0, 5, 3, 8], fill=(220, 240, 255, 160)); d.ellipse([12, 5, 15, 8], fill=(220, 240, 255, 160))
    return im

def draw_npc(robe, hat=None, beard=False, t=0):
    im, d = canvas(24, 32); b = [0, -1][t]
    d.polygon([(6, 31), (18, 31), (16, 14 + b), (8, 14 + b)], fill=robe + (255,))
    d.rectangle([7, 29, 17, 31], fill=sh(robe, .7) + (255,))
    d.ellipse([7, 4 + b, 17, 15 + b], fill=(240, 205, 170, 255))
    if hat: d.polygon([(5, 8 + b), (19, 8 + b), (12, -1 + b)], fill=hat + (255,))
    if beard: d.polygon([(8, 11 + b), (16, 11 + b), (12, 20 + b)], fill=(235, 235, 240, 255))
    d.rectangle([9, 9 + b, 10, 10 + b], fill=(40, 40, 50, 255)); d.rectangle([14, 9 + b, 15, 10 + b], fill=(40, 40, 50, 255))
    return im

def draw_boss(kind, t):
    """Крупные спрайты боссов 64x64 (простые силуэты — заменяйте своими рисунками)."""
    im, d = canvas(64, 64); b = [0, -1, -2, -1][t]
    if kind == "miller":
        d.polygon([(10, 63), (54, 63), (48, 22 + b), (16, 22 + b)], fill=(150, 150, 165, 255))
        d.ellipse([18, 4 + b, 46, 30 + b], fill=(200, 205, 215, 255)); d.polygon([(14, 12 + b), (50, 12 + b), (32, -2 + b)], fill=(90, 90, 110, 255))
        d.ellipse([24, 14 + b, 30, 20 + b], fill=(255, 220, 80, 255)); d.ellipse([34, 14 + b, 40, 20 + b], fill=(255, 220, 80, 255))
        d.rectangle([2, 26 + b, 12, 58], fill=(110, 110, 125, 255)); d.rectangle([52, 26 + b, 62, 58], fill=(110, 110, 125, 255))
    elif kind == "queen":
        d.polygon([(8, 63), (56, 63), (46, 24 + b), (18, 24 + b)], fill=(180, 160, 230, 235))
        d.ellipse([20, 6 + b, 44, 30 + b], fill=(235, 225, 250, 255))
        d.polygon([(18, 10 + b), (22, 0 + b), (27, 8 + b), (32, -2 + b), (37, 8 + b), (42, 0 + b), (46, 10 + b)], fill=(255, 235, 140, 255))
        d.ellipse([25, 15 + b, 30, 21 + b], fill=(90, 60, 140, 255)); d.ellipse([34, 15 + b, 39, 21 + b], fill=(90, 60, 140, 255))
    else:
        d.polygon([(10, 63), (54, 63), (46, 22 + b), (18, 22 + b)], fill=(60, 56, 90, 255))
        d.ellipse([20, 4 + b, 44, 28 + b], fill=(230, 205, 175, 255)); d.polygon([(18, 18 + b), (46, 18 + b), (32, 46 + b)], fill=(240, 240, 245, 255))
        d.ellipse([25, 12 + b, 29, 16 + b], fill=(255, 90, 70, 255)); d.ellipse([35, 12 + b, 39, 16 + b], fill=(255, 90, 70, 255))
        d.rectangle([30, 26 + b, 34, 60], fill=(255, 240, 180, 255))
    return im

def one_clip(name, frames, clip, fps=8, cell=None, pivot=None, loop=True):
    sheet(name, frames, {clip: (0, len(frames) - 1, loop)}, fps=fps, pivot=pivot)

def main():
    for n, p in BIOMES.items():
        make_tiles(n, p); make_bg(n, p)
    one_clip("slime", [draw_slime(i) for i in range(4)], "move", fps=6, pivot=(12, 19))
    one_clip("bat", [draw_bat(i) for i in range(4)], "fly", fps=10, pivot=(16, 12))
    one_clip("ghost", [draw_ghost(i) for i in range(4)], "float", fps=6, pivot=(14, 17))
    one_clip("bolt", [draw_bolt(i) for i in range(3)], "idle", fps=10, pivot=(6, 6))
    one_clip("spark", [draw_spark(i) for i in range(4)], "idle", fps=8, pivot=(7, 7))
    one_clip("shard", [draw_shard(i) for i in range(4)], "idle", fps=6, pivot=(12, 12))
    one_clip("orb", [draw_orb(i) for i in range(4)], "idle", fps=6, pivot=(8, 8))
    one_clip("heart", [draw_heart(i) for i in range(4)], "idle", fps=6, pivot=(8, 8))
    one_clip("spike", [draw_spike(0)], "idle", pivot=(8, 15))
    sheet("flag", [draw_flag(False)] + [draw_flag(True, i) for i in range(4)], {"off": (0, 0, False), "on": (1, 4, True)}, fps=6, pivot=(8, 31))
    sheet("door", [draw_door(False), draw_door(True)], {"closed": (0, 0, False), "open": (1, 1, False)}, pivot=(12, 31))
    one_clip("firefly", [draw_firefly(i) for i in range(4)], "idle", fps=8, pivot=(8, 8))
    # NPC
    one_clip("elder", [draw_npc((120, 90, 150), (90, 60, 120), True, i) for i in range(2)], "idle", fps=2, pivot=(12, 31))
    one_clip("villager", [draw_npc((190, 120, 90), None, False, i) for i in range(2)], "idle", fps=2, pivot=(12, 31))
    one_clip("hermit", [draw_npc((90, 140, 110), (60, 100, 80), True, i) for i in range(2)], "idle", fps=2, pivot=(12, 31))
    one_clip("gavryl", [draw_npc((70, 80, 130), (50, 55, 100), True, i) for i in range(2)], "idle", fps=2, pivot=(12, 31))
    for k in ("miller", "queen", "keeper"):
        one_clip("boss_" + k, [draw_boss(k, i) for i in range(4)], "idle", fps=5, pivot=(32, 63))
    # герой — из движка
    for ext in ("png", "json"):
        shutil.copy(os.path.join(ROOT, "engine", "assets", "hero", "hero_sheet." + ext), os.path.join(A, "sprites", "hero." + ext))
    hj = os.path.join(A, "sprites", "hero.json"); j = json.load(open(hj)); j["image"] = "hero.png"; json.dump(j, open(hj, "w"), indent=1)
    print("Графика готова:", A)

main()

#!/usr/bin/env python3
"""Генератор музики для гри: короткі зациклені мелодії (синтез, без семплів).
Запуск: python3 tools/make_music.py   (нужен numpy)  ->  game/assets/audio/music_<имя>.wav
Хотите свою музику — просто замініть WAV-файл з таким самим ім'ям (будь-який нормальний WAV 16 біт).
"""
import os, wave, zlib
import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "game", "assets", "audio")
os.makedirs(OUT, exist_ok=True)
SR = 16000

SCALES = {"minor": [0, 2, 3, 5, 7, 8, 10], "major": [0, 2, 4, 5, 7, 9, 11], "dorian": [0, 2, 3, 5, 7, 9, 10], "lydian": [0, 2, 4, 6, 7, 9, 11], "phrygian": [0, 1, 3, 5, 7, 8, 10]}
# имя: (корень MIDI, лад, темп bpm, тембр лидера, плотность арпеджио, прогрессия по ступеням)
THEMES = {
    "title":   (57, "minor", 72, "bell", 2, [0, 5, 3, 4]),
    "village": (62, "major", 84, "pluck", 2, [0, 4, 5, 3]),
    "forest":  (59, "dorian", 78, "flute", 2, [0, 3, 0, 4]),
    "swamp":   (55, "phrygian", 66, "pad", 1, [0, 1, 0, 5]),
    "mill":    (57, "minor", 96, "pluck", 2, [0, 5, 3, 6]),
    "cliffs":  (62, "lydian", 100, "flute", 2, [0, 1, 4, 0]),
    "cave":    (52, "minor", 56, "bell", 1, [0, 3, 0, 6]),
    "wreck":   (55, "dorian", 70, "pad", 2, [0, 6, 5, 4]),
    "mirror":  (60, "lydian", 88, "bell", 4, [0, 2, 3, 1]),
    "stairs":  (57, "minor", 104, "pluck", 4, [0, 3, 5, 4]),
    "summit":  (54, "minor", 92, "pad", 2, [0, 5, 6, 4]),
    "boss":    (52, "phrygian", 138, "saw", 4, [0, 1, 5, 4]),
}

def midi(n): return 440.0 * 2 ** ((n - 69) / 12)

def env(n, a=0.01, d=0.25, sus=0.0, rel=0.05):
    t = np.arange(n) / SR
    e = np.where(t < a, t / a, sus + (1 - sus) * np.exp(-(t - a) / d))
    return e * np.minimum(1, (n - np.arange(n)) / (rel * SR))

def voice(freq, dur, kind):
    n = int(dur * SR); t = np.arange(n) / SR
    if kind == "bell": w = np.sin(2 * np.pi * freq * t) + .4 * np.sin(2 * np.pi * freq * 2.76 * t) * np.exp(-t * 6); e = env(n, .003, .5)
    elif kind == "flute": w = np.sin(2 * np.pi * freq * t) + .15 * np.sin(2 * np.pi * freq * 2 * t) + 0.01 * np.sin(2 * np.pi * freq * 9 * t); e = env(n, .05, .3, .6, .08)
    elif kind == "pad": w = np.sin(2 * np.pi * freq * t) + .5 * np.sin(2 * np.pi * freq * 1.005 * t); e = env(n, .25, 1.0, .7, .3)
    elif kind == "saw": w = 2 * ((freq * t) % 1) - 1; e = env(n, .005, .15, .3, .03)
    else: w = np.sign(np.sin(2 * np.pi * freq * t)) * .6 + .4 * np.sin(2 * np.pi * freq * 2 * t); e = env(n, .003, .18)   # pluck
    return w * e

def render(name):
    root, scale_name, bpm, lead, dens, prog = THEMES[name]
    sc = SCALES[scale_name]; rnd = np.random.RandomState(zlib.crc32(name.encode()))
    beat = 60.0 / bpm; bars = 8; total = bars * 4 * beat
    buf = np.zeros(int(total * SR) + SR)
    def deg(d, octv=0): return root + sc[d % 7] + 12 * (d // 7) + 12 * octv
    def add(x, t, v):
        i = int(t * SR); buf[i:i + len(v)] += v * x
    for bar in range(bars):
        chord = prog[bar % 4]
        t0 = bar * 4 * beat
        # бас — корень аккорда
        for b in range(4):
            add(.30, t0 + b * beat, voice(midi(deg(chord, -2)), beat * .9, "pluck" if name != "boss" else "saw"))
        # подложка — тоника, терция, квинта
        for k in (0, 2, 4): add(.10, t0, voice(midi(deg(chord + k, -1)), 4 * beat, "pad"))
        # арпеджио / мелодия
        steps = 4 * dens
        stepdur = 4 * beat / steps
        for s in range(steps):
            if rnd.rand() < (0.22 if dens < 4 else 0.12): continue
            d = chord + [0, 2, 4, 2, 7, 4, 2, 4][int(rnd.randint(0, 8))]
            add(.20, t0 + s * stepdur, voice(midi(deg(d, 1)), stepdur * 1.6, lead))
        if name in ("boss", "stairs", "mill"):                          # барабанный стук
            for b in range(4):
                n = int(.08 * SR); add(.35 if name == "boss" else .2, t0 + b * beat, rnd.randn(n) * np.exp(-np.arange(n) / (SR * .02)))
    out = buf[: int(total * SR)]
    # лёгкая «реверберация»
    d = int(.23 * SR); out = out.copy(); out[d:] += out[:-d] * .28
    out = out / max(1e-6, np.abs(out).max()) * .7
    # зацикливание без щелчка: короткий кроссфейд конца в начало
    f = int(.05 * SR); out[:f] = out[:f] * np.linspace(0, 1, f) + out[-f:] * np.linspace(1, 0, f)
    out = out[:-f]
    pcm = (out * 32767).astype("<i2")
    with wave.open(os.path.join(OUT, f"music_{name}.wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())

for n in THEMES: render(n)
print("Музику записано в", os.path.abspath(OUT))

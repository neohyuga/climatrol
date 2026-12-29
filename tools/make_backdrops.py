#!/usr/bin/env python3
"""Draw the port's battle backgrounds into build/delta-rt/rt_backdrop.c (tools/build_edition.py runs this).

The pictures are the port's own, drawn here from code: nothing is taken from the game's art. Each is 576 x 224,
the widest frame the port draws, with the game's 320 in the middle. The horizon sits about where the stock floor
grid begins. Interiors (but the Biosystems lab) keep to the Mega Drive's colours (three bits a channel) with ordered dithering; open-air
scenes use in-between colours instead, and very little dithering.

    python tools/make_backdrops.py [--preview DIR] [name ...]    # --preview also writes DIR/<name>.ppm
                                                                 # with names, only previews those
"""
import argparse
import math
import random
from collections import Counter
from pathlib import Path

W, H = 576, 224
CX = W // 2
ROOT = Path(__file__).resolve().parent.parent
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


class Canvas:
    """Colours are (r, g, b) on the Mega Drive's 0-7 scale; a smooth canvas also takes the values between."""

    def __init__(self, smooth=False):
        self.p = [[(0, 0, 0)] * W for _ in range(H)]
        self.smooth = smooth

    def put(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.p[y][x] = c

    def ramp(self, x, y, colors, t):
        """The colour at t (0..1) along a ramp: dithered between neighbours, or mixed on a smooth canvas."""
        t = min(max(t, 0.0), 1.0) * (len(colors) - 1)
        i = int(t)
        if self.smooth:
            if i >= len(colors) - 1:
                self.put(x, y, colors[-1])
            else:
                f = round((t - i) * 6) / 6
                self.put(x, y, tuple(a + (b - a) * f for a, b in zip(colors[i], colors[i + 1])))
            return
        if i < len(colors) - 1 and (t - i) * 16 > BAYER[y & 3][x & 3] + 0.5:
            i += 1
        self.put(x, y, colors[i])

    def rect(self, x0, y0, x1, y1, c):
        for y in range(max(y0, 0), min(y1, H)):
            for x in range(max(x0, 0), min(x1, W)):
                self.p[y][x] = c


def _hash(x, y, seed):
    n = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return (n ^ (n >> 16)) / 0xFFFFFFFF


def noise(x, y, seed=0):
    xi, yi = math.floor(x), math.floor(y)
    fx, fy = x - xi, y - yi
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = _hash(xi, yi, seed) + (_hash(xi + 1, yi, seed) - _hash(xi, yi, seed)) * fx
    b = _hash(xi, yi + 1, seed) + (_hash(xi + 1, yi + 1, seed) - _hash(xi, yi + 1, seed)) * fx
    return a + (b - a) * fy


def fbm(x, y, seed=0, octaves=4):
    v, amp, total = 0.0, 1.0, 0.0
    for o in range(octaves):
        v += noise(x * (1 << o), y * (1 << o), seed + o) * amp
        total += amp
        amp *= 0.55
    return v / total


# --- Motavia: the green, terraformed plains --------------------------------------------------------------

def _motavia_day(c, horizon):
    """Motavia's sky: the gradient, the high cloud, and Dezolis."""
    sky = [(0, 0.3, 2.3), (0.3, 1.3, 3.6), (1.1, 2.4, 4.6), (2.1, 3.7, 5.4), (3.4, 5.1, 6.0), (4.6, 6.2, 6.4)]
    for y in range(horizon):
        t = min(y / (horizon - 8), 1.0) * (len(sky) - 1)
        i = min(int(t), len(sky) - 2)
        row = tuple(a + (b - a) * (t - i) for a, b in zip(sky[i], sky[i + 1]))
        for x in range(W):
            c.put(x, y, row)
    # thin high cloud
    for y in range(8, 70):
        for x in range(W):
            v = fbm(x / 58, y / 7, 11)
            if v > 0.62:                    # three flat tones, as a painter of sprites would
                k = 0.3 if v < 0.65 else 0.55 if v < 0.71 else 0.8
                c.put(x, y, tuple(a + (b - a) * k for a, b in zip(c.p[y][x], (6.4, 6.6, 7))))
    # Dezolis, pale, low in the sky on the right
    px, py, r = CX + 92, 30, 17
    for y in range(py - r, py + r + 1):
        for x in range(px - r, px + r + 1):
            d = math.hypot(x - px, y - py)
            if d <= r:
                light = ((px - x) * 0.55 + (py - y) * 0.75) / r * 0.55 + 0.52
                light += (fbm(x / 9, y / 5, 4) - 0.5) * 0.7
                c.ramp(x, y, [(1, 2, 4), (2, 3, 5), (3, 5, 6), (5, 6, 7), (7, 7, 7)], light)


def _ridge(base, height, scale, seed, x):
    return base - int(fbm(x / scale, 0.5, seed, 5) ** 1.7 * height)


def motavia():
    c = Canvas(smooth=True)
    horizon = 96
    _motavia_day(c, horizon)

    for x in range(W):                              # far mountains, lost in the haze
        top = _ridge(94, 66, 70, 21, x)
        slope = _ridge(94, 66, 70, 21, x + 9) - _ridge(94, 66, 70, 21, x - 9)
        for y in range(top, horizon):
            lit = 0.55 + max(-0.3, min(0.3, slope / 26)) + (fbm((x + y * 0.8) / 11, y / 23, 22, 3) - 0.5) * 0.9
            c.ramp(x, y, [(1, 2, 4), (2, 3, 5), (3, 4, 5), (4, 5, 6)], lit - (y - top) / 110 + (y - 80) / 40 * 0.4)

    # a city far off: domes and the tower
    def dome(dx, rad):
        for y in range(horizon - 8 - rad, horizon):
            for x in range(dx - rad, dx + rad + 1):
                if math.hypot(x - dx, min(y - (horizon - 8), 0) * 1.25) <= rad:
                    c.ramp(x, y, [(1, 2, 3), (2, 3, 4), (4, 5, 5)], 0.5 + (dx - x) / rad * 0.5)

    tx = CX - 6
    c.rect(tx - 2, 58, tx + 3, horizon, (2, 3, 4))
    c.rect(tx - 2, 58, tx - 1, horizon, (4, 5, 6))
    c.rect(tx, 50, tx + 1, 58, (3, 4, 5))
    c.rect(tx - 5, 64, tx + 6, 67, (3, 4, 5))
    for y in range(68, horizon - 8, 4):
        c.put(tx + 1, y, (7, 6, 3))
    for dx, rad in ((tx - 22, 9), (tx + 19, 11), (tx - 8, 6), (tx + 34, 6)):
        dome(dx, rad)

    for x in range(W):                              # nearer wooded hills
        top = _ridge(97, 30, 44, 31, x)
        top -= int(noise(x / 3, 2, 32) * 3)
        for y in range(top, horizon):
            v = fbm(x / 4, y / 3, 33, 3)
            c.ramp(x, y, [(0, 1, 2), (0, 2, 2), (1, 3, 3), (2, 4, 3)], v * 1.3 - (y - top) / 40)

    # the plain
    grass = [(0, 1, 1), (0, 2, 1), (1, 2, 1), (1, 3, 1), (2, 3, 1), (2, 4, 1)]
    for y in range(horizon, H):
        z = 150.0 / (y - horizon + 9)
        for x in range(W):
            wx = (x - CX) * z / 150
            big = fbm(wx * 1.6, z * 0.55, 41)
            fine = noise(wx * 30, z * 9, 42)
            t = 0.55 + (big - 0.5) * 1.5 + (fine - 0.5) * 0.45
            c.ramp(x, y, grass, t)
            dirt = fbm(wx * 0.9 + 7, z * 0.42, 43)
            if dirt > 0.62:
                c.ramp(x, y, [c.p[y][x], (2, 2, 1), (3, 2, 1), (4, 3, 2)], (dirt - 0.62) * 7 + (fine - 0.5) * 0.4)
            if y < horizon + 10:                    # haze at the horizon
                c.ramp(x, y, [c.p[y][x], (2, 4, 4)], (horizon + 10 - y) / 13)

    # tufts and stones, larger the nearer
    rng = random.Random(7)
    spots = sorted((horizon + 4 + int((rng.random() ** 1.3) * (H - horizon - 4)), rng.randrange(W), rng.random())
                   for _ in range(520))
    for y, x, kind in spots:
        size = 1 + (y - horizon) / 24
        if kind < 0.95:
            for _ in range(int(2 + size)):
                bx = x + rng.randint(-int(size) - 1, int(size) + 1)
                lean = rng.choice((-1, 0, 0, 1))
                tall = rng.randint(1, max(1, int(size * 1.4)))
                c.put(bx, y + 1, (0, 1, 0))
                for k in range(tall):
                    c.put(bx + (lean if k > tall // 2 else 0), y - k, (3, 5, 1) if k == tall - 1 else (1, 3, 1))
        else:
            rx, ry = max(2, int(size * 1.6)), max(1, int(size * 0.9))
            for j in range(-ry, ry + 1):
                for i in range(-rx, rx + 1):
                    if (i / rx) ** 2 + (j / ry) ** 2 <= 1:
                        c.ramp(x + i, y + j, [(1, 1, 1), (2, 2, 2), (3, 3, 3), (4, 4, 3)],
                               0.55 - j / ry * 0.45 - i / rx * 0.2)
            for i in range(-rx, rx + 2):
                c.put(x + i, y + ry + 1, (0, 1, 0))
    return c


# --- Motavia from the Jet Scooter: open water and the far shore -------------------------------------------

def water():
    c = Canvas(smooth=True)
    horizon = 96
    _motavia_day(c, horizon)

    for x in range(W):                              # the same far mountains, lower and farther off
        top = _ridge(horizon, 48, 70, 61, x)
        slope = _ridge(horizon, 48, 70, 61, x + 9) - _ridge(horizon, 48, 70, 61, x - 9)
        for y in range(top, horizon):
            lit = 0.55 + max(-0.3, min(0.3, slope / 26)) + (fbm((x + y * 0.8) / 11, y / 23, 62, 3) - 0.5) * 0.9
            c.ramp(x, y, [(1, 2, 4), (2, 3, 5), (3, 4, 5), (4, 5, 6)], lit - (y - top) / 110 + (y - 82) / 40 * 0.4)

    shore = 101                                     # the far shore: woods on a strip of sand
    for x in range(W):
        top = _ridge(shore - 3, 15, 38, 63, x) - int(noise(x / 3, 2, 64) * 3)
        for y in range(top, shore - 1):
            v = fbm(x / 4, y / 3, 65, 3)
            c.ramp(x, y, [(0, 1, 2), (0, 2, 2), (1, 3, 3), (2, 4, 3)], v * 1.3 - (y - top) / 30)
        c.put(x, shore - 1, (4, 4, 3) if noise(x / 7, 0, 66) > 0.4 else (3, 3, 2))

    sea = [(0, 0.4, 2), (0, 0.9, 2.8), (0.3, 1.6, 3.6), (0.9, 2.6, 4.4), (2, 3.8, 5.1), (3.6, 5.2, 5.9)]
    glint = (5.6, 6.5, 6.8)
    for y in range(shore, H):
        d = y - shore
        z = 150.0 / (d + 9)
        near = d / (H - shore)
        for x in range(W):
            wx = (x - CX) * z / 150
            swell = fbm(wx * 1.3, z * 0.9, 67)
            ripple = noise(wx * 11 + swell * 3, z * 13, 68)         # long flat waves, finer toward the shore
            t = 0.84 - min(near * 2.3, 1.0) * 0.5 - near * 0.08 + (swell - 0.5) * 0.55 + (ripple - 0.5) * 0.5
            c.ramp(x, y, sea, t)
            if ripple > 0.76 and swell > 0.5:
                c.put(x, y, tuple(a + (b - a) * 0.45 for a, b in zip(c.p[y][x], glint)))

    for y in range(shore, shore + 14):              # the shore, mirrored and broken by the waves
        d = y - shore
        for x in range(W):
            sx = x + int((noise(x / 9, y / 1.5, 69) - 0.5) * 6)
            top = _ridge(shore - 3, 15, 38, 63, sx)
            if d < (shore - 1 - top) * 0.9 and noise(x / 14, y / 1.2, 70) > 0.3:
                c.p[y][x] = tuple(a + (b - a) * 0.6 * (1 - d / 18) for a, b in zip(c.p[y][x], (0, 1.3, 2.2)))

    px = CX + 92                                    # Dezolis on the water: dashes of its light, under it
    for y in range(shore + 2, H, 2):
        d = y - shore
        for x in range(px - 26, px + 27):
            spread = 7 + d * 0.16
            k = (1 - abs(x - px) / spread) * (1 - d / 150)
            if k > 0 and noise(x / 5, y / 2, 71) > 0.55:
                c.p[y][x] = tuple(a + (b - a) * min(k, 0.75) for a, b in zip(c.p[y][x], glint))
    return c


# --- Shure and Nido: the old plant towers, in the colours of their maps -----------------------------------

def _disc(c, cx, cy, r, colors, lit=0.5):
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                c.ramp(x, y, colors, lit + ((cx - x) + (cy - y)) / (2.6 * r))


def _machines(c, k, n, x0, x1):
    if n % 2:                                   # a machine with its lamps
        mx = x0 + 18
        c.rect(mx, 42, mx + 36, 62, k["shade"])
        c.rect(mx + 2, 44, mx + 34, 45, k["trim"])
        for j in range(4):
            c.rect(mx + 5 + j * 8, 49, mx + 10 + j * 8, 56, k["knob"])
            c.rect(mx + 6 + j * 8, 50, mx + 9 + j * 8, 51, k["knob_top"])
        c.rect(mx + 5, 58, mx + 9, 60, k["lamp"])
        c.rect(mx + 13, 58, mx + 17, 60, k["lamp2"])
    else:                                       # a run of red indicators
        c.rect(x0 + 6, 48, x1 - 6, 53, (0, 0, 0))
        for vx in range(x0 + 9, x1 - 10, 9):
            c.rect(vx, 50, vx + 4, 51, k["dash"])


def _valves(c, k, n, x0, x1):
    mid = (x0 + x1) // 2
    if n % 2:                                   # a hand wheel on its pipe stub
        _disc(c, mid, 52, 13, k["pipe"], 0.55)
        _disc(c, mid, 52, 9, [k["shade"], k["face"]], 0.5)
        for d in range(-10, 11):
            c.put(mid + d, 52, k["pipe"][4])
            c.put(mid, 52 + d, k["pipe"][4])
        _disc(c, mid, 52, 3, k["pipe"], 0.6)
    else:                                       # a water gauge
        c.rect(x0 + 10, 41, x1 - 10, 63, (0, 0, 0))
        for j in range(5):
            gx = x0 + 14 + j * 10
            level = 45 + int(_hash(n, j, 71) * 12)
            c.rect(gx, 43, gx + 6, 61, (0, 1, 2))
            c.rect(gx, level, gx + 6, 61, (1, 3, 5))
            c.rect(gx, level, gx + 6, level + 1, (4, 6, 7))


def _water(c, k, n, x0, x1):
    if n % 2:
        _machines(c, k, 1, x0, x1)
        return
    c.rect(x0 + 6, 40, x1 - 6, 64, k["left"])   # a sluice window
    for y in range(43, 61):
        for x in range(x0 + 9, x1 - 9):
            wave = noise(x / 9 + math.sin(y / 3), y / 2.4, 76 + n)
            c.ramp(x, y, [(0, 1, 3), (0, 2, 4), (1, 4, 5), (4, 6, 7)], wave * 1.5 - 0.35 - (y - 43) / 70)
    for vx in range(x0 + 22, x1 - 12, 16):
        c.rect(vx, 43, vx + 2, 61, k["shade"])


def _dials(c, k, n, x0, x1):
    mid = (x0 + x1) // 2
    if n % 2:                                   # two round housings
        for dx in (-17, 17):
            c.rect(mid + dx - 14, 38, mid + dx + 14, 64, (1, 1, 1))
            c.rect(mid + dx - 14, 38, mid + dx + 14, 39, (4, 4, 4))
            _disc(c, mid + dx, 51, 9, [(1, 1, 1), (2, 2, 2), (3, 3, 3), (5, 5, 5)], 0.55)
            _disc(c, mid + dx, 51, 4, [(0, 0, 0), (1, 1, 1), (2, 2, 2)], 0.4)
    else:                                       # a console of screens
        c.rect(x0 + 8, 40, x1 - 8, 63, (1, 1, 1))
        for j in range(3):
            sx = x0 + 12 + j * 18
            c.rect(sx, 43, sx + 14, 55, (0, 1, 1))
            y = 49
            for x in range(sx + 1, sx + 13):
                y = min(max(y + int(_hash(x, n, 77) * 5) - 2, 45), 53)
                c.put(x, y, (2, 7, 3))
        for j in range(10):
            c.rect(x0 + 12 + j * 5, 58, x0 + 14 + j * 5, 60, (6, 1, 0) if j % 3 == 0 else (5, 5, 1))


FIXTURES = {"machines": _machines, "valves": _valves, "water": _water, "dials": _dials}


SHURE = dict(
    wall=[(0, 0, 0), (1, 0, 0), (1, 1, 1), (2, 1, 1), (3, 2, 2)],
    face=(2, 1, 1), top=(4, 2, 2), left=(3, 2, 2), shade=(1, 0, 0), trim=(4, 3, 3), knob=(3, 2, 2), knob_top=(5, 3, 3),
    pipe=[(0, 0, 0), (1, 1, 0), (1, 2, 0), (2, 3, 1), (3, 4, 1), (4, 5, 2)],
    collar=(1, 2, 0), collar_top=(3, 4, 1), window=(3, 6, 6), lamp=(6, 0, 0), lamp2=(3, 5, 5), dash=(5, 1, 0),
    skirt=(4, 3, 2), skirt_low=(1, 0, 0),
    floor=[(1, 0, 0), (2, 1, 0), (2, 1, 1), (3, 2, 1), (4, 3, 2), (5, 4, 3)],
    crack=(1, 0, 0), crack_lip=(4, 3, 2), feature="machines")


def tower(**style):
    k = dict(SHURE, **style)
    c = Canvas()
    base = 100                                      # where the far wall meets the floor
    for y in range(base):
        for x in range(W):
            v = 0.28 + (y / base) * 0.22 + (noise(x / 2, y / 2, 51) - 0.5) * 0.18
            c.ramp(x, y, k["wall"], v)

    # wall panels between the uprights
    pitch = 96
    first = CX - pitch // 2 - pitch * 3
    for n in range(7):
        x0 = first + n * pitch + 12
        x1 = x0 + pitch - 24
        for y0, y1 in ((36, 66), (71, 96)):
            c.rect(x0, y0, x1, y1, k["face"])
            c.rect(x0, y0, x1, y0 + 1, k["top"])
            c.rect(x0, y0, x0 + 1, y1, k["left"])
            c.rect(x0, y1 - 1, x1, y1, (0, 0, 0))
            c.rect(x1 - 1, y0, x1, y1, k["shade"])
            for vx in range(x0 + 6, x1 - 6, 6):
                if y0 > 40:
                    c.rect(vx, y0 + 6, vx + 2, y1 - 6, (0, 0, 0))
        FIXTURES[k["feature"]](c, k, n, x0, x1)

    olive = k["pipe"]
    shade = [0.0, 0.45, 0.85, 1.0, 0.8, 0.6, 0.45, 0.3, 0.2, 0.0]

    def pipe_v(px, width, y0, y1):
        for y in range(y0, y1):
            for i in range(width):
                c.ramp(px + i, y, olive, shade[i * len(shade) // width] * 0.8)

    def pipe_h(py, width, dim):
        for j in range(width):
            for x in range(W):
                c.ramp(x, py + j, olive, shade[j * len(shade) // width] * dim)

    for n in range(8):
        px = first + n * pitch - 7
        pipe_v(px, 6, 0, base)
        pipe_v(px + 9, 6, 0, base)
    pipe_h(20, 14, 0.85)
    pipe_h(68, 5, 0.7)
    for n in range(8):                              # couplers on the big pipe, ribbed, with a window of light
        px = first + n * pitch - 13
        for j in range(17):
            for i in range(27):
                c.ramp(px + i, 19 + j, olive, shade[j * len(shade) // 17] * (1.0 if i % 4 else 0.4))
        for j in range(3):
            c.rect(px + 8 + j * 4, 30, px + 10 + j * 4, 31, k["window"])
        c.rect(px + 9, 66, px + 15, 75, k["collar"])
        c.rect(px + 10, 67, px + 14, 68, k["collar_top"])

    c.rect(0, base - 4, W, base - 3, k["skirt"])   # the skirting
    c.rect(0, base - 3, W, base, k["skirt_low"])

    # the floor: the maps' tan slats, in perspective
    tan = k["floor"]
    for y in range(base, H):
        z = 200.0 / (y - base + 22)
        for x in range(W):
            wx = (x - CX) * z / 200
            u, v = wx * 2.6, z * 1.9
            row = math.floor(v)
            u += 0.5 * (row & 1)
            fv, fu = v - row, u - math.floor(u)
            t = 0.62 + (noise(wx * 14, z * 12, 61) - 0.5) * 0.22 + (_hash(math.floor(u), row, 62) - 0.5) * 0.16
            if fv < 0.09:
                t = 0.22                            # the joint between two rows
            elif fv < 0.2:
                t += 0.2
            if fu < 0.014 * max(z, 1.2):
                t = 0.24
            t -= max(0.0, (base + 26 - y) / 60)     # shadow under the wall
            t -= max(0.0, abs(x - CX) - 170) / 420
            c.ramp(x, y, tan, t)
    # cracks, as on the maps
    rng = random.Random(3)
    for sx, sy in ((CX - 112, 148), (CX + 126, 133), (CX + 215, 190), (CX - 220, 176)):
        for _ in range(4):
            x, y = sx, sy
            dx, dy = rng.choice((-1, 1)), rng.choice((-1, 0, 1))
            for _ in range(rng.randint(7, 16)):
                x += dx
                if rng.random() < 0.4:
                    y += dy
                c.put(x, y, k["crack"])
                c.put(x, y + 1, k["crack_lip"])
    return c


# --- open air: in-between colours, no dithering to speak of ----------------------------------------------

def _mix(a, b, t):
    t = min(max(t, 0.0), 1.0)
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def _gradient(stops, t):
    t = min(max(t, 0.0), 1.0) * (len(stops) - 1)
    i = min(int(t), len(stops) - 2)
    return _mix(stops[i], stops[i + 1], t - i)


def _sky(c, stops, horizon):
    for y in range(horizon):
        row = _gradient(stops, y / max(horizon - 8, 1))
        for x in range(W):
            c.put(x, y, row)


def _stars(c, n, limit, seed):
    rng = random.Random(seed)
    for _ in range(n):
        x, y = rng.randrange(W), rng.randrange(limit)
        b = rng.random()
        c.put(x, y, _mix(c.p[y][x], (6.5, 6.8, 7), 0.35 + b * 0.65))
        if b > 0.96:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if 0 <= x + dx < W and 0 <= y + dy < limit:
                    c.put(x + dx, y + dy, _mix(c.p[y + dy][x + dx], (5, 6, 7), 0.45))


def _motavia_in_sky(c, px, py, r):
    """The green and brown neighbour, lit from the upper left."""
    for y in range(py - r, py + r + 1):
        for x in range(px - r, px + r + 1):
            d = math.hypot(x - px, y - py)
            if d <= r:
                light = 0.55 + ((px - x) * 0.55 + (py - y) * 0.75) / r * 0.55
                land = fbm(x / 7, y / 5, 81)
                base = (1.6, 3.6, 2.0) if land > 0.52 else (4.3, 3.0, 1.6) if land > 0.45 else (1.4, 2.6, 4.2)
                if fbm(x / 8, y / 2.5, 82) > 0.63:
                    base = (5.6, 5.8, 6)
                c.put(x, y, _mix((0.2, 0.3, 1.2), base, light))


def dezolis():
    c = Canvas(smooth=True)
    horizon = 96
    _sky(c, [(0, 0, 0.8), (0.2, 0.4, 1.8), (0.9, 1.3, 3.0), (2.1, 2.9, 4.4), (3.8, 4.6, 5.4)], horizon)
    _stars(c, 150, 62, 5)
    _motavia_in_sky(c, CX + 92, 28, 19)

    def range_of(base, height, scale, seed, lit, dark, snow):
        def top_at(x):
            return base - int(abs(fbm(x / scale, 0.5, seed, 5) - 0.25) ** 1.4 * height)
        for x in range(W):
            top = top_at(x)
            slope = top_at(x + 7) - top_at(x - 7)
            for y in range(top, horizon):
                v = 0.5 + slope / 14 + (fbm((x + y * 0.9) / 9, y / 19, seed + 1, 3) - 0.5) * 1.3
                face = lit if v > 0.55 else dark if v < 0.3 else _mix(dark, lit, 0.55)
                c.put(x, y, _mix(face, snow, (y - top - 16) / 34))

    range_of(94, 170, 64, 83, (4.7, 5.3, 6.2), (1.8, 2.6, 4.4), (3.6, 4.3, 5.5))
    range_of(98, 62, 40, 85, (5.0, 5.6, 6.4), (2.4, 3.3, 4.9), (4.0, 4.8, 5.8))

    snow = [(2.0, 2.8, 4.4), (2.8, 3.6, 5.0), (3.6, 4.4, 5.5), (4.3, 5.1, 6.0), (4.9, 5.7, 6.4), (5.4, 6.1, 6.6)]
    for y in range(horizon, H):
        z = 150.0 / (y - horizon + 9)
        for x in range(W):
            wx = (x - CX) * z / 150
            drift = fbm(wx * 0.9 + z * 0.3, z * 2.1, 86)
            t = 0.64 + (drift - 0.5) * 1.15 + (noise(wx * 30, z * 14, 87) - 0.5) * 0.14
            col = _gradient(snow, t)
            c.put(x, y, _mix(col, (3.8, 4.6, 5.6), (horizon + 12 - y) / 14))

    def pine(x, y, tall):
        for dx in range(-tall // 4, tall // 2):
            c.put(x + dx, y, (2.0, 2.8, 4.4))
        c.rect(x, y - 3, x + 2, y, (1.6, 1.1, 1.0))
        tiers = max(3, tall // 8)
        step = (tall - 3) / (tiers + 0.6)
        for n in range(tiers - 1, -1, -1):            # the lowest tier last, so it lies over
            top = y - tall + int(n * step)
            deep = int(step * 1.6)
            for k in range(deep):
                half = int((k + 1) / deep * (2 + (n + 1) * tall / tiers / 4.2))
                for dx in range(-half, half + 1):
                    col = (0.5, 2.4, 2.0) if dx < -half // 4 else (0.2, 1.6, 1.8) if dx < half // 2 else (0.1, 1.0, 1.5)
                    if k >= deep - 2 and (dx + n) % 4 == 0:
                        continue
                    if abs(dx) >= half - 1 or k < 2:
                        col = (5.8, 6.4, 6.8) if dx <= 0 else (3.6, 4.5, 5.8)
                    c.put(x + dx, top + k, col)

    rng = random.Random(9)
    for x in range(0, W, 7):                        # a far wood along the horizon
        if fbm(x / 60, 3, 88) > 0.48:
            pine(x + rng.randrange(5), horizon + rng.randrange(4), 6 + rng.randrange(8))
    for x, y, tall in ((28, 122, 34), (52, 116, 24), (8, 140, 44), (534, 120, 32), (556, 134, 46), (508, 113, 20),
                       (112, 106, 15), (466, 105, 14)):
        pine(x, y, tall)
    for _ in range(260):                            # flecks of falling snow
        x, y = rng.randrange(W), rng.randrange(H)
        c.put(x, y, _mix(c.p[y][x], (7, 7, 7), 0.55))
    return c


def uzo():
    """The island: open sea, sandstone cliffs, a beach."""
    c = Canvas(smooth=True)
    horizon = 92
    _sky(c, [(0, 0.8, 3.2), (0.7, 2.1, 4.8), (1.9, 3.8, 5.8), (3.8, 5.6, 6.4), (5.4, 6.4, 6.4)], horizon)
    for y in range(10, 62):
        for x in range(W):
            v = fbm(x / 34, y / 11, 91)
            if v > 0.6 - (y / 62) * 0.04:
                k = 0.45 if v < 0.63 else 0.7 if v < 0.68 else 0.92
                c.put(x, y, _mix(c.p[y][x], (6.9, 6.9, 7), k))
    sea = 118
    for y in range(horizon, sea):
        for x in range(W):
            col = _gradient([(1.0, 3.4, 5.0), (0.2, 2.6, 4.8), (0.3, 3.6, 5.2), (1.6, 5.0, 5.6)],
                            (y - horizon) / (sea - horizon))
            glint = noise(x / (3 + (y - horizon) / 4), y * 1.1, 92)
            if glint > 0.74:
                col = _mix(col, (5.6, 6.8, 7), (glint - 0.74) * 4)
            c.put(x, y, col)
    sand = [(3.2, 2.1, 1.0), (4.2, 3.0, 1.5), (5.0, 3.8, 2.0), (5.7, 4.6, 2.6), (6.3, 5.4, 3.3)]
    for x in range(W):
        shore = sea - int(noise(x / 40, 1, 93) * 6)
        foam = 1 + int(noise(x / 9, 2, 94) * 3)
        for y in range(shore, H):
            z = 150.0 / (y - horizon + 9)
            wx = (x - CX) * z / 150
            ripple = math.sin(z * 7 + fbm(wx * 3, z, 95) * 9)
            t = 0.68 + ripple * 0.11 + (fbm(wx * 1.2, z * 0.6, 96) - 0.5) * 0.9 + (noise(x / 1.5, y / 1.5, 97) - 0.5) * 0.18
            col = _gradient(sand, t)
            if y < shore + foam:
                col = (6.6, 6.9, 6.8)
            elif y < shore + foam + 3:
                col = _mix(col, (2.4, 3.0, 2.6), 0.5)
            c.put(x, y, col)

    def cliff(x0, x1, top, foot, seed):
        for x in range(x0, x1):
            edge = min(x - x0, x1 - 1 - x)
            t = top + int(noise(x / 13, 4, seed) * 16) + max(0, 26 - edge)
            for y in range(max(t, 0), foot + int(noise(x / 7, 5, seed) * 6)):
                flute = noise(x / 4 + noise(y / 9, x / 30, seed + 1) * 2, y / 34, seed + 2)
                v = flute * 1.5 - 0.25 - (y - t) / 260
                col = _gradient([(1.6, 0.9, 0.4), (3.0, 1.9, 0.8), (4.4, 3.0, 1.4), (5.4, 4.1, 2.2)], v)
                if y < t + 3:
                    col = (6.2, 5.3, 3.3)
                c.put(x, y, col)

    cliff(-30, 112, 38, 124, 98)
    cliff(486, 606, 30, 128, 101)
    cliff(392, 446, 74, 104, 104)
    rng = random.Random(11)
    for _ in range(46):
        y = 128 + int(rng.random() ** 1.4 * 92)
        x = rng.randrange(W)
        rx = max(2, int((y - 100) / 16 * (0.5 + rng.random())))
        ry = max(1, rx // 2)
        for j in range(-ry, ry + 1):
            for i in range(-rx, rx + 1):
                if (i / rx) ** 2 + (j / ry) ** 2 <= 1:
                    c.put(x + i, y + j, _gradient([(2.0, 1.2, 0.8), (3.4, 2.4, 1.5), (5.2, 4.2, 2.8)],
                                                  0.5 - j / ry * 0.5 - i / rx * 0.3))
        for i in range(-rx, rx + 2):
            c.put(x + i, y + ry + 1, (3.6, 2.5, 1.2))
    return c


def underwater():
    """The passage under the sea."""
    c = Canvas(smooth=True)
    floor = 108
    for y in range(floor + 12):
        for x in range(W):
            col = _gradient([(1.0, 4.4, 4.4), (0.2, 3.0, 3.8), (0, 1.8, 3.0), (0, 1.0, 2.2), (0, 0.8, 1.8)],
                            y / floor)
            slant = (x + y * 0.55) / 26
            ray = noise(slant, 0.3, 111) - 0.55
            if ray > 0:
                col = _mix(col, (3.6, 6.4, 5.8), ray * 1.7 * (1 - y / floor))
            if y < 18:                              # the surface, seen from below
                v = fbm((x + y * 2) / 16, y / 2.6, 112)
                if v > 0.56:
                    col = _mix(col, (5.6, 7, 6.6), (v - 0.56) * 5 * (1 - y / 18))
            c.put(x, y, col)
    for base, height, col, seed in ((104, 58, (0.1, 1.5, 2.3), 113), (112, 42, (0.1, 1.0, 1.5), 114)):
        for x in range(W):
            top = base - int(fbm(x / 33, 0.5, seed, 5) ** 2 * height * 1.6)
            for y in range(top, floor + 4):
                c.put(x, y, _mix(col, (0, 0.8, 1.6), (y - top) / 60))
    sand = [(0, 0.8, 1.2), (0.6, 1.8, 1.8), (1.4, 2.8, 2.4), (2.6, 4.0, 3.0), (4.2, 5.4, 3.8)]
    for y in range(floor, H):
        z = 150.0 / (y - floor + 11)
        for x in range(W):
            wx = (x - CX) * z / 150
            net = abs(noise(wx * 5 + noise(wx * 3, z * 3, 115), z * 3.2, 116) - 0.5)
            t = 0.42 + (fbm(wx * 1.4, z * 0.7, 117) - 0.5) * 0.9
            col = _gradient(sand, t)
            if net < 0.035:
                col = _mix(col, (4.6, 6.6, 5.4), 0.45)
            c.put(x, y, _mix(col, (0, 1.2, 2.2), (floor + 14 - y) / 18))

    rng = random.Random(13)

    def weed(x, y, tall, dark):
        for k in range(tall):
            dx = int(math.sin(k / 7 + x) * (1 + k / 14))
            green = (0.4, 3.4, 1.4) if not dark else (0.1, 1.9, 1.3)
            for w in range(max(1, int(3 * (1 - k / tall)))):
                c.put(x + dx + w, y - k, green if w == 0 else (0, 1.4, 0.9))
            if k % 6 == 3:
                for i in range(1, 4):
                    c.put(x + dx + (i if k % 12 < 6 else -i), y - k - i // 2, green)

    for x0, y0, n, tall in ((30, 150, 9, 72), (548, 146, 9, 80), (96, 116, 6, 34), (470, 118, 6, 30)):
        for i in range(n):
            weed(x0 + rng.randint(-24, 24), y0 + rng.randint(-8, 10), rng.randint(tall // 2, tall), i % 2)
    for cx, cy, r in ((66, 168, 14), (512, 164, 17), (532, 196, 11), (40, 204, 12), (428, 124, 7), (150, 122, 6)):
        for _ in range(r * 2):                      # branching coral
            x, y = cx + rng.randint(-r // 3, r // 3), cy
            dx = rng.uniform(-1, 1)
            for k in range(rng.randint(r // 2, r + 4)):
                x2 = x + int(dx * k * 0.7)
                c.put(x2, y - k, (5.6, 2.4, 1.2) if k % 5 else (6.6, 4.0, 2.0))
                c.put(x2 + 1, y - k, (3.4, 1.0, 0.8))
    for _ in range(60):                             # bubbles
        x, y = rng.randrange(W), rng.randrange(8, 150)
        r = 1 if rng.random() < 0.8 else 2
        for dx, dy in ((-r, 0), (r, 0), (0, -r), (0, r)):
            c.put(x + dx, y + dy, _mix(c.p[y][x], (4.6, 6.8, 6.6), 0.6))
        c.put(x - r + 1, y - r + 1, (6.4, 7, 7))
    return c


def crevice():
    """Down in the ice."""
    c = Canvas(smooth=True)
    floor = 108
    ice = [(0.4, 0.9, 2.2), (1.2, 2.1, 3.6), (2.2, 3.3, 4.8), (3.4, 4.5, 5.8), (5.0, 6.0, 6.7)]

    def rim(x):
        return 8 + int(fbm(x / 26, 0.7, 121) * 34) + int(noise(x / 5, 3, 122) * 5) - int(max(0, abs(x - CX) - 100) / 9)

    for y in range(floor + 4):
        for x in range(W):
            warp = noise(x / 30, y / 16, 123) * 2.2
            column = noise(x / 11 + warp, y / 90, 124)
            fine = noise(x / 2.6 + warp * 3, y / 26, 125)
            v = 0.34 + (column - 0.5) * 1.5 + (fine - 0.5) * 0.45 - (y / floor) * 0.12 - abs(x - CX) / 2000
            ledge = fbm(x / 40, y / 7, 126)
            if ledge > 0.64:
                v += (ledge - 0.64) * 2.6
            col = _gradient(ice, v)
            if y < rim(x):
                col = _gradient([(0, 0, 0.8), (0.4, 0.8, 2.4)], y / 40)
            elif y < rim(x) + 2:
                col = (5.6, 6.4, 6.9)
            c.put(x, y, col)
    _stars(c, 40, 12, 14)
    for x in range(0, W, 3):                        # icicles under the rim
        n = int(noise(x / 3, 9, 127) ** 3 * 30)
        for k in range(n):
            y = rim(x) + k
            c.put(x, y, _mix((6.2, 6.8, 7), (3.0, 4.2, 5.8), k / max(n, 1)))
            if k < n // 2:
                c.put(x + 1, y, (2.2, 3.2, 4.8))
    for y in range(floor, H):
        z = 160.0 / (y - floor + 14)
        for x in range(W):
            wx = (x - CX) * z / 160
            t = 0.55 + (fbm(wx * 1.5, z * 0.9, 128) - 0.5) * 1.6 + (noise(wx * 1.5 + z * 3, z * 0.4, 129) - 0.5) * 0.3
            col = _gradient([(1.0, 1.8, 3.4), (2.0, 3.0, 4.6), (3.0, 4.2, 5.5), (4.4, 5.4, 6.3), (5.8, 6.5, 6.9)], t)
            c.put(x, y, _mix(col, (1.2, 2.0, 3.6), (floor + 16 - y) / 18))
    rng = random.Random(15)
    for sx, sy in ((CX - 190, 132), (CX - 96, 176), (CX + 70, 140), (CX + 160, 190), (CX - 20, 122)):
        for way in (-1, 1):                         # fissures, running out both ways
            x, y = sx, sy
            for k in range(rng.randint(14, 30)):
                x += way
                if rng.random() < 0.28:
                    y += way if rng.random() < 0.8 else -way
                c.put(x, y, (1.6, 2.6, 4.4))
                c.put(x, y + 1, (5.8, 6.5, 7))
    for sx, sy, tall in ((36, 150, 40), (66, 138, 22), (536, 146, 46), (506, 126, 20), (14, 196, 30), (556, 204, 36)):
        for k in range(tall):                       # shards standing on the floor
            half = max(0, (tall - k) * 2 // 9)
            for dx in range(-half, half + 1):
                c.put(sx + dx, sy - k, (5.8, 6.6, 7) if dx < -half // 3 else (3.0, 4.2, 5.8) if dx < half // 2
                      else (1.6, 2.6, 4.4))
    return c


# --- interiors: the Mega Drive's colours, dithered as the towers are ---------------------------------------

def _floor(c, base, ramp, seed, rows=1.9, cols=2.6, light=0.62, fade=170):
    """A tiled floor in perspective, the towers' way."""
    for y in range(base, H):
        z = 200.0 / (y - base + 22)
        for x in range(W):
            wx = (x - CX) * z / 200
            u, v = wx * cols, z * rows
            row = math.floor(v)
            u += 0.5 * (row & 1)
            fv, fu = v - row, u - math.floor(u)
            t = light + (noise(wx * 14, z * 12, seed) - 0.5) * 0.22 + (_hash(math.floor(u), row, seed + 1) - 0.5) * 0.18
            if fv < 0.09:
                t = 0.22
            elif fv < 0.2:
                t += 0.2
            if fu < 0.014 * max(z, 1.2):
                t = 0.24
            t -= max(0.0, (base + 26 - y) / 60)
            t -= max(0.0, abs(x - CX) - fade) / 420
            c.ramp(x, y, ramp, t)


def tube():
    """The transit tubes: a long ribbed bore."""
    c = Canvas()
    base = 104
    shell = [(0, 0, 0), (0, 1, 1), (1, 2, 2), (2, 3, 3), (3, 4, 4), (4, 5, 6)]
    vx, vy = CX, 92
    for y in range(base):
        for x in range(W):
            d = math.hypot((x - vx) / 2.4, y - vy)
            depth = 2600.0 / (d + 9)
            rib = (depth / 22) % 1
            t = 0.12 + min(d, 120) / 190 + (noise(x / 2, y / 2, 131) - 0.5) * 0.1
            if rib < 0.16:
                t += 0.28
            elif rib < 0.30:
                t -= 0.22
            ang = math.atan2(vy - y, (x - vx) / 2.4)
            if abs((ang / 0.5236) % 1 - 0.5) > 0.47:
                t -= 0.18                           # the seams between plates
            c.ramp(x, y, shell, t)
    for y in range(20, base):                       # lamps running along the walls
        for x in range(W):
            d = math.hypot((x - vx) / 2.4, y - vy)
            ang = math.atan2(vy - y, (x - vx) / 2.4)
            if min(abs(ang - 0.42), abs(ang - 2.72)) < 0.028 and d > 22 and (2600.0 / (d + 9) / 22) % 1 > 0.55:
                c.put(x, y, (6, 7, 6))
    for y in range(vy - 12, base):                  # the far door
        for x in range(vx - 30, vx + 31):
            c.put(x, y, (0, 1, 1) if abs(x - vx) > 2 else (3, 5, 5))
    c.rect(vx - 30, vy - 13, vx + 31, vy - 12, (4, 6, 6))
    for x in (vx - 31, vx + 30):
        c.rect(x, vy - 12, x + 1, base, (4, 6, 6))
    c.rect(0, base - 4, W, base - 2, (3, 5, 5))
    c.rect(0, base - 2, W, base, (0, 1, 1))
    _floor(c, base, [(0, 0, 1), (0, 1, 2), (1, 2, 3), (2, 3, 4), (3, 4, 5), (4, 5, 6)], 132, rows=1.6, cols=1.5,
           light=0.64)
    for y in range(base, H):                        # rails
        k = (y - 92) / 12
        for side in (-1, 1):
            x = int(vx + side * (30 + (y - base) * 1.55))
            for i in range(int(k) + 2):
                c.put(x + side * i, y, (5, 7, 7) if i == 0 else (2, 3, 3) if i < k else (0, 1, 1))
    return c


def skure():
    """The buried city under Dezolis: black gulfs, grey ribbed walkways edged in red."""
    c = Canvas()
    base = 106
    for y in range(base):
        for x in range(W):
            v = fbm(x / 46, y / 5, 141)
            c.ramp(x, y, [(0, 0, 0), (0, 0, 0), (1, 1, 1), (2, 2, 2)], (v - 0.36) * 1.8)
    rng = random.Random(16)
    for lit, tallest, dim in ((0.10, 66, (1, 1, 1)), (0.18, 40, (2, 2, 2))):     # towers far off, then nearer
        x = -8
        while x < W:
            w, h = rng.randint(14, 34), rng.randint(14, tallest)
            c.rect(x, base - h, x + w, base, dim)
            c.rect(x, base - h, x + w, base - h + 1, (3, 3, 3))
            c.rect(x + w - 3, base - h + 1, x + w, base, (0, 0, 0))
            for wy in range(base - h + 4, base - 6, 5):
                for wx in range(x + 3, x + w - 5, 4):
                    if rng.random() < lit:
                        c.rect(wx, wy, wx + 2, wy + 2, (6, 4, 1) if rng.random() < 0.8 else (4, 6, 7))
            x += w + rng.randint(2, 12)
    steel = [(0, 0, 0), (1, 1, 1), (2, 2, 2), (3, 3, 3), (4, 4, 4), (6, 6, 6)]

    def column(px, w, top):
        for y in range(top, base):
            for i in range(w):
                t = 0.68 - i / w * 0.45 + (0.25 if y % 6 == 0 else 0) - (0.2 if y % 6 == 1 else 0)
                c.ramp(px + i, y, steel, t)
            c.put(px - 1, y, (5, 0, 0))
            c.put(px - 2, y, (2, 0, 0))
            c.put(px + w, y, (5, 0, 0))
            c.put(px + w + 1, y, (2, 0, 0))

    def walkway(y0, h, x0, x1):
        for y in range(y0, y0 + h):
            for x in range(x0, x1):
                t = 0.62 - (y - y0) / h * 0.3 + (0.22 if x % 6 == 0 else 0) - (0.22 if x % 6 == 1 else 0)
                c.ramp(x, y, steel, t)
        c.rect(x0, y0 - 2, x1, y0, (5, 0, 0))
        c.rect(x0, y0 + h, x1, y0 + h + 2, (3, 0, 0))

    for px, w, top in ((34, 22, 0), (140, 12, 34), (226, 9, 58), (338, 9, 58), (424, 12, 34), (520, 22, 0)):
        column(px, w, top)
    walkway(38, 10, 46, 150)
    walkway(38, 10, 426, 530)
    walkway(66, 6, 146, 232)
    walkway(66, 6, 342, 430)
    walkway(84, 4, 232, 342)
    for x, y in ((93, 30), (483, 30), (188, 60), (388, 60), (288, 78)):   # beacons
        c.rect(x - 3, y, x + 4, y + 6, (1, 1, 1))
        c.rect(x - 2, y + 1, x + 3, y + 4, (7, 3, 1))
        c.rect(x - 1, y + 1, x + 1, y + 2, (7, 7, 3))
    c.rect(0, base - 4, W, base - 2, (6, 0, 0))
    c.rect(0, base - 2, W, base, (2, 0, 0))
    _floor(c, base, steel, 142, rows=2.4, cols=1.1, light=0.56)
    for y in range(base, H):
        for side in (-1, 1):
            x = int(CX + side * (150 + (y - base) * 1.15))
            for i in range(2 + (y - base) // 24):
                c.put(x + side * i, y, (6, 0, 0) if i < 1 + (y - base) // 40 else (2, 0, 0))
    return c


def gaira():
    """Aboard the satellite: dark teal plate, amber lamps, a port onto space."""
    c = Canvas()
    base = 104
    wall = [(0, 0, 0), (0, 1, 1), (1, 2, 2), (2, 3, 3), (3, 4, 4)]
    for y in range(base):
        for x in range(W):
            c.ramp(x, y, wall, 0.3 + y / base * 0.22 + (noise(x / 2, y / 2, 151) - 0.5) * 0.14)
    for y in range(20, 78):                         # the port
        for x in range(CX - 104, CX + 105):
            edge = min(x - (CX - 104), CX + 104 - x, y - 20, 77 - y)
            if edge + (min(x - (CX - 104), CX + 104 - x) < 10 and min(y - 20, 77 - y) < 10) * -6 >= 0:
                c.put(x, y, (0, 0, 0) if edge > 3 else (4, 5, 5) if edge > 1 else (1, 1, 1))
    rng = random.Random(17)
    for _ in range(90):
        x, y = rng.randrange(CX - 99, CX + 99), rng.randrange(25, 73)
        c.put(x, y, rng.choice(((7, 7, 7), (4, 4, 5), (2, 2, 3))))
    for y in range(30, 74):
        for x in range(CX + 34, CX + 80):
            d = math.hypot(x - (CX + 56), y - 52)
            if d <= 19:
                light = 0.55 + ((CX + 56 - x) * 0.6 + (52 - y) * 0.7) / 19 * 0.5
                land = fbm(x / 7, y / 5, 81)
                ramp = [(0, 0, 0), (0, 1, 0), (1, 3, 1), (3, 5, 2)] if land > 0.52 else \
                       [(0, 0, 0), (1, 1, 0), (4, 2, 1), (6, 4, 2)] if land > 0.45 else \
                       [(0, 0, 0), (0, 1, 2), (0, 2, 4), (2, 4, 6)]
                c.ramp(x, y, ramp, light)
    for x in (CX - 36, CX + 35):
        c.rect(x, 22, x + 2, 76, (3, 4, 4))
    for x0 in (14, 92, CX + 122, CX + 200):         # banks of amber lamps
        c.rect(x0, 26, x0 + 62, 74, (1, 2, 2))
        c.rect(x0, 26, x0 + 62, 27, (3, 4, 4))
        c.rect(x0, 73, x0 + 62, 74, (0, 0, 0))
        for j in range(4):
            for i in range(5):
                on = _hash(x0 + i, j, 152) > 0.3
                gx, gy = x0 + 6 + i * 11, 31 + j * 10
                c.rect(gx, gy, gx + 7, gy + 6, (0, 0, 0))
                c.rect(gx + 1, gy + 1, gx + 6, gy + 5, (6, 3, 0) if on else (2, 1, 0))
                if on:
                    c.rect(gx + 2, gy + 2, gx + 4, gy + 3, (7, 6, 2))
    for x in (2, 82, 162, CX - 116, CX + 108, CX + 188, CX + 268):     # ribs
        for y in range(base):
            for i in range(8):
                c.ramp(x + i, y, wall, (0.9, 1.0, 0.85, 0.7, 0.55, 0.45, 0.3, 0.1)[i])
    c.rect(0, 10, W, 12, (3, 4, 4))
    c.rect(0, 12, W, 14, (0, 0, 0))
    for x in range(8, W, 24):
        c.rect(x, 86, x + 16, 96, (0, 1, 1))
        for k in range(3):
            c.rect(x + 2, 88 + k * 3, x + 14, 89 + k * 3, (0, 0, 0))
    c.rect(0, base - 4, W, base - 3, (4, 5, 5))
    c.rect(0, base - 3, W, base, (0, 0, 0))
    _floor(c, base, [(0, 0, 0), (0, 1, 1), (1, 1, 1), (1, 2, 2), (2, 3, 3), (4, 4, 4)], 153, rows=1.4, cols=1.6)
    return c


def temple(brick, floor, trim, inlay, rock, window, seed, feature):
    """The old places of Dezolis: brick walls, pillars, what each one keeps in its alcoves."""
    c = Canvas()
    base = 104
    for y in range(base):
        row = y // 9
        for x in range(W):
            u = x + (row & 1) * 12
            t = 0.5 + (noise(x / 3, y / 3, seed) - 0.5) * 0.3 + (_hash(u // 24, row, seed + 1) - 0.5) * 0.25
            if y % 9 == 0 or u % 24 == 0:
                t = 0.14
            elif y % 9 == 1:
                t += 0.22
            t -= max(0, 34 - y) / 70
            c.ramp(x, y, brick, t)
    rng = random.Random(seed)

    def boulder(cx, cy, r):
        for y in range(cy - r, cy + r + 1):
            for x in range(cx - r - 2, cx + r + 3):
                d = ((x - cx) / (r + 2)) ** 2 + ((y - cy) / r) ** 2 + (noise(x / 3, y / 3, seed + 2) - 0.5) * 0.5
                if d <= 1:
                    lit = 0.5 + ((cx - x) * 0.5 + (cy - y)) / r * 0.45 + (noise(x / 2, y / 2, seed + 3) - 0.5) * 0.5
                    c.ramp(x, y, rock, lit)

    pitch = 112
    first = CX - pitch // 2 - pitch * 3
    for n in range(6):                              # alcoves between the pillars
        mid = first + n * pitch + pitch // 2
        for y in range(34, base):
            half = 30 if y >= 56 else int(30 * math.sqrt(max(0, 1 - ((56 - y) / 22) ** 2)))
            for x in range(mid - half, mid + half + 1):
                c.ramp(x, y, [(0, 0, 0), brick[1]], (y - 34) / 90)
            for side in (-1, 1):
                for i in range(1, 4):
                    c.put(mid + side * (half + i), y, trim[3 - (i == 3)])
        if feature == "blocks" and n % 2 == 0:
            boulder(mid - 9, 89, 13)
            boulder(mid + 14, 96, 7)
        elif feature == "rocks":
            boulder(mid - 8, 91, 12)
            boulder(mid + 13, 95, 8)
            if n % 2:
                boulder(mid + 2, 76, 8)
        elif feature == "lattice":
            for y in range(56, 98):
                for x in range(mid - 24, mid + 25):
                    a, b = (x - mid) % 12, (y - 56) % 12
                    if a < 3 or b < 3:
                        c.put(x, y, inlay[2] if a == 0 or b == 0 else inlay[1])
                    elif a in (b, 14 - b):
                        c.put(x, y, inlay[0])
        elif feature == "ice":
            for y in range(48, 98):
                half = 22 if y >= 62 else int(22 * math.sqrt(max(0, 1 - ((62 - y) / 14) ** 2)))
                for x in range(mid - half, mid + half + 1):
                    c.ramp(x, y, window, 0.75 - (y - 48) / 90 + (noise((x + y) / 9, y / 30, seed + 4) - 0.5) * 0.9)
                    if x == mid or y == 70:
                        c.put(x, y, trim[1])
        else:                                       # carved blocks
            for j, y0 in enumerate((78, 58)):
                for i in range(2 - j):
                    bx = mid - 21 + i * 22 + j * 11
                    c.rect(bx, y0, bx + 20, y0 + 20, inlay[1])
                    c.rect(bx, y0, bx + 20, y0 + 2, inlay[2])
                    c.rect(bx, y0, bx + 2, y0 + 20, inlay[2])
                    c.rect(bx + 2, y0 + 18, bx + 20, y0 + 20, inlay[0])
                    c.rect(bx + 6, y0 + 6, bx + 14, y0 + 14, inlay[0])
                    c.rect(bx + 8, y0 + 8, bx + 12, y0 + 12, inlay[2])
    for n in range(7):                              # pillars
        px = first + n * pitch - 13
        for y in range(16, base):
            for i in range(26):
                t = 0.95 - abs(i - 8) / 18 + (noise((px + i) / 2, y / 5, seed + 5) - 0.5) * 0.25
                if i % 7 == 3:
                    t -= 0.22
                c.ramp(px + i, y, trim, t)
        for y0, h, over in ((16, 8, 5), (24, 4, 2), (base - 12, 4, 2), (base - 8, 8, 5)):
            for y in range(y0, y0 + h):
                for i in range(-over, 26 + over):
                    c.ramp(px + i, y, trim, 0.9 - (y - y0) / h * 0.4 - abs(i - 9) / 44)
            c.rect(px - over, y0 + h - 1, px + 26 + over, y0 + h, brick[0])
    for y in range(16):                             # the lintel
        for x in range(W):
            t = 0.55 - y / 40 + (noise(x / 3, y / 3, seed + 6) - 0.5) * 0.25
            if x % 56 == 0 or y == 15:
                t = 0.1
            c.ramp(x, y, trim, t)
    c.rect(0, base - 2, W, base, (0, 0, 0))
    _floor(c, base, floor, seed + 7, rows=2.2, cols=2.0, light=0.64)
    for sx, sy, r in ((40, 128, 9), (532, 134, 12), (20, 190, 15), (556, 196, 13)):
        if feature in ("rocks", "blocks"):
            boulder(sx, sy, r)
    return c


def naval():
    return temple([(0, 0, 0), (1, 1, 0), (2, 2, 1), (3, 3, 2), (4, 4, 3), (5, 5, 3)],
                  [(0, 0, 0), (1, 1, 0), (2, 2, 1), (3, 3, 2), (4, 4, 3), (5, 5, 4)],
                  [(0, 1, 0), (1, 2, 1), (2, 3, 2), (3, 4, 3), (4, 5, 4)], [(3, 1, 0), (6, 3, 1), (7, 5, 2)],
                  [(0, 0, 0), (0, 1, 0), (1, 2, 1), (3, 4, 2), (4, 5, 3)], None, 161, "blocks")


def menobe():
    return temple([(0, 0, 0), (0, 1, 1), (1, 2, 1), (2, 3, 2), (3, 4, 3), (4, 5, 4)],
                  [(0, 0, 0), (0, 1, 0), (1, 2, 1), (2, 3, 2), (3, 4, 3), (4, 5, 4)],
                  [(1, 0, 0), (2, 1, 1), (3, 2, 2), (4, 3, 3), (5, 4, 4)], None,
                  [(0, 0, 0), (1, 0, 0), (2, 1, 1), (4, 2, 2), (5, 4, 3)], None, 171, "rocks")


def ikuto():
    return temple([(0, 0, 0), (1, 1, 2), (2, 2, 3), (3, 3, 4), (4, 4, 5), (5, 5, 6)],
                  [(0, 0, 0), (1, 1, 2), (2, 2, 3), (3, 3, 4), (4, 4, 5), (5, 5, 6)],
                  [(1, 1, 0), (2, 2, 1), (3, 3, 2), (4, 4, 3), (5, 5, 4)], [(3, 0, 1), (6, 2, 2), (7, 4, 4)],
                  None, None, 181, "lattice")


def guaron():
    return temple([(0, 0, 0), (2, 1, 1), (3, 2, 2), (4, 3, 3), (5, 4, 4), (6, 5, 5)],
                  [(0, 0, 1), (1, 1, 2), (2, 2, 4), (3, 3, 5), (4, 4, 6), (5, 6, 7)],
                  [(1, 1, 3), (2, 2, 4), (3, 3, 5), (4, 4, 6), (5, 5, 7)], None,
                  None, [(0, 1, 3), (1, 2, 5), (2, 4, 6), (4, 6, 7), (7, 7, 7)], 191, "ice")


# --- the Biosystems lab: its own picture, in colour ---------------------------------------------------------

def biolab():
    """Specimen tanks in four colours round a sealed door, their light lying on a polished floor."""
    c = Canvas(smooth=True)
    base = 104

    def add(x, y, glow, k):                         # light laid over what is there, in flat steps
        if 0 <= x < W and 0 <= y < H:
            k = round(min(max(k, 0.0), 1.0) * 10) / 10
            c.put(x, y, _mix(c.p[y][x], glow, k))

    def bar(y0, width, stops, x0=0, x1=W):          # a pipe lying across, round in section
        for j in range(width):
            col = _gradient(stops, math.sin((j + 0.7) / (width + 0.4) * math.pi) * (1.0 - 0.45 * j / width))
            c.rect(x0, y0 + j, x1, y0 + j + 1, col)

    def post(x0, width, y0, y1, stops):             # and one standing up
        for i in range(width):
            col = _gradient(stops, math.sin((i + 0.7) / (width + 0.4) * math.pi) * (1.0 - 0.45 * i / width))
            c.rect(x0 + i, y0, x0 + i + 1, y1, col)

    copper = [(1.0, 0.3, 0.4), (3.4, 1.4, 0.7), (5.4, 2.8, 1.2), (7, 5.4, 3.0)]
    violet = [(0.6, 0.2, 1.4), (2.2, 1.2, 3.8), (4.0, 2.6, 5.6), (6.0, 5.0, 7)]
    brass = [(1.0, 0.7, 0.2), (3.2, 2.3, 0.6), (5.6, 4.4, 1.2), (7, 6.6, 3.6)]
    steel = [(0.5, 0.6, 1.3), (1.6, 2.0, 3.2), (3.0, 3.6, 4.8), (5.2, 5.8, 6.6)]

    for y in range(base):                           # the wall: deep blue plates, warmer at the foot
        row = _gradient([(0.3, 0.2, 1.1), (0.8, 0.8, 2.4), (1.4, 1.2, 2.9), (2.0, 1.2, 2.8)], y / base)
        for x in range(W):
            u = (x - CX) % 32
            col = row
            if u == 0 or (y - 34) % 24 == 0:
                col = _mix(row, (0, 0, 0.4), 0.55)
            elif u == 1 or (y - 34) % 24 == 1:
                col = _mix(row, (3.0, 3.0, 5.2), 0.4)
            c.put(x, y, col)

    bar(0, 9, violet)
    bar(11, 14, copper)
    bar(27, 5, brass)
    for x in range(CX % 64 - 64, W, 64):            # collars round the big pipe
        post(x, 7, 9, 27, steel)
        c.rect(x + 2, 17, x + 5, 19, (2.0, 7, 4.0))

    fluids = (                                      # dark, middle, bright
        ((0.0, 1.4, 0.9), (0.4, 4.4, 1.8), (4.4, 7, 3.6)),       # green
        ((0.8, 0.2, 1.8), (4.0, 0.9, 4.6), (7, 4.4, 6.4)),       # magenta
        ((1.6, 0.6, 0.0), (6.0, 3.2, 0.2), (7, 6.4, 2.4)),       # amber
    )

    def specimen(mx, kind, dark, seed):
        def blob(x0, y0, rx, ry):
            for y in range(y0 - ry, y0 + ry + 1):
                for x in range(x0 - rx, x0 + rx + 1):
                    if ((x - x0) / rx) ** 2 + ((y - y0) / ry) ** 2 <= 1:
                        c.put(x, y, dark)

        if kind == 0:                               # curled up
            blob(mx - 1, 60, 8, 9)
            blob(mx + 2, 72, 6, 8)
            for k in range(16):
                blob(mx + 2 - int(math.sin(k / 15 * 2.6) * 10), 78 + int(math.sin(k / 15 * 3.4) * 5), 2, 2)
            eyes = ((mx - 4, 58),)
        elif kind == 1:                             # a bell trailing arms
            blob(mx, 57, 10, 9)
            for j, dx in enumerate((-7, -2, 3, 8)):
                for k in range(24 - j % 2 * 5):
                    blob(mx + dx + int(math.sin(k / 4 + j + seed) * 2), 63 + k, 1, 1)
            eyes = ((mx - 4, 55), (mx + 3, 55))
        else:                                       # hunched, with claws
            blob(mx, 56, 6, 6)
            blob(mx, 69, 9, 10)
            for side in (-1, 1):
                for k in range(12):
                    blob(mx + side * (8 + k // 4), 64 + k, 2, 2)
                    blob(mx + side * (3 + k // 6), 76 + k, 2, 2)
            eyes = ((mx - 3, 55), (mx + 2, 55))
        for ex, ey in eyes:
            c.rect(ex, ey, ex + 2, ey + 2, (7, 7, 4.0))

    def tank(mx, fluid, kind, seed):
        deep, mid, lit = fluid
        for y in range(28, base):                   # its light on the wall behind
            for x in range(mx - 44, mx + 45):
                d = math.hypot((x - mx) / 1.25, (y - 66) / 1.5)
                add(x, y, mid, (1 - d / 34) * 0.55)
        for y in range(40, 92):
            for x in range(mx - 19, mx + 20):
                side = abs(x - mx) / 19
                t = 1.0 - side ** 2 * 0.75 - abs(y - 74) / 70
                t += (noise(x / 7, y / 11, seed) - 0.5) * 0.35
                c.put(x, y, _gradient([deep, mid, lit], round(t * 9) / 9))
        specimen(mx, kind, _mix(deep, (0, 0, 0.3), 0.45), seed)
        for y in range(42, 90):                     # the glass
            add(mx - 15, y, (7, 7, 7), 0.6)
            add(mx - 14, y, (7, 7, 7), 0.3)
            add(mx + 15, y, (7, 7, 7), 0.25)
        rng = random.Random(seed)
        for _ in range(11):                         # bubbles
            bx, by = mx + rng.randint(-12, 12), rng.randint(44, 87)
            c.put(bx, by, (7, 7, 7))
            add(bx + 1, by, lit, 0.8)
            add(bx, by + 1, lit, 0.8)
        for y0, h in ((34, 7), (91, 9)):            # cap and foot
            for i in range(44):
                col = _gradient(steel, math.sin((i + 0.7) / 44.4 * math.pi) * (1.0 - 0.4 * i / 44))
                c.rect(mx - 22 + i, y0, mx - 21 + i, y0 + h, col)
            c.rect(mx - 22, y0, mx + 22, y0 + 1, (5.6, 6.2, 7))
            c.rect(mx - 22, y0 + h - 1, mx + 22, y0 + h, (0.3, 0.3, 1.0))
        c.rect(mx - 19, 40, mx + 20, 41, lit)
        for i, lamp in enumerate(((7, 1.0, 1.0), (7, 6.0, 1.0), (1.0, 7, 3.0))):
            c.rect(mx - 9 + i * 7, 95, mx - 5 + i * 7, 97, lamp)

    tanks = [(CX + dx, fluids[f], k, n) for n, (dx, f, k) in enumerate((
        (-240, 0, 1), (-168, 1, 2), (-96, 0, 0), (96, 2, 2), (168, 1, 1), (240, 2, 0)))]
    for mx in (CX - 204, CX - 132, CX + 132, CX + 204):
        post(mx - 4, 8, 32, base, copper if abs(mx - CX) > 160 else violet)
        for y in (52, 80):
            post(mx - 6, 12, y, y + 5, steel)
    for i, t in enumerate(tanks):
        tank(t[0], t[1], t[2], 201 + i)

    for side in (-1, 1):                            # a console each side of the door
        x0 = CX + side * 54 - 13
        c.rect(x0, 46, x0 + 26, 100, (0.6, 0.6, 1.6))
        c.rect(x0, 46, x0 + 26, 48, (3.0, 3.6, 4.8))
        c.rect(x0 + 3, 51, x0 + 23, 68, (0.0, 0.8, 1.4))
        y = 60
        for x in range(x0 + 4, x0 + 22):
            y = min(max(y + int(_hash(x, side, 207) * 7) - 3, 53), 66)
            c.rect(x, y, x + 1, y + 2, (1.0, 7, 4.4))
        for j in range(3):
            for i in range(5):
                lamp = ((7, 1.4, 1.0), (7, 5.6, 0.6), (1.4, 6.4, 7), (2.0, 7, 2.0))[int(_hash(i, j + side, 208) * 4)]
                c.rect(x0 + 3 + i * 4, 73 + j * 6, x0 + 6 + i * 4, 76 + j * 6, lamp)

    for y in range(36, base):                       # the sealed door, kept dark for what stands before it
        for x in range(CX - 36, CX + 37):
            cut = max(0, 12 - (y - 36))
            if abs(x - CX) > 36 - cut:
                continue
            edge = min(36 - cut - abs(x - CX), y - 36)
            if edge < 3:
                col = (5.6, 4.4, 1.2) if (x + y) // 5 % 2 else (0.6, 0.4, 0.8)
            elif abs(x - CX) < 2:
                col = (0, 0, 0.4)
            else:
                col = _gradient([(0.5, 0.5, 1.5), (1.5, 1.6, 3.0)], (y - 36) / 68)
                if (y - 36) % 17 < 2:
                    col = _mix(col, (3.2, 3.4, 5.0), 0.5)
            c.put(x, y, col)
    c.rect(CX - 9, 40, CX + 10, 45, (1.0, 0.2, 0.4))
    c.rect(CX - 6, 41, CX + 7, 44, (7, 1.2, 1.0))

    for y in range(base, H):                        # the floor: polished slate blue
        z = 200.0 / (y - base + 22)
        for x in range(W):
            wx = (x - CX) * z / 200
            u, v = wx * 1.7, z * 1.5
            col = _gradient([(1.0, 0.9, 2.2), (1.7, 1.8, 3.4), (2.1, 2.5, 4.0), (2.0, 2.4, 3.8)], (y - base) / 90)
            col = _mix(col, (3.2, 2.0, 3.8), (_hash(math.floor(u), math.floor(v), 209) - 0.5) * 0.5 + 0.1)
            if v - math.floor(v) < 0.07 or u - math.floor(u) < 0.012 * max(z, 1.2):
                col = _mix(col, (0.2, 0.1, 0.9), 0.65)
            elif v - math.floor(v) < 0.14:
                col = _mix(col, (4.0, 4.6, 6.4), 0.3)
            c.put(x, y, col)
    for i, (mx, fluid, _, _) in enumerate(tanks):   # each tank's colour, lying down the floor toward us
        _, mid, lit = fluid
        for y in range(base, 200):
            far = (y - base) / 96
            centre = mx + (mx - CX) * far * 0.75
            half = 20 + far * 18
            for x in range(int(centre - half), int(centre + half) + 1):
                side = 1 - abs(x - centre) / half
                ripple = 0.75 + noise(x / 9, y / 2.2, 210 + i) * 0.5
                add(x, y, mid, side * (1 - far) * 0.95 * ripple)
                add(x, y, lit, max(0.0, side - 0.7) * (1 - far * 1.4) * 1.1)

    c.rect(0, base - 4, W, base - 3, (6.6, 6.0, 2.4))          # hazard stripes along the wall's foot
    for y in range(base - 3, base + 1):
        for x in range(W):
            c.put(x, y, (6.0, 4.6, 0.6) if (x + y) // 6 % 2 else (0.5, 0.3, 0.9))
    c.rect(0, base + 1, W, base + 3, (0.3, 0.2, 0.9))
    return c


def _towers():
    """The other towers, coloured after their maps."""
    def t(face, top, left, shade, pipe, floor, window, lamp, lamp2, dash, feature, **more):
        look = dict(face=face, top=top, left=left, shade=shade, pipe=pipe, floor=floor, window=window, lamp=lamp,
                    lamp2=lamp2, dash=dash, feature=feature, trim=top, knob=left, knob_top=top,
                    wall=[(0, 0, 0), shade, (1, 1, 1), face, left], collar=pipe[2], collar_top=pipe[4],
                    skirt=floor[4], skirt_low=floor[0], crack=floor[0], crack_lip=floor[4])
        look.update(more)
        return lambda: tower(**look)

    grey_pipe = [(0, 0, 0), (1, 1, 1), (1, 2, 2), (2, 3, 2), (3, 4, 3), (4, 5, 4)]
    blue_pipe = [(0, 0, 0), (0, 1, 2), (1, 2, 3), (2, 3, 4), (3, 4, 5), (5, 6, 7)]
    rust_pipe = [(0, 0, 0), (1, 1, 0), (2, 1, 1), (3, 2, 2), (4, 3, 3), (5, 4, 4)]
    rose_pipe = [(0, 0, 0), (1, 0, 1), (2, 1, 2), (4, 1, 3), (5, 2, 4), (6, 4, 5)]
    lilac_pipe = [(0, 0, 0), (1, 1, 2), (2, 2, 3), (3, 3, 4), (4, 4, 6), (5, 5, 7)]
    olive_pipe = SHURE["pipe"]
    green_pipe = [(0, 0, 0), (0, 1, 0), (1, 2, 1), (2, 3, 2), (2, 4, 2), (4, 5, 4)]
    teal_pipe = [(0, 0, 0), (0, 1, 1), (0, 2, 2), (1, 3, 3), (2, 4, 4), (4, 6, 6)]
    return (
        ("roron", t((2, 1, 0), (4, 2, 1), (3, 2, 0), (1, 0, 0), grey_pipe,
                    [(0, 0, 0), (1, 1, 0), (2, 2, 1), (3, 3, 2), (4, 4, 2), (4, 4, 3)],
                    (4, 6, 5), (6, 3, 0), (3, 5, 3), (6, 3, 0), "machines")),
        ("dam_yellow", t((2, 2, 0), (4, 4, 1), (3, 3, 0), (1, 1, 0), blue_pipe,
                         [(1, 0, 0), (2, 1, 1), (3, 2, 2), (4, 3, 3), (4, 3, 3), (5, 4, 4)],
                         (5, 7, 7), (6, 1, 0), (3, 5, 7), (6, 4, 0), "valves")),
        ("dam_red", t((3, 0, 0), (6, 2, 2), (4, 1, 1), (1, 0, 0), rust_pipe,
                      [(1, 0, 1), (2, 1, 2), (3, 2, 3), (4, 2, 3), (4, 3, 4), (5, 4, 5)],
                      (7, 5, 4), (7, 1, 0), (7, 5, 2), (6, 4, 0), "valves")),
        ("dam_blue", t((0, 2, 3), (1, 4, 5), (0, 3, 4), (0, 1, 2), rose_pipe,
                       [(0, 0, 1), (1, 1, 2), (1, 2, 3), (2, 3, 4), (3, 3, 4), (4, 4, 5)],
                       (7, 5, 6), (6, 1, 2), (2, 6, 6), (6, 2, 3), "valves")),
        ("dam_green", t((0, 2, 0), (2, 4, 2), (1, 3, 1), (0, 1, 0), lilac_pipe,
                        [(0, 0, 0), (1, 1, 0), (2, 2, 0), (3, 3, 1), (3, 3, 1), (4, 4, 2)],
                        (6, 6, 7), (6, 2, 0), (5, 6, 2), (5, 5, 0), "valves")),
        ("climatrol", t((2, 1, 3), (4, 3, 5), (3, 2, 4), (1, 0, 2), olive_pipe,
                        [(1, 0, 1), (2, 1, 2), (2, 2, 3), (3, 2, 4), (4, 3, 4), (5, 4, 5)],
                        (3, 6, 7), (2, 5, 7), (6, 6, 2), (2, 5, 7), "water")),
        ("control", t((2, 2, 2), (4, 4, 4), (3, 3, 3), (1, 1, 1), green_pipe,
                      [(0, 1, 1), (1, 2, 2), (2, 3, 3), (3, 4, 4), (3, 4, 4), (4, 5, 5)],
                      (6, 7, 5), (6, 0, 4), (3, 7, 4), (6, 1, 0), "dials")),
    )


SCENES = ((("motavia", motavia), ("water", water), ("tower", tower), ("biolab", biolab)) + _towers()
          + tuple((f.__name__, f) for f in (dezolis, crevice, uzo, underwater, tube, skure, gaira, naval, menobe,
                                            ikuto, guaron)))


def rgb_of(canvas):
    """The picture as 8-bit RGB in at most 256 colours (median cut, if the in-between colours are more)."""
    pixels = [tuple(int(x * 255 // 7) for x in c) for row in canvas.p for c in row]
    count = Counter(pixels)
    if len(count) <= 256:
        return pixels
    weight = (3, 4, 2)                              # the eye's, roughly

    def spread(box):
        return max((max(c[k] for c in box) - min(c[k] for c in box)) * weight[k] for k in range(3)), len(box)

    boxes = [list(count)]
    while len(boxes) < 256:
        i = max((i for i in range(len(boxes)) if len(boxes[i]) > 1),
                key=lambda i: spread(boxes[i])[0] * sum(count[c] for c in boxes[i]) ** 0.4)
        box = boxes.pop(i)
        k = max(range(3), key=lambda k: (max(c[k] for c in box) - min(c[k] for c in box)) * weight[k])
        box.sort(key=lambda c: c[k])
        half, seen, cut = sum(count[c] for c in box) / 2, 0, 1
        for cut, c in enumerate(box, 1):
            seen += count[c]
            if seen >= half:
                break
        cut = min(max(cut, 1), len(box) - 1)
        boxes += [box[:cut], box[cut:]]
    to = {}
    for box in boxes:
        n = sum(count[c] for c in box)
        mean = tuple(round(sum(c[k] * count[c] for c in box) / n) for k in range(3))
        to.update((c, mean) for c in box)
    return [to[c] for c in pixels]


def emit(name, pixels):
    pal, index, rows = [], {}, []
    for rgb in pixels:
        if rgb not in index:
            index[rgb] = len(pal)
            pal.append(rgb)
        rows.append(index[rgb])
    words = [r << 16 | g << 8 | b for r, g, b in pal]
    out = [f"static const uint32_t {name}_pal[{len(pal)}] = {{"]
    out += ["    " + ", ".join(f"0x{v:06X}" for v in words[i:i + 10]) + "," for i in range(0, len(words), 10)]
    out += ["};", f"static const uint8_t {name}_px[CLIM_BACKDROP_W * CLIM_BACKDROP_H] = {{"]
    out += [",".join(map(str, rows[i:i + 48])) + "," for i in range(0, len(rows), 48)]
    out += ["};", ""]
    return "\n".join(out)


def generate(out=None, preview=None, only=()):
    parts = ["/* Generated by tools/make_backdrops.py: the port's own battle backgrounds. Never commit. */",
             '#include "backdrop.h"', ""]
    for name, draw in SCENES:
        if only and name not in only:
            continue
        pixels = rgb_of(draw())
        parts.append(emit(name, pixels))
        if preview:
            data = bytes(v for rgb in pixels for v in rgb)
            (preview / f"{name}.ppm").write_bytes(b"P6 %d %d 255\n" % (W, H) + data)
    if only:
        return
    parts.append("const ClimBackdrop clim_backdrops[CLIM_BACKDROPS] = {")
    parts += [f"    [CLIM_BACKDROP_{n.upper()}] = {{{n}_px, {n}_pal, sizeof {n}_pal / sizeof {n}_pal[0]}},"
              for n, _ in SCENES]
    parts.append("};\n")
    out = out or ROOT / "build" / "delta-rt" / "rt_backdrop.c"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(parts))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", type=Path)
    ap.add_argument("names", nargs="*")
    a = ap.parse_args()
    generate(preview=a.preview, only=a.names)


if __name__ == "__main__":
    main()

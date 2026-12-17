# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Hunter's Totem HD: the carved pole's art. Every section (the stump and the five quest tiers) is one height field
(radial offset in game units) plus albedo and specular, drawn at PX texels per unit round the whole pole
(2048 texels = the full circumference at R = 20). The mesh is displaced by the low frequencies; the normal map carries the rest.
u: 0..2048 round the pole, the front (-y) at u = 1024, angle grows towards +x; v: down from the section's top."""
import math, os
import numpy as np
import cv2
from PIL import Image, ImageDraw

R = 20.0
CIRC = 2 * math.pi * R
W = 2032
PX = W / CIRC                       # ~16.2 texels per unit
COLLAR_H, COLLAR_W = 9.0, 2.5
SS = 2                              # drawing supersample

WOOD = np.array([100, 84, 68], np.float32)
WOOD_DARK = np.array([58, 42, 32], np.float32)
OCHRE = np.array([128, 52, 34], np.float32)
SOOT = np.array([40, 32, 28], np.float32)


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t)


def noise_wrap(h, w, sy, sx, rng, octaves=4, wrap=True):
    """fractal value noise, periodic across u when wrap"""
    out = np.zeros((h, w), np.float32); amp = 1.0; tot = 0
    for o in range(octaves):
        gy = max(2, int(round(h / sy * 2 ** o))); gx = max(2, int(round(w / sx * 2 ** o)))
        g = rng.normal(0, 1, (gy + 3, gx)).astype(np.float32)
        if wrap:
            g = np.concatenate([g[:, -2:], g, g[:, :3]], 1)
            big = cv2.resize(g, ((gx + 5) * 64, (gy + 3) * 64), interpolation=cv2.INTER_CUBIC)
            cx = big.shape[1] / (gx + 5); x0 = int(round(2 * cx)); x1 = int(round((gx + 2) * cx))
            big = big[: int(round((gy + 1) * big.shape[0] / (gy + 3))), x0:x1]
        else:
            big = g
        out += amp * cv2.resize(big, (w, h), interpolation=cv2.INTER_CUBIC); tot += amp; amp *= 0.5
    return out / tot


def blur(a, s):
    k = int(s * 3) * 2 + 1
    return cv2.GaussianBlur(a.astype(np.float32), (k, k), s, borderType=cv2.BORDER_WRAP if False else cv2.BORDER_REFLECT)


def blur_wrap(a, s):
    p = int(s * 4) + 2
    b = np.concatenate([a[:, -p:], a, a[:, :p]], 1)
    return blur(b, s)[:, p:-p]


class Canvas:
    """drawing in units: x across (0 at the canvas centre), y down from the canvas top; supersampled masks"""
    def __init__(self, wu, hu):
        self.wu, self.hu = wu, hu
        self.w, self.h = int(round(wu * PX * SS)), int(round(hu * PX * SS))
        self.layers = {}

    def layer(self, name):
        if name not in self.layers:
            im = Image.new('L', (self.w, self.h), 0); self.layers[name] = (im, ImageDraw.Draw(im))
        return self.layers[name][1]

    def p(self, x, y):
        return ((x + self.wu / 2) * PX * SS, y * PX * SS)

    def poly(self, name, pts, fill=255):
        self.layer(name).polygon([self.p(*q) for q in pts], fill=fill)

    def ellipse(self, name, cx, cy, rx, ry, fill=255):
        a, b = self.p(cx - rx, cy - ry), self.p(cx + rx, cy + ry)
        self.layer(name).ellipse([a, b], fill=fill)

    def line(self, name, pts, width, fill=255):
        d = self.layer(name); P = [self.p(*q) for q in pts]; wpx = max(1, int(round(width * PX * SS)))
        d.line(P, fill=fill, width=wpx, joint='curve')
        r = wpx / 2
        for q in (P[0], P[-1]):
            d.ellipse([q[0] - r, q[1] - r, q[0] + r, q[1] + r], fill=fill)

    def taper(self, name, pts, w0, w1, fill=255):
        """a stroke tapering from w0 to w1 along pts (polygon outline)"""
        P = np.array(pts, float); n = len(P)
        L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); t = L / max(L[-1], 1e-6)
        d = np.gradient(P, axis=0); d /= np.maximum(np.linalg.norm(d, axis=1)[:, None], 1e-9)
        nrm = np.stack([-d[:, 1], d[:, 0]], 1); wv = (w0 + (w1 - w0) * t)[:, None] / 2
        out = list(map(tuple, P + nrm * wv)) + list(map(tuple, (P - nrm * wv)[::-1]))
        self.poly(name, out, fill)
        self.ellipse(name, P[0][0], P[0][1], w0 / 2, w0 / 2, fill)

    def get(self, name):
        if name not in self.layers: return np.zeros((self.h // SS, self.w // SS), np.float32)
        a = np.asarray(self.layers[name][0], np.float32) / 255
        return cv2.resize(a, (self.w // SS, self.h // SS), interpolation=cv2.INTER_AREA)


def dist_in(mask):
    """distance (units) from the mask's edge, inside it"""
    m = (mask > 0.5).astype(np.uint8)
    return cv2.distanceTransform(m, cv2.DIST_L2, 5) / PX


def relief(mask, depth, bevel):
    """a raised, rounded-over figure: 0 outside, depth deep inside (bevel = rounding width, units)"""
    d = dist_in(mask)
    t = np.clip(d / bevel, 0, 1)
    return depth * np.sqrt(1 - (1 - t) ** 2) * (mask > 0.02)


def groove(mask, depth, width):
    """a V-cut groove along a (thin) mask"""
    d = dist_in(mask); t = np.clip(d / max(width / 2, 1e-3), 0, 1)
    return -depth * t


# ---------------- glyphs: elder-futhark-like strokes in a 0..1 box (x, y down) ----------------
GLYPHS = {
    'F': [[(0.2, 0), (0.2, 1)], [(0.2, 0.15), (0.8, 0)], [(0.2, 0.45), (0.8, 0.3)]],
    'U': [[(0.2, 1), (0.2, 0), (0.8, 0.3), (0.8, 1)]],
    'TH': [[(0.25, 0), (0.25, 1)], [(0.25, 0.25), (0.75, 0.5), (0.25, 0.75)]],
    'A': [[(0.25, 0), (0.25, 1)], [(0.25, 0), (0.8, 0.25)], [(0.25, 0.3), (0.8, 0.55)]],
    'R': [[(0.2, 0), (0.2, 1)], [(0.2, 0), (0.75, 0.25), (0.2, 0.5), (0.8, 1)]],
    'K': [[(0.75, 0.1), (0.25, 0.4), (0.75, 0.7)]],
    'G': [[(0.15, 0), (0.85, 1)], [(0.85, 0), (0.15, 1)]],
    'W': [[(0.25, 0), (0.25, 1)], [(0.25, 0), (0.75, 0.25), (0.25, 0.5)]],
    'H': [[(0.2, 0), (0.2, 1)], [(0.8, 0), (0.8, 1)], [(0.2, 0.35), (0.8, 0.6)]],
    'N': [[(0.5, 0), (0.5, 1)], [(0.2, 0.35), (0.8, 0.6)]],
    'I': [[(0.5, 0), (0.5, 1)]],
    'J': [[(0.5, 0.1), (0.2, 0.4), (0.5, 0.6)], [(0.6, 0.4), (0.85, 0.6), (0.6, 0.9)]],
    'P': [[(0.2, 0), (0.2, 1)], [(0.2, 0), (0.6, 0.25), (0.8, 0.1)], [(0.2, 1), (0.6, 0.75), (0.8, 0.9)]],
    'Z': [[(0.5, 0), (0.5, 1)], [(0.15, 0.05), (0.5, 0.4), (0.85, 0.05)]],
    'S': [[(0.7, 0), (0.25, 0.4), (0.75, 0.6), (0.3, 1)]],
    'T': [[(0.5, 0), (0.5, 1)], [(0.15, 0.3), (0.5, 0), (0.85, 0.3)]],
    'B': [[(0.25, 0), (0.25, 1)], [(0.25, 0), (0.75, 0.25), (0.25, 0.5), (0.75, 0.75), (0.25, 1)]],
    'E': [[(0.15, 0), (0.15, 1)], [(0.85, 0), (0.85, 1)], [(0.15, 0), (0.5, 0.35), (0.85, 0)]],
    'M': [[(0.15, 0), (0.15, 1)], [(0.85, 0), (0.85, 1)], [(0.15, 0), (0.85, 0.45)], [(0.85, 0), (0.15, 0.45)]],
    'L': [[(0.3, 0), (0.3, 1)], [(0.3, 0), (0.8, 0.3)]],
    'NG': [[(0.5, 0.05), (0.85, 0.5), (0.5, 0.95), (0.15, 0.5), (0.5, 0.05)]],
    'D': [[(0.15, 0), (0.15, 1)], [(0.85, 0), (0.85, 1)], [(0.15, 0), (0.85, 1)], [(0.85, 0), (0.15, 1)]],
    'O': [[(0.5, 0.05), (0.85, 0.35), (0.5, 0.65), (0.15, 0.35), (0.5, 0.05)], [(0.3, 0.5), (0.1, 1)], [(0.7, 0.5), (0.9, 1)]],
}
LATIN = {'A': 'A', 'B': 'B', 'C': 'K', 'D': 'D', 'E': 'E', 'F': 'F', 'G': 'G', 'H': 'H', 'I': 'I', 'J': 'J', 'K': 'K', 'L': 'L',
         'M': 'M', 'N': 'N', 'O': 'O', 'P': 'P', 'Q': 'K', 'R': 'R', 'S': 'S', 'T': 'T', 'U': 'U', 'V': 'W', 'W': 'W', 'X': 'G',
         'Y': 'J', 'Z': 'Z'}


def runes(cv, name, text, x0, y0, size, spacing, vertical=False, width=0.55):
    """text in runes, each glyph size tall (0.55 wide); words split by a dot pair"""
    x, y = x0, y0
    for ch in text.upper():
        if ch == ' ':
            cv.ellipse(name, x + size * 0.15 if not vertical else x, y + size * 0.3 if not vertical else y + size * 0.15, width * 0.6, width * 0.6)
            cv.ellipse(name, x + size * 0.15 if not vertical else x, y + size * 0.7 if not vertical else y + size * 0.15, width * 0.6, width * 0.6) if not vertical else None
            if vertical: y += size * 0.5
            else: x += size * 0.45
            continue
        g = GLYPHS[LATIN.get(ch, 'I')]
        gw = size * 0.6
        for st in g:
            if vertical:
                pts = [(x - gw / 2 + px * gw, y + py * size) for px, py in st]
            else:
                pts = [(x + px * gw, y + py * size) for px, py in st]
            cv.line(name, pts, width)
        if vertical: y += size + spacing
        else: x += gw + spacing
    return x, y


# ---------------- figures (canvas units) ----------------
def wolf_howl(cv, name, cx, cy, s, flip=False, gname='g'):
    """a wolf's head and ruffed neck in profile facing +x, base at (cx, cy), about 21 s tall"""
    pts = [(-8.0, 0), (-8.6, 2.2), (-7.6, 3.0), (-8.4, 5.2), (-7.2, 6.0), (-7.8, 8.4), (-6.4, 9.0), (-6.6, 11.4), (-4.8, 13.6),
           (-3.6, 15.4), (-3.0, 20.6), (-0.6, 16.6), (1.2, 16.0), (4.6, 13.6), (8.6, 12.2), (10.4, 11.6), (10.9, 10.8), (10.6, 10.0),
           (9.2, 9.7), (10.0, 9.0), (9.6, 8.3), (6.8, 8.0), (4.4, 6.8), (2.8, 5.0), (2.0, 3.2), (2.4, 1.4), (1.4, 0)]
    sx = -1 if flip else 1
    T = lambda x, y: (cx + sx * x * s, cy - y * s)
    cv.poly(name, [T(x, y) for x, y in pts])
    cv.poly(gname, [T(2.4, 13.0), T(4.0, 13.4), T(3.4, 12.5)])                      # eye
    cv.line(gname, [T(10.0, 9.1), T(6.6, 9.0), T(5.0, 9.8)], 0.3 * s)               # mouth line
    cv.line(gname, [T(-1.2, 15.6), T(-2.4, 18.6)], 0.3 * s)                          # ear hollow
    for k in range(6):                                                               # ruff strokes
        y = 2.0 + k * 1.9
        cv.line(gname, [T(-5.2 + 0.2 * k, y), T(-2.2 + 0.4 * k, y + 1.3)], 0.25 * s)
    return T


def paw(cv, name, cx, cy, s, rot=0.0):
    c, sn = math.cos(rot), math.sin(rot)
    T = lambda x, y: (cx + (x * c - y * sn) * s, cy + (x * sn + y * c) * s)
    pad = [T(math.cos(a) * 1.5, 0.9 + math.sin(a) * (1.25 if math.sin(a) > 0 else 1.0)) for a in np.linspace(0, 2 * math.pi, 24)]
    cv.poly(name, pad)
    for tx, ty in ((-1.75, -0.7), (-0.6, -1.55), (0.6, -1.55), (1.75, -0.7)):
        x, y = T(tx, ty); cv.ellipse(name, x, y, 0.55 * s, 0.75 * s)


def antler(cv, name, base, sx, s, w=1.3):
    """one antler: main beam out and up with four tines (sx = +1 right, -1 left)"""
    bx, by = base
    beam = [(bx, by), (bx + sx * 2 * s, by - 3 * s), (bx + sx * 5 * s, by - 5 * s), (bx + sx * 7.5 * s, by - 8.5 * s),
            (bx + sx * 8.6 * s, by - 12.5 * s), (bx + sx * 8.0 * s, by - 16.5 * s)]
    cv.taper(name, beam, w * s, w * 0.45 * s)
    for (i, dx, dy, l) in ((1, 1.2, -1.6, 0.9), (2, 0.2, -2.6, 1.0), (3, 1.6, -2.4, 0.85), (4, 0.6, -2.4, 0.7)):
        x, y = beam[i]
        cv.taper(name, [(x, y), (x + sx * dx * s * l * 0.6, y + dy * s * l * 0.6), (x + sx * dx * s * l, y + dy * s * l * 1.15)],
                 w * 0.75 * s, w * 0.3 * s)
    cv.taper(name, [beam[1], (beam[1][0] - sx * 0.6 * s, beam[1][1] - 2.2 * s), (beam[1][0] - sx * 0.3 * s, beam[1][1] - 3.6 * s)], w * 0.7 * s, w * 0.3 * s)


def stag_head(cv, rname, gname, cx, cy, s):
    """a stag's head from the front with antlers; cy = the muzzle's bottom"""
    face = [(cx + x * s, cy - y * s) for x, y in [(-1.2, 0), (1.2, 0), (2.0, 2.5), (2.8, 6.5), (3.6, 9.5), (3.3, 11.5), (2.0, 12.6),
                                                     (0, 13.0), (-2.0, 12.6), (-3.3, 11.5), (-3.6, 9.5), (-2.8, 6.5), (-2.0, 2.5)]]
    cv.poly(rname, face)
    for sx in (-1, 1):
        ear = [(cx + sx * x * s, cy - y * s) for x, y in [(3.0, 10.6), (6.8, 12.4), (8.4, 12.2), (6.6, 10.4), (3.4, 9.4)]]
        cv.poly(rname, ear)
        antler(cv, rname, (cx + sx * 1.6 * s, cy - 12.4 * s), sx, s)
        cv.ellipse(gname, cx + sx * 2.0 * s, cy - 8.6 * s, 0.75 * s, 0.4 * s)       # eye
    cv.line(gname, [(cx, cy - 11.5 * s), (cx, cy - 5.0 * s)], 0.35 * s)
    cv.ellipse(gname, cx - 0.6 * s, cy - 1.0 * s, 0.45 * s, 0.35 * s); cv.ellipse(gname, cx + 0.6 * s, cy - 1.0 * s, 0.45 * s, 0.35 * s)


def cat_face(cv, rname, gname, cx, cy, s):
    """a sabre cat's face from the front, fangs hanging below; cy = the face's centre"""
    cv.ellipse(rname, cx, cy, 8.0 * s, 6.6 * s)
    for sx in (-1, 1):
        cv.poly(rname, [(cx + sx * 3.4 * s, cy - 5.0 * s), (cx + sx * 6.8 * s, cy - 9.4 * s), (cx + sx * 7.8 * s, cy - 3.6 * s)])
        cv.ellipse(rname, cx + sx * 6.6 * s, cy + 2.8 * s, 3.4 * s, 3.2 * s)                       # cheek ruff
        eye = [(cx + sx * x * s, cy - y * s) for x, y in [(1.6, 1.4), (3.2, 2.4), (5.0, 2.0), (3.4, 0.9)]]
        cv.poly(gname, eye)
        cv.taper(rname, [(cx + sx * 1.5 * s, cy + 3.6 * s), (cx + sx * 1.7 * s, cy + 7.0 * s), (cx + sx * 1.3 * s, cy + 10.5 * s),
                         (cx + sx * 0.7 * s, cy + 13.0 * s)], 1.4 * s, 0.15 * s)                   # the sabre fang
        for k in range(3):
            cv.line(gname, [(cx + sx * (0.8 + k * 0.9) * s, cy - (6.4 - k * 0.2) * s), (cx + sx * (1.1 + k * 1.1) * s, cy - (3.6 + k * 0.3) * s)], 0.35 * s)
        for k in range(3):
            cv.line(gname, [(cx + sx * 2.6 * s, cy + (3.0 + k * 0.7) * s), (cx + sx * 6.0 * s, cy + (2.4 + k * 1.1) * s)], 0.2 * s)
    cv.poly(gname, [(cx - 1.1 * s, cy + 1.2 * s), (cx + 1.1 * s, cy + 1.2 * s), (cx, cy + 2.4 * s)])
    cv.ellipse(rname, cx - 1.2 * s, cy + 3.4 * s, 1.5 * s, 1.1 * s); cv.ellipse(rname, cx + 1.2 * s, cy + 3.4 * s, 1.5 * s, 1.1 * s)


def bow_arrows(cv, rname, gname, cx, cy, s):
    """a strung bow, an arrow nocked and pointing up, two arrows crossed behind it; (cx, cy) the bow's centre"""
    for sx in (-1, 1):
        a = (cx - 7.5 * s * sx, cy + 11 * s); b = (cx + 7.5 * s * sx, cy - 11 * s)
        cv.line(rname, [a, b], 0.7 * s)
        hx, hy = b; d = np.array([b[0] - a[0], b[1] - a[1]]); d /= np.linalg.norm(d); n = np.array([-d[1], d[0]])
        tip = np.array(b) + d * 2.4 * s
        cv.poly(rname, [tuple(tip), tuple(np.array(b) + n * 1.1 * s), tuple(np.array(b) - n * 1.1 * s)])
        for f in (0.0, 1.2):
            q = np.array(a) + d * f * s
            cv.poly(rname, [tuple(q), tuple(q - n * 1.1 * s - d * 1.0 * s), tuple(q - n * 1.1 * s + d * 1.4 * s), tuple(q + d * 1.6 * s)])
            cv.poly(rname, [tuple(q), tuple(q + n * 1.1 * s - d * 1.0 * s), tuple(q + n * 1.1 * s + d * 1.4 * s), tuple(q + d * 1.6 * s)])
    arc = [(cx - 6.0 * s * math.sin(t) * 0 + (-3.0 - 5.0 * math.cos(t)) * s, cy + 13.0 * s * math.sin(t)) for t in np.linspace(-1.35, 1.35, 30)]
    cv.taper(rname, arc[:15], 0.9 * s, 1.7 * s); cv.taper(rname, arc[14:], 1.7 * s, 0.9 * s)
    cv.line(rname, [arc[0], (cx + 1.0 * s, cy), arc[-1]], 0.25 * s)
    cv.line(rname, [(cx + 1.0 * s, cy + 1.5 * s), (cx + 1.0 * s, cy - 14.5 * s)], 0.6 * s)
    cv.poly(rname, [(cx + 1.0 * s, cy - 17.5 * s), (cx - 0.2 * s, cy - 14.3 * s), (cx + 2.2 * s, cy - 14.3 * s)])


def hunters_mark(cv, rname, gname, cx, cy, s):
    """the stump's emblem: a double ring, crossed arrows and a wolf's paw"""
    for r0, r1 in ((9.6, 8.6), (7.6, 7.0)):
        cv.ellipse(rname, cx, cy, r0 * s, r0 * s); cv.ellipse(rname, cx, cy, r1 * s, r1 * s, fill=0)
    for sx in (-1, 1):
        a = (cx - 6.2 * s * sx, cy + 6.2 * s); b = (cx + 6.2 * s * sx, cy - 6.2 * s)
        cv.line(rname, [a, b], 0.6 * s)
        d = np.array([b[0] - a[0], b[1] - a[1]]); d /= np.linalg.norm(d); n = np.array([-d[1], d[0]])
        cv.poly(rname, [tuple(np.array(b) + d * 2.2 * s), tuple(np.array(b) + n * s), tuple(np.array(b) - n * s)])
    paw(cv, rname, cx, cy - 0.6 * s, s * 1.15)
    for k in range(24):
        t = 2 * math.pi * k / 24
        cv.line(gname, [(cx + 8.1 * s * math.cos(t), cy + 8.1 * s * math.sin(t)), (cx + 8.1 * s * math.cos(t + 0.13), cy + 8.1 * s * math.sin(t + 0.13))], 0.3 * s)


def claw_marks(cv, gname, cx, cy, s):
    for k in range(3):
        x0 = cx + (k - 1) * 3.0 * s
        cv.taper(gname, [(x0 - 3.5 * s, cy - 9 * s), (x0 - 0.5 * s, cy - 1 * s), (x0 + 2.5 * s, cy + 9 * s)], 0.25 * s, 1.5 * s)


def big_paw(cv, rname, gname, cx, cy, s):
    paw(cv, rname, cx, cy, s * 2.4)
    for tx, ty in ((-1.75, -0.7), (-0.6, -1.55), (0.6, -1.55), (1.75, -0.7)):
        x, y = cx + tx * s * 2.4, cy + ty * s * 2.4
        ang = math.atan2(ty - 0.6, tx); d = np.array([math.cos(ang), math.sin(ang)])
        base = np.array([x, y]) + d * 0.9 * s * 2.4; tip = base + d * 2.6 * s
        n = np.array([-d[1], d[0]])
        cv.poly(rname, [tuple(base + n * 0.55 * s), tuple(tip), tuple(base - n * 0.55 * s)])


# ---------------- section composition ----------------
SECTIONS = ['Stump', 'Orphans', 'Beast', 'WhiteStag', 'SabreCat', 'Apprentice']
TITLE = {'Stump': 'HEARTHWARD', 'Orphans': 'ORPHANS', 'Beast': 'THE BEAST', 'WhiteStag': 'WHITE STAG', 'SabreCat': 'SABRE PAIR',
         'Apprentice': 'APPRENTICE'}


def section(key, hu, seed):
    """the height field, albedo (0..255), specular (0..1) and paint masks of one section hu units tall (top collar included)"""
    rng = np.random.default_rng(seed)
    h = int(round(hu * PX))
    U = (np.arange(W) + 0.5) / W; th = 2 * math.pi * (U - 0.5)                 # angle, 0 at the front
    zt = (np.arange(h) + 0.5) / PX                                                # units below the top
    TH, ZT = np.meshgrid(th, zt)
    X = (U - 0.5) * CIRC                                                          # arc units from the front
    XX, _ = np.meshgrid(X, zt)
    H = np.zeros((h, W), np.float32)
    paint = np.zeros((h, W), np.float32); soot = np.zeros((h, W), np.float32); light = np.zeros((h, W), np.float32)

    # adze-dressed surface: long shallow gouges running with the grain, each column its own length and phase
    ncol = 44
    cu = TH / (2 * math.pi) * ncol + 0.5 * noise_wrap(h, W, 30, 80, rng, 2)
    ci = np.floor(cu) % ncol; fx = cu - np.floor(cu)
    ph = (ci * 0.6180339 % 1.0)[...] * 9.0; ln = 6.0 + 5.0 * ((ci * 0.37) % 1.0)
    fz = ((ZT + ph) % ln) / ln
    scal = -0.10 * np.sin(math.pi * fx) ** 0.7 * np.sin(math.pi * fz) ** 0.5 * (0.7 + 0.3 * noise_wrap(h, W, 20, 40, rng, 2))
    H += scal

    body_top = COLLAR_H + 1.0
    body_bot = hu - 1.6
    # --- the back: fish-scale feathers, rows of 4.2 x 3.4 scales
    sw, sh = 5.6, 4.6
    back = smooth(1.75, 2.05, np.abs(TH)) * smooth(body_top, body_top + 1.2, ZT) * (1 - smooth(body_bot - 1.2, body_bot, ZT))
    rowi = np.floor((ZT - body_top) / sh); xo = XX + (rowi % 2) * sw / 2
    lx = (xo % sw) / sw * 2 - 1; ly = ((ZT - body_top) % sh) / sh
    dd = np.sqrt(lx ** 2 + (1 - ly) ** 2 * 0.9)                                   # round end down
    sc = np.where(dd < 1.0, 1.1 * np.sqrt(np.clip(1 - dd ** 2, 0, 1)) * (0.4 + 0.6 * ly), 0.0)
    H += back * (sc - 1.1)
    soot += back * 0.18

    # --- the front panel: a recessed oval-ended panel with a beaded border (the trophy hangs here)
    fw = 15.5
    inpanel = (np.abs(XX) < fw) & (ZT > body_top) & (ZT < body_bot)
    edge = np.minimum.reduce([fw - np.abs(XX), ZT - body_top, body_bot - ZT])
    pm = smooth(0.0, 0.9, edge) * inpanel
    H += -0.9 * pm
    bead_d = np.abs(edge - 0.55)
    bead_on = (edge > -0.2) & (edge < 1.3) & inpanel
    phase = (np.where(np.abs(np.abs(XX) - fw) < 1.3, ZT, XX) % 1.3) / 1.3
    bead = np.clip(1 - (bead_d / 0.55) ** 2, 0, 1) ** 0.5 * (0.75 + 0.25 * np.cos(2 * math.pi * phase)) * bead_on
    H += 0.55 * bead
    paint += pm * (1 - bead_on) * 0.3

    # --- the side panels: sunken background with raised figures (the same carving mirrored on both sides)
    sx0, sx1 = fw + 2.2, fw + 2.2 + 26.0          # arc units from the front
    cw, chh = sx1 - sx0, body_bot - body_top
    cv = Canvas(cw, chh)
    figure_engrave(key, cv, cw, chh)
    fig = cv.get('r'); eng = cv.get('g'); runes_m = cv.get('runes')
    hf = relief(fig, 2.0, 1.1) + groove(eng, 0.7, 0.5) * (fig > 0.3) + groove(eng, 0.9, 0.5) * (fig <= 0.3)
    # the cartouche: a rounded rectangle sunk 2.0, figures rise back to the surface
    cmask = Canvas(cw, chh); cmask.poly('m', [(-cw / 2 + 0.6, 0.6), (cw / 2 - 0.6, 0.6), (cw / 2 - 0.6, chh - 0.6), (-cw / 2 + 0.6, chh - 0.6)])
    cm = cmask.get('m'); cd = dist_in(cm); sunk = np.clip(cd / 0.9, 0, 1)
    rim = np.clip(1 - np.abs(cd - 0.0) / 0.6, 0, 1) * (cm < 0.5)
    side = -2.0 * sunk + hf * (sunk > 0) + groove(runes_m, 0.6, 0.45)
    yy0 = int(round(body_top * PX)); hh, ww = side.shape
    for sgn in (1, -1):
        piece = side if sgn > 0 else side[:, ::-1]
        x0 = int(round((sgn * (sx0 + cw / 2) - cw / 2) * PX + W / 2))
        cols = (np.arange(ww) + x0) % W
        H[yy0:yy0 + hh, cols] += piece
        soot[yy0:yy0 + hh, cols] += (sunk * (1 - np.clip(hf / 1.0, 0, 1)) * 0.5) if sgn > 0 else (sunk * (1 - np.clip(hf / 1.0, 0, 1)) * 0.5)[:, ::-1]
        light[yy0:yy0 + hh, cols] += (np.clip(hf / 2.0, 0, 1)) if sgn > 0 else np.clip(hf / 2.0, 0, 1)[:, ::-1]

    # --- the collar at the top: a raised band with a two-strand braid, rope rims, faded red in the grooves
    cz = ZT < COLLAR_H
    band = smooth(COLLAR_H, COLLAR_H - 0.6, ZT) * smooth(0.0, 0.55, ZT)
    H += COLLAR_W * band
    zc = (ZT - COLLAR_H / 2) / (COLLAR_H / 2)                                     # -1..1 down the collar
    n_rep = 26
    ph = TH / (2 * math.pi) * n_rep * 2 * math.pi
    s1 = 0.52 * np.sin(ph); s2 = -s1
    wst = 0.30
    d1 = np.abs(zc - s1); d2 = np.abs(zc - s2)
    top1 = np.cos(ph) > 0                                                         # which strand passes over at each crossing
    st1 = np.clip(1 - (d1 / wst) ** 2, 0, 1) ** 0.5; st2 = np.clip(1 - (d2 / wst) ** 2, 0, 1) ** 0.5
    near = np.exp(-(s1 ** 2) / 0.04)
    st1 = st1 * np.where(top1, 1.0, 1 - 0.55 * near); st2 = st2 * np.where(top1, 1 - 0.55 * near, 1.0)
    braid = np.maximum(st1, st2)
    rimz = np.minimum(np.abs(zc - 0.86), np.abs(zc + 0.86))
    rope = np.clip(1 - (rimz / 0.13) ** 2, 0, 1) ** 0.5 * (0.7 + 0.3 * np.sin((XX * 2.2 + ZT * 3.0)))
    collar = (-0.85 + 0.85 * braid + 0.6 * rope * (rimz < 0.13)) * (np.abs(zc) < 0.98) * band
    H += collar
    paint += ((braid < 0.05) & (rimz > 0.15) & (np.abs(zc) < 0.75)).astype(np.float32) * band * 0.9

    # --- the stump: roots flaring into the footing and a runic band
    if key == 'Stump':
        zb = hu - ZT                                                              # units above the stump's foot
        roots = 0.55 + 0.45 * np.cos(7 * TH + 0.6 * np.sin(3 * TH))
        H += 5.5 * np.exp(-zb / 7.0) * roots ** 1.5
    # tie the bottom edge back to the bare radius (the tier below's collar meets it)
    H *= smooth(0.0, 0.5, hu - ZT) if key != 'Stump' else 1.0
    H *= smooth(0.0, 0.25, ZT)

    # fine detail kept for the normal map: grain, checks
    gr = noise_wrap(h, W, 200, 6, rng, 4) * 0.08 + noise_wrap(h, W, 40, 2.5, rng, 2) * 0.03
    checks = np.zeros((h, W), np.float32)
    for _ in range(9):
        x = rng.uniform(0, CIRC); z0 = rng.uniform(COLLAR_H + 1, hu - 10); L = rng.uniform(5, 22)
        xs = x + np.cumsum(rng.normal(0, 0.12, 60)); zs = np.linspace(z0, min(hu - 1, z0 + L), 60)
        img = np.zeros((h, W), np.uint8)
        P = np.stack([((xs % CIRC) / CIRC * W), zs * PX], 1).astype(np.int32)
        cv2.polylines(img, [P], False, 255, 2, lineType=cv2.LINE_AA)
        checks += img.astype(np.float32) / 255
    checks = np.clip(checks, 0, 1) * (1 - band)
    detail = gr - 0.45 * checks

    # albedo
    n1 = noise_wrap(h, W, 300, 9, rng, 5); n2 = noise_wrap(h, W, 60, 120, rng, 3)
    streak = np.sin((n1 * 7 + n2 * 2) * math.pi)
    alb = WOOD[None, None] * (1 + 0.10 * n2[..., None] + 0.07 * streak[..., None])
    weather = smooth(-0.2, 1.0, noise_wrap(h, W, 25, 40, rng, 4))[..., None]
    alb = alb * (1 - 0.22 * weather) + np.array([128, 122, 114], np.float32) * 0.22 * weather
    cav = np.clip(blur_wrap(H, 6) - H, 0, 3)
    edge_wear = np.clip(H - blur_wrap(H, 3), 0, 2)
    alb = alb * (1 - np.clip(0.28 * cav, 0, 0.55))[..., None] * (1 + 0.18 * np.clip(edge_wear, 0, 1))[..., None]
    alb = alb * (1 - 0.65 * np.clip(soot, 0, 1)[..., None]) + SOOT * 0.65 * np.clip(soot, 0, 1)[..., None] * 0.6
    pm_ = np.clip(paint, 0, 1)[..., None] * (0.55 + 0.45 * smooth(-0.6, 0.8, noise_wrap(h, W, 12, 18, rng, 3)))[..., None]
    alb = alb * (1 - 0.75 * pm_) + OCHRE * 0.75 * pm_
    alb = alb * (1 + 0.12 * np.clip(light, 0, 1))[..., None]
    alb = alb * (1 - 0.5 * checks[..., None])
    spec = 0.12 + 0.06 * np.clip(light, 0, 1) + 0.05 * paint
    return dict(H=H.astype(np.float32), detail=detail.astype(np.float32), alb=np.clip(alb, 0, 255), spec=spec.astype(np.float32), hu=hu)


def figure_engrave(key, cv, cw, chh):
    """the side carving of one section, drawn on a cw x chh canvas (units): layers r (raised), g (engraved), runes"""
    cx = 0.0
    if key == 'Stump':
        runes(cv, 'runes', 'HUNTERS', -cw / 2 + 4.0, 3.0, 4.2, 1.4, vertical=True)
        runes(cv, 'runes', 'LEDGER', cw / 2 - 4.0, 6.0, 4.2, 1.4, vertical=True)
        hunters_mark(cv, 'r', 'g', cx, chh * 0.42, 1.0)
    elif key == 'Orphans':
        wolf_howl(cv, 'r', cx - 1.6, chh - 9.5, 1.05)
        cv.ellipse('r', cx + 7.0, 5.0, 3.4, 3.4); cv.ellipse('r', cx + 8.4, 4.3, 3.0, 3.0, fill=0)     # crescent moon
        for k, (px, py) in enumerate(((-8.5, chh - 5.0), (-3.5, chh - 3.0), (1.5, chh - 5.2), (6.5, chh - 3.2))):
            paw(cv, 'r', px, py, 0.62 if k % 2 else 0.55, rot=0.25)
    elif key == 'Beast':
        big_paw(cv, 'r', 'g', cx, chh * 0.56, 1.0)
        claw_marks(cv, 'g', cx, chh * 0.5, 1.0)
        for k in range(7):
            x = -cw / 2 + 2.0 + k * (cw - 4.0) / 6
            cv.poly('r', [(x - 1.4, 1.2), (x + 1.4, 1.2), (x, 4.6)])
            cv.poly('r', [(x - 1.4, chh - 1.2), (x + 1.4, chh - 1.2), (x, chh - 4.6)])
    elif key == 'WhiteStag':
        stag_head(cv, 'r', 'g', cx, chh - 5.0, 1.32)
    elif key == 'SabreCat':
        cat_face(cv, 'r', 'g', cx, chh * 0.38, 1.25)
    elif key == 'Apprentice':
        bow_arrows(cv, 'r', 'g', cx + 1.5, chh * 0.52, 1.3)


def to_normal(detail):
    """vanilla convention (rack_textures.shade): n = (-dD/du, -dD/dv, 1), v down"""
    dy, dx = np.gradient(detail * PX)
    n = np.dstack([-dx, -dy, np.ones_like(detail)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    return (n * 0.5 + 0.5) * 255

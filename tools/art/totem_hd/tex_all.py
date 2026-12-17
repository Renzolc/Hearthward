# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Hunter's Totem HD textures: TotemPole (4096), TotemTrophies (4096), TotemStone (2048); diffuse + normal (specular in the
normal map's alpha). Writes DDS under <out>/textures/Renzo/Hearthward/Totem and decoded PNGs for the previews under <png>.
Also saves the pole sections' height fields (work/pole_H.npz) so the mesh is displaced by exactly what the normal map carries."""
import os, sys, math
import numpy as np, cv2
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import lib_hd as L
import totem_cfg as C
import pole_art as A

rng = np.random.default_rng(5307)


def nz(h, w, sy, sx, o=4, wrap=False):
    return A.noise_wrap(h, w, sy, sx, rng, o, wrap=wrap)


def normals(H, ppu):
    dy, dx = np.gradient(H.astype(np.float32) * ppu)
    n = np.dstack([-dx, -dy, np.ones_like(H)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    return (n * 0.5 + 0.5) * 255


def streaks(h, w, length, angle_deg=90, dens=1.0, seed_scale=1.0):
    """hair / grain strands: noise smeared along a direction"""
    n = rng.normal(0, 1, (h, w)).astype(np.float32)
    n = cv2.GaussianBlur(n, (0, 0), 0.7 * seed_scale)
    k = np.zeros((length * 2 + 1, length * 2 + 1), np.float32)
    a = math.radians(angle_deg)
    for t in np.linspace(-length, length, length * 4):
        x = int(round(length + t * math.cos(a))); y = int(round(length + t * math.sin(a))); k[y, x] = 1
    k /= k.sum()
    s = cv2.filter2D(n, -1, k, borderType=cv2.BORDER_WRAP)
    return s / (s.std() + 1e-6)


# ======================= trophies =======================
def fur(h, w, base, dark, light, flow=90):
    s1 = streaks(h, w, 14, flow); s2 = streaks(h, w, 6, flow + 8); s3 = streaks(h, w, 22, flow - 6)
    hgt = 0.5 * s1 + 0.3 * s2 + 0.2 * s3
    clump = nz(h, w, 18, 18, 3)
    t = np.clip(0.5 + 0.28 * hgt + 0.2 * clump, 0, 1)[..., None]
    col = np.array(dark, np.float32) * (1 - t) + np.array(light, np.float32) * t
    col = col * (0.85 + 0.3 * np.clip(nz(h, w, 120, 120, 3)[..., None] * 0.5 + 0.5, 0, 1))
    col = col * 0.5 + np.array(base, np.float32) * 0.5 * (col / max(1, np.mean(col)) * np.mean(base) / max(1, np.mean(base)))
    return col, hgt * 0.06 + clump * 0.12


def pelt_shape():
    half = [(0, 0.8), (1.6, 0.1), (2.6, 1.8), (3.4, 3.4), (6.5, 3.6), (10.5, 1.4), (12.3, 2.3), (11.6, 4.6), (8.6, 6.8), (9.2, 10.0),
            (9.7, 16.0), (9.0, 22.0), (10.4, 26.0), (12.2, 30.4), (10.8, 31.7), (8.0, 28.8), (5.8, 28.4), (2.2, 29.6), (1.4, 33.6), (0, 34.0)]
    full = half + [(-x, y) for x, y in half[::-1][1:-1]]
    return full


def pelt_region(w, h):
    ppu_x = w / C.PELT_W; ppu_y = h / C.PELT_H
    col, hgt = fur(h, w, (118, 114, 108), (52, 50, 48), (190, 186, 178), flow=90)
    X = (np.arange(w) + 0.5) / ppu_x - C.PELT_W / 2; Y = (np.arange(h) + 0.5) / ppu_y
    XX, YY = np.meshgrid(X, Y)
    stripe = np.exp(-(XX / 2.6) ** 2) * A.smooth(4, 8, YY) * (1 - A.smooth(27, 31, YY))
    col = col * (1 - 0.45 * stripe[..., None])
    edge_l = A.smooth(5.0, 9.5, np.abs(XX))
    col = col * (1 - 0.25 * edge_l[..., None]) + np.array([200, 192, 178], np.float32) * 0.25 * edge_l[..., None]
    im = Image.new('L', (w * 2, h * 2), 0); d = ImageDraw.Draw(im)
    d.polygon([((x + C.PELT_W / 2) * ppu_x * 2, y * ppu_y * 2) for x, y in pelt_shape()], fill=255)
    m = np.asarray(im.resize((w, h), Image.LANCZOS), np.float32) / 255
    dist = cv2.distanceTransform((m > 0.5).astype(np.uint8), cv2.DIST_L2, 5)
    ragged = dist + 6.0 * streaks(h, w, 10, 90) + 4.0 * nz(h, w, 30, 30, 3)
    alpha = np.clip((ragged - 2.0) / 3.0, 0, 1) * (m > 0.02)
    hgt = hgt + 0.15 * np.clip(dist / 40, 0, 1)
    spec = np.full((h, w), 0.06, np.float32)
    return col, hgt, spec, alpha, (ppu_x + ppu_y) / 2


def leather(h, w):
    n = nz(h, w, 40, 40, 5); p = rng.random((h, w)).astype(np.float32)
    cr = np.abs(nz(h, w, 25, 90, 3)); creases = np.clip(1 - cr * 6, 0, 1)
    hgt = 0.05 * n - 0.06 * (p > 0.985) - 0.12 * creases
    col = np.array([98, 64, 42], np.float32) * (1 + 0.16 * n[..., None]) * (1 - 0.35 * creases[..., None])
    return col, hgt, np.full((h, w), 0.22, np.float32) + 0.1 * n


def iron(h, w):
    n = nz(h, w, 30, 30, 5); pits = (rng.random((h, w)) > 0.992).astype(np.float32)
    pits = cv2.GaussianBlur(pits, (0, 0), 1.2) * 8
    rust = A.smooth(0.25, 0.75, nz(h, w, 60, 60, 4))
    hgt = 0.04 * n - 0.15 * pits + 0.05 * rust
    col = np.array([66, 66, 68], np.float32) * (1 + 0.14 * n[..., None])
    col = col * (1 - 0.6 * rust[..., None]) + np.array([112, 66, 40], np.float32) * 0.6 * rust[..., None]
    spec = 0.55 - 0.4 * rust
    return col, hgt, spec


def bone(h, w, base=(206, 196, 172)):
    n = nz(h, w, 50, 50, 5); fine = nz(h, w, 4, 4, 2); pores = cv2.GaussianBlur((rng.random((h, w)) > 0.993).astype(np.float32), (0, 0), 0.8) * 6
    cracks = np.zeros((h, w), np.float32)
    for _ in range(int(h * w / 60000)):
        p = np.array([rng.uniform(0, w), rng.uniform(0, h)]); a = rng.uniform(0, 2 * math.pi); pts = [p.copy()]
        for _ in range(30):
            a += rng.normal(0, 0.35); p = p + 6 * np.array([math.cos(a), math.sin(a)]); pts.append(p.copy())
        img = np.zeros((h, w), np.uint8); cv2.polylines(img, [np.array(pts, np.int32)], False, 255, 1, cv2.LINE_AA); cracks += img / 255.0
    stain = A.smooth(0.0, 0.9, nz(h, w, 80, 80, 4))
    hgt = 0.03 * n + 0.01 * fine - 0.08 * pores - 0.1 * cracks
    col = np.array(base, np.float32) * (1 + 0.06 * n[..., None] + 0.03 * fine[..., None])
    col = col * (1 - 0.22 * stain[..., None]) + np.array([150, 120, 80], np.float32) * 0.22 * stain[..., None]
    col = col * (1 - 0.5 * np.clip(cracks + pores * 0.3, 0, 1)[..., None])
    return col, hgt, 0.22 + 0.08 * n


def antler_strip(h, w):
    """u along the antler (0 base .. 1 tip), v round it: ridges along its length, pale polished tips"""
    ridges = streaks(h, w, 40, 0) * 0.5 + streaks(h, w, 12, 0) * 0.3
    knob = (rng.random((h, w)) > 0.996).astype(np.float32); knob = cv2.GaussianBlur(knob, (0, 0), 2.0) * 20
    U = np.linspace(0, 1, w)[None, :] * np.ones((h, 1))
    base_k = 1 - A.smooth(0.0, 0.35, U)
    hgt = 0.06 * ridges * (0.4 + 0.6 * base_k) + 0.12 * knob * base_k
    col = np.array([118, 88, 58], np.float32)[None, None] * (1 + 0.15 * ridges[..., None])
    tip = A.smooth(0.55, 0.95, U)[..., None]
    col = col * (1 - tip) + np.array([226, 214, 190], np.float32) * tip
    return col, hgt, 0.18 + 0.25 * tip[..., 0]


def wood(h, w, base=(126, 96, 70), along='v', ppu=40):
    if along == 'v':
        s = streaks(h, w, 30, 90) * 0.6 + streaks(h, w, 8, 90) * 0.4
    else:
        s = streaks(h, w, 30, 0) * 0.6 + streaks(h, w, 8, 0) * 0.4
    n = nz(h, w, 90, 90, 3)
    col = np.array(base, np.float32) * (1 + 0.09 * s[..., None] + 0.1 * n[..., None])
    return col, 0.035 * s, np.full((h, w), 0.12, np.float32)


def planks_disc(size, ppu, n_planks=5, paint='round'):
    col, hgt, spec = wood(size, size, (120, 92, 66))
    X = (np.arange(size) + 0.5) / ppu; Y = X.copy(); XX, YY = np.meshgrid(X, Y)
    pw = size / ppu / n_planks
    seam = np.abs(((XX + 0.37) % pw) - pw / 2) > pw / 2 - 0.12
    hgt = hgt - 0.25 * seam
    col = col * (1 - 0.45 * seam[..., None])
    for i in range(n_planks):
        m = ((XX // pw) == i)[..., None]
        col = col * np.where(m, 0.9 + 0.2 * rng.random(), 1.0)
    cx = cy = size / ppu / 2
    rr = np.hypot(XX - cx, YY - cy); ang = np.arctan2(YY - cy, XX - cx)
    chip = A.smooth(-0.75, -0.5, nz(size, size, 30, 30, 4))
    if paint == 'round':
        quarter = (np.floor((ang + math.pi) / (math.pi / 4)) % 2) == 0
        pc = np.where(quarter[..., None], np.array([132, 38, 30], np.float32), np.array([206, 190, 150], np.float32))
        pm = (rr < C.SHIELD_R - 1.4) & (rr > 6.2)
        ring = (np.abs(rr - 5.6) < 0.35)
        pm = (pm * chip)[..., None]
        col = col * (1 - 0.85 * pm) + pc * 0.85 * pm
        col = col * (1 - 0.8 * ring[..., None]) + np.array([30, 26, 24], np.float32) * 0.8 * ring[..., None]
        hgt = hgt + 0.05 * pm[..., 0]
    return col, hgt, spec + 0.08 * chip, ppu


def heater_face(w, h, ppu):
    col, hgt, spec = wood(h, w, (118, 90, 64))
    X = (np.arange(w) + 0.5) / ppu - C.HEATER_W / 2; Y = (np.arange(h) + 0.5) / ppu
    XX, YY = np.meshgrid(X, Y)
    pw = C.HEATER_W / 4
    seam = np.abs(((XX + 50) % pw) - pw / 2) > pw / 2 - 0.12
    hgt = hgt - 0.22 * seam; col = col * (1 - 0.4 * seam[..., None])
    chip = A.smooth(-1.0, -0.8, nz(h, w, 40, 40, 3))
    upper = (YY - 2.0) < -(XX) * 1.0 + 10.0
    band = np.abs((YY - 2.0) + XX - 10.0) < 2.6
    green = np.array([44, 74, 52], np.float32); cream = np.array([210, 196, 160], np.float32); red = np.array([136, 36, 28], np.float32)
    pc = np.where(band[..., None], red, np.where(upper[..., None], green, cream))
    # a cream wolf's paw in the green field
    im = Image.new('L', (w, h), 0); d = ImageDraw.Draw(im)
    P = lambda x, y: ((x + C.HEATER_W / 2) * ppu, y * ppu)
    cxp, cyp, s = -6.0, 9.5, 1.5
    pad = [P(cxp + math.cos(a) * 1.5 * s, cyp + (0.9 + math.sin(a) * (1.25 if math.sin(a) > 0 else 1.0)) * s) for a in np.linspace(0, 2 * math.pi, 30)]
    d.polygon(pad, fill=255)
    for tx, ty in ((-1.75, -0.7), (-0.6, -1.55), (0.6, -1.55), (1.75, -0.7)):
        x, y = P(cxp + tx * s, cyp + ty * s); d.ellipse([x - 0.55 * s * ppu, y - 0.75 * s * ppu, x + 0.55 * s * ppu, y + 0.75 * s * ppu], fill=255)
    pawm = np.asarray(im, np.float32)[..., None] / 255
    pc = pc * (1 - pawm) + cream * pawm
    pm = chip[..., None]
    col = col * (1 - 0.85 * pm) + pc * 0.85 * pm
    return col, hgt + 0.05 * chip, spec + 0.06 * chip


def tablet(w, h, i):
    col, hgt, spec = wood(h, w, (116, 88, 62))
    im = Image.new('L', (w, h), 0); d = ImageDraw.Draw(im)
    g = A.GLYPHS[['F', 'TH', 'K', 'T', 'O', 'R'][i]]
    for st in g:
        d.line([(w * (0.25 + 0.5 * x), h * (0.18 + 0.64 * y)) for x, y in st], fill=255, width=int(w * 0.08), joint='curve')
    m = cv2.GaussianBlur(np.asarray(im, np.float32) / 255, (0, 0), 2.0)
    return col * (1 - 0.6 * m[..., None]), hgt - 0.6 * m, spec


def build_trophies():
    S = C.TROPHY_S
    col = np.zeros((S, S, 3), np.float32) + 128; hgt = np.zeros((S, S), np.float32); spec = np.zeros((S, S), np.float32)
    alpha = np.ones((S, S), np.float32); nrm = np.zeros((S, S, 3), np.float32); nrm[...] = (127.5, 127.5, 255)
    def put(name, c, hh, sp, ppu, al=None):
        x0, y0, x1, y1 = C.TROPHY_REG[name]
        col[y0:y1, x0:x1] = c; spec[y0:y1, x0:x1] = sp; nrm[y0:y1, x0:x1] = normals(hh, ppu)
        if al is not None: alpha[y0:y1, x0:x1] = al
    def wh(name):
        x0, y0, x1, y1 = C.TROPHY_REG[name]; return x1 - x0, y1 - y0
    w, h = wh('PELT'); c, hh, sp, al, ppu = pelt_region(w, h); put('PELT', c, hh, sp, ppu, al)
    w, h = wh('FURTILE'); c, hh = fur(h, w, (112, 104, 96), (48, 44, 40), (182, 172, 160)); put('FURTILE', c, hh, np.full((h, w), 0.06, np.float32), 60)
    w, h = wh('SMOOTH'); put('SMOOTH', np.full((h, w, 3), 200, np.float32) * (1 + 0.03 * nz(h, w, 40, 40, 3))[..., None], np.zeros((h, w)), np.full((h, w), 0.8, np.float32), 60)
    w, h = wh('LEATHER'); c, hh, sp = leather(h, w); put('LEATHER', c, hh, sp, 80)
    w, h = wh('IRON'); c, hh, sp = iron(h, w); put('IRON', c, hh, sp, 80)
    w, h = wh('BONE'); c, hh, sp = bone(h, w); put('BONE', c, hh, sp, 50)
    w, h = wh('ANTLER'); c, hh, sp = antler_strip(h, w); put('ANTLER', c, hh, sp, 40)
    w, h = wh('ROUNDSHIELD'); c, hh, sp, ppu = planks_disc(w, w / (2 * C.SHIELD_R)); put('ROUNDSHIELD', c, hh, sp, ppu)
    w, h = wh('HEATER'); ppu = w / C.HEATER_W; c, hh, sp = heater_face(w, h, ppu); put('HEATER', c, hh, sp, ppu)
    w, h = wh('WOODTILE'); c, hh, sp = wood(h, w); put('WOODTILE', c, hh, sp, 40)
    for i in range(6):
        w, h = wh('TABLET%d' % i); c, hh, sp = tablet(w, h, i); put('TABLET%d' % i, c, hh, sp, 25)
    return np.dstack([np.clip(col, 0, 255), alpha * 255]), np.dstack([nrm, np.clip(spec, 0, 1) * 255])


# ======================= stone =======================
def granite(h, w, sx=1.0, sy=1.0, lichen=True):
    """sx, sy: how far the region is stretched when mapped (pre-compensates so it looks even on the stone)"""
    n = nz(h, w, 70 * sy, 70 * sx, 5); f = nz(h, w, 5 * sy, 5 * sx, 2)
    spk = rng.random((h, w)).astype(np.float32)
    col = np.array([112, 110, 105], np.float32) * (1 + 0.10 * n[..., None] + 0.05 * f[..., None])
    col = np.where((spk > 0.93)[..., None], col * 0.65, col); col = np.where((spk < 0.04)[..., None], col * 1.25, col)
    hgt = 0.12 * n + 0.04 * f
    if lichen:
        lc = A.smooth(0.55, 0.8, nz(h, w, 40 * sy, 40 * sx, 4))[..., None]
        col = col * (1 - 0.35 * lc) + np.array([150, 148, 112], np.float32) * 0.35 * lc
    return col, hgt, np.full((h, w), 0.15, np.float32) + 0.05 * f


def build_stone():
    S = C.STONE_S
    col = np.zeros((S, S, 3), np.float32) + 120; nrm = np.zeros((S, S, 3), np.float32); nrm[...] = (127.5, 127.5, 255); spec = np.zeros((S, S), np.float32)
    def put(name, c, hh, sp, ppu):
        x0, y0, x1, y1 = C.STONE_REG[name]
        col[y0:y1, x0:x1] = c; spec[y0:y1, x0:x1] = sp; nrm[y0:y1, x0:x1] = normals(hh, ppu)
    words = ['HUNT', 'PACK', 'BEAST', 'STAG', 'SABRE', 'KIN']
    for i in range(6):
        x0, y0, x1, y1 = C.STONE_REG['FACE%d' % i]; w, h = x1 - x0, y1 - y0
        ppu_x = w / 14.0; ppu_y = h / (C.STONE_H[i] + 6.0)
        c, hh, sp = granite(h, w, sx=1.0, sy=ppu_y / ppu_x)
        im = Image.new('L', (w, h), 0); d = ImageDraw.Draw(im)
        # a carved serpent band framing a column of runes
        top = 6.0 * ppu_y; bot = (C.STONE_H[i] - 4.0 + 6.0) * ppu_y
        bot = h - 6.0 * ppu_y - 2
        top = h - (C.STONE_H[i] - 3.0 + 6.0) * ppu_y
        for xx in (0.16 * w, 0.84 * w):
            pts = [(xx + 0.04 * w * math.sin(t * 0.025), top + t) for t in np.arange(0, bot - top, 3)]
            d.line(pts, fill=255, width=max(2, int(0.55 * ppu_x)))
        y = top + 3.0 * ppu_y
        gl_h = min(4.5 * ppu_y, (bot - top - 6 * ppu_y) / max(1, len(words[i])) * 0.8)
        for ch in words[i]:
            g = A.GLYPHS[A.LATIN[ch]]
            for st in g:
                d.line([(w * 0.5 + (x - 0.5) * gl_h * 0.6, y + yy * gl_h) for x, yy in st], fill=255, width=max(2, int(0.7 * ppu_x)), joint='curve')
            y += gl_h * 1.3
        m = cv2.GaussianBlur(np.asarray(im, np.float32) / 255, (0, 0), 1.5)
        c = c * (1 - 0.55 * m[..., None]) + np.array([60, 40, 34], np.float32) * 0.25 * m[..., None]
        put('FACE%d' % i, c, hh - 0.9 * m, sp, (ppu_x + ppu_y) / 2)
    x0, y0, x1, y1 = C.STONE_REG['SIDE']; w, h = x1 - x0, y1 - y0
    c, hh, sp = granite(h, w, sx=1.0, sy=(h / 56.0) / (w / 8.0)); put('SIDE', c, hh, sp, h / 56.0)
    x0, y0, x1, y1 = C.STONE_REG['TOP']; w, h = x1 - x0, y1 - y0
    c, hh, sp = granite(h, w); put('TOP', c, hh, sp, w / 14.0)
    # the footing: dressed blocks round the drum (u: half the circumference, v: its 8 units of height)
    x0, y0, x1, y1 = C.STONE_REG['FOOT']; w, h = x1 - x0, y1 - y0
    ppu_x = w / (math.pi * C.FOOT_R); ppu_y = h / C.FOOT_H
    c, hh, sp = granite(h, w, sx=1.0, sy=ppu_y / ppu_x, lichen=False)
    X = (np.arange(w) + 0.5) / ppu_x; Y = (np.arange(h) + 0.5) / ppu_y; XX, YY = np.meshgrid(X, Y)
    joint = (np.abs((XX % (math.pi * C.FOOT_R / 6)) - 1) < 0.18) | (np.abs(YY - 6.6) < 0.15)
    jm = cv2.GaussianBlur(joint.astype(np.float32), (0, 0), 1.0)
    put('FOOT', c * (1 - 0.5 * jm[..., None]), hh - 0.35 * jm, sp, ppu_x)
    x0, y0, x1, y1 = C.STONE_REG['FOOTTOP']; w, h = x1 - x0, y1 - y0
    c, hh, sp = granite(h, w, lichen=False)
    XX, YY = np.meshgrid(np.linspace(-1, 1, w), np.linspace(-1, 1, h)); ang = np.arctan2(YY, XX)
    joint = (np.abs(((ang + math.pi) % (math.pi / 6)) - 0.02) < 0.012)
    jm = cv2.GaussianBlur(joint.astype(np.float32), (0, 0), 1.0)
    put('FOOTTOP', c * (1 - 0.5 * jm[..., None]), hh - 0.35 * jm, sp, w / (2 * C.FOOT_R))
    return np.dstack([np.clip(col, 0, 255), np.full((S, S), 255.0)]), np.dstack([nrm, np.clip(spec, 0, 1) * 255])


# ======================= pole =======================
def build_pole():
    S = C.POLE_S
    col = np.zeros((S, S, 3), np.float32) + 100; nrm = np.zeros((S, S, 3), np.float32); nrm[...] = (127.5, 127.5, 255); spec = np.zeros((S, S), np.float32)
    Hs = {}
    for i, k in enumerate(C.SECTIONS):
        s = A.section(k, C.SEC_HU[k], 100 + i)
        Hs[k] = s['H']; Hs[k + '_detail'] = s['detail']
        x0, y0 = C.SEC_ORIGIN[k]; h = s['H'].shape[0]
        def wrap(a):
            return np.concatenate([a[:, -8:], a, a[:, :8]], 1)
        # the normal map carries the detail plus the part of H the mesh cannot follow (set later by the mesh build)
        col[y0:y0 + h, x0:x0 + 2048] = wrap(s['alb'])
        spec[y0:y0 + h, x0:x0 + 2048] = wrap(s['spec'])
        col[y0 - 8:y0, x0:x0 + 2048] = col[y0:y0 + 1, x0:x0 + 2048]; col[y0 + h:y0 + h + 8, x0:x0 + 2048] = col[y0 + h - 1:y0 + h, x0:x0 + 2048]
    # end grain disc (the crown cap's top), the cap's side band and the dragon's wood
    x0, y0, x1, y1 = C.POLE_REG['ENDGRAIN']; w, h = x1 - x0, y1 - y0
    XX, YY = np.meshgrid(np.linspace(-1, 1, w), np.linspace(-1, 1, h)); rr = np.hypot(XX, YY); ang = np.arctan2(YY, XX)
    rings = np.sin((rr * 34 + 0.6 * nz(h, w, 200, 200, 3)) * math.pi)
    cracks = np.exp(-((((ang + 0.3 * nz(h, w, 300, 300, 2)) % (math.pi / 3)) - 0.5) ** 2) / 0.0006) * A.smooth(0.15, 0.6, rr)
    knot = np.zeros((h, w), np.float32)
    ringb = (np.abs(rr - 0.9) < 0.04) | (np.abs(rr - 0.78) < 0.025)
    c = np.array([150, 118, 86], np.float32) * (1 + 0.1 * rings[..., None]) * (1 - 0.6 * cracks[..., None])
    c = c * (1 - 0.5 * ringb[..., None])
    hh = 0.05 * rings - 0.6 * cracks - 0.4 * ringb
    col[y0:y1, x0:x1] = c; nrm[y0:y1, x0:x1] = normals(hh, w / 48.0); spec[y0:y1, x0:x1] = 0.1
    x0, y0, x1, y1 = C.POLE_REG['CAPSIDE']; w, h = x1 - x0, y1 - y0
    X, Y = np.meshgrid(np.arange(w), np.arange(h))
    rope = np.sin((X / w * 60 + Y / h * 1.0) * 2 * math.pi) * 0.5 + 0.5
    c, hw_, sp = wood(h, w, (120, 92, 66), along='u')
    col[y0:y1, x0:x1] = c * (0.75 + 0.35 * rope[..., None]); nrm[y0:y1, x0:x1] = normals(0.5 * rope + hw_, w / 150.0); spec[y0:y1, x0:x1] = 0.12
    x0, y0, x1, y1 = C.POLE_REG['DRAGON']; w, h = x1 - x0, y1 - y0
    c, hw_, sp = wood(h, w, (116, 86, 60))
    XX, YY = np.meshgrid(np.arange(w) / 34.0, np.arange(h) / 30.0)
    row = np.floor(YY); lx = ((XX + (row % 2) * 0.5) % 1) * 2 - 1; ly = YY % 1
    dd = np.sqrt(lx ** 2 + (1 - ly) ** 2 * 0.9)
    scale = np.where(dd < 1, np.sqrt(np.clip(1 - dd ** 2, 0, 1)) * (0.4 + 0.6 * ly), 0)
    edge = np.clip(1 - np.abs(dd - 1) / 0.08, 0, 1)
    col[y0:y1, x0:x1] = c * (1 - 0.12 * edge[..., None]); nrm[y0:y1, x0:x1] = normals(0.1 * scale + 2.0 * hw_, 34.0 / 1.8); spec[y0:y1, x0:x1] = 0.14
    return col, nrm, spec, Hs


def save(out, png, name, dif, nm, fmt_d):
    d = os.path.join(out, 'textures', 'Renzo', 'Hearthward', 'Totem'); os.makedirs(d, exist_ok=True)
    # Dec 17 2026 slim pass: game sizes (atlas UVs are normalised, so only the pixel count changes)
    sz = {'TotemPole': 2048, 'TotemTrophies': 2048, 'TotemStone': 1024}.get(name)
    if sz and dif.shape[0] > sz:
        dif = cv2.resize(np.asarray(dif, np.float32), (sz, sz), interpolation=cv2.INTER_AREA)
        nm = cv2.resize(np.asarray(nm, np.float32), (sz, sz), interpolation=cv2.INTER_AREA)
        v = nm[..., :3] / 127.5 - 1.0; v /= np.maximum(np.linalg.norm(v, axis=2, keepdims=True), 1e-6)
        nm = np.concatenate([(v + 1.0) * 127.5, nm[..., 3:4]], 2)
        dif = np.clip(dif, 0, 255); nm = np.clip(nm, 0, 255)
    pd = os.path.join(png, 'textures', 'renzo', 'hearthward', 'totem'); os.makedirs(pd, exist_ok=True)
    L.write_dds(os.path.join(d, name + '.dds'), dif, fmt_d)
    L.write_dds(os.path.join(d, name + '_n.dds'), nm, 'BC7', normal=True)
    for n_ in (name, name + '_n'):
        a = L.read_dds(os.path.join(d, n_ + '.dds'))
        Image.fromarray(a).save(os.path.join(pd, n_.lower() + '.png'))
    print('wrote', name, dif.shape)


if __name__ == '__main__':
    out = sys.argv[1]; png = sys.argv[2]; which = sys.argv[3:] or ['trophy', 'stone', 'pole']
    if 'trophy' in which:
        dif, nm = build_trophies(); save(out, png, 'TotemTrophies', dif, nm, 'BC7')
    if 'stone' in which:
        dif, nm = build_stone(); save(out, png, 'TotemStone', dif, nm, 'BC1')
    if 'pole' in which:
        col, nrm, spec, Hs = build_pole()
        np.savez_compressed(os.path.join(HERE, 'work', 'pole_art.npz'), col=col.astype(np.float16), nrm=nrm.astype(np.uint8), spec=spec.astype(np.float16),
                            **{k: v for k, v in Hs.items()})
        print('pole art saved (normal map finished by the mesh build)')

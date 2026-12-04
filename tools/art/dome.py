# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Hearthward's own lair dome (0.16.1): mesh and textures generated here, no third-party art.

  meshes/Renzo/Hearthward/HearthwardDome.nif   radius 296 (the old sphere's size, so the layouts' dome scale still fits)
     HW_DomeShell   hex-lattice shell, outward single-sided layer, fresnel falloff (bright rim, faint face-on), additive
     HW_DomeShellIn same lattice, inward single-sided layer at half strength (far wall from outside, everything from inside)
     HW_DomeAurora  inner curtain layer, soft vertical streaks, strongest mid-height
     HW_DomeRunes   rune band just above the floor edge, fading upward
     HW_DomeRing    flat rune circle on the floor edge
  textures/Renzo/Hearthward/DomeHex.dds, DomeAurora.dds, DomeRunes.dds   (white RGB, intensity in alpha: the DLL tints)

usage: dome.py <out root>   (writes <root>/meshes/... and <root>/textures/...)"""
import math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
import nifwrite as NW
from dome_texture import write_dds

R = 296.0
TEXDIR = 'textures\\Renzo\\Hearthward\\'
ZTEST, FALLOFF, VALPHA, SOFT = 0x80000000, 0x40, 0x8, 0x40000000
VCOLS, DOUBLE = 0x20, 0x10


# ---------------- textures ----------------
def blur(a, sigma):
    if sigma <= 0:
        return a
    r = int(3 * sigma) + 1
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2); k /= k.sum()
    out = a.copy()
    for ax in (0, 1):
        out = sum(np.roll(out, i, axis=ax) * w for i, w in zip(range(-r, r + 1), k))
    return out


def hex_tex(n=512, cols=5, rows=3, seed=3):
    """Tileable stretched hex lattice: glowing edges, faint cells, a few brighter cells.

    0.26.1: made for a temporally unstable pipeline (DLSS/TAA on a thin additive grid seen through two walls). The cells are
    1.6x larger (5 x 3 per tile instead of 8 x 5), the lines three times as wide and soft (a line was ~1 pixel wide at a
    distance and crawled with every camera sub-pixel), the cell fill never drops to nothing, and the bright cells are gone
    (a single bright cell is a one-frame sparkle when its history is rejected)."""
    rng = np.random.default_rng(seed)
    y, x = (np.mgrid[0:n, 0:n] + 0.5) / n
    px, py = x * cols * math.sqrt(3), y * rows * 3 / 2 * 2 / 2 * 2  # lattice units
    s = 1.0
    # axial hex rounding
    q = (math.sqrt(3) / 3 * px - 1 / 3 * py) / s
    r = (2 / 3 * py) / s
    cx, cz = q, r
    cy = -cx - cz
    rx, ry, rz = np.round(cx), np.round(cy), np.round(cz)
    dx, dy, dz = abs(rx - cx), abs(ry - cy), abs(rz - cz)
    m1 = (dx > dy) & (dx > dz); m2 = ~m1 & (dy > dz)
    rx = np.where(m1, -ry - rz, rx); ry = np.where(m2, -rx - rz, ry); rz = np.where(~m1 & ~m2, -rx - ry, rz)
    fx, fy, fz = cx - rx, cy - ry, cz - rz
    edge = (abs(fx) + abs(fy) + abs(fz)) / 2  # cube distance: 0 centre .. 0.5 on the hex edge
    rxw = np.mod(rx, cols * 2).astype(int); rzw = np.mod(rz, rows * 2).astype(int)
    cell = rng.random((cols * 2 + 1, rows * 2 + 1))[rxw, rzw]
    line = np.exp(-((0.5 - edge) / 0.085) ** 2)
    glow = np.exp(-((0.5 - edge) / 0.24) ** 2)
    a = 0.13 + 0.42 * line + 0.20 * glow + 0.04 * (cell - 0.5)
    lum = 0.88 + 0.12 * line
    return lum.clip(0, 1), a.clip(0, 1)


def aurora_tex(w=512, h=256, seed=11):
    rng = np.random.default_rng(seed)
    u = (np.arange(w) + 0.5) / w
    curt = np.zeros(w)
    for k in range(1, 24):
        curt += rng.normal() / k ** 0.8 * np.sin(2 * np.pi * (k * u + rng.random()))
    curt = (curt - curt.min()) / (curt.max() - curt.min())
    streak = np.zeros(w)
    for k in range(20, 90, 7):
        streak += 0.15 * (0.5 + 0.5 * np.sin(2 * np.pi * (k * u + rng.random())))
    v = (np.arange(h) + 0.5) / h
    prof = np.sin(np.pi * v) ** 1.5
    wave = 0.5 + 0.5 * np.sin(2 * np.pi * (2 * u[None, :] + 0.6 * v[:, None]) + 3 * curt[None, :])
    a = prof[:, None] * (0.25 + 0.55 * curt[None, :] ** 2 + 0.2 * streak[None, :]) * (0.6 + 0.4 * wave)
    a = blur(a, 1.5)
    lum = 0.8 + 0.2 * wave
    return lum.clip(0, 1), (a / a.max()).clip(0, 1)


def glyph(sz, rng):
    img = np.zeros((sz, sz))
    pts = [(sz * (0.22 + 0.28 * i), sz * (0.22 + 0.28 * j)) for j in range(3) for i in range(3)]
    yy, xx = np.mgrid[0:sz, 0:sz] + 0.5

    def seg(p, q, w):
        (x0, y0), (x1, y1) = p, q
        dx, dy = x1 - x0, y1 - y0
        t = np.clip(((xx - x0) * dx + (yy - y0) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
        d = np.hypot(xx - (x0 + t * dx), yy - (y0 + t * dy))
        return np.clip(1.0 - (d - w) / 2.2, 0, 1)
    nbr = [(a, b) for a in range(9) for b in range(a + 1, 9)
           if abs(a % 3 - b % 3) <= 1 and abs(a // 3 - b // 3) <= 1]
    spine = rng.integers(0, 2)
    strokes = [(1, 7)] if spine else [(3, 5)]
    strokes += [nbr[i] for i in rng.choice(len(nbr), rng.integers(3, 6), replace=False)]
    for a, b in strokes:
        img = np.maximum(img, seg(pts[a], pts[b], sz * 0.04))
    if rng.random() < 0.4:  # a small ring
        c = pts[rng.integers(0, 9)]
        d = np.hypot(xx - c[0], yy - c[1])
        img = np.maximum(img, np.clip(1.0 - abs(d - sz * 0.09) / 1.4, 0, 1))
    return img


def rune_tex(w=1024, h=128, seed=21):
    rng = np.random.default_rng(seed)
    a = np.zeros((h, w))
    g = h * 0.62
    for i in range(int(w // h)):
        gl = glyph(int(g), rng)
        y0 = int((h - g) / 2); x0 = int(i * h + (h - g) / 2)
        a[y0:y0 + gl.shape[0], x0:x0 + gl.shape[1]] = np.maximum(a[y0:y0 + gl.shape[0], x0:x0 + gl.shape[1]], gl)
    yy = np.arange(h)[:, None] + 0.5
    for yl in (h * 0.09, h * 0.91):
        a = np.maximum(a, np.clip(1.0 - abs(yy - yl) / 1.5, 0, 1) * np.ones((1, w)))
    dots = np.zeros_like(a)
    for i in range(int(w // h)):
        cx = i * h; cy = h * 0.5
        yy2, xx2 = np.mgrid[0:h, 0:w] + 0.5
        dots = np.maximum(dots, np.clip(1.0 - (np.hypot(xx2 - cx, yy2 - cy) - 3) / 1.2, 0, 1))
    a = np.maximum(a, dots)
    out = np.clip(1.0 * a + 0.35 * blur(a, 2.5) + 0.15 * blur(a, 8.0), 0, 1)
    return np.ones_like(out), out


# ---------------- mesh ----------------
def sphere(r, seg, rings, z_top, z_bot, u_tiles, v_tiles, alpha_fn):
    """Latitude band of a sphere between heights z_bot..z_top (fractions of r). UV u wraps u_tiles times."""
    V, N, UV, C = [], [], [], []
    p_top, p_bot = math.asin(min(z_top, 1.0)), math.asin(max(z_bot, -1.0))
    for j in range(rings + 1):
        t = j / rings
        phi = p_top + (p_bot - p_top) * t
        z, rc = math.sin(phi), math.cos(phi)
        for i in range(seg + 1):
            th = 2 * math.pi * i / seg
            n = (rc * math.cos(th), rc * math.sin(th), z)
            V.append((r * n[0], r * n[1], r * n[2])); N.append(n)
            UV.append((u_tiles * i / seg, v_tiles * t)); C.append((1, 1, 1, alpha_fn(z)))
    T = []
    for j in range(rings):
        for i in range(seg):
            a = j * (seg + 1) + i; b = a + seg + 1
            T += [(a, b, a + 1), (a + 1, b, b + 1)]
    return V, N, UV, C, T


def annulus(r0, r1, z, seg, u_tiles):
    V, N, UV, C, T = [], [], [], [], []
    for j, rr in enumerate((r0, r1)):
        for i in range(seg + 1):
            th = 2 * math.pi * i / seg
            V.append((rr * math.cos(th), rr * math.sin(th), z)); N.append((0, 0, 1))
            UV.append((u_tiles * i / seg, float(j))); C.append((1, 1, 1, 1))
    for i in range(seg):
        a, b = i, i + seg + 1
        T += [(a, b, a + 1), (a + 1, b, b + 1)]
    return V, N, UV, C, T


def shapes():
    sm = lambda e0, e1, x: min(max((x - e0) / (e1 - e0), 0.0), 1.0)
    shell = sphere(R, 72, 30, 1.0, -0.35, 9, 4, lambda z: (0.35 + 0.65 * sm(-0.35, -0.05, z)) * (1 - 0.75 * sm(0.80, 0.995, z)))
    V_, N_, UV_, C_, T_ = shell
    shell_in = (V_, [(-x, -y, -z) for x, y, z in N_], UV_, [(r, g, b, a * 0.5) for r, g, b, a in C_],
                [(a, c, b) for a, b, c in T_])  # reversed winding and inward normals: front faces face the centre
    aur = sphere(R * 0.975, 72, 18, 0.85, -0.05, 3, 1, lambda z: sm(-0.05, 0.08, z) * (1 - sm(0.6, 0.85, z)))
    runes = sphere(R * 1.006, 96, 4, 0.13, -0.03, 10, 1, lambda z: 1.0 - 0.8 * sm(0.07, 0.13, z))
    ring = annulus(R * 0.93, R * 1.04, 9.0, 96, 12)  # 0.24.0: 9 units up (1.5 sat in the ground and z-fought it)
    lair = (0.55, 0.80, 1.00, 1.0)
    return [
        # 0.26.1: the hex shell is two single-sided layers instead of one double-sided one. Seen from outside, a double-sided
        # lattice draws the near wall AND the far wall at full strength; two thin lattices at different projected scales
        # beat against each other (moire) and every camera movement makes the pattern crawl and strobe, worst under DLSS/TAA.
        # Now the outward layer (full strength) is only the wall facing you from outside, and the inward layer (the far
        # wall from outside, the whole dome seen from inside) is half strength, so the beat has half the contrast.
        NW.Shape('HW_DomeShell', *shell, TEXDIR + 'DomeHex.dds', ZTEST | FALLOFF | VALPHA, VCOLS,
                 falloff=(1.0, 0.0, 0.07, 1.0), emissive=lair, emult=1.4),
        NW.Shape('HW_DomeShellIn', *shell_in, TEXDIR + 'DomeHex.dds', ZTEST | FALLOFF | VALPHA, VCOLS,
                 falloff=(1.0, 0.0, 0.07, 1.0), emissive=lair, emult=1.4),
        NW.Shape('HW_DomeAurora', *aur, TEXDIR + 'DomeAurora.dds', ZTEST | VALPHA, VCOLS | DOUBLE,
                 emissive=lair, emult=0.8),
        NW.Shape('HW_DomeRunes', *runes, TEXDIR + 'DomeRunes.dds', ZTEST | VALPHA, VCOLS | DOUBLE,
                 emissive=lair, emult=1.8),
        NW.Shape('HW_DomeRing', *ring, TEXDIR + 'DomeRunes.dds', ZTEST | VALPHA, VCOLS | DOUBLE,
                 emissive=lair, emult=1.5),
    ]


def main(root):
    md = os.path.join(root, 'meshes', 'Renzo', 'Hearthward'); td = os.path.join(root, 'textures', 'Renzo', 'Hearthward')
    os.makedirs(md, exist_ok=True); os.makedirs(td, exist_ok=True)
    NW.write(os.path.join(md, 'HearthwardDome.nif'), 'HearthwardDome', shapes())
    import nifcheck  # 0.16.2: refuse to ship a NIF whose blocks do not parse to their exact sizes
    probs = nifcheck.check(os.path.join(md, 'HearthwardDome.nif'))
    if probs:
        raise SystemExit('HearthwardDome.nif failed the structural check: ' + '; '.join(probs))
    for name, (lum, a) in (('DomeHex', hex_tex()), ('DomeAurora', aurora_tex()), ('DomeRunes', rune_tex())):
        rgba = np.dstack([lum, lum, lum, a])
        write_dds(os.path.join(td, name + '.dds'), (rgba * 255).round().astype(np.uint8))


if __name__ == '__main__':
    main(sys.argv[1])

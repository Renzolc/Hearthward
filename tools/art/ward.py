# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.49.0 Hearthward's ward (the ward bubble and the lair dome): one calm shell, a rune ring on the ground, and hex ripples
where something strikes it. Mesh and textures generated here, no third-party art; the shader setup is copied from the vanilla
ward (meshes\\magic\\wardbodyfx.nif "WardShield05", meshes\\magic\\wardinhandfx.nif "WardShieldHand01": BSEffectShaderProperty
ZBuffer_Test + Soft_Effect + Use_Falloff + Vertex_Alpha, Vertex_Colors, additive NiAlphaProperty 0x100D, z-write off),
except that the shell is single-sided (the vanilla ward is double-sided) and the palette is replaced by the material colour
(the DLL tints).

  meshes/Renzo/Hearthward/HearthwardDome.nif  (same file and 296-unit radius as 0.16.1-0.48.x, so every record and save fits)
    HW_WardShell     outer shell, front faces out only; nearly clear face-on, fresnel glow at the silhouette, a brighter band at
                     the base where it meets the ground. Soft_Effect: no hard line where it enters the ground.
    HW_WardShellIn   the inside view: a second, inward-facing shell 2.5% smaller (7.4 units, about 19 world units on a
                     medium foundation): never coplanar with the outer one; half as strong.
    HW_WardBase      node (the DLL sets its height to the ground under the rim, once per load) holding
      HW_WardRing    a flat ring of Nordic runes lying on the ground at the base (up-facing decal, Soft_Effect)
      HW_WardWisps   faint light rising a little from the ring (a low band inside the shell; the DLL scrolls it upward)
    HW_WardRipple0-3 nodes, hidden; each holds a cap of the sphere 0.6% outside the shell around +x with a hex patch. On a hit
                     the DLL turns one at the impact point, flares it and fades it out within a second.
  textures/Renzo/Hearthward/WardVeil.dds, WardRunes.dds, WardWisps.dds, WardRipple.dds (white RGB, intensity in alpha)

usage: ward.py <out root>"""
import math, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dome_texture import write_dds

R = 296.0
TEXDIR = 'textures\\Renzo\\Hearthward\\'
# SLSF1 / SLSF2 (vanilla WardShield05:1 is f1 0xC0000078, f2 0x30)
ZTEST, SOFT, FALLOFF, VALPHA = 0x80000000, 0x40000000, 0x40, 0x8
VCOLS, DOUBLE = 0x20, 0x10
PALE = (0.62, 0.82, 1.00, 1.0)
CAP = 0.24            # a ripple's angular radius (radians): about 180 world units on a medium foundation
RIPPLES = 4


# ---------------------------------------------------------------- textures
def blur(a, sigma, axes=(0, 1)):
    if sigma <= 0:
        return a
    r = int(3 * sigma) + 1
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2); k /= k.sum()
    out = a.astype(np.float64)
    for ax in axes:
        out = sum(np.roll(out, i, axis=ax) * w for i, w in zip(range(-r, r + 1), k))
    return out


def tile_noise(n, m, octaves, seed, lo=1, amp_pow=1.0):
    """tileable smooth noise from a few low-frequency waves (no high frequencies at all)"""
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:n, 0:m]
    y = y / n; x = x / m
    v = np.zeros((n, m))
    for k in range(lo, lo + octaves):
        for _ in range(3):
            fx, fy = rng.integers(-k, k + 1, 2)
            v += np.sin(2 * np.pi * (fx * x + fy * y) + rng.uniform(0, 2 * np.pi)) / k ** amp_pow
    return (v - v.min()) / (v.max() - v.min())


def veil_tex(n=256):
    """the resting shell: almost flat, a very slow cloudiness (2 waves per tile at most), so nothing in it can alias,
    crawl or confuse an upscaler or frame generator"""
    v = tile_noise(n, n, 2, 5)
    a = 0.78 + 0.22 * (v - 0.5)
    return np.ones_like(a), a.clip(0, 1)


# Elder Futhark runes as polylines in a 0..1 box (x right, y up)
RUNES = {
    'fehu': [[(0.3, 0), (0.3, 1)], [(0.3, 0.55), (0.75, 0.85)], [(0.3, 0.8), (0.65, 1.0)]],
    'uruz': [[(0.3, 0), (0.3, 1), (0.75, 0.6), (0.75, 0)]],
    'thurisaz': [[(0.35, 0), (0.35, 1)], [(0.35, 0.72), (0.72, 0.5), (0.35, 0.28)]],
    'ansuz': [[(0.3, 0), (0.3, 1)], [(0.3, 1.0), (0.72, 0.75)], [(0.3, 0.72), (0.72, 0.47)]],
    'raido': [[(0.3, 0), (0.3, 1), (0.72, 0.75), (0.3, 0.5), (0.72, 0)]],
    'kaunan': [[(0.72, 0.85), (0.32, 0.5), (0.72, 0.15)]],
    'gebo': [[(0.2, 0), (0.8, 1)], [(0.8, 0), (0.2, 1)]],
    'wunjo': [[(0.3, 0), (0.3, 1), (0.72, 0.75), (0.3, 0.5)]],
    'hagalaz': [[(0.25, 0), (0.25, 1)], [(0.75, 0), (0.75, 1)], [(0.25, 0.65), (0.75, 0.35)]],
    'naudiz': [[(0.5, 0), (0.5, 1)], [(0.25, 0.68), (0.75, 0.38)]],
    'isa': [[(0.5, 0), (0.5, 1)]],
    'jera': [[(0.5, 0.95), (0.22, 0.68), (0.5, 0.42)], [(0.5, 0.58), (0.78, 0.32), (0.5, 0.05)]],
    'eihwaz': [[(0.5, 0), (0.5, 1)], [(0.5, 1), (0.78, 0.8)], [(0.5, 0), (0.22, 0.2)]],
    'perth': [[(0.3, 0), (0.3, 1)], [(0.3, 1), (0.72, 0.72), (0.72, 0.85)], [(0.3, 0), (0.72, 0.28), (0.72, 0.15)]],
    'algiz': [[(0.5, 0), (0.5, 1)], [(0.5, 0.55), (0.18, 0.95)], [(0.5, 0.55), (0.82, 0.95)]],
    'sowilo': [[(0.65, 1.0), (0.3, 0.68), (0.7, 0.34), (0.35, 0.0)]],
    'tiwaz': [[(0.5, 0), (0.5, 1)], [(0.2, 0.7), (0.5, 1), (0.8, 0.7)]],
    'berkanan': [[(0.3, 0), (0.3, 1), (0.7, 0.75), (0.3, 0.5), (0.7, 0.25), (0.3, 0)]],
    'ehwaz': [[(0.22, 0), (0.22, 1), (0.5, 0.7), (0.78, 1), (0.78, 0)]],
    'mannaz': [[(0.22, 0), (0.22, 1), (0.78, 0.55)], [(0.78, 0), (0.78, 1), (0.22, 0.55)]],
    'laguz': [[(0.35, 0), (0.35, 1), (0.75, 0.7)]],
    'ingwaz': [[(0.5, 0.15), (0.8, 0.5), (0.5, 0.85), (0.2, 0.5), (0.5, 0.15)]],
    'dagaz': [[(0.2, 0), (0.2, 1), (0.8, 0), (0.8, 1), (0.2, 0)]],
    'othala': [[(0.2, 0), (0.7, 0.45), (0.5, 0.75)], [(0.8, 0), (0.3, 0.45), (0.5, 0.75)]],
}
ORDER = ['fehu', 'uruz', 'thurisaz', 'ansuz', 'raido', 'kaunan', 'gebo', 'wunjo', 'hagalaz', 'naudiz', 'isa', 'jera',
         'eihwaz', 'perth', 'algiz', 'sowilo', 'tiwaz', 'berkanan', 'ehwaz', 'mannaz', 'laguz', 'ingwaz', 'dagaz', 'othala']


def strokes_to_dist(polys, xx, yy):
    d = np.full(xx.shape, 1e9)
    for poly in polys:
        for (x0, y0), (x1, y1) in zip(poly[:-1], poly[1:]):
            dx, dy = x1 - x0, y1 - y0
            t = np.clip(((xx - x0) * dx + (yy - y0) * dy) / (dx * dx + dy * dy + 1e-12), 0, 1)
            d = np.minimum(d, np.hypot(xx - (x0 + t * dx), yy - (y0 + t * dy)))
    return d


def rune_tex(w=2048, h=128):
    """24 Elder Futhark runes round the strip (the ring shows them 3 times), between two thin border lines, with a soft
    halo. Strokes about 6 px wide and anti-aliased; the mip chain is prefiltered (dome_texture.write_dds)."""
    a = np.zeros((h, w))
    cell = w / len(ORDER)
    gh = h * 0.64                      # glyph height
    yy, xx = np.mgrid[0:h, 0:w] + 0.5
    for i, name in enumerate(ORDER):
        x0 = i * cell + (cell - gh * 0.75) / 2
        y0 = (h - gh) / 2
        sl = slice(int(i * cell), int((i + 1) * cell))
        gx = (xx[:, sl] - x0) / (gh * 0.75)
        gy = 1.0 - (yy[:, sl] - y0) / gh           # texture rows go down; v=1 (outer edge) is the glyphs' top
        d = strokes_to_dist(RUNES[name], gx, gy) * gh   # in pixels
        a[:, sl] = np.maximum(a[:, sl], np.clip(1.0 - (d - 2.6) / 1.6, 0, 1))
    for yl in (h * 0.07, h * 0.93):  # hairline borders, faint
        a = np.maximum(a, 0.30 * np.clip(1.0 - (np.abs(yy - yl) - 0.8) / 1.4, 0, 1))
    for i in range(len(ORDER)):      # a small dot between runes
        cx, cy = i * cell, h * 0.5
        a = np.maximum(a, np.clip(1.0 - (np.hypot(xx - cx, yy - cy) - 3.0) / 1.5, 0, 1))
    halo = blur(a, 4.0) * 0.55 + blur(a, 12.0) * 0.45
    band = 0.16 * np.exp(-((yy - h / 2) / (h * 0.30)) ** 2)   # a soft glowing band the runes sit in
    out = np.clip(a * 0.95 + halo + band, 0, 1)
    return np.ones_like(out), out


def wisps_tex(n=256):
    """soft rising streaks, tileable both ways (the DLL scrolls v); only low frequencies"""
    rng = np.random.default_rng(17)
    y, x = np.mgrid[0:n, 0:n] / n
    cols = np.zeros(n)
    u = np.arange(n) / n
    for k in range(2, 7):
        cols += rng.normal() * np.sin(2 * np.pi * (k * u + rng.random())) / k ** 0.8
    cols = (cols - cols.min()) / (cols.max() - cols.min())
    puff = tile_noise(n, n, 2, 29)
    a = (cols[None, :] ** 2) * (0.45 + 0.55 * puff)
    a = blur(a, 6.0)
    return np.ones_like(a), (a / a.max()).clip(0, 1)


def ripple_tex(n=256, cells=6.5):
    """a circular patch of glowing hexagons, brightest in the middle, gone at the edge (clamped, not tiled)"""
    y, x = (np.mgrid[0:n, 0:n] + 0.5) / n
    px, py = (x - 0.5) * cells * 2, (y - 0.5) * cells * 2
    q = (math.sqrt(3) / 3 * px - 1 / 3 * py); r = 2 / 3 * py
    cx, cz = q, r; cy = -cx - cz
    rx, ry, rz = np.round(cx), np.round(cy), np.round(cz)
    dx, dy, dz = abs(rx - cx), abs(ry - cy), abs(rz - cz)
    m1 = (dx > dy) & (dx > dz); m2 = ~m1 & (dy > dz)
    rx = np.where(m1, -ry - rz, rx); ry = np.where(m2, -rx - rz, ry); rz = np.where(~m1 & ~m2, -rx - ry, rz)
    edge = (abs(cx - rx) + abs(cy - ry) + abs(cz - rz)) / 2
    line = np.exp(-((0.5 - edge) / 0.07) ** 2)
    rad = np.hypot(x - 0.5, y - 0.5) / 0.5
    mask = np.clip(1.0 - rad, 0, 1) ** 1.1
    a = (0.85 * line + 0.18) * mask + 0.25 * np.exp(-(rad / 0.35) ** 2)
    a = blur(a, 0.8)
    a[rad >= 0.985] = 0.0
    return np.ones_like(a), a.clip(0, 1)


# ---------------------------------------------------------------- meshes
def sphere_band(r, seg, rings, zf_top, zf_bot, u_tiles, v_tiles, alpha_fn, inward=False):
    V, N, UV, C = [], [], [], []
    p_top, p_bot = math.asin(min(zf_top, 1.0)), math.asin(max(zf_bot, -1.0))
    for j in range(rings + 1):
        t = j / rings
        phi = p_top + (p_bot - p_top) * t
        z, rc = math.sin(phi), math.cos(phi)
        for i in range(seg + 1):
            th = 2 * math.pi * i / seg
            n = (rc * math.cos(th), rc * math.sin(th), z)
            V.append((r * n[0], r * n[1], r * n[2]))
            N.append(tuple(-c for c in n) if inward else n)
            UV.append((u_tiles * i / seg, v_tiles * t)); C.append((1, 1, 1, alpha_fn(z)))
    T = []
    for j in range(rings):
        for i in range(seg):
            a = j * (seg + 1) + i; b = a + seg + 1
            # rows run top to bottom; (a, b, a+1) is counter-clockwise seen from outside (the engine's front faces, as vanilla)
            T += [(a, a + 1, b), (a + 1, b + 1, b)] if inward else [(a, b, a + 1), (a + 1, b, b + 1)]
    return V, N, UV, C, T


def annulus(r0, r1, seg, u_tiles, rows=2):
    V, N, UV, C, T = [], [], [], [], []
    for j in range(rows + 1):
        rr = r0 + (r1 - r0) * j / rows
        for i in range(seg + 1):
            th = 2 * math.pi * i / seg
            V.append((rr * math.cos(th), rr * math.sin(th), 0.0)); N.append((0, 0, 1))
            UV.append((u_tiles * i / seg, 1.0 - j / rows)); C.append((1, 1, 1, 1))
    for j in range(rows):
        for i in range(seg):
            a = j * (seg + 1) + i; b = a + seg + 1
            T += [(a, b, a + 1), (a + 1, b, b + 1)]   # counter-clockwise from above (+z)
    return V, N, UV, C, T


def cylinder(r, z0, z1, seg, rows, u_tiles, alpha_fn):
    V, N, UV, C, T = [], [], [], [], []
    for j in range(rows + 1):
        z = z0 + (z1 - z0) * j / rows
        for i in range(seg + 1):
            th = 2 * math.pi * i / seg
            V.append((r * math.cos(th), r * math.sin(th), z)); N.append((math.cos(th), math.sin(th), 0.0))
            UV.append((u_tiles * i / seg, 1.0 - j / rows)); C.append((1, 1, 1, alpha_fn(j / rows)))
    for j in range(rows):
        for i in range(seg):
            a = j * (seg + 1) + i; b = a + seg + 1
            T += [(a, a + 1, b), (a + 1, b + 1, b)]
    return V, N, UV, C, T


def cap(r, ang, rings=8, seg=32):
    """a cap of the sphere of radius r round +x, angular radius ang; uv is planar (y, z) over the cap, centred on 0.5"""
    V, N, UV, C, T = [(r, 0.0, 0.0)], [(1.0, 0.0, 0.0)], [(0.5, 0.5)], [(1, 1, 1, 1)], []
    half = r * math.sin(ang)
    for j in range(1, rings + 1):
        a = ang * j / rings
        for i in range(seg):
            th = 2 * math.pi * i / seg
            n = (math.cos(a), math.sin(a) * math.cos(th), math.sin(a) * math.sin(th))
            V.append(tuple(r * c for c in n)); N.append(n)
            UV.append((0.5 + r * n[1] / (2 * half), 0.5 - r * n[2] / (2 * half)))
            C.append((1, 1, 1, 1.0 - (j / rings) ** 3))
    for i in range(seg):
        T.append((0, 1 + i, 1 + (i + 1) % seg))
    for j in range(1, rings):
        o0, o1 = 1 + (j - 1) * seg, 1 + j * seg
        for i in range(seg):
            a, b, c, d = o0 + i, o0 + (i + 1) % seg, o1 + i, o1 + (i + 1) % seg
            T += [(a, c, b), (b, c, d)]
    return V, N, UV, C, T


def sm(e0, e1, x):
    t = min(max((x - e0) / (e1 - e0), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def shell_alpha(z):
    """vertex alpha over height (z = fraction of R): a faint body, a little fainter at the top, a soft brighter band at the
    base (the foundation's top to the ground round it is about z -0.15..0 on a bubble), gone well under the ground"""
    body = 0.30 * (1.0 - 0.35 * sm(0.45, 1.0, z))
    base = 0.70 * math.exp(-((z + 0.06) / 0.10) ** 2)
    under = sm(-0.35, -0.18, z)
    return min(1.0, (body + base) * under)


class Shape:
    def __init__(self, name, mesh, tex, f1, f2, falloff=(1.0, 1.0, 1.0, 1.0), emult=1.0, soft=16.0, clamp=3,
                 alpha_flags=0x100D, threshold=0, hidden=False):
        V, N, UV, C, T = mesh
        self.name = name
        self.V, self.N = np.asarray(V, np.float32), np.asarray(N, np.float32)
        self.UV, self.C, self.T = np.asarray(UV, np.float32), np.asarray(C, np.float32), np.asarray(T, np.uint16)
        self.tex, self.f1, self.f2, self.falloff, self.emult, self.soft, self.clamp = tex, f1, f2, falloff, emult, soft, clamp
        self.alpha_flags, self.threshold, self.hidden = alpha_flags, threshold, hidden
        assert len(self.V) < 65536


class Node:
    def __init__(self, name, kids, hidden=False):
        self.name, self.kids, self.hidden = name, kids, hidden


def model():
    shell = Shape('HW_WardShell', sphere_band(R, 96, 40, 1.0, -0.35, 3, 1.5, shell_alpha), TEXDIR + 'WardVeil.dds',
                  ZTEST | SOFT | FALLOFF | VALPHA, VCOLS, falloff=(1.0, 0.12, 0.05, 1.0), emult=1.15, soft=24.0)
    # seen from inside there is no silhouette: a faint veil face-on (0.22 of 0.9 of the shell's), stronger toward the base and at grazing angles
    shell_in = Shape('HW_WardShellIn', sphere_band(R * 0.975, 96, 40, 1.0, -0.35, 3, 1.5, lambda z: 0.9 * shell_alpha(z), inward=True),
                     TEXDIR + 'WardVeil.dds', ZTEST | SOFT | FALLOFF | VALPHA, VCOLS, falloff=(1.0, 0.12, 0.22, 1.0), emult=1.15, soft=24.0)
    ring = Shape('HW_WardRing', annulus(R * 0.92, R * 1.06, 192, 3, rows=2), TEXDIR + 'WardRunes.dds',
                 ZTEST | SOFT | VALPHA, VCOLS, emult=0.95, soft=6.0)
    # the wisps: a low band 4% inside the shell (12 world units clear of it at their top on a medium foundation)
    wisps = Shape('HW_WardWisps', cylinder(R * 0.96, -0.03 * R, 0.22 * R, 96, 6, 8, lambda t: sm(0.0, 0.2, t) * (1 - sm(0.3, 1.0, t)) * 0.45),
                  TEXDIR + 'WardWisps.dds', ZTEST | SOFT | VALPHA, VCOLS | DOUBLE, emult=1.0, soft=10.0)
    kids = [shell, shell_in, Node('HW_WardBase', [ring, wisps])]
    for k in range(RIPPLES):
        kids.append(Node(f'HW_WardRipple{k}', [Shape(f'HW_WardRipple{k}Patch', cap(R * 1.006, CAP), TEXDIR + 'WardRipple.dds',
                                                     ZTEST | SOFT | VALPHA, VCOLS | DOUBLE, emult=2.2, soft=8.0, clamp=0)], hidden=True))
    return kids


# ---------------------------------------------------------------- NIF writer (SSE 20.2.0.7 / 12 / 100)
def _sized(s):
    b = s.encode('latin1'); return struct.pack('<I', len(b)) + b


def _short(s):
    b = s.encode('latin1') + b'\0'; return struct.pack('<B', len(b)) + b


def _avobj(name_idx, flags, extra=()):
    out = struct.pack('<II', name_idx, len(extra)) + b''.join(struct.pack('<i', r) for r in extra)
    out += struct.pack('<iI3f9ffi', -1, flags, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1.0, -1)
    return out


def _shape_bytes(sh, name_idx, shader_ref, alpha_ref):
    nv, nt = len(sh.V), len(sh.T)
    vflags = 0x01 | 0x02 | 0x08 | 0x20
    vsize = 28
    desc = (vsize // 4) | (4 << 8) | (5 << 16) | (6 << 24) | (vflags << 44)
    lo, hi = sh.V.min(0), sh.V.max(0); c = (lo + hi) / 2
    rad = float(np.max(np.linalg.norm(sh.V - c, axis=1))) * 1.001
    out = _avobj(name_idx, 0x0008000E | (1 if sh.hidden else 0))
    out += struct.pack('<4f', *c, rad) + struct.pack('<iii', -1, shader_ref, alpha_ref)
    vb = np.zeros((nv, vsize), np.uint8)
    pos = np.zeros((nv, 4), np.float32); pos[:, :3] = sh.V
    vb[:, 0:16] = pos.view(np.uint8).reshape(nv, 16)
    vb[:, 16:20] = sh.UV.astype(np.float16).view(np.uint8).reshape(nv, 4)
    vb[:, 20:23] = np.clip(np.round((sh.N + 1.0) * 0.5 * 255.0), 0, 255).astype(np.uint8); vb[:, 23] = 128
    vb[:, 24:28] = np.clip(np.round(sh.C * 255.0), 0, 255).astype(np.uint8)
    data = vb.tobytes() + sh.T.astype('<u2').tobytes()
    out += struct.pack('<QHHI', desc, nt, nv, len(data)) + data + struct.pack('<I', 0)
    return out


def _effect_bytes(sh):
    out = struct.pack('<IIi', 0xFFFFFFFF, 0, -1)
    out += struct.pack('<II4f', sh.f1, sh.f2, 0.0, 0.0, 1.0, 1.0)
    out += _sized(sh.tex) + struct.pack('<4B', sh.clamp, 255, 0, 0)
    out += struct.pack('<4f', *sh.falloff) + struct.pack('<4f', *PALE) + struct.pack('<ff', sh.emult, sh.soft)
    out += _sized('')
    return out


def write(path, root_name, kids):
    types = ['BSFadeNode', 'BSXFlags', 'NiNode', 'BSTriShape', 'BSEffectShaderProperty', 'NiAlphaProperty']
    strings = [root_name, 'BSX']
    blocks = [None, (1, struct.pack('<II', 1, 0))]  # root filled in last

    def sidx(s):
        if s not in strings:
            strings.append(s)
        return strings.index(s)

    def emit(obj):
        if isinstance(obj, Shape):
            i = len(blocks); blocks.extend([None, None, None])
            blocks[i] = (3, _shape_bytes(obj, sidx(obj.name), i + 1, i + 2))
            blocks[i + 1] = (4, _effect_bytes(obj))
            blocks[i + 2] = (5, struct.pack('<IIiHB', 0xFFFFFFFF, 0, -1, obj.alpha_flags, obj.threshold))
            return i
        i = len(blocks); blocks.append(None)
        refs = [emit(k) for k in obj.kids]
        b = _avobj(sidx(obj.name), 0x0008000E | (1 if obj.hidden else 0))
        b += struct.pack('<I', len(refs)) + b''.join(struct.pack('<i', r) for r in refs) + struct.pack('<I', 0)
        blocks[i] = (2, b)
        return i

    kid_refs = [emit(k) for k in kids]
    root = _avobj(0, 0x0008000E, extra=(1,))
    root += struct.pack('<I', len(kid_refs)) + b''.join(struct.pack('<i', r) for r in kid_refs) + struct.pack('<I', 0)
    blocks[0] = (0, root)
    out = b'Gamebryo File Format, Version 20.2.0.7\n'
    out += struct.pack('<IBII', 0x14020007, 1, 12, len(blocks)) + struct.pack('<I', 100)
    out += _short('Renzo') + _short('') + _short('')
    out += struct.pack('<H', len(types)) + b''.join(_sized(t) for t in types)
    out += b''.join(struct.pack('<H', t) for t, _ in blocks) + b''.join(struct.pack('<I', len(d)) for _, d in blocks)
    out += struct.pack('<II', len(strings), max(len(s) for s in strings)) + b''.join(_sized(s) for s in strings)
    out += struct.pack('<I', 0)
    out += b''.join(d for _, d in blocks)
    out += struct.pack('<Ii', 1, 0)
    with open(path, 'wb') as f:
        f.write(out)


TEXTURES = {'WardVeil': veil_tex, 'WardRunes': rune_tex, 'WardWisps': wisps_tex, 'WardRipple': ripple_tex}


def main(root):
    md = os.path.join(root, 'meshes', 'Renzo', 'Hearthward'); td = os.path.join(root, 'textures', 'Renzo', 'Hearthward')
    os.makedirs(md, exist_ok=True); os.makedirs(td, exist_ok=True)
    path = os.path.join(md, 'HearthwardDome.nif')
    write(path, 'HearthwardDome', model())
    import nifcheck
    probs = nifcheck.check(path)
    if probs:
        raise SystemExit('HearthwardDome.nif failed the structural check: ' + '; '.join(probs))
    for name, fn in TEXTURES.items():
        lum, a = fn()
        rgba = np.dstack([lum, lum, lum, a])
        write_dds(os.path.join(td, name + '.dds'), (rgba * 255).round().astype(np.uint8))


if __name__ == '__main__':
    main(sys.argv[1])

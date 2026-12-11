# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.52.0 the Trophy Rack's own texture atlas (original procedural art, no third-party images):
textures/Renzo/Hearthward/TrophyRack.dds (+ _n), 2048 x 2048, BC1 with mips. Normal maps use the vanilla convention
(n = normalise(-dh/du, -dh/dv, 1) with v down the image; checked against vanilla maps by curl: tools/art/trophyrack.py notes).
Regions (u, v in 0..1, v down):
  PLANKS   0.0-0.5 x 0.0-0.5   shield boards (vertical planks, grooves, grain)
  IRON     0.5-1.0 x 0.0-0.25  hammered dark iron (rims, brackets, hooks, rivets, nails)
  LEATHER  0.5-1.0 x 0.25-0.3125 leather thong
  WOOD     0.5-1.0 x 0.3125-0.5 plain dark grain (tablet sides and backs, shield edges)
  CELLS    8 cells of 0.25 x 0.25 in v 0.5-1.0: carved faces 0 flame (Hearth), 1 shield (Ward), 2 flask (Alchemy),
           3 anvil (Forge), 4 cairn (Ancestors), 5 raven (Wanderer), 6 heater shield with a bow and arrow (Apprentice), 7 spare
Diffuse carries baked relief shading (light from the upper left front) as vanilla carved wood does.
usage: rack_textures.py <out textures root> [--png <preview textures root>]"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import dds_bc1

S = 2048
WOOD = np.array([62.0, 51.0, 42.0])      # vanilla noble wood mean (NobleFurnBed01 planks)
IRON = np.array([58.0, 57.0, 60.0])
LEATHER = np.array([84.0, 58.0, 38.0])
REGIONS = dict(PLANKS=(0, 0, .5, .5), IRON=(.5, 0, 1, .25), LEATHER=(.5, .25, 1, .3125), WOOD=(.5, .3125, 1, .5))
CELL_NAMES = ['Flame', 'Shield', 'Flask', 'Anvil', 'Cairn', 'Raven', 'Bow', 'Spare']
# a tablet's face inside its cell (cell-local 0..1): the outline the mesh maps onto
TAB_U = (0.125, 0.875); TAB_V = (0.0, 1.0)


def cell_rect(i):
    return ((i % 4) * .25, .5 + (i // 4) * .25, (i % 4) * .25 + .25, .5 + (i // 4) * .25 + .25)


def noise(h, w, scale_y, scale_x, rng, octaves=4):
    out = np.zeros((h, w), np.float32); amp = 1.0; tot = 0
    for o in range(octaves):
        gy, gx = max(2, int(h / scale_y * 2 ** o)), max(2, int(w / scale_x * 2 ** o))
        g = rng.normal(0, 1, (gy, gx)).astype(np.float32)
        im = Image.fromarray(g).resize((w, h), Image.BICUBIC)
        out += amp * np.asarray(im); tot += amp; amp *= 0.5
    return out / tot


def blur(a, r):
    """separable gaussian (sigma r), edges clamped"""
    k = np.arange(-int(3 * r) - 1, int(3 * r) + 2); g = np.exp(-0.5 * (k / r) ** 2); g /= g.sum(); n = len(k) // 2
    a = np.asarray(a, np.float32)
    for ax in (0, 1):
        p = np.pad(a, [(n, n) if i == ax else (0, 0) for i in range(2)], mode='edge')
        a = sum(g[j] * np.take(p, range(j, j + a.shape[ax]), axis=ax) for j in range(len(k)))
    return a


def grain(h, w, rng, along='v'):
    """wood grain height and colour variation: long streaks along v (or u)"""
    if along == 'v':
        n1 = noise(h, w, h * 0.6, 10, rng, 5); n2 = noise(h, w, h, 60, rng, 3)
    else:
        n1 = noise(h, w, 10, w * 0.6, rng, 5); n2 = noise(h, w, 60, w, rng, 3)
    return n1, n2


def shade(hmap, strength):
    dy, dx = np.gradient(hmap * strength)
    n = np.dstack([-dx, -dy, np.ones_like(hmap)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    L = np.array([-0.45, -0.55, 0.70]); L /= np.linalg.norm(L)   # from the upper left front (image space: v down)
    return n, np.clip(n @ L, 0, 1)


def wood_rgb(h, w, rng, along='v', dark=1.0):
    n1, n2 = grain(h, w, rng, along)
    streak = np.sin((n1 * 6 + n2 * 2) * math.pi)
    col = WOOD[None, None] * dark * (1 + 0.10 * n2[..., None] + 0.06 * streak[..., None])
    return col, 0.25 * n1 + 0.1 * streak


def planks(h, w, rng, boards=5):
    col, hm = wood_rgb(h, w, rng)
    bw = w / boards
    x = np.arange(w)[None, :].repeat(h, 0)
    edge = np.minimum((x % bw), bw - (x % bw))
    groove = np.clip(1 - edge / 6.0, 0, 1)
    tone = np.array([rng.uniform(0.85, 1.12) for _ in range(boards)])[np.minimum((x // bw).astype(int), boards - 1)]
    col = col * tone[..., None]
    hm = hm - 1.6 * groove
    return col, hm


def iron(h, w, rng):
    hm = 0.6 * noise(h, w, 40, 40, rng, 4) + 0.25 * noise(h, w, 8, 8, rng, 2)
    dents = blur((rng.uniform(0, 1, (h, w)) > 0.9985).astype(np.float32), 6) * 40
    hm = hm - np.clip(dents, 0, 1.5)
    col = IRON[None, None] * (1 + 0.12 * hm[..., None])
    rust = np.clip(noise(h, w, 60, 60, rng, 3) - 0.55, 0, 1)
    col = col * (1 - rust[..., None]) + np.array([96, 58, 34]) * rust[..., None]
    return col, hm


def leather(h, w, rng):
    hm = 0.5 * noise(h, w, 6, 30, rng, 3)
    col = LEATHER[None, None] * (1 + 0.15 * hm[..., None])
    return col, hm


def mask_draw(size, fn, ss=4):
    im = Image.new('L', (size * ss, size * ss), 0); d = ImageDraw.Draw(im); fn(d, size * ss)
    return np.asarray(im.resize((size, size), Image.LANCZOS)).astype(np.float32) / 255


def tablet_outline(d, s, inset=0.0):
    """the tablet face (cell-local): rectangle with a round arched top, inside TAB_U"""
    u0, u1 = TAB_U[0] * s + inset, TAB_U[1] * s - inset
    r = (u1 - u0) / 2; top = inset + 0; bot = s - inset
    d.rectangle([u0, top + r, u1, bot], fill=255); d.ellipse([u0, top, u1, top + 2 * r], fill=255)


def poly(d, s, pts, fill=255):
    d.polygon([(x * s, y * s) for x, y in pts], fill=fill)


def em_flame(d, s):
    poly(d, s, [(0.50, 0.20), (0.55, 0.34), (0.60, 0.43), (0.66, 0.32), (0.69, 0.47), (0.70, 0.58), (0.66, 0.67), (0.59, 0.72),
                (0.50, 0.74), (0.41, 0.72), (0.34, 0.67), (0.30, 0.58), (0.31, 0.47), (0.35, 0.36), (0.40, 0.46), (0.45, 0.33)])
    poly(d, s, [(0.50, 0.46), (0.56, 0.58), (0.54, 0.66), (0.50, 0.68), (0.46, 0.66), (0.44, 0.58)], fill=0)   # inner hollow
    d.line([0.28 * s, 0.84 * s, 0.72 * s, 0.76 * s], fill=255, width=int(0.045 * s))                    # crossed logs
    d.line([0.28 * s, 0.76 * s, 0.72 * s, 0.84 * s], fill=255, width=int(0.045 * s))


def em_shield(d, s):
    d.ellipse([0.27 * s, 0.32 * s, 0.73 * s, 0.78 * s], fill=255)
    d.ellipse([0.31 * s, 0.36 * s, 0.69 * s, 0.74 * s], fill=0)
    d.ellipse([0.43 * s, 0.48 * s, 0.57 * s, 0.62 * s], fill=255)                    # boss
    for a in range(4):
        ang = a * math.pi / 2 + math.pi / 4; c = (0.5, 0.55)
        x0, y0 = c[0] + 0.07 * math.cos(ang), c[1] + 0.07 * math.sin(ang)
        x1, y1 = c[0] + 0.19 * math.cos(ang), c[1] + 0.19 * math.sin(ang)
        d.line([x0 * s, y0 * s, x1 * s, y1 * s], fill=255, width=int(0.025 * s))


def em_flask(d, s):
    d.ellipse([0.30 * s, 0.46 * s, 0.70 * s, 0.84 * s], fill=255)
    d.rectangle([0.45 * s, 0.30 * s, 0.55 * s, 0.50 * s], fill=255)
    d.rectangle([0.41 * s, 0.26 * s, 0.59 * s, 0.31 * s], fill=255)
    d.ellipse([0.34 * s, 0.50 * s, 0.66 * s, 0.80 * s], fill=0)
    d.chord([0.34 * s, 0.50 * s, 0.66 * s, 0.80 * s], 10, 170, fill=255)            # liquid
    d.ellipse([0.42 * s, 0.56 * s, 0.47 * s, 0.61 * s], fill=0)                      # bubble


def em_anvil(d, s):
    poly(d, s, [(0.22, 0.42), (0.40, 0.42), (0.40, 0.40), (0.76, 0.40), (0.78, 0.50), (0.62, 0.52), (0.58, 0.60),
                (0.58, 0.68), (0.68, 0.74), (0.68, 0.80), (0.32, 0.80), (0.32, 0.74), (0.42, 0.68), (0.42, 0.60),
                (0.36, 0.52), (0.30, 0.50)])
    d.line([0.62 * s, 0.22 * s, 0.50 * s, 0.36 * s], fill=255, width=int(0.03 * s))  # hammer
    d.rectangle([0.58 * s, 0.17 * s, 0.72 * s, 0.24 * s], fill=255)


def em_cairn(d, s):
    stones = [(0.30, 0.72, 0.70, 0.84), (0.34, 0.60, 0.66, 0.72), (0.38, 0.49, 0.62, 0.60), (0.41, 0.39, 0.59, 0.49),
              (0.44, 0.30, 0.56, 0.39)]
    for x0, y0, x1, y1 in stones:
        d.ellipse([x0 * s, y0 * s, x1 * s, y1 * s], fill=255)
        d.ellipse([(x0 + 0.015) * s, (y0 + 0.012) * s, (x1 - 0.015) * s, (y1 - 0.012) * s], fill=200)


def em_raven(d, s):
    poly(d, s, [(0.50, 0.46), (0.42, 0.40), (0.30, 0.30), (0.18, 0.28), (0.26, 0.36), (0.22, 0.38), (0.32, 0.44),
                (0.28, 0.48), (0.40, 0.52), (0.46, 0.58), (0.44, 0.70), (0.50, 0.66), (0.56, 0.70), (0.54, 0.58),
                (0.60, 0.52), (0.72, 0.48), (0.68, 0.44), (0.78, 0.38), (0.74, 0.36), (0.82, 0.28), (0.70, 0.30),
                (0.58, 0.40)])
    d.ellipse([0.46 * s, 0.38 * s, 0.54 * s, 0.47 * s], fill=255)
    poly(d, s, [(0.50, 0.34), (0.53, 0.40), (0.47, 0.40)])                          # beak
    for k in range(3):                                                               # the road under it
        d.line([(0.30 + 0.06 * k) * s, (0.86 - 0.04 * k) * s, (0.36 + 0.06 * k) * s, (0.84 - 0.04 * k) * s], fill=255,
               width=int(0.02 * s))


def em_bow(d, s):
    d.arc([0.24 * s, 0.24 * s, 0.56 * s, 0.84 * s], 270, 90, fill=255, width=int(0.035 * s))
    d.line([0.40 * s, 0.25 * s, 0.40 * s, 0.83 * s], fill=255, width=int(0.008 * s))
    d.line([0.30 * s, 0.70 * s, 0.70 * s, 0.38 * s], fill=255, width=int(0.02 * s))   # arrow
    poly(d, s, [(0.70, 0.38), (0.64, 0.38), (0.71, 0.32)])
    poly(d, s, [(0.30, 0.70), (0.27, 0.76), (0.33, 0.74)])


EMBLEMS = [em_flame, em_shield, em_flask, em_anvil, em_cairn, em_raven, em_bow, None]


def heater_outline(d, s, inset=0.0):
    i = inset / s
    d.polygon([((0.10 + i) * s, (0.04 + i) * s), ((0.90 - i) * s, (0.04 + i) * s), ((0.90 - i) * s, 0.48 * s),
               (0.5 * s, (0.97 - i) * s), ((0.10 + i) * s, 0.48 * s)], fill=255)


def carved_cell(i, size, rng):
    """height and colour of one carved face: a raised border, a recessed field, the emblem standing at surface level"""
    if i == 6:   # the apprentice's heater shield: planks with the bow carved in
        col, hm = planks(size, size, rng, boards=4)
        face = mask_draw(size, lambda d, s: heater_outline(d, s)); inner = mask_draw(size, lambda d, s: heater_outline(d, s, 0.06 * s))
    else:
        col, hm = wood_rgb(size, size, rng); hm = hm * 0.6
        face = mask_draw(size, lambda d, s: tablet_outline(d, s)); inner = mask_draw(size, lambda d, s: tablet_outline(d, s, 0.07 * s))
    border = np.clip(face - inner, 0, 1)
    em = mask_draw(size, EMBLEMS[i]) if EMBLEMS[i] else np.zeros((size, size), np.float32)
    em = em * inner
    field_depth = 2.2 if i != 6 else 1.4
    relief = blur(em, 2.5)                                             # rounded carving
    h = hm + field_depth * (blur(border, 2.0) + relief) - field_depth
    h = h * np.maximum(face, 0.0)
    ao = np.clip(blur(h, 10) - h, 0, 2)                                # dark in the recesses
    col = col * (1 - 0.30 * ao[..., None])
    raised = np.clip(blur(border, 1.0) + relief, 0, 1) * face
    col = col * (0.86 + 0.26 * raised[..., None])                      # worn raised faces lighter, the field darker
    edge = np.clip(np.abs(np.gradient(blur(em, 1.2))[0]) + np.abs(np.gradient(blur(em, 1.2))[1]), 0, 1) * 3
    col = col * (1 + 0.25 * np.clip(edge, 0, 1)[..., None])            # worn highlights on the carved edges
    return col, h


def build(rng_seed=20520):
    rng = np.random.default_rng(rng_seed)
    col = np.zeros((S, S, 3), np.float32); hgt = np.zeros((S, S), np.float32); strength = np.zeros((S, S), np.float32)
    def put(rect, c, h, k):
        u0, v0, u1, v1 = [int(round(x * S)) for x in rect]
        col[v0:v1, u0:u1] = c; hgt[v0:v1, u0:u1] = h; strength[v0:v1, u0:u1] = k
    r = REGIONS['PLANKS']; n = int(S * .5); c, h = planks(n, n, rng); put(r, c, h, 1.2)
    r = REGIONS['IRON']; c, h = iron(int(S * .25), int(S * .5), rng); put(r, c, h, 1.0)
    r = REGIONS['LEATHER']; c, h = leather(int(S * .0625), int(S * .5), rng); put(r, c, h, 0.8)
    r = REGIONS['WOOD']; c, h = wood_rgb(int(S * .1875), int(S * .5), rng); put(r, c, h, 0.8)
    for i in range(8):
        c, h = carved_cell(i, int(S * .25), rng); put(cell_rect(i), c, h, 4.0)
    nrm, light = shade(hgt, strength)
    col = col * (0.72 + 0.45 * light[..., None])
    nmap = (nrm * 0.5 + 0.5) * 255
    return np.clip(col, 0, 255), np.clip(nmap, 0, 255)


def main(out_root, png_root=None):
    col, nmap = build()
    d = os.path.join(out_root, 'Renzo', 'Hearthward'); os.makedirs(d, exist_ok=True)
    dds_bc1.write_dds(os.path.join(d, 'TrophyRack.dds'), col)
    dds_bc1.write_dds(os.path.join(d, 'TrophyRack_n.dds'), nmap)
    if png_root:
        p = os.path.join(png_root, 'renzo', 'hearthward'); os.makedirs(p, exist_ok=True)
        # previews read the BC1 data back, so they show what ships
        Image.fromarray(dds_bc1.read_dds(os.path.join(d, 'TrophyRack.dds')).clip(0, 255).astype(np.uint8)).save(os.path.join(p, 'trophyrack.png'))
        Image.fromarray(dds_bc1.read_dds(os.path.join(d, 'TrophyRack_n.dds')).clip(0, 255).astype(np.uint8)).save(os.path.join(p, 'trophyrack_n.png'))
    print('wrote', d)


if __name__ == '__main__':
    a = sys.argv[1:]
    main(a[0] if a else os.path.join(HERE, '..', '..', 'assets', 'textures'), a[a.index('--png') + 1] if '--png' in a else None)

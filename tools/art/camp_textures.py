# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Procedural 2048x2048 Nordic craft texture atlas for Hearthward's custom camp models
(CampfireHearth.nif, HitchingPost.nif, MissiveBoard.nif):
  textures/Renzo/Hearthward/CampCraft.dds + CampCraft_n.dds (BC1 with full mip chain).
Normal maps use Skyrim SE's tangent-space convention: n = normalise(-dh/du, -dh/dv, 1) with v down.

Atlas layout (u, v in 0..1, v down):
  WOOD_CARVED (0.00, 0.00, 0.50, 0.375)  Dark carved Nordic oak timber + subtle knotwork trim
  STONE_RUNE  (0.50, 0.00, 1.00, 0.375)  Chiseled grey basalt hearthstone + carved rune/chevron trim
  IRON        (0.00, 0.375, 0.25, 0.625) Hammered dark forged iron
  ROPE        (0.25, 0.375, 0.50, 0.625) Braided warm hemp rope (diagonal 3-strand twist)
  ASH_EMBER   (0.50, 0.375, 0.75, 0.625) Charcoal/ash bed with glowing warm ember core
  SHINGLE     (0.75, 0.375, 1.00, 0.625) Overlapping weathered dark cedar roof shingles
  PARCHMENT   (0.00, 0.625, 0.50, 1.00)  2x2 grid of 4 weathered bounty notice slips with ink & wax seals
  BACKBOARD   (0.50, 0.625, 1.00, 1.00)  Dark recessed oak notice backing planks
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import dds_bc1

S = 2048

REGIONS = dict(
    WOOD_CARVED=(0.00, 0.000, 0.50, 0.375),
    STONE_RUNE=(0.50, 0.000, 1.00, 0.375),
    IRON=(0.00, 0.375, 0.25, 0.625),
    ROPE=(0.25, 0.375, 0.50, 0.625),
    ASH_EMBER=(0.50, 0.375, 0.75, 0.625),
    SHINGLE=(0.75, 0.375, 1.00, 0.625),
    PARCHMENT=(0.00, 0.625, 0.50, 1.000),
    BACKBOARD=(0.50, 0.625, 1.00, 1.000),
)


def _noise(h, w, sy, sx, rng, octaves=4):
    out = np.zeros((h, w), np.float32)
    amp = 1.0
    tot = 0.0
    for o in range(octaves):
        gy = max(2, int(h / sy * (2 ** o)))
        gx = max(2, int(w / sx * (2 ** o)))
        g = rng.normal(0, 1, (gy, gx)).astype(np.float32)
        im = Image.fromarray(g).resize((w, h), Image.BICUBIC)
        out += amp * np.asarray(im, np.float32)
        tot += amp
        amp *= 0.5
    return out / tot


def _shade(hmap, strength):
    dy, dx = np.gradient(hmap.astype(np.float32) * strength)
    n = np.dstack([-dx, -dy, np.ones_like(hmap, np.float32)])
    n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-6)
    L = np.array([-0.42, -0.52, 0.74], np.float32)
    L /= np.linalg.norm(L)
    lit = np.clip(n @ L, 0.0, 1.0)
    return n, lit


def _place(diff, norm, reg, d, n):
    u0, v0, u1, v1 = reg
    x0, y0, x1, y1 = int(round(u0 * S)), int(round(v0 * S)), int(round(u1 * S)), int(round(v1 * S))
    diff[y0:y1, x0:x1] = d
    norm[y0:y1, x0:x1] = n


def _make_wood(h, w, rng):
    # Warm dark carved Nordic timber matching Hunter's Totem
    g1 = _noise(h, w, h * 0.55, 9, rng, 5)
    g2 = _noise(h, w, h * 0.9, 48, rng, 3)
    fine = _noise(h, w, 16, 4, rng, 3)
    hmap = 0.55 * g1 + 0.30 * g2 + 0.15 * fine
    # Subtle adze-carved horizontal chevron/knotwork trim band near top & bottom
    yy = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    xx = np.linspace(0, 1, w, dtype=np.float32)[None, :]
    band = ((yy > 0.06) & (yy < 0.15)) | ((yy > 0.85) & (yy < 0.94))
    chev = np.abs(((xx * 24.0) % 1.0) - 0.5) * 2.0
    ridge = np.sin(xx * 24.0 * 2.0 * math.pi) * 0.35 + (chev - 0.5) * 0.5
    hmap = np.where(band, hmap * 0.5 + 0.85 * ridge, hmap)
    # Beaded border grooves framing the trim
    for yline in (0.055, 0.155, 0.845, 0.945):
        hmap -= 0.75 * np.exp(-((yy - yline) / 0.005) ** 2)
    n, lit = _shade(hmap, 2.4)
    base = np.array([72.0, 54.0, 39.0], np.float32)
    col = base[None, None, :] * (0.72 + 0.42 * lit[..., None])
    col += (g2[..., None] * np.array([10.0, 7.0, 4.0], np.float32))
    col = np.where(band[..., None], col * 0.92 + np.array([8.0, 5.0, 2.0]), col)
    return np.clip(col, 0, 255), n


def _make_stone(h, w, rng):
    # Chiseled Nordic basalt/granite hearthstone with carved rune border
    c1 = _noise(h, w, 90, 90, rng, 5)
    c2 = _noise(h, w, 18, 18, rng, 4)
    pits = np.minimum(0.0, _noise(h, w, 10, 10, rng, 3) + 0.35)
    hmap = 0.60 * c1 + 0.30 * c2 + 0.35 * pits
    # Carved Nordic rune/geometric border along upper third (v in 0.14..0.34)
    yy = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    xx = np.linspace(0, 1, w, dtype=np.float32)[None, :]
    in_band = (yy > 0.15) & (yy < 0.33)
    # Draw crisp Elder-Futhark-inspired geometric runes with PIL
    rim = Image.new('L', (w, h), 0)
    dr = ImageDraw.Draw(rim)
    y_top, y_bot = int(0.16 * h), int(0.32 * h)
    y_mid = (y_top + y_bot) // 2
    dr.line([(0, y_top - 4), (w, y_top - 4)], fill=220, width=5)
    dr.line([(0, y_bot + 4), (w, y_bot + 4)], fill=220, width=5)
    n_runes = 16
    step = w // n_runes
    for i in range(n_runes):
        cx = i * step + step // 2
        dx = int(step * 0.28)
        k = i % 6
        if k == 0:  # Ansuz-like
            dr.line([(cx - dx // 2, y_top + 6), (cx - dx // 2, y_bot - 6)], fill=230, width=5)
            dr.line([(cx - dx // 2, y_top + 10), (cx + dx, y_mid - 4)], fill=230, width=5)
            dr.line([(cx - dx // 2, y_mid - 2), (cx + dx, y_bot - 14)], fill=230, width=5)
        elif k == 1:  # Othala diamond
            dr.line([(cx, y_top + 6), (cx + dx, y_mid), (cx, y_bot - 14), (cx - dx, y_mid), (cx, y_top + 6)], fill=230, width=5)
            dr.line([(cx - dx // 2, y_bot - 18), (cx - dx, y_bot - 4)], fill=230, width=5)
            dr.line([(cx + dx // 2, y_bot - 18), (cx + dx, y_bot - 4)], fill=230, width=5)
        elif k == 2:  # Algiz
            dr.line([(cx, y_top + 6), (cx, y_bot - 6)], fill=230, width=5)
            dr.line([(cx, y_mid), (cx - dx, y_top + 10)], fill=230, width=5)
            dr.line([(cx, y_mid), (cx + dx, y_top + 10)], fill=230, width=5)
        elif k == 3:  # Tiwaz
            dr.line([(cx, y_top + 6), (cx, y_bot - 6)], fill=230, width=5)
            dr.line([(cx, y_top + 6), (cx - dx, y_mid - 4)], fill=230, width=5)
            dr.line([(cx, y_top + 6), (cx + dx, y_mid - 4)], fill=230, width=5)
        elif k == 4:  # Dagaz hourglass
            dr.line([(cx - dx, y_top + 8), (cx - dx, y_bot - 8)], fill=230, width=5)
            dr.line([(cx + dx, y_top + 8), (cx + dx, y_bot - 8)], fill=230, width=5)
            dr.line([(cx - dx, y_top + 8), (cx + dx, y_bot - 8)], fill=230, width=5)
            dr.line([(cx + dx, y_top + 8), (cx - dx, y_bot - 8)], fill=230, width=5)
        else:  # Sowilo chevron
            dr.line([(cx + dx, y_top + 8), (cx - dx // 2, y_mid), (cx + dx // 2, y_mid), (cx - dx, y_bot - 8)], fill=230, width=5)
    rim = rim.filter(ImageFilter.GaussianBlur(1.4))
    rune = np.asarray(rim, np.float32) / 255.0
    hmap -= 1.15 * rune
    n, lit = _shade(hmap, 3.0)
    base = np.array([106.0, 103.0, 98.0], np.float32)
    col = base[None, None, :] * (0.68 + 0.46 * lit[..., None])
    # Soot darkening near bottom & rune grooves
    soot = np.clip((yy - 0.65) / 0.35, 0.0, 1.0) * 0.28
    col *= (1.0 - soot[..., None])
    col *= (1.0 - 0.32 * rune[..., None])
    # Subtle warm lichen flecks
    fleck = np.clip(c1 - 0.35, 0.0, 1.0)
    col += fleck[..., None] * np.array([8.0, 10.0, 4.0], np.float32)
    return np.clip(col, 0, 255), n


def _make_iron(h, w, rng):
    d1 = _noise(h, w, 28, 28, rng, 4)
    d2 = _noise(h, w, 7, 7, rng, 3)
    hmap = 0.65 * d1 + 0.35 * d2
    n, lit = _shade(hmap, 2.2)
    base = np.array([56.0, 58.0, 63.0], np.float32)
    col = base[None, None, :] * (0.65 + 0.55 * lit[..., None])
    # Subtle warm forge highlight
    col += np.clip(lit - 0.65, 0, 1)[..., None] * np.array([28.0, 24.0, 22.0], np.float32)
    return np.clip(col, 0, 255), n


def _make_rope(h, w, rng):
    yy = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    xx = np.linspace(0, 1, w, dtype=np.float32)[None, :]
    twist = np.sin((xx * 14.0 + yy * 6.0) * 2.0 * math.pi)
    strand = np.abs(twist) ** 0.65 * np.sign(twist)
    fib = _noise(h, w, 12, 5, rng, 4)
    hmap = 0.80 * strand + 0.25 * fib
    n, lit = _shade(hmap, 3.2)
    base = np.array([148.0, 122.0, 84.0], np.float32)
    col = base[None, None, :] * (0.65 + 0.50 * lit[..., None])
    return np.clip(col, 0, 255), n


def _make_ash_ember(h, w, rng):
    yy = np.linspace(-1, 1, h, dtype=np.float32)[:, None]
    xx = np.linspace(-1, 1, w, dtype=np.float32)[None, :]
    r = np.sqrt(xx * xx + yy * yy)
    c1 = _noise(h, w, 24, 24, rng, 5)
    c2 = _noise(h, w, 7, 7, rng, 4)
    hmap = 0.60 * c1 + 0.40 * c2
    n, lit = _shade(hmap, 2.8)
    ash = np.array([42.0, 40.0, 40.0], np.float32)[None, None, :] * (0.65 + 0.50 * lit[..., None])
    # Glowing ember veins near center (r < 0.72)
    cracks = np.clip(-c2 - 0.12, 0.0, 1.0) * 2.4
    core = np.clip(1.0 - r / 0.78, 0.0, 1.0) ** 1.4
    glow = np.clip(core * (0.35 + 1.4 * cracks), 0.0, 1.0)
    ember_col = np.zeros((h, w, 3), np.float32)
    ember_col[..., 0] = 245.0 * glow
    ember_col[..., 1] = 115.0 * (glow ** 1.5)
    ember_col[..., 2] = 22.0 * (glow ** 2.2)
    col = ash * (1.0 - 0.75 * glow[..., None]) + ember_col
    return np.clip(col, 0, 255), n


def _make_shingle(h, w, rng):
    rows, cols = 6, 8
    yy = np.linspace(0, rows, h, dtype=np.float32)[:, None]
    xx = np.linspace(0, cols, w, dtype=np.float32)[None, :]
    ri = np.floor(yy).astype(np.int32)
    rf = yy - ri
    xs = (xx + (ri % 2) * 0.5) % cols
    ci = np.floor(xs).astype(np.int32)
    cf = xs - ci
    grain = _noise(h, w, 40, 6, rng, 4)
    # Overlap step height + vertical gap between shingles
    hmap = (1.0 - rf) * 0.75 + 0.25 * grain
    gap = np.exp(-((np.minimum(cf, 1.0 - cf)) / 0.045) ** 2)
    hmap -= 0.7 * gap
    # Slight per-shingle tint variation
    tint = (((ri * 37 + ci * 17) % 11) - 5.0) * 2.2
    n, lit = _shade(hmap, 3.0)
    base = np.array([76.0, 56.0, 42.0], np.float32)
    col = (base[None, None, :] + tint[..., None]) * (0.62 + 0.52 * lit[..., None])
    # Shadow tucked under each course edge
    under = np.exp(-(rf / 0.08) ** 2)
    col *= (1.0 - 0.35 * under[..., None])
    return np.clip(col, 0, 255), n


def _make_parchment(h, w, rng):
    # 2x2 grid of 4 distinct medieval bounty notices
    p_noise = _noise(h, w, 36, 36, rng, 4)
    fine = _noise(h, w, 6, 6, rng, 3)
    hmap = 0.55 * p_noise + 0.15 * fine
    im = Image.new('RGB', (w, h), (206, 186, 146))
    dr = ImageDraw.Draw(im)
    cw, ch = w // 2, h // 2
    seals = [(158, 34, 28), (138, 42, 26), (176, 98, 26), (146, 28, 32)]
    for idx in range(4):
        ox, oy = (idx % 2) * cw, (idx // 2) * ch
        pad = 22
        x0, y0, x1, y1 = ox + pad, oy + pad, ox + cw - pad, oy + ch - pad
        # Aged border vignette
        dr.rectangle([ox, oy, ox + cw - 1, oy + ch - 1], fill=(176, 152, 114))
        dr.rectangle([x0 - 6, y0 - 6, x1 + 6, y1 + 6], fill=(196, 174, 134))
        dr.rectangle([x0, y0, x1, y1], fill=(214, 196, 158))
        # Dark ink header bar + double rule
        dr.rectangle([x0 + 18, y0 + 22, x1 - 18, y0 + 40], fill=(48, 34, 24))
        dr.line([(x0 + 18, y0 + 48), (x1 - 18, y0 + 48)], fill=(64, 46, 32), width=3)
        # Small bounty icon (sword / skull / shield / wolf)
        icx, icy = (x0 + x1) // 2, y0 + 88
        if idx == 0:  # Crossed blades
            dr.line([(icx - 24, icy - 18), (icx + 24, icy + 18)], fill=(52, 36, 26), width=5)
            dr.line([(icx + 24, icy - 18), (icx - 24, icy + 18)], fill=(52, 36, 26), width=5)
        elif idx == 1:  # Shield emblem
            dr.polygon([(icx - 20, icy - 18), (icx + 20, icy - 18), (icx + 18, icy + 4), (icx, icy + 22), (icx - 18, icy + 4)],
                       outline=(52, 36, 26), fill=(186, 162, 122))
        elif idx == 2:  # Diamond target
            dr.polygon([(icx, icy - 20), (icx + 22, icy), (icx, icy + 20), (icx - 22, icy)], outline=(52, 36, 26), width=4)
            dr.ellipse([icx - 6, icy - 6, icx + 6, icy + 6], fill=(52, 36, 26))
        else:  # Crown / hold mark
            dr.polygon([(icx - 24, icy + 14), (icx - 20, icy - 14), (icx - 8, icy), (icx, icy - 18),
                        (icx + 8, icy), (icx + 20, icy - 14), (icx + 24, icy + 14)], fill=(52, 36, 26))
        # Faux handwritten script lines
        for row in range(6):
            ly = y0 + 132 + row * 26
            if ly > y1 - 56:
                break
            x_cur = x0 + 22
            while x_cur < x1 - 46:
                wlen = int(rng.integers(24, 68))
                x_end = min(x1 - 22, x_cur + wlen)
                dr.line([(x_cur, ly), (x_end, ly + int(rng.integers(-2, 3)))], fill=(58, 42, 30), width=4)
                x_cur = x_end + int(rng.integers(10, 20))
        # Wax seal at lower right
        sx, sy = x1 - 48, y1 - 44
        sr = 22
        dr.ellipse([sx - sr - 2, sy - sr - 2, sx + sr + 2, sy + sr + 2], fill=(82, 20, 16))
        dr.ellipse([sx - sr, sy - sr, sx + sr, sy + sr], fill=seals[idx])
        dr.ellipse([sx - sr + 6, sy - sr + 6, sx + sr - 6, sy + sr - 6], outline=(218, 120, 96), width=2)
    col = np.asarray(im, np.float32)
    n, lit = _shade(hmap, 1.4)
    col *= (0.86 + 0.24 * lit[..., None])
    return np.clip(col, 0, 255), n


def _make_backboard(h, w, rng):
    # Dark recessed oak planks with vertical seams
    g1 = _noise(h, w, h * 0.55, 8, rng, 5)
    g2 = _noise(h, w, h * 0.9, 44, rng, 3)
    hmap = 0.60 * g1 + 0.40 * g2
    xx = np.linspace(0, 6, w, dtype=np.float32)[None, :]
    seam = np.exp(-((np.minimum(xx % 1.0, 1.0 - (xx % 1.0))) / 0.025) ** 2)
    hmap -= 1.2 * seam
    n, lit = _shade(hmap, 2.4)
    base = np.array([54.0, 42.0, 32.0], np.float32)
    col = base[None, None, :] * (0.68 + 0.46 * lit[..., None])
    col *= (1.0 - 0.45 * seam[..., None])
    return np.clip(col, 0, 255), n


def build(out_tex_root, png_root=None):
    rng = np.random.default_rng(20261218)
    diff = np.zeros((S, S, 3), np.float32)
    norm = np.zeros((S, S, 3), np.float32)
    norm[..., 2] = 1.0

    makers = [
        ('WOOD_CARVED', _make_wood),
        ('STONE_RUNE', _make_stone),
        ('IRON', _make_iron),
        ('ROPE', _make_rope),
        ('ASH_EMBER', _make_ash_ember),
        ('SHINGLE', _make_shingle),
        ('PARCHMENT', _make_parchment),
        ('BACKBOARD', _make_backboard),
    ]
    for name, fn in makers:
        u0, v0, u1, v1 = REGIONS[name]
        w = int(round((u1 - u0) * S))
        h = int(round((v1 - v0) * S))
        d, n = fn(h, w, rng)
        _place(diff, norm, REGIONS[name], d, n)

    diff_u8 = np.clip(np.round(diff), 0, 255).astype(np.uint8)
    norm_u8 = np.clip(np.round((norm * 0.5 + 0.5) * 255.0), 0, 255).astype(np.uint8)

    rel_dir = os.path.join('Renzo', 'Hearthward')
    dds_dir = os.path.join(out_tex_root, rel_dir)
    os.makedirs(dds_dir, exist_ok=True)
    d_path = os.path.join(dds_dir, 'CampCraft.dds')
    n_path = os.path.join(dds_dir, 'CampCraft_n.dds')
    dds_bc1.write_dds(d_path, diff_u8)
    dds_bc1.write_dds(n_path, norm_u8)
    print(f'wrote {d_path} ({os.path.getsize(d_path)} bytes) & {n_path} ({os.path.getsize(n_path)} bytes)')

    if png_root:
        pdir = os.path.join(png_root, 'textures', 'renzo', 'hearthward')
        os.makedirs(pdir, exist_ok=True)
        Image.fromarray(diff_u8).save(os.path.join(pdir, 'campcraft.png'))
        # Add reasonable specular in alpha for moderngl preview
        spec = np.full((S, S), 38, np.uint8)
        for name, sv in [('IRON', 155), ('STONE_RUNE', 52), ('PARCHMENT', 24), ('ASH_EMBER', 18)]:
            u0, v0, u1, v1 = REGIONS[name]
            spec[int(v0 * S):int(v1 * S), int(u0 * S):int(u1 * S)] = sv
        Image.fromarray(np.dstack([norm_u8, spec])).save(os.path.join(pdir, 'campcraft_n.png'))
    return d_path, n_path


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'assets', 'textures')
    png = sys.argv[2] if len(sys.argv) > 2 else None
    build(out, png)

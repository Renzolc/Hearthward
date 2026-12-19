# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Render 3D previews (moderngl EGL + normal maps + shadows) of Hearthward's 3 custom Nordic camp models
plus a combined 3-panel overview sheet with Missive Board scale comparison."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'totem_hd'))
sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import render_hd as R


def _label(im, title, subtitle):
    dr = ImageDraw.Draw(im)
    w, h = im.size
    bar_h = 74
    overlay = Image.new('RGBA', (w, bar_h), (18, 20, 24, 215))
    im_rgba = im.convert('RGBA')
    im_rgba.alpha_composite(overlay, (0, h - bar_h))
    im = im_rgba.convert('RGB')
    dr = ImageDraw.Draw(im)
    try:
        f1 = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 26)
        f2 = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
    except Exception:
        f1 = ImageFont.load_default(); f2 = f1
    dr.text((22, h - bar_h + 10), title, fill=(242, 232, 210), font=f1)
    dr.text((22, h - bar_h + 44), subtitle, fill=(188, 184, 174), font=f2)
    return im


def _make_ghost_box(lo, hi, col=(0.85, 0.25, 0.20, 1.0)):
    """Thin wireframe-style outline bars showing the old 192x30x211 vanilla Missive Board footprint."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    t = 1.6
    parts = []
    # 4 vertical posts + 2 horizontal bars at y_mid = (y0+y1)/2
    ym = (y0 + y1) * 0.5
    bars = [
        ((x0, ym, z0), (x0 + t, ym + t, z1)),
        ((x1 - t, ym, z0), (x1, ym + t, z1)),
        ((x0, ym, z1 - t), (x1, ym + t, z1)),
        ((x0, ym, z0), (x1, ym + t, z0 + t)),
    ]
    V, N, UV, C, T = [], [], [], [], []
    o = 0
    for a, b in bars:
        pts = np.array([
            [a[0], a[1], a[2]], [b[0], a[1], a[2]], [b[0], b[1], a[2]], [a[0], b[1], a[2]],
            [a[0], a[1], b[2]], [b[0], a[1], b[2]], [b[0], b[1], b[2]], [a[0], b[1], b[2]],
        ], float)
        faces = [(0,1,5,4),(2,3,7,6),(1,2,6,5),(3,0,4,7),(4,5,6,7),(3,2,1,0)]
        for i0, i1, i2, i3 in faces:
            p0, p1, p2, p3 = pts[i0], pts[i1], pts[i2], pts[i3]
            n = np.cross(p1 - p0, p2 - p0); n /= max(np.linalg.norm(n), 1e-6)
            V.extend([p0, p1, p2, p3]); N.extend([n]*4); UV.extend([[0,0],[1,0],[1,1],[0,1]]); C.extend([col]*4)
            T.extend([[o, o+1, o+2], [o, o+2, o+3]]); o += 4
    return dict(V=np.array(V), N=np.array(N), UV=np.array(UV), C=np.array(C), T=np.array(T), tex='', ntex='', alpha=False)


def main():
    mesh_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'assets', 'meshes', 'Renzo', 'Hearthward')
    png_root = sys.argv[2] if len(sys.argv) > 2 else '/tmp/hw-camp-png'
    out_dir = sys.argv[3] if len(sys.argv) > 3 else '/workspace/hearthward-custom-previews'
    os.makedirs(out_dir, exist_ok=True)

    R.ROOTS.insert(0, png_root)

    # 1. Campfire Hearth (3/4 elevated view showing stone ring, runes, iron band, grate studs, ember core, split logs)
    cf_parts = R.load_parts(os.path.join(mesh_dir, 'CampfireHearth.nif'))
    im_cf = R.render(cf_parts, eye=(110, -165, 115), tgt=(0, 0, 8), size=(900, 760), fov=36, ssaa=2, sun=(0.5, -0.7, 0.72))
    im_cf_l = _label(im_cf, 'Custom Nordic Campfire Hearth', '148u outer x 96u inner pit x 21u rim | 14 runestones, iron band, ember bed')
    im_cf_l.save(os.path.join(out_dir, 'campfire.png'))

    # 2. Hitching Post (3/4 front view showing stone plinth, carved post, coiled rope, crossbar, iron rings, horse-head finial)
    hp_parts = R.load_parts(os.path.join(mesh_dir, 'HitchingPost.nif'))
    im_hp = R.render(hp_parts, eye=(96, -210, 78), tgt=(0, 0, 56), size=(900, 760), fov=36, ssaa=2, sun=(0.55, -0.75, 0.65))
    im_hp_l = _label(im_hp, 'Custom Nordic Hitching Post', '56u wide x 30u deep x 113u tall | horse-head finial, iron rings, coiled rope')
    im_hp_l.save(os.path.join(out_dir, 'hitching_post.png'))

    # 3. Compact Missive Board (front 3/4 view + red outline showing old 192x211 vanilla board size behind it!)
    mb_parts = R.load_parts(os.path.join(mesh_dir, 'MissiveBoard.nif'))
    im_mb = R.render(mb_parts, eye=(92, -245, 88), tgt=(0, 0, 68), size=(900, 760), fov=36, ssaa=2, sun=(0.45, -0.80, 0.60))
    im_mb_l = _label(im_mb, 'Custom Compact Missive Board', '68u wide x 27u deep x 136u tall | cedar hood, iron brackets, 4 bounty slips')
    im_mb_l.save(os.path.join(out_dir, 'missive_board.png'))

    # 4. Scale Comparison: New Missive Board in front of red wireframe of Old Vanilla 192x211 Missive Board
    ghost = _make_ghost_box((-96, 18, 0), (96, 22, 211), col=(0.85, 0.22, 0.18, 1.0))
    im_cmp = R.render(mb_parts + [ghost], eye=(35, -310, 122), tgt=(0, 8, 105), size=(900, 760), fov=38, ssaa=2, sun=(0.45, -0.80, 0.60))
    im_cmp_l = _label(im_cmp, 'Missive Board Scale Comparison', 'New: 68w x 136h vs Old Vanilla (red): 192w x 211h (~65% narrower, ~1/5 bulk)')
    im_cmp_l.save(os.path.join(out_dir, 'missive_board_scale.png'))

    # Combined 2x2 overview sheet
    W, H = 900, 760
    sheet = Image.new('RGB', (W * 2, H * 2), (20, 22, 26))
    sheet.paste(im_cf_l, (0, 0))
    sheet.paste(im_hp_l, (W, 0))
    sheet.paste(im_mb_l, (0, H))
    sheet.paste(im_cmp_l, (W, H))
    sheet.save(os.path.join(out_dir, 'camp_models_overview.png'))
    print('Rendered previews to', out_dir)


if __name__ == '__main__':
    main()

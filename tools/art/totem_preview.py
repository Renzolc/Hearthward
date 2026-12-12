# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.53.0 previews of the Hunter's Totem (tools/art/totempole.py): every growth stage, the full pole, close-ups and a
side view against the ground line. usage: HW_ASSETS=<png texture root> totem_preview.py <outdir>"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import totempole as TP, render as RD
from PIL import Image, ImageDraw

out = sys.argv[1] if len(sys.argv) > 1 else '/workspace/hwtotem/previews'
os.makedirs(out, exist_ok=True)
base, slots, crowns, boxes, _ = TP.build()


def stage_nif(k, spared=False, name=None):
    shown = TP.QUESTS[:k]
    if spared and 'WhiteStag' in shown:
        shown = [('WhiteStagSpared' if s == 'WhiteStag' else s) for s in shown]
    p = os.path.join(out, name or f'HuntersTotem_stage{k}{"_spared" if spared else ""}.nif')
    TP.write(p, 'HWHuntersTotem', base, slots, crowns, boxes, shown=shown, crown_shown=k)
    return p


def shot(nifp, eye, tgt, fn, size=(800, 1000), fov=40, ortho=None, ground=True, label=None):
    sc = [dict(model=nifp, pos=(0, 0, 0), yaw=0, scale=1)]
    if ground:
        sc.append(dict(model='__ground__', pos=(0, 0, 0), yaw=0, scale=1))
    P = RD.ortho(*ortho, 1, 5000) if ortho else RD.persp(fov, size[0] / size[1], 1, 20000)
    im = RD.render(sc, (P, RD.look_at(eye, tgt)), size=size, ssaa=2)
    if label:
        d = ImageDraw.Draw(im); d.rectangle([0, 0, size[0], 30], fill=(20, 20, 20)); d.text((10, 9), label, fill=(240, 230, 200))
    im.save(os.path.join(out, fn))
    return im


labels = ['Empty: stump and standing stones', '1 Orphans of the Pack', '2 Beast of the Hunt', '3 The White Stag (hunted)',
          '4 The Sabre Cat Pair', '5 The Hunter\'s Apprentice (complete)']
ims = []
for k in range(6):
    n = stage_nif(k)
    top = TP.top_of(k) + 60; d = max(330.0, top * 1.25)
    ims.append(shot(n, (0.55 * d, -0.9 * d, top * 0.55 + 40), (0, 0, top * 0.48), f'totem_stage{k}.png', size=(600, 900), label=labels[k]))
W = Image.new('RGB', (1800, 1800))
for i, im in enumerate(ims):
    W.paste(im, ((i % 3) * 600, (i // 3) * 900))
W.save(os.path.join(out, 'totem_stages.png'))
full = stage_nif(5, name='HuntersTotem_full.nif')
empty = stage_nif(0, name='HuntersTotem_empty.nif')
shot(empty, (0, -560, 120), (0, 0, 60), 'totem_empty_front.png', size=(900, 800), label='Empty (every new camp)')
shot(empty, (300, -380, 170), (0, 0, 40), 'totem_empty_34.png', size=(900, 800), label='Empty, from above: the ring of standing stones')
shot(full, (0, -700, 230), (0, 0, 215), 'totem_full_front.png', size=(800, 1100), label='Fully stocked, front')
shot(full, (380, -520, 300), (0, 0, 205), 'totem_full_34.png', size=(800, 1100), label='Fully stocked, three-quarter')
shot(full, (-140, -175, 240), (0, 0, 215), 'totem_full_closeup_upper.png', size=(1000, 900), fov=45, label='Close-up: White Stag, Sabre Cat Pair, Apprentice, crown')
shot(full, (120, -160, 105), (0, 0, 110), 'totem_full_closeup_lower.png', size=(1000, 900), fov=45, label='Close-up: Orphans, Beast')
sp = stage_nif(5, spared=True, name='HuntersTotem_full_spared.nif')
shot(sp, (-140, -190, 230), (0, 0, 215), 'totem_spared_closeup.png', size=(900, 800), fov=40, label='White Stag spared: shed antlers instead of the skull')
im = shot(full, (700, 0, 215), (0, 0, 215), 'totem_full_side_level.png', size=(700, 1000), ortho=(175, 250), ground=False, label='Side, ground line in red')
d = ImageDraw.Draw(im); y = int(500 + 215 / 250 * 500); d.line([0, y, 700, y], fill=(200, 30, 30), width=1); d.text((8, y + 6), 'z = 0 (ground)', fill=(200, 30, 30))
im.save(os.path.join(out, 'totem_full_side_level.png'))
print('ok', out)

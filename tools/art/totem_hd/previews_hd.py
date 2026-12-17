# SPDX-License-Identifier: GPL-3.0-or-later
"""renders of the HD totem: every stage front and three-quarter, carvings close-ups, and old vs new"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import totem_hd as TH, totem_cfg as C, render_hd as RD
import totempole as TP

out = os.path.join(HERE, 'renders'); os.makedirs(out, exist_ok=True)
nifdir = os.path.join(HERE, 'work', 'stages'); os.makedirs(nifdir, exist_ok=True)
which = sys.argv[1:] or ['stages', 'close', 'compare']
base, slots, crowns, boxes = TH.main(os.path.join(HERE, 'out'), os.path.join(HERE, 'work', 'pngroot'), write_tex=False)
try:
    FONT = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 26)
except Exception:
    FONT = ImageFont.load_default()


def stage_nif(k, spared=False):
    shown = C.QUESTS[:k]
    if spared: shown = [('WhiteStagSpared' if s == 'WhiteStag' else s) for s in shown]
    p = os.path.join(nifdir, f'stage{k}{"_spared" if spared else ""}.nif')
    TP.write(p, 'HWHuntersTotem', base, slots, crowns, boxes, shown=shown, crown_shown=k)
    return p


def label(im, text):
    d = ImageDraw.Draw(im); d.rectangle([0, 0, im.width, 44], fill=(22, 20, 18)); d.text((14, 8), text, fill=(240, 228, 200), font=FONT)
    return im


LABELS = ['Stage 0: new camp - carved stump, runestones, dragon crown', 'Stage 1: Orphans of the Pack', 'Stage 2: Beast of the Hunt',
          'Stage 3: The White Stag (hunted)', 'Stage 4: The Sabre Cat Pair', "Stage 5: The Hunter's Apprentice (complete)"]

if 'stages' in which:
    for k in range(6):
        parts = RD.load_parts(stage_nif(k))
        top = C.top_of(k) + 80
        d = max(240.0, top * 1.05)
        im = RD.render(parts, (0, -d * 1.55, top * 0.5 + 20), (0, 0, top * 0.47), size=(1200, 1600), fov=38)
        label(im, LABELS[k] + ' - front').save(os.path.join(out, f'stage{k}_front.png'))
        im = RD.render(parts, (d * 0.95, -d * 1.25, top * 0.55 + 40), (0, 0, top * 0.46), size=(1200, 1600), fov=38)
        label(im, LABELS[k] + ' - three-quarter').save(os.path.join(out, f'stage{k}_34.png'))
        print('stage', k)
    parts = RD.load_parts(stage_nif(5, spared=True))
    top = C.top_of(5) + 80; d = top * 1.05
    im = RD.render(parts, (d * 0.95, -d * 1.25, top * 0.55 + 40), (0, 0, top * 0.46), size=(1200, 1600), fov=38)
    label(im, 'Stage 5, White Stag spared: shed antlers bound crossed - three-quarter').save(os.path.join(out, 'stage5_spared_34.png'))

if 'close' in which:
    parts = RD.load_parts(stage_nif(5))
    for nm, eye, tgt, lab in (
        ('closeup_carvings_side', (150, -95, 205), (14, -6, 200), 'Close-up: side carvings (White Stag, Sabre Cat, Beast paw) and braided collars'),
        ('closeup_trophies_upper', (60, -170, 300), (0, -20, 290), "Close-up: Sabre Cat fangs, Elsa's heater shield, dragon crown"),
        ('closeup_trophies_lower', (55, -165, 150), (0, -20, 150), 'Close-up: wolf pelt, wolf-head shield, stag skull'),
        ('closeup_base', (120, -170, 70), (0, 0, 45), 'Close-up: stump, Hunter\'s Mark, roots, footing and runestones'),
        ('closeup_dragon', (70, -95, 380), (0, -6, 362), 'Close-up: carved dragon crown')):
        im = RD.render(parts, eye, tgt, size=(1800, 1350), fov=40)
        label(im, lab).save(os.path.join(out, nm + '.png'))
        print(nm)
    p2 = RD.load_parts(stage_nif(5, spared=True))
    im = RD.render(p2, (55, -115, 200), (0, -20, 196), size=(1800, 1350), fov=40)
    label(im, 'Close-up: White Stag spared - shed antlers bound crossed with leather and an iron spike').save(os.path.join(out, 'closeup_spared.png'))

if 'compare' in which:
    old = os.path.join(HERE, 'work', 'old_stage5.nif')
    new = stage_nif(5)
    top = C.top_of(5) + 80; d = top * 1.05
    a = RD.render(RD.load_parts(old), (d * 0.95, -d * 1.25, top * 0.55 + 40), (0, 0, top * 0.46), size=(1000, 1400), fov=38)
    b = RD.render(RD.load_parts(new), (d * 0.95, -d * 1.25, top * 0.55 + 40), (0, 0, top * 0.46), size=(1000, 1400), fov=38)
    W = Image.new('RGB', (2000, 1400)); W.paste(label(a, 'Current (0.53.12): vanilla log, trophies and stones'), (0, 0)); W.paste(label(b, 'Redesign: all custom, carved, high-res'), (1000, 0))
    W.save(os.path.join(out, 'compare_current_vs_new.png'))
    print('compare')

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Offline renders of the 0.44.0 Trophy Board, full (six hides) and partly offered."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import foundation as F, trophyboard as TB, foundation_preview as FP
import render as RD

SLOT_X = (-50.0, 0.0, 50.0)
FULL = [('Grey', 1.0), ('Light', 1.25), ('Tawny', 0.95), ('Dark', 1.15), ('Grey', 1.1), ('Light', 1.0)]

def main(outdir, gen):
    os.makedirs(outdir, exist_ok=True)
    d = os.path.join(gen, 'meshes', 'Renzo', 'Hearthward')
    tp = os.path.join(outdir, '_ground_tb.nif'); FP.terrain(tp, 600, 0, slope_deg=0.0)
    def scene(n):
        sc = [dict(model=tp, pos=(0, 0, 0), yaw=0, scale=1), dict(model=os.path.join(d, 'TrophyBoard.nif'), pos=(0, 0, 0), yaw=0, scale=1)]
        for i, (look, k) in enumerate(FULL[:n]):
            sc.append(dict(model=os.path.join(d, 'Pelts', f'HWPeltHang{look}.nif'), pos=(SLOT_X[i % 3], TB.BAR_Y, TB.BAR_Z[i // 3]), yaw=0, scale=k))
        return sc
    asp = 1200 / 900
    views = {
        'a_front': (6, (RD.persp(40, asp, 5, 20000), RD.look_at((0, -420, 120), (0, 0, 110)))),
        'b_three_quarter': (6, (RD.persp(40, asp, 5, 20000), RD.look_at((260, -330, 170), (0, 0, 100)))),
        'c_side': (6, (RD.persp(40, asp, 5, 20000), RD.look_at((380, -40, 120), (0, 0, 110)))),
        'd_hide_close': (6, (RD.persp(35, asp, 2, 20000), RD.look_at((60, -120, 185), (0, -10, 150)))),
        'e_back': (6, (RD.persp(40, asp, 5, 20000), RD.look_at((-200, 380, 150), (0, 0, 110)))),
        'f_two_offered': (2, (RD.persp(40, asp, 5, 20000), RD.look_at((150, -380, 140), (0, 0, 110)))),
    }
    out = []
    for k, (n, v) in views.items():
        img = RD.render(scene(n), v, sun=(0.35, -0.55, 0.75))
        p = os.path.join(outdir, f'trophyboard_{k}.png'); img.save(p); out.append(p)
    return out

if __name__ == '__main__':
    for p in main(sys.argv[1], sys.argv[2]): print(p)

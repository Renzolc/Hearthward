# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Offline renders of the 0.44.0 foundation meshes on a levelled patch of grass that ramps back to a slope."""
import math, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import foundation as F
import render as RD

def terrain(path, R, top, slope_deg=14.0, flat_margin=380.0, ramp=512.0):  # flat_margin: PlinthMath kLevelMargin
    """ground: flat (z 0) to R+flat_margin, then a smoothstep back to a plane tilted slope_deg falling toward +y"""
    m = F.Mesh('Ground', ('textures\\landscape\\fieldgrass02.dds', ''), False)
    S = R + 1400; n = 90
    xs = np.linspace(-S, S, n)
    def h(x, y):
        land = -math.tan(math.radians(slope_deg)) * y
        d = math.hypot(x, y); flat = R + flat_margin
        w = 1.0 if d <= flat else max(0.0, 1 - (d - flat) / ramp)
        w = w * w * (3 - 2 * w)
        return land * (1 - w)
    Z = np.array([[h(x, y) for x in xs] for y in xs])
    for j in range(n - 1):
        for i in range(n - 1):
            ps = [(xs[i], xs[j], Z[j, i]), (xs[i + 1], xs[j], Z[j, i + 1]), (xs[i + 1], xs[j + 1], Z[j + 1, i + 1]), (xs[i], xs[j + 1], Z[j + 1, i])]
            a = np.array(ps); nrm = np.cross(a[1] - a[0], a[3] - a[0]); nrm /= np.linalg.norm(nrm)
            m.quad(ps, [tuple(nrm)] * 4, [(p[0] / 300, p[1] / 300) for p in ps], [(0.75, 0.8, 0.7, 1)] * 4)
    F.write(path, 'Ground', [m], [([(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)], F.M_DIRT, 'hull')])

def views(info, top):
    R, yL, yE = info['R'], info['yL'], info['yEnd']
    asp = 1200 / 900
    v = {}
    v['a_overview'] = (RD.persp(45, asp, 10, 20000), RD.look_at((R * 1.9, R * 2.3, top + R * 1.3), (0, R * 0.25, top - 60)))
    v['b_stairs_close'] = (RD.persp(45, asp, 5, 20000), RD.look_at((260, yL + 520, top + 60), (0, yL + 40, top - 70)))
    v['c_stairs_side'] = (RD.persp(40, asp, 5, 20000), RD.look_at((620, yL + 160, top + 20), (0, yL + 120, top - 70)))
    v['d_rim_junction_top'] = (RD.persp(40, asp, 5, 20000), RD.look_at((info['W'] * 0.5 + 10, yL - 60, top + 330), (info['W'] * 0.5 + 10, yL - 40, top)))
    v['e_rim_junction_close'] = (RD.persp(40, asp, 5, 20000), RD.look_at((info['W'] * 0.5 + 170, yL + 140, top + 90), (info['W'] * 0.5, info['Ro'] - 10, top - 10)))
    v['f_topdown'] = (RD.ortho(R * 1.25 * asp, R * 1.25, 10, 40000), RD.look_at((0, 0.01, top + 9000), (0, 0, 0), up=(0, 1, 0)))
    v['g_back_slope'] = (RD.persp(45, asp, 10, 20000), RD.look_at((-R * 1.6, -R * 2.2, top + R * 0.6), (0, 0, top - 140)))
    v['h_ring_close'] = (RD.persp(40, asp, 5, 20000), RD.look_at((-R * 0.9, -R * 0.9, top + 160), (-R * 0.70, -R * 0.70, top - 30)))
    return v

def main(outdir, gen, sizes=(1,), floors=None):
    os.makedirs(outdir, exist_ok=True)
    top = 86.0
    paths = []
    for s in sizes:
        meshes, shapes, info = F.build(s, 'Dirt')
        tp = os.path.join(outdir, f'_ground{s}.nif'); terrain(tp, info['R'], top)
        for f in (floors or F.SHIP_FLOORS):
            nifp = os.path.join(gen, 'meshes', 'Renzo', 'Hearthward', 'Foundation', f'HWFoundation{F.SIZE_NAMES[s]}{f}.nif')
            scene = [dict(model=tp, pos=(0, 0, 0), yaw=0, scale=1), dict(model=nifp, pos=(0, 0, top), yaw=0, scale=1)]
            vs = views(info, top)
            names = list(vs) if f in ('Dirt',) else ['a_overview', 'f_topdown']
            for k in names:
                img = RD.render(scene, vs[k], sun=(0.35, 0.55, 0.75))
                p = os.path.join(outdir, f'{F.SIZE_NAMES[s].lower()}_{f.lower()}_{k}.png'); img.save(p); paths.append(p)
    return paths

if __name__ == '__main__':
    out = sys.argv[1]; gen = sys.argv[2]
    sizes = tuple(int(x) for x in sys.argv[3].split(',')) if len(sys.argv) > 3 else (1,)
    for p in main(out, gen, sizes): print(p)

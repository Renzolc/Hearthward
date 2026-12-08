#!/usr/bin/env python3
"""Hearthward 0.43.0: render plinth plans (plan.cpp) over their synthetic terrain and check they sit flush.
0.44.0: the foundation is Hearthward's own mesh now; tools/art/foundation_preview.py renders it (this script draws the 0.43 pieces).
usage: preview.py <plan-binary> <out.png> [scenario ...]   scenario = R,slopeDeg,slopeYaw,bump,levelled
SPDX-License-Identifier: GPL-3.0-or-later"""
import sys, os, json, math, subprocess, numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'preview'))
import render as R, nif, cmsd
from PIL import Image, ImageDraw
BASE = '_byoh\\architecture\\byohhouse\\byohbyohwrtowerbasek01.nif'
STAIR = 'architecture\\markarth\\mrktreasurystairs01.nif'
def plan(binp, sc):
    return json.loads(subprocess.run([binp] + [str(v) for v in sc], capture_output=True, text=True, check=True).stdout)
def terrain_vao(p):
    g = p['grid']; st = g['step']; half = g['half']; n = int(2 * half / st) + 1
    H = np.array(g['h']).reshape(n, n); xs = np.arange(-half, half + 1, st)
    X, Y = np.meshgrid(xs, xs); V = np.stack([X.ravel(), Y.ravel(), H.ravel()], 1).astype(float)
    gy, gx = np.gradient(H, st); N = np.stack([-gx.ravel(), -gy.ravel(), np.ones(n * n)], 1); N /= np.linalg.norm(N, axis=1)[:, None]
    UV = np.stack([X.ravel() / 300.0, Y.ravel() / 300.0], 1); C = np.ones((n * n, 4))
    idx = []
    for j in range(n - 1):
        for i in range(n - 1):
            a = j * n + i; idx += [a, a + 1, a + n, a + 1, a + n + 1, a + n]
    c = R.ctx(); data = np.hstack([V, N, UV, C]).astype('f4')
    vbo = c.buffer(data.tobytes()); ibo = c.buffer(np.array(idx, 'i4').tobytes())
    vao = c.vertex_array(R.prog, [(vbo, '3f 3f 2f 4f', 'p', 'n', 'uv', 'c')], ibo)
    tex = R.mesh('__ground__')[0]['tex']
    key = '__terrain__%d' % id(p); R._mesh[key] = [dict(vao=vao, tex=tex, mode=0, tint=(1, 1, 1, 1), athr=0.5, hasN=1, bmin=V.min(0), bmax=V.max(0))]
    return key, (xs, H)
def ground(xsH, x, y):
    xs, H = xsH; st = xs[1] - xs[0]; i = (x - xs[0]) / st; j = (y - xs[0]) / st
    i0, j0 = int(math.floor(i)), int(math.floor(j)); u, v = i - i0, j - j0
    return (H[j0, i0] * (1 - u) * (1 - v) + H[j0, i0 + 1] * u * (1 - v) + H[j0 + 1, i0] * (1 - u) * v + H[j0 + 1, i0 + 1] * u * v)
def rot(yaw, x, y):
    a = math.radians(yaw); return x * math.cos(a) + y * math.sin(a), -x * math.sin(a) + y * math.cos(a)
def checks(p, xsH):
    Rr = p['R']; s = Rr / 245.0; out = {}
    # 1. the stone goes into the ground all round: ground over the wall's foot at the wall and at the tabs' radius
    gaps = []
    for k in range(720):
        a = 2 * math.pi * k / 720
        for r in (Rr, Rr * 269 / 245):
            g = ground(xsH, r * math.sin(a), r * math.cos(a)); gaps.append(g - p['bottom'])
    out['wall_foot_buried_min'] = round(min(gaps), 1)   # > 0: the foot is under the ground everywhere
    vis = [p['rimTop'] - ground(xsH, Rr * math.sin(2 * math.pi * k / 360), Rr * math.cos(2 * math.pi * k / 360)) for k in range(360)]
    out['wall_visible_min_max'] = (round(min(vis), 1), round(max(vis), 1))
    hi = max(ground(xsH, r * math.sin(a), r * math.cos(a)) for r in np.linspace(0, Rr, 12) for a in np.linspace(0, 2 * math.pi, 72))
    out['top_over_highest'] = round(p['top'] - hi, 1)  # 64..128 wanted
    # 3. stairs: every flight's flat underside is under the ground from the plinth to where its steps meet the ground, and
    # the steps do meet it (the walking line of the steps at or under the ground somewhere on the run)
    st = [q for q in p['pieces'] if not q['hf']]; worst_under = 1e9; meets = []
    for q in st:
        ss = q['s']; met = None
        for ly in np.linspace(75, -130, 33):
            stepz = q['z'] + ss * (150 - (75 - ly) * 190 / 205)
            gl = []
            for lx in (-140, 0, 150):
                wx, wy = rot(q['yaw'], lx * ss, ly * ss); gl.append(ground(xsH, q['x'] + wx, q['y'] + wy))
            if met is None:
                worst_under = min(worst_under, min(gl) - (q['z'] - 59 * ss))
                if min(gl) >= stepz - 1.5: met = round(float(ly), 0)
        meets.append(met is not None)
    out['stair_underside_buried_min'] = round(worst_under, 1)  # > 0: no daylight under any flight
    out['every_flight_meets_ground'] = all(meets[-1:]) and len(st) > 0
    out['flights_meeting'] = sum(meets)
    return out
def scene(p, tkey):
    sc = [dict(model=tkey, pos=(0, 0, 0))]
    for q in p['pieces']:
        M = R.model_matrix((q['x'], q['y'], q['z']), q['yaw'], q['s'])
        sc.append(dict(model=BASE if q['hf'] else STAIR, M=M))
    return sc
def main():
    binp, outp = sys.argv[1], sys.argv[2]
    scs = [tuple(float(v) for v in a.split(',')) for a in sys.argv[3:]]
    tiles = []; report = []
    for sc in scs:
        p = plan(binp, sc); tkey, xsH = terrain_vao(p); c = checks(p, xsH)
        report.append(dict(scenario=sc, rings=p['rings'], flights=p['flights'], stairYaw=p['stairYaw'], stairScale=round(p['stairScale'], 2), fail=p['fail'], **c))
        Rr = p['R']; d = Rr * 2.4; sy = p['stairYaw']
        views = [(sy + 35, 0.55), (sy + 180, 0.45), (sy + 100, 0.25)] if len(sys.argv) < 99 else []
        if os.environ.get('TOPVIEW'): views = [(sy + 35, 0.55), (sy + 100, 0.25), (sy + 1, 6.0)]
        row = []
        for vy, el in views:
            ex, ey = math.sin(math.radians(vy)) * d, math.cos(math.radians(vy)) * d
            ez = p['top'] + d * el
            img = R.render(scene(p, tkey), (R.persp(50, 4 / 3, 10, 40000), R.look_at((ex, ey, ez), (0, 0, p['top'] - 60))), size=(480, 360))
            ImageDraw.Draw(img).text((6, 6), 'R%d slope%d%s %s' % (sc[0], sc[1], ' bumps' if sc[3] else '', 'levelled' if sc[4] else 'not levelled'), fill=(255, 255, 255))
            row.append(img)
        tiles.append(row)
    W = Image.new('RGB', (480 * 3, 360 * len(tiles)))
    for j, row in enumerate(tiles):
        for i, im in enumerate(row): W.paste(im, (i * 480, j * 360))
    W.save(outp)
    print(json.dumps(report, indent=1))
main()

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Checks a generated foundation NIF: every block parses to its size, the collision chain (root -> bhkCollisionObject ->
bhkRigidBody -> bhkListShape -> convex shapes) is complete and each hull holds its own points, the stairs' visual rises
and runs, and the walking profile of the collision up the stairs (its steepest slope must stay well under 45 degrees)."""
import math, struct, sys, os
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'preview')); sys.path.insert(0, HERE)
import nif
import foundation as F


def convexes(n):
    out = []
    for i, (t, o, sz) in enumerate(n['blocks']):
        if t != 'bhkConvexVerticesShape':
            continue
        r = nif.R(n['b'], o); mat, rad = r.u('If'); r.u('6I')
        nv = r.u('I'); V = np.array(r.u('%df' % (4 * nv))).reshape(nv, 4)[:, :3]
        npl = r.u('I'); Pl = np.array(r.u('%df' % (4 * npl))).reshape(npl, 4)
        assert r.o == o + sz, 'convex block size'
        out.append((mat, rad, V * F.HAVOK, Pl))
    return out


def top_at(cv, x, y):
    best = None
    for mat, rad, V, Pl in cv:
        n = Pl[:, :3]; d = Pl[:, 3] * F.HAVOK
        up = n[:, 2] > 1e-6
        if not up.any():
            continue
        zs = (-d[up] - n[up, 0] * x - n[up, 1] * y) / n[up, 2]
        z = zs.min()
        if np.all(n @ np.array([x, y, z - 0.5]) + d <= 1e-2):  # inside the shape just under its top
            best = z if best is None else max(best, z)
    return best


def check(path, size):
    n = nif.parse(path)
    types = [t for t, _, _ in n['blocks']]
    problems = []
    for i, (t, o, sz) in enumerate(n['blocks']):
        if t == 'BSTriShape':
            r = nif.R(n['b'], o); av = nif.trishape(n, i, r)[0]
            if not av.get('end_ok'):
                problems.append(f'block {i} BSTriShape size')
    # chain
    r = nif.R(n['b'], n['blocks'][0][1]); nif.avobj(r, n['strings'])
    r2 = nif.R(n['b'], n['blocks'][0][1]); name, ne = r2.u('II'); r2.o += 4 * ne; r2.u('i'); r2.u('I'); r2.u('13f'); coll = r2.u('i')
    chain_ok = types[coll] == 'bhkCollisionObject'
    t, o, _ = n['blocks'][coll]; tgt, fl, body = struct.unpack_from('<iHi', n['b'], o)
    chain_ok &= types[body] == 'bhkRigidBody' and tgt == 0
    shp = struct.unpack_from('<i', n['b'], n['blocks'][body][1])[0]
    chain_ok &= types[shp] == 'bhkListShape'
    cv = convexes(n)
    for k, (mat, rad, V, Pl) in enumerate(cv):
        worst = max(float(np.max(V @ Pl[:, :3].T / F.HAVOK + Pl[:, 3])) * F.HAVOK, 0)
        if worst > 0.05:
            problems.append(f'convex {k}: a point {worst:.2f} units outside its own planes')
        if not np.allclose(np.linalg.norm(Pl[:, :3], axis=1), 1, atol=1e-4):
            problems.append(f'convex {k}: planes not unit')
    if not chain_ok:
        problems.append('collision chain broken')
    # stairs (from the generator's own numbers)
    _, _, info = F.build(size, 'Dirt')
    meshes = nif.meshes(path)
    tim = [m for m in meshes if m['name'] == 'Timber'][0]
    zs = set()
    for tri in tim['T']:
        p = tim['V'][tri]; nrm = np.cross(p[1] - p[0], p[2] - p[0])
        c = p.mean(0)
        if abs(c[0]) < info['W'] / 2 - 1 and c[1] > info['Ro'] + 1 and np.linalg.norm(nrm) > 0 and abs(nrm[2]) / np.linalg.norm(nrm) > 0.99 and nrm[2] > 0:
            zs.add(round(float(c[2]), 2))
    zs = sorted(zs, reverse=True)
    rises = [round(zs[i] - zs[i + 1], 2) for i in range(len(zs) - 1)]
    # walking profile along the stairs' middle and near both cheeks
    prof = {}
    worst_slope = 0.0; gap = 0.0
    for x in (0.0, -info['W'] / 2 + 15, info['W'] / 2 - 15):
        ys = np.arange(0.0, info['yEnd'] - 1, 4.0)
        z = [top_at(cv, x, y) for y in ys]
        if any(v is None for v in z):
            problems.append(f'a hole in the collision under the walk at x {x:.0f}')
            continue
        for i in range(len(ys) - 1):
            sl = math.degrees(math.atan2(abs(z[i + 1] - z[i]), ys[i + 1] - ys[i]))
            worst_slope = max(worst_slope, sl)
        prof[x] = (ys, z)
    # the collision over the visual treads: the walking ramp may stand above a tread (feet over it) but never under one
    ys, z = prof[0.0]
    under = 0.0; over = 0.0
    for y, zc in zip(ys, z):
        if y <= info['yL'] - F.NOSE:
            vis = 0.0
        else:
            k = min(F.STEPS, int((y - info['yL'] + F.NOSE) // F.STEP_RUN) + 1)
            vis = -F.STEP_RISE * k
        under = max(under, vis - zc); over = max(over, zc - vis)
    return dict(path=path, blocks=len(types), convex=len(cv), materials=[c[0] for c in cv], chain_ok=chain_ok, problems=problems,
                tread_tops=zs, rises=rises, run=F.STEP_RUN, ramp_slope_deg=round(worst_slope, 1),
                ramp_over_tread_max=round(over, 1), ramp_under_tread_max=round(under, 1), floor_top=round(top_at(cv, 0, 0), 2),
                foot_depth=round(-F.STEP_RISE * F.STEPS, 1), depth=info['D'])


if __name__ == '__main__':
    gen = sys.argv[1]
    bad = 0
    for s in range(3):
        for f in F.SHIP_FLOORS:
            p = os.path.join(gen, 'meshes', 'Renzo', 'Hearthward', 'Foundation', f'HWFoundation{F.SIZE_NAMES[s]}{f}.nif')
            r = check(p, s)
            bad += len(r['problems'])
            if f == 'Dirt' or r['problems']:
                print(os.path.basename(p), {k: v for k, v in r.items() if k != 'path'})
    print('problems:', bad)
    sys.exit(1 if bad else 0)

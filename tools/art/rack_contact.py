# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.52.0 "nothing floats": for every part of the Trophy Rack (tools/art/trophyrack.py CONTACTS) the gap to what holds it and how
far it sinks in. Each part's triangles are sampled densely (every vertex plus a barycentric grid at most ~0.35 units apart);
each sample's signed distance to the holder (boxes, shield discs, the ground plane z = 0) is exact.
  gap  = the smallest signed distance if it is positive (0 when the part touches or enters the holder)
  sink = how deep the deepest sample is inside the holder
Contact passes when gap <= 0.5 and sink <= 1.0 (the frame's joints are seated 1.0 on purpose).
usage: rack_contact.py [--strict]   prints the table; exit 1 if any part fails"""
import os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import trophyrack as TR


def samples(V, Tr, step=0.35):
    pts = [V[np.unique(Tr)]]
    for a, b, c in Tr:
        A, Bp, C = V[a], V[b], V[c]
        L = max(np.linalg.norm(Bp - A), np.linalg.norm(C - A), np.linalg.norm(C - Bp))
        n = int(min(60, max(1, np.ceil(L / step))))
        i, j = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); k = (i + j) <= n
        u, v = i[k] / n, j[k] / n
        pts.append(A + np.outer(u, Bp - A) + np.outer(v, C - A))
    return np.vstack(pts)


def sd_box(P, lo, hi):
    lo, hi = np.array(lo), np.array(hi); c = (lo + hi) / 2; h = (hi - lo) / 2
    q = np.abs(P - c) - h
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0)


def sd_disc(P, cx, cz, r, y0, y1):
    rad = np.hypot(P[:, 0] - cx, P[:, 2] - cz) - r
    ax = np.maximum(y0 - P[:, 1], P[:, 1] - y1)
    q = np.stack([rad, ax], 1)
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0)


def sd_prism(P, poly, y0, y1):
    """a convex outline (x, z) extruded between y0 and y1"""
    Q = np.array(poly, float); X = P[:, [0, 2]]
    dmin = np.full(len(P), np.inf); inside = np.ones(len(P), bool); c = Q.mean(0)
    for i in range(len(Q)):
        a, b = Q[i], Q[(i + 1) % len(Q)]; e = b - a
        t = np.clip(((X - a) @ e) / (e @ e), 0, 1); dmin = np.minimum(dmin, np.linalg.norm(X - (a + np.outer(t, e)), axis=1))
        nrm = np.array([e[1], -e[0]]); nrm = nrm if (c - a) @ nrm < 0 else -nrm
        inside &= ((X - a) @ nrm) <= 0
    d2 = np.where(inside, -dmin, dmin)
    ax = np.maximum(y0 - P[:, 1], P[:, 1] - y1)
    q = np.stack([d2, ax], 1)
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0)


def sd(P, t):
    if t[0] == 'prism': return sd_prism(P, *t[1:])
    if t[0] == 'box': return sd_box(P, t[1], t[2])
    if t[0] == 'disc': return sd_disc(P, *t[1:])
    if t[0] == 'ground': return P[:, 2]
    raise ValueError(t)


def measure():
    base, slots, boxes = TR.build()
    rows = []
    for c in TR.CONTACTS:
        m = c['mesh']; V = np.array(m.V, float); Tr = np.array(m.T[c['t0']:c['t1']], int)
        P = samples(V, Tr)
        d = np.min([sd(P, t) for t in c['targets']], 0)
        gap = max(0.0, float(d.min())); sink = max(0.0, float(-d.min()))
        ok = gap <= 0.5 and sink <= 1.0 + 1e-6
        rows.append((c['name'], gap, sink, ok, len(P)))
    return rows, base, slots


def solids():
    """everything solid on the rack, for the clearance check (nothing may pass into a piece that does not hold it)"""
    out = {}
    for sx, side in ((-1, 'left'), (1, 'right')):
        cx = sx * TR.POST_X
        out[f'{side} post'] = ('box', (cx - TR.POST_H, -TR.POST_H, TR.FOOT_H), (cx + TR.POST_H, TR.POST_H, TR.POST_TOP + TR.CAP_H))
    for z, nm in zip(TR.BARS, ('upper bar', 'lower bar')):
        out[nm] = ('box', (-TR.IN, TR.BAR_Y[0], z - TR.BAR_HALF), (TR.IN, TR.BAR_Y[1], z + TR.BAR_HALF))
    out['shelf'] = ('box', (-TR.IN, TR.SHELF_Y[0], TR.APRON_Z[0]), (TR.IN, TR.SHELF_Y[1], TR.SHELF_TOP))
    out['top beam (lowest edge)'] = ('box', (-TR.IN, TR.BEAM_Y[0], TR.BEAM_Z[0]), (TR.IN, TR.BEAM_Y[1], TR.BEAM_Z[1]))
    for c in TR.CONTACTS:
        for t in c['targets']:
            if t[0] in ('disc', 'prism'): out[c['name'].split(':')[0] + ' shield'] = t
    for i, x in enumerate(TR.TOTEM_X):
        out[f'Totem{TR.TOTEMS[i]} tablet'] = ('box', (x - TR.TABLET_W / 2, TR.TABLET_Y[0], TR.SHELF_TOP), (x + TR.TABLET_W / 2, TR.TABLET_Y[1], TR.SHELF_TOP + TR.TABLET_H))
    return out


def clearance(slots):
    """for each trophy: the deepest it goes into any solid other than its holders (0 = it only touches what holds it)"""
    S = solids(); rows = []
    holders = {}
    for c in TR.CONTACTS:
        holders.setdefault(id(c['mesh']), []).extend(c['targets'])
    for key, ms in slots.items():
        for m in ms:
            V = np.array(m.V, float); P = samples(V, np.array(m.T, int), 0.7)
            worst = (0.0, '-')
            for nm, t in S.items():
                if t in holders.get(id(m), []) or nm.startswith(key) or (key == 'WhiteStag' and nm.startswith('Stag')): continue
                d = float(sd(P, t).min())
                if -d > worst[0]: worst = (-d, nm)
            rows.append((f'{key}: {m.name}', worst[0], worst[1]))
    return rows


def main():
    rows, base, slots = measure()
    w = max(len(r[0]) for r in rows)
    print(f"{'part -> holder':<{w}}  {'gap':>6}  {'sink':>6}  result")
    for n, g, s, ok, k in rows:
        print(f'{n:<{w}}  {g:6.2f}  {s:6.2f}  {"ok" if ok else "FAIL"}')
    fails = [r for r in rows if not r[3]]
    print()
    print('clearance: deepest pass into anything that does not hold it (must be 0.00)')
    for n, d, what in clearance(slots):
        print(f'{n:<{w}}  {d:6.2f}  {what}')
        if d > 0.05: fails.append(n)
    fb, fs = TR.tri_count(base, slots)
    print(f'{len(rows)} parts, {len(fails)} failing; tris frame {fb}, slots {sum(fs.values())}, total {fb + sum(fs.values())}')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())

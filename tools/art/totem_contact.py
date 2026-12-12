# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.53.0 "nothing floats, nothing sinks" for the Hunter's Totem (tools/art/totempole.py CONTACTS): for every piece the gap
to what holds it and how far it goes in (the same exact signed distances as rack_contact.py, plus the pole's 16-sided log,
and the standing stones as meshes). Pass: gap <= 0.5 and sink <= 1.0 (pegs are driven 1.0 into the log on purpose).
The standing stones keep vanilla's own ground line (dlc2stonecircle01: z = 0 is the ground, the root below it is buried):
their row shows the buried depth and passes when the stone's cross-section at z = 0 is solid (no gap under it).
Also: the base's lowest point (must be z = 0) and a clearance pass (no trophy goes into a solid that does not hold it).
usage: totem_contact.py   prints the table; exit 1 if anything fails"""
import os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import totempole as TP
import rack_contact as RC


def sd_polyz(P, poly, z0, z1):
    Q = np.array(poly, float); X = P[:, :2]
    dmin = np.full(len(P), np.inf); inside = np.ones(len(P), bool); c = Q.mean(0)
    for i in range(len(Q)):
        a, b = Q[i], Q[(i + 1) % len(Q)]; e = b - a
        t = np.clip(((X - a) @ e) / (e @ e), 0, 1); dmin = np.minimum(dmin, np.linalg.norm(X - (a + np.outer(t, e)), axis=1))
        nrm = np.array([e[1], -e[0]]); nrm = nrm if (c - a) @ nrm < 0 else -nrm
        inside &= ((X - a) @ nrm) <= 0
    d2 = np.where(inside, -dmin, dmin)
    ax = np.maximum(z0 - P[:, 2], P[:, 2] - z1)
    q = np.stack([d2, ax], 1)
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0)


def sd(P, t):
    if t[0] == 'polyz':
        return sd_polyz(P, *t[1:])
    return RC.sd(P, t)


def nearest(A, B, chunk=2000):
    best = np.full(len(A), np.inf)
    for i in range(0, len(B), chunk):
        d = np.linalg.norm(A[:, None, :] - B[None, i:i + chunk, :], axis=2).min(1); best = np.minimum(best, d)
    return best


def measure():
    base, slots, crowns, boxes, stones = TP.build()
    rows = []
    for c in TP.CONTACTS:
        m = c['mesh']; V = np.array(m.V, float); Tr = np.array(m.T[c['t0']:c['t1']], int)
        P = RC.samples(V, Tr)
        if c['kind'] == 'buried':
            # the stone at the ground plane: its section at z = 0 (samples within 0.5 of it) and its deepest point
            near0 = np.abs(P[:, 2]) < 0.5
            rows.append((c['name'], 0.0 if near0.any() else float(P[:, 2].min()), float(-P[:, 2].min()), bool(near0.any()), 'buried'))
            continue
        if c['kind'] == 'stone':
            loc = c['local']; st = stones[c['targets'][0][1]]
            S = TP.TR.surface_points(st['V'], st['T'], 0.35)
            Sl = (S - np.array([*loc['c'], 0.0])) @ loc['Rl']
            Sl = Sl[:, [0, 1, 2]]
            dsd = RC.sd_prism(Sl, loc['poly'], loc['y0'], loc['y1'])     # the stone's surface against the tablet (analytic)
            gap = max(0.0, float(dsd.min())); sink = max(0.0, float(-dsd.min()))
            rows.append((c['name'], gap, sink, gap <= 0.5 and sink <= 1.0 + 1e-6, 'rest'))
            continue
        d = np.min([sd(P, t) for t in c['targets']], 0)
        gap = max(0.0, float(d.min())); sink = max(0.0, float(-d.min()))
        rows.append((c['name'], gap, sink, gap <= 0.5 and sink <= 1.0 + 1e-6, 'rest'))
    return rows, base, slots, crowns


def solids():
    out = {}
    out['log (full height)'] = ('polyz', tuple(TP.poly(TP.R)), TP.FOOT_H, TP.top_of(5))
    for k in range(6):
        z = TP.top_of(k)
        out[f'collar {k}'] = ('polyz', tuple(TP.poly(TP.R + TP.COLLAR_W)), z - TP.COLLAR_H, z)
    return out


def clearance(slots):
    S = solids(); holders = {}
    for c in TP.CONTACTS:
        holders.setdefault(id(c['mesh']), []).extend(c['targets'])
    rows = []
    for key, ms in slots.items():
        if key.startswith('Totem'):
            continue
        for m in ms:
            if 'Log' in m.name or 'Collar' in m.name:
                continue
            V = np.array(m.V, float); P = RC.samples(V, np.array(m.T, int), 0.7)
            worst = (0.0, '-')
            for nm, t in S.items():
                if any(t == h for h in holders.get(id(m), [])):
                    continue
                if nm == 'log (full height)' and any(h[0] == 'polyz' for h in holders.get(id(m), [])):
                    continue          # held by the log face: its own contact row measures that
                dd = float(sd(P, t).min())
                if -dd > worst[0]:
                    worst = (-dd, nm)
            rows.append((f'{key}: {m.name}', worst[0], worst[1]))
    return rows


def main():
    rows, base, slots, crowns = measure()
    w = max(len(r[0]) for r in rows)
    print(f"{'part -> holder':<{w}}  {'gap':>6}  {'sink':>6}  result")
    fails = []
    for n, g, s, ok, kind in rows:
        res = ('ok' if ok else 'FAIL') + (' (buried root, vanilla ground line)' if kind == 'buried' else '')
        print(f'{n:<{w}}  {g:6.2f}  {s:6.2f}  {res}')
        if not ok:
            fails.append(n)
    zmin = min(float(np.array(m.V)[:, 2].min()) for m in base if m.name != 'TotemStones')
    print(f'\nbase lowest point (footing, stump): z = {zmin:.2f} (must be 0.00)')
    if abs(zmin) > 1e-4:
        fails.append('base z')
    print('\nclearance: deepest pass of a trophy into a solid that does not hold it (must be 0.00)')
    for n, d, what in clearance(slots):
        print(f'{n:<{w}}  {d:6.2f}  {what}')
        if d > 0.05:
            fails.append(n)
    print(f'\n{len(rows)} contacts, {len(fails)} failing')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())

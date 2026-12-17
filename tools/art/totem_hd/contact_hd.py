# SPDX-License-Identifier: GPL-3.0-or-later
"""'nothing floats, nothing sinks' for the HD totem (totem_hd.CONTACTS / CLEAR), the same pass rule as tools/art/totem_contact.py:
gap <= 0.5 and sink <= 1.0. Holders: the carved log (its real displaced radius), another mesh (nearest surface point, signed by
its face normal), the ground, the top of a level (caps). Clearance: no trophy goes into the log where nothing holds it
(pieces the log holds may sink up to 1.0, everything else 0.05). usage: contact_hd.py   exit 1 on any failure"""
import os, sys, math
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
import totem_hd as TH, totem_cfg as C
from scipy.spatial import cKDTree


def samples(m, t0, t1):
    T = m.T[t0:t1]; V = m.V
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    return np.vstack([a, b, c, (a + b + c) / 3, (a + b) / 2, (b + c) / 2, (c + a) / 2])


def pole_sd(P):
    th = np.arctan2(P[:, 0], -P[:, 1]); r = np.hypot(P[:, 0], P[:, 1])
    z = np.clip(P[:, 2], C.FOOT_H, C.top_of(5))
    return r - TH.surf_r(th, z)


def mesh_sd(P, m, t0, t1):
    T = m.T[t0:t1]; V = m.V
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    fn = np.cross(b - a, c - a); fn /= np.maximum(np.linalg.norm(fn, axis=1)[:, None], 1e-12)
    area = 0.5 * np.linalg.norm(np.cross(b - a, c - a), axis=1)
    ns = np.clip(np.ceil(area / 0.02).astype(int), 3, 4000)
    idx = np.repeat(np.arange(len(T)), ns)
    rng = np.random.default_rng(1); u = rng.random(len(idx)); v = rng.random(len(idx)); f = u + v > 1; u[f] = 1 - u[f]; v[f] = 1 - v[f]
    S = a[idx] + (b[idx] - a[idx]) * u[:, None] + (c[idx] - a[idx]) * v[:, None]; Nn = fn[idx]
    S = np.vstack([S, a, b, c]); Nn = np.vstack([Nn, fn, fn, fn])
    d, i = cKDTree(S).query(P)
    return np.sign(np.sum((P - S[i]) * Nn[i], 1)) * d


def main():
    base, slots, crowns, boxes, stones, D = TH.build()
    rows = []; fails = []
    pole_held = set()
    for c in TH.CONTACTS:
        m = c['mesh']; P = samples(m, c['t0'], c['t1']); h = c['holder']
        if h[0] == 'pole':
            if 'cap' in c['name']:
                k = int(c['name'].split()[1].rstrip(':')); ztop = C.top_of(k)
                inner = np.hypot(P[:, 0], P[:, 1]) < C.R
                d = P[inner, 2] - ztop
            else:
                d = pole_sd(P); pole_held.add(id(m))
        elif h[0] == 'ground':
            d = P[:, 2]
        elif h[0] == 'mesh_z':
            d = P[:, 2] - h[1]
        elif h[0] == 'buried':
            near0 = np.abs(P[:, 2]) < 0.6
            rows.append((c['name'], 0.0, float(-P[:, 2].min()), bool(near0.any()), 'buried')); continue
        else:
            d = mesh_sd(P, h[1], h[2], h[3])
        gap = max(0.0, float(d.min())); sink = max(0.0, float(-d.min()))
        if c.get('kind') == 'through':
            rows.append((c['name'], gap, sink, gap <= 0.5, 'through')); continue
        rows.append((c['name'], gap, sink, gap <= 0.5 and sink <= 1.0 + 0.05, 'rest'))
    w = max(len(r[0]) for r in rows)
    print(f"{'part -> holder':<{w}}  {'gap':>6}  {'sink':>6}  result")
    for n, g, s, ok, kind in rows:
        print(f"{n:<{w}}  {g:6.2f}  {s:6.2f}  {'ok' if ok else 'FAIL'}{' (root buried below the ground line)' if kind == 'buried' else (' (wraps round / passes through it by design)' if kind == 'through' else '')}")
        if not ok: fails.append(n)
    zmin = min(float(m.V[:, 2].min()) for m in base if not m.name.startswith('TotemStones'))
    print(f'\nbase lowest point (footing, stump): z = {zmin:.2f} (must be 0.00)')
    if abs(zmin) > 1e-3: fails.append('base z')
    print('\nclearance: deepest pass into the carved log (held by the log: up to 1.00 allowed; free pieces: 0.05)')
    for n, m, t0, t1 in TH.CLEAR:
        P = samples(m, t0, t1)
        ztop = C.top_of(int(n.split()[1].rstrip(':'))) if n.startswith('crown') else C.top_of(5)
        r = np.hypot(P[:, 0], P[:, 1]); near = (r < C.R + 6) & (P[:, 2] > C.FOOT_H) & (P[:, 2] < ztop)
        dd = float(-pole_sd(P[near]).min()) if near.any() else 0.0; dd = max(0.0, dd)
        lim = 1.05 if id(m) in pole_held else 0.05
        print(f'{n:<{w}}  {dd:6.2f}  {"ok" if dd <= lim else "FAIL"}')
        if dd > lim: fails.append('clear ' + n)
    print(f'\n{len(rows)} contacts, {len(fails)} failing' + (': ' + ', '.join(fails) if fails else ''))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.44.0 Hearthward's own Trophy Board and the hides that hang on it (vanilla textures by path only).

The board: two round log posts staked into the ground with carved, tapered tops, two log crossbars lashed to them (hides hang
from both), a small plank gable roof over the top and a pair of braces; timber in the foundation's style. Collision: a convex
box round each post, each crossbar and the roof. Front is -y (where you stand to offer pelts).

The hides: one sheet each, draped over the crossbar (origin at the bar's centre) and hanging down in front of it, cut out by
the vanilla pelt texture's alpha (alpha test, no blending), double sided, lit like any static: no emissive, no soft or rim
lighting, true normals. Four looks (the fur side of the vanilla pelt atlas, in four tints: grey wolf, pale, dark bear, tawny fox / sabre)."""
import math, os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import foundation as F
import havok_boxes as HB

T = 'textures\\'
TEX_POST = (T + 'architecture\\farmhouse\\WoodPost02.dds', T + 'architecture\\farmhouse\\WoodPost02_n.dds')
TEX_PLANK = F.TEX_TIMBER
TEX_PELT = (T + 'architecture\\farmhouse\\Pelt01.dds', T + 'architecture\\farmhouse\\Pelt01_n.dds')
POST_X, POST_R, POST_TOP = 88.0, 7.5, 200.0
BAR_Z = (175.0, 100.0)
BAR_R = 5.0
BAR_X = 102.0
BAR_Y = -POST_R - BAR_R + 1.5   # the bars sit just in front of the posts
WRAP = BAR_R + 0.4             # hides scale 0.93..1.25 and stay on the bar
ROOF_RIDGE, ROOF_EAVE, ROOF_HALF_D, ROOF_HALF_W = 212.0, 190.0, 30.0, 112.0
PELT_W, PELT_H = 50.0, 54.0
WOOD_C = (0.62, 0.56, 0.5, 1.0)
DARK_C = (0.32, 0.27, 0.22, 1.0)


def log(m, p0, p1, r, c, n=10, rep=48.0, taper=None):
    """a round log from p0 to p1 (u round it, v along it)"""
    p0, p1 = np.array(p0, float), np.array(p1, float)
    ax = p1 - p0; L = np.linalg.norm(ax); ax /= L
    ref = np.array([0, 0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0, 0])
    e1 = np.cross(ax, ref); e1 /= np.linalg.norm(e1); e2 = np.cross(ax, e1)
    r1 = r if taper is None else taper
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        d0 = math.cos(a0) * e1 + math.sin(a0) * e2; d1 = math.cos(a1) * e1 + math.sin(a1) * e2
        ps = [p0 + d0 * r, p1 + d0 * r1, p1 + d1 * r1, p0 + d1 * r]
        m.quad([tuple(q) for q in ps], [tuple(d0), tuple(d0), tuple(d1), tuple(d1)],
               [(i / n, 0), (i / n, L / rep), ((i + 1) / n, L / rep), ((i + 1) / n, 0)], [c] * 4)
    return e1, e2


def cap(m, centre, normal, r, c, n=10, apex=None):
    """close a log's end: flat, or a carved point (apex)"""
    centre = np.array(centre, float); normal = np.array(normal, float); normal /= np.linalg.norm(normal)
    ref = np.array([0, 0, 1.0]) if abs(normal[2]) < 0.9 else np.array([1.0, 0, 0])
    e1 = np.cross(normal, ref); e1 /= np.linalg.norm(e1); e2 = np.cross(normal, e1)
    tip = centre + normal * (apex or 0.0)
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        q0 = centre + r * (math.cos(a0) * e1 + math.sin(a0) * e2); q1 = centre + r * (math.cos(a1) * e1 + math.sin(a1) * e2)
        nn = np.cross(q1 - q0, tip - q0) if apex else normal
        if np.dot(nn, normal) < 0: nn = -nn
        nn = nn / max(np.linalg.norm(nn), 1e-9)
        ii = [m.vert(tuple(q), tuple(nn), uv, c) for q, uv in ((q0, (i / n, 0)), (q1, ((i + 1) / n, 0)), (tip, ((i + 0.5) / n, 0.15)))]
        m._face(*ii)


def box(m, lo, hi, c, rep=96.0):
    lo, hi = np.array(lo, float), np.array(hi, float)
    x0, y0, z0 = lo; x1, y1, z1 = hi
    faces = [((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), (0, -1, 0), lambda p: (p[0] / rep, -p[2] / rep)),
             ((x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1), (0, 1, 0), lambda p: (p[0] / rep, -p[2] / rep)),
             ((x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1), (-1, 0, 0), lambda p: (p[1] / rep, -p[2] / rep)),
             ((x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1), (1, 0, 0), lambda p: (p[1] / rep, -p[2] / rep)),
             ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (0, 0, 1), lambda p: (p[0] / rep, p[1] / rep)),
             ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (0, 0, -1), lambda p: (p[0] / rep, p[1] / rep))]
    for a, b, cc, d, n, uvf in faces:
        m.flat_quad([a, b, cc, d], n, uvf, c)


def board():
    wood = F.Mesh('Posts', TEX_POST, False); plank = F.Mesh('Roof', TEX_PLANK, False); lash = F.Mesh('Lashings', TEX_POST, False)
    for sx in (-1, 1):
        x = sx * POST_X
        log(wood, (x, 0, -24), (x, 0, POST_TOP), POST_R, WOOD_C, n=12)
        cap(wood, (x, 0, POST_TOP), (0, 0, 1), POST_R, WOOD_C, n=12, apex=9.0)       # the carved point (under the roof's ridge)
        cap(wood, (x, 0, POST_TOP - 18), (0, 0, 1), POST_R + 1.5, DARK_C, n=12)      # a carved ring under it
        log(wood, (x, 0, POST_TOP - 18), (x, 0, POST_TOP - 14), POST_R + 1.5, DARK_C, n=12, rep=12.0)
        # braces from the post's foot outward (sturdier stance)
        for sy in (-1, 1):
            log(wood, (x + sx * 2, sy * 34, -6), (x, sy * 3, 62), 3.6, WOOD_C, n=8)
        for z in BAR_Z:  # rope lashings where the bars cross the posts
            for dz in (-6.5, 6.5):
                log(lash, (x, 0, z + dz - 2), (x, 0, z + dz + 2), POST_R + 0.8, DARK_C, n=12, rep=8.0)
    for z in BAR_Z:
        log(wood, (-BAR_X, -POST_R - BAR_R + 1.5, z), (BAR_X, -POST_R - BAR_R + 1.5, z), BAR_R, WOOD_C, n=10)
        cap(wood, (-BAR_X, -POST_R - BAR_R + 1.5, z), (-1, 0, 0), BAR_R, WOOD_C)
        cap(wood, (BAR_X, -POST_R - BAR_R + 1.5, z), (1, 0, 0), BAR_R, WOOD_C)
    # roof: two plank slopes and a ridge log
    t = 3.0
    for sy in (-1, 1):
        a = (-ROOF_HALF_W, 0.0, ROOF_RIDGE); b = (ROOF_HALF_W, 0.0, ROOF_RIDGE)
        c = (ROOF_HALF_W, sy * ROOF_HALF_D, ROOF_EAVE); d = (-ROOF_HALF_W, sy * ROOF_HALF_D, ROOF_EAVE)
        n = np.cross(np.array(c) - np.array(b), np.array(a) - np.array(b)); n /= np.linalg.norm(n)
        if n[2] < 0: n = -n
        uvf = lambda p: (p[0] / 192.0, abs(p[1]) / 192.0 * 1.3)
        plank.flat_quad([a, b, c, d], tuple(n), uvf, WOOD_C)
        dn = -np.array(n); off = dn * t
        plank.flat_quad([tuple(np.array(q) + off) for q in (a, b, c, d)], tuple(dn), uvf, WOOD_C)
        # the eave edge and the gable ends
        plank.flat_quad([c, d, tuple(np.array(d) + off), tuple(np.array(c) + off)], (0, sy, 0), lambda p: (p[0] / 192.0, p[2] / 192.0), WOOD_C)
        for ex in (-ROOF_HALF_W, ROOF_HALF_W):
            p1 = (ex, 0.0, ROOF_RIDGE); p2 = (ex, sy * ROOF_HALF_D, ROOF_EAVE)
            plank.flat_quad([p1, p2, tuple(np.array(p2) + off), tuple(np.array(p1) + off)], (math.copysign(1, ex), 0, 0), lambda p: (p[1] / 192.0, p[2] / 192.0), WOOD_C)
    log(wood, (-ROOF_HALF_W - 4, 0, ROOF_RIDGE + 1.5), (ROOF_HALF_W + 4, 0, ROOF_RIDGE + 1.5), 4.0, DARK_C, n=8)
    # collision (0.44.4): boxes only, the vanilla stair chain (havok_boxes.py): posts, bars, the two roof slopes
    shapes = []
    for sx in (-1, 1):
        x = sx * POST_X
        shapes.append(HB.aabb((x - POST_R, -POST_R, -24), (x + POST_R, POST_R, POST_TOP), HB.M_WOOD))
    for z in BAR_Z:
        y = -POST_R - BAR_R + 1.5
        shapes.append(HB.aabb((-BAR_X, y - BAR_R, z - BAR_R), (BAR_X, y + BAR_R, z + BAR_R), HB.M_WOOD))
    shapes.append(HB.slab(-ROOF_HALF_W, ROOF_HALF_W, (-ROOF_HALF_D, ROOF_EAVE), (0.0, ROOF_RIDGE), 8.0, HB.M_WOOD))
    shapes.append(HB.slab(-ROOF_HALF_W, ROOF_HALF_W, (0.0, ROOF_RIDGE), (ROOF_HALF_D, ROOF_EAVE), 8.0, HB.M_WOOD))
    return [wood, lash, plank], shapes


def cube(lo, hi):
    return [(x, y, z) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]


PELTS = {  # name: (u range in the atlas, vertex colour)
    'Grey': ((0.0, 0.5), (0.72, 0.72, 0.76, 1.0)),
    'Light': ((0.0, 0.5), (1.0, 1.0, 1.0, 1.0)),
    'Dark': ((0.0, 0.5), (0.5, 0.4, 0.33, 1.0)),
    'Tawny': ((0.0, 0.5), (1.0, 0.74, 0.5, 1.0)),
}


def pelt(name):
    (u0, u1), col = PELTS[name]
    m = F.Mesh('Hide', TEX_PELT, False, alpha=True, double=True)
    nx, ny = 8, 12
    # rows: over the top of the bar, round its front, then hanging (a gentle belly forward and a little sway)
    rows = []
    for j in range(ny + 1):
        t = j / ny
        if j == 0:
            y, z = 0.0, WRAP
        elif j == 1:
            y, z = -(WRAP) * 0.75, (WRAP) * 0.65
        else:
            tt = (j - 1) / (ny - 1)
            z = (WRAP) * 0.65 - tt * (PELT_H - 6)
            y = -(WRAP + 0.4) - 2.5 * math.sin(math.pi * tt)
        rows.append((y, z, t))
    V = {}
    for j, (y, z, t) in enumerate(rows):
        for i in range(nx + 1):
            s = i / nx
            x = (s - 0.5) * PELT_W
            yy = y - 1.2 * math.cos(math.pi * (s - 0.5)) * min(1.0, j / 3)  # cupped a little across
            V[(i, j)] = (x, yy, z, (u0 + (u1 - u0) * s, t))
    for j in range(ny):
        for i in range(nx):
            q = [V[(i, j)], V[(i + 1, j)], V[(i + 1, j + 1)], V[(i, j + 1)]]
            p = np.array([a[:3] for a in q])
            n = np.cross(p[1] - p[0], p[3] - p[0]); n /= max(np.linalg.norm(n), 1e-9)
            if n[1] > 0: n = -n   # facing the front (-y), toward you
            m.quad([tuple(a[:3]) for a in q], [tuple(n)] * 4, [a[3] for a in q], [col] * 4)
    return m   # origin = the bar's centre: scaling a hide keeps it wrapped on the bar


def main(outdir):
    d = os.path.join(outdir, 'meshes', 'Renzo', 'Hearthward')
    meshes, shapes = board()
    F.write(os.path.join(d, 'TrophyBoard.nif'), 'HWTrophyBoard', meshes, shapes)
    print(os.path.join(d, 'TrophyBoard.nif'))
    for nm in PELTS:
        p = os.path.join(d, 'Pelts', f'HWPeltHang{nm}.nif')
        F.write(p, f'HWPeltHang{nm}', [pelt(nm)], [])
        print(p)


def add_geometry(_unused=None, model_key='Renzo\\Hearthward\\TrophyBoard.nif', label='Trophy board'):
    """put the board's surface into tools/piece_geometry.json.gz (as tools/piece_geometry.py samples it) for tests/test_preset_overlap.py"""
    import gzip, json
    meshes, _ = board()
    pts = []
    for m in meshes:
        V = np.array(m.V, float); T = np.array(m.T, int)
        a, bb, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
        pts.append(V)
        for u in np.linspace(0, 1, 6):
            for v in np.linspace(0, 1 - u, max(2, int(6 * (1 - u)) + 1)):
                pts.append(a + (bb - a) * u + (c - a) * v)
    P = np.vstack(pts)
    cell = np.floor(P / 3.0).astype(np.int32)
    _, keep = np.unique(cell, axis=0, return_index=True)
    P = P[np.sort(keep)]
    dest = os.path.join(HERE, '..', 'piece_geometry.json.gz')
    g = json.load(gzip.open(dest, 'rt'))
    g['models'][model_key] = {'b': [round(float(v), 1) for v in list(P.min(0)) + list(P.max(0))], 'p': np.round(P).astype(int).ravel().tolist()}
    g['labels'][label] = model_key
    with gzip.open(dest, 'wt', compresslevel=9) as f:
        json.dump(g, f, separators=(',', ':'), sort_keys=True)
    print('geometry:', model_key, len(P), 'points')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'assets'))
    if '--geometry' in sys.argv:
        add_geometry(None)


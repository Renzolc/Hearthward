# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Custom Nordic camp models matching Hearthward's Hunter's Totem aesthetic:
  1. assets/meshes/Renzo/Hearthward/CampfireHearth.nif  (carved Nordic stone hearth ring, iron band & studs, ash/ember bed, split logs)
  2. assets/meshes/Renzo/Hearthward/HitchingPost.nif    (carved Nordic timber post on stone plinth, crossbar, horse-head finial, iron rings, coiled rope)
  3. assets/meshes/Renzo/Hearthward/MissiveBoard.nif    (compact trailside Nordic notice post, 66x24x136 — ~1/5 the bulk of the 192x30x211 vanilla board!)

Uses Hearthward's proven SSE NIF + 250-byte bhkRigidBody box-collision pipeline (tools/art/foundation.py + tools/art/havok_boxes.py).
Texture atlas: textures\\Renzo\\Hearthward\\CampCraft.dds (+ _n.dds).
usage: camp_models.py [assets_root] [--png <png_root>]
"""
import math, os, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import foundation as F
import havok_boxes as HB
import camp_textures as CT

TEX = (r'textures\Renzo\Hearthward\CampCraft.dds', r'textures\Renzo\Hearthward\CampCraft_n.dds')
WHITE = (1.0, 1.0, 1.0, 1.0)


def pad_rect(name, pad=0.005):
    u0, v0, u1, v1 = CT.REGIONS[name]
    return (u0 + pad, v0 + pad, u1 - pad, v1 - pad)


def parchment_rect(idx, pad=0.006):
    u0, v0, u1, v1 = CT.REGIONS['PARCHMENT']
    um, vm = (u0 + u1) * 0.5, (v0 + v1) * 0.5
    c, r = idx % 2, idx // 2
    a0 = u0 if c == 0 else um
    a1 = um if c == 0 else u1
    b0 = v0 if r == 0 else vm
    b1 = vm if r == 0 else v1
    return (a0 + pad, b0 + pad, a1 - pad, b1 - pad)


class Mesh:
    """Array mesh compatible with foundation.trishape_bytes / foundation.write."""
    def __init__(self, name, tex=TEX, spec=True, alpha=False, double=False):
        self.name, self.tex, self.spec, self.alpha, self.double = name, tex, spec, alpha, double
        self.V = np.zeros((0, 3), float)
        self.N = np.zeros((0, 3), float)
        self.UV = np.zeros((0, 2), float)
        self.C = np.zeros((0, 4), float)
        self.T = np.zeros((0, 3), np.int64)

    def add(self, V, N, UV, C, T):
        V = np.asarray(V, float)
        N = np.asarray(N, float)
        UV = np.asarray(UV, float)
        T = np.asarray(T, np.int64)
        C = np.asarray(C, float)
        if C.ndim == 1:
            C = np.tile(C, (len(V), 1))
        fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
        dot = np.sum(fn * (N[T[:, 0]] + N[T[:, 1]] + N[T[:, 2]]), axis=1)
        flip = dot < 0
        T = T.copy()
        T[flip] = T[flip][:, [0, 2, 1]]
        keep = np.linalg.norm(fn, axis=1) > 1e-9
        T = T[keep]
        if len(T) == 0:
            return
        o = len(self.V)
        self.V = np.vstack([self.V, V])
        self.N = np.vstack([self.N, N])
        self.UV = np.vstack([self.UV, UV])
        self.C = np.vstack([self.C, C])
        self.T = np.vstack([self.T, T + o])


def _vnormals(V, T):
    n = np.zeros_like(V)
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    for i in range(3):
        np.add.at(n, T[:, i], fn)
    l = np.linalg.norm(n, axis=1, keepdims=True)
    l[l < 1e-12] = 1.0
    return n / l


def _rot_mat(rx=0.0, ry=0.0, rz=0.0):
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)
    Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]], float)
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]], float)
    Rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]], float)
    return Rz @ Ry @ Rx


def add_quad(m, p0, p1, p2, p3, uv_rect, col=WHITE):
    """Add a flat quad (p0->p1->p2->p3 CCW from front) with atlas UVs."""
    V = np.array([p0, p1, p2, p3], float)
    n = np.cross(V[1] - V[0], V[2] - V[0])
    nl = np.linalg.norm(n)
    if nl < 1e-9:
        return
    n /= nl
    N = np.tile(n, (4, 1))
    u0, v0, u1, v1 = uv_rect
    UV = np.array([[u0, v1], [u1, v1], [u1, v0], [u0, v0]], float)
    T = np.array([[0, 1, 2], [0, 2, 3]], np.int64)
    m.add(V, N, UV, col, T)


def add_box(m, center, half, uv_rect, rx=0.0, ry=0.0, rz=0.0, col=WHITE, bevel=0.0):
    """Add an oriented box (optionally chamfered on top/bottom edges)."""
    c = np.asarray(center, float)
    hx, hy, hz = half
    R = _rot_mat(rx, ry, rz)
    if bevel <= 0.0:
        pts = np.array([
            [-hx, -hy, -hz], [hx, -hy, -hz], [hx, hy, -hz], [-hx, hy, -hz],
            [-hx, -hy,  hz], [hx, -hy,  hz], [hx, hy,  hz], [-hx, hy,  hz],
        ], float)
        W = pts @ R.T + c
        faces = [
            (0, 1, 5, 4),
            (2, 3, 7, 6),
            (1, 2, 6, 5),
            (3, 0, 4, 7),
            (4, 5, 6, 7),
            (3, 2, 1, 0),
        ]
        for a, b, d, e in faces:
            add_quad(m, W[a], W[b], W[d], W[e], uv_rect, col)
    else:
        b = min(bevel, hx * 0.45, hy * 0.45, hz * 0.45)
        rings = [
            (hx - b, hy - b, -hz),
            (hx,     hy,     -hz + b),
            (hx,     hy,      hz - b),
            (hx - b, hy - b,  hz),
        ]
        pts = []
        for rx_, ry_, z_ in rings:
            pts.append(np.array([[-rx_, -ry_, z_], [rx_, -ry_, z_], [rx_, ry_, z_], [-rx_, ry_, z_]], float) @ R.T + c)
        for k in range(3):
            r0, r1 = pts[k], pts[k + 1]
            for i in range(4):
                j = (i + 1) % 4
                add_quad(m, r0[i], r0[j], r1[j], r1[i], uv_rect, col)
        add_quad(m, pts[3][0], pts[3][1], pts[3][2], pts[3][3], uv_rect, col)
        add_quad(m, pts[0][3], pts[0][2], pts[0][1], pts[0][0], uv_rect, col)


def add_cylinder(m, p0, p1, r0, r1, uv_rect, seg=16, cap0=True, cap1=True, col=WHITE):
    """Add a tapered cylinder/frustum between p0 and p1."""
    p0 = np.asarray(p0, float)
    p1 = np.asarray(p1, float)
    ax = p1 - p0
    L = np.linalg.norm(ax)
    if L < 1e-6:
        return
    z = ax / L
    ref = np.array([0.0, 0.0, 1.0]) if abs(z[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    x = np.cross(ref, z); x /= np.linalg.norm(x)
    y = np.cross(z, x)
    ang = np.linspace(0, 2 * math.pi, seg + 1)
    u0, v0, u1, v1 = uv_rect
    V, N, UV = [], [], []
    for k, (pt, rad, vv) in enumerate([(p0, r0, v1), (p1, r1, v0)]):
        for i, a in enumerate(ang):
            d = math.cos(a) * x + math.sin(a) * y
            V.append(pt + rad * d)
            N.append(d)
            UV.append([u0 + (u1 - u0) * (i / seg), vv])
    V = np.array(V, float); N = np.array(N, float); UV = np.array(UV, float)
    T = []
    for i in range(seg):
        a, b, c_, d_ = i, i + 1, seg + 1 + i, seg + 1 + i + 1
        T.append([a, b, d_]); T.append([a, d_, c_])
    m.add(V, N, UV, col, np.array(T, np.int64))
    um, vm = (u0 + u1) * 0.5, (v0 + v1) * 0.5
    ur, vr = (u1 - u0) * 0.4, (v1 - v0) * 0.4
    if cap0 and r0 > 1e-4:
        Vc = [p0] + [p0 + r0 * (math.cos(a) * x + math.sin(a) * y) for a in ang[:-1]]
        Nc = np.tile(-z, (seg + 1, 1))
        UVc = [[um, vm]] + [[um + ur * math.cos(a), vm + vr * math.sin(a)] for a in ang[:-1]]
        Tc = [[0, 1 + (i + 1) % seg, 1 + i] for i in range(seg)]
        m.add(Vc, Nc, UVc, col, Tc)
    if cap1 and r1 > 1e-4:
        Vc = [p1] + [p1 + r1 * (math.cos(a) * x + math.sin(a) * y) for a in ang[:-1]]
        Nc = np.tile(z, (seg + 1, 1))
        UVc = [[um, vm]] + [[um + ur * math.cos(a), vm + vr * math.sin(a)] for a in ang[:-1]]
        Tc = [[0, 1 + i, 1 + (i + 1) % seg] for i in range(seg)]
        m.add(Vc, Nc, UVc, col, Tc)


def add_lathe(m, profile_rz, uv_rect, seg=32, center=(0, 0, 0), col=WHITE):
    """Revolve a list of (r, z) points around Z axis."""
    cx, cy, cz = center
    u0, v0, u1, v1 = uv_rect
    ang = np.linspace(0, 2 * math.pi, seg + 1)
    nr = len(profile_rz)
    P = np.zeros((nr, seg + 1, 3), float)
    UV = np.zeros((nr, seg + 1, 2), float)
    arc = [0.0]
    for i in range(1, nr):
        arc.append(arc[-1] + math.hypot(profile_rz[i][0] - profile_rz[i - 1][0], profile_rz[i][1] - profile_rz[i - 1][1]))
    tot = max(arc[-1], 1e-6)
    for i, (r, z) in enumerate(profile_rz):
        vv = v0 + (v1 - v0) * (arc[i] / tot)
        for j, a in enumerate(ang):
            P[i, j] = [cx + r * math.cos(a), cy + r * math.sin(a), cz + z]
            UV[i, j] = [u0 + (u1 - u0) * (j / seg), vv]
    idx = np.arange(nr * (seg + 1)).reshape(nr, seg + 1)
    a, b, d, e = idx[:-1, :-1], idx[:-1, 1:], idx[1:, :-1], idx[1:, 1:]
    T = np.concatenate([np.stack([a, b, e], -1).reshape(-1, 3), np.stack([a, e, d], -1).reshape(-1, 3)])
    V = P.reshape(-1, 3)
    N = _vnormals(V, T)
    rad_v = V - np.array([cx, cy, cz])
    rad_v[:, 2] = 0.0
    if np.sum(N * rad_v) < 0:
        N = -N
    bad = np.linalg.norm(N, axis=1) < 1e-6
    if bad.any():
        N[bad] = np.array([0.0, 0.0, 1.0])
    m.add(V, N, UV.reshape(-1, 2), col, T)


def add_tube(m, path, radius, uv_rect, ring=10, closed=False, col=WHITE):
    """Sweep a circular cross-section along a 3D polyline."""
    P = np.asarray(path, float)
    n_pts = len(P)
    u0, v0, u1, v1 = uv_rect
    Tvec = np.zeros_like(P)
    for i in range(n_pts):
        if closed:
            Tvec[i] = P[(i + 1) % n_pts] - P[(i - 1) % n_pts]
        elif i == 0:
            Tvec[i] = P[1] - P[0]
        elif i == n_pts - 1:
            Tvec[i] = P[-1] - P[-2]
        else:
            Tvec[i] = P[i + 1] - P[i - 1]
        l = np.linalg.norm(Tvec[i])
        Tvec[i] = Tvec[i] / max(l, 1e-6)
    ref = np.array([0.0, 0.0, 1.0]) if abs(Tvec[0, 2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    nx = np.cross(ref, Tvec[0]); nx /= np.linalg.norm(nx)
    ny = np.cross(Tvec[0], nx)
    ang = np.linspace(0, 2 * math.pi, ring + 1)
    verts = np.zeros((n_pts, ring + 1, 3), float)
    norms = np.zeros((n_pts, ring + 1, 3), float)
    uvs = np.zeros((n_pts, ring + 1, 2), float)
    for i in range(n_pts):
        if i > 0:
            nx = nx - Tvec[i] * np.dot(nx, Tvec[i])
            nl = np.linalg.norm(nx)
            if nl < 1e-6:
                ref = np.array([0, 0, 1.0]) if abs(Tvec[i, 2]) < 0.9 else np.array([1.0, 0, 0])
                nx = np.cross(ref, Tvec[i])
            nx /= np.linalg.norm(nx)
            ny = np.cross(Tvec[i], nx)
        vv = v0 + (v1 - v0) * (i / max(1, n_pts - 1))
        for j, a in enumerate(ang):
            d = math.cos(a) * nx + math.sin(a) * ny
            verts[i, j] = P[i] + radius * d
            norms[i, j] = d
            uvs[i, j] = [u0 + (u1 - u0) * (j / ring), vv]
    idx = np.arange(n_pts * (ring + 1)).reshape(n_pts, ring + 1)
    a, b, d, e = idx[:-1, :-1], idx[:-1, 1:], idx[1:, :-1], idx[1:, 1:]
    Tri = np.concatenate([np.stack([a, b, e], -1).reshape(-1, 3), np.stack([a, e, d], -1).reshape(-1, 3)])
    m.add(verts.reshape(-1, 3), norms.reshape(-1, 3), uvs.reshape(-1, 2), col, Tri)


def build_campfire():
    stone = Mesh('HearthStones', TEX, spec=True)
    iron = Mesh('HearthIron', TEX, spec=True)
    ash = Mesh('HearthAshEmbers', TEX, spec=False)
    logs = Mesh('HearthLogs', TEX, spec=True)

    r_stone = pad_rect('STONE_RUNE')
    r_iron = pad_rect('IRON')
    r_ash = pad_rect('ASH_EMBER')
    r_wood = pad_rect('WOOD_CARVED')

    # Stepped circular foundation plinth ring (Z: 0..4.2, r: 47..74)
    add_lathe(stone, [
        (74.0, 0.0), (74.0, 2.6), (72.2, 4.2), (47.0, 4.2), (47.0, 0.0)
    ], r_stone, seg=42)

    # 14 hand-built beveled Nordic hearthstones with organic height/radius variation
    rng = np.random.default_rng(7714)
    n_stones = 14
    boxes = []
    for i in range(n_stones):
        a = 2 * math.pi * i / n_stones
        r_mid = 59.5 + rng.uniform(-0.9, 0.9)
        h = 15.8 + rng.uniform(-1.6, 2.4)
        w_tang = 13.0 + rng.uniform(-0.6, 0.5)
        w_rad = 10.2 + rng.uniform(-0.5, 0.6)
        cx, cy = r_mid * math.cos(a), r_mid * math.sin(a)
        tilt_r = rng.uniform(-0.04, 0.04)
        add_box(stone, (cx, cy, h * 0.5 + 1.5), (w_rad, w_tang, h * 0.5 + 0.5),
                r_stone, rx=tilt_r, rz=a, bevel=2.2)
        boxes.append(HB.Box((cx, cy, h * 0.5 + 0.5), (w_rad * 0.92, w_tang * 0.92, h * 0.5 + 0.5), HB.M_STONE, rz=a))

    # Forged dark-iron cinch band around the outer hearthstones
    add_lathe(iron, [
        (69.2, 8.4), (70.8, 8.8), (70.8, 11.8), (69.2, 12.2), (69.2, 8.4)
    ], r_iron, seg=48)

    # 7 forged iron staple-clamps straddling alternate stone joints + domed rivets
    for i in range(7):
        a = 2 * math.pi * (i * 2 + 0.5) / n_stones
        cx, cy = 69.8 * math.cos(a), 69.8 * math.sin(a)
        add_box(iron, (cx, cy, 10.3), (1.6, 4.6, 2.6), r_iron, rz=a, bevel=0.4)
        for sign in (-1, 1):
            ang_r = a + sign * 0.045
            rx_, ry_ = 71.0 * math.cos(ang_r), 71.0 * math.sin(ang_r)
            add_cylinder(iron, (rx_ * 0.985, ry_ * 0.985, 10.3), (rx_ * 1.012, ry_ * 1.012, 10.3), 1.05, 0.7, r_iron, seg=8)

    # 4 low inward-pointing forged iron grate/pot-rest lugs
    for i in range(4):
        a = math.pi * 0.25 + i * math.pi * 0.5
        cx, cy = 48.0 * math.cos(a), 48.0 * math.sin(a)
        add_box(iron, (cx, cy, 14.5), (5.5, 2.0, 1.4), r_iron, rz=a, bevel=0.35)
        tx, ty = 43.5 * math.cos(a), 43.5 * math.sin(a)
        add_cylinder(iron, (tx, ty, 14.5), (tx, ty, 17.8), 1.3, 0.9, r_iron, seg=8)

    # Gently domed ash & glowing ember bed inside the ring (r = 51, Z = 0.8..5.5)
    seg_a, rings_a = 32, 6
    u0, v0, u1, v1 = r_ash
    um, vm = (u0 + u1) * 0.5, (v0 + v1) * 0.5
    ur, vr = (u1 - u0) * 0.48, (v1 - v0) * 0.48
    ang = np.linspace(0, 2 * math.pi, seg_a + 1)
    P = np.zeros((rings_a + 1, seg_a + 1, 3), float)
    UV = np.zeros((rings_a + 1, seg_a + 1, 2), float)
    for ir in range(rings_a + 1):
        frac = ir / rings_a
        rad = max(0.3, 51.0 * frac)
        z = 5.4 * (1.0 - frac ** 1.7) + 0.8
        for ia, a in enumerate(ang):
            P[ir, ia] = [rad * math.cos(a), rad * math.sin(a), z]
            UV[ir, ia] = [um + ur * frac * math.cos(a), vm + vr * frac * math.sin(a)]
    idx = np.arange((rings_a + 1) * (seg_a + 1)).reshape(rings_a + 1, seg_a + 1)
    a_, b_, d_, e_ = idx[:-1, :-1], idx[:-1, 1:], idx[1:, :-1], idx[1:, 1:]
    Tri = np.concatenate([np.stack([a_, d_, b_], -1).reshape(-1, 3), np.stack([b_, d_, e_], -1).reshape(-1, 3)])
    V = P.reshape(-1, 3)
    N = _vnormals(V, Tri)
    N[N[:, 2] < 0] *= -1
    bad = np.linalg.norm(N, axis=1) < 1e-6
    if bad.any():
        N[bad] = np.array([0.0, 0.0, 1.0])
    ash.add(V, N, UV.reshape(-1, 2), WHITE, Tri)

    # 4 low charred split hearth logs laid in a star cradle around the ember core
    for i in range(4):
        a = i * math.pi * 0.5 + 0.18
        p0 = np.array([39.0 * math.cos(a), 39.0 * math.sin(a), 3.6])
        p1 = np.array([15.0 * math.cos(a + 0.55), 15.0 * math.sin(a + 0.55), 8.2])
        add_cylinder(logs, p0, p1, 3.6, 2.8, r_wood, seg=9, col=(0.55, 0.50, 0.46, 1.0))

    return [stone, iron, ash, logs], boxes


def build_hitching_post():
    stone = Mesh('HitchPlinth', TEX, spec=True)
    wood = Mesh('HitchTimber', TEX, spec=True)
    iron = Mesh('HitchIron', TEX, spec=True)
    rope = Mesh('HitchRope', TEX, spec=True)

    r_stone = pad_rect('STONE_RUNE')
    r_wood = pad_rect('WOOD_CARVED')
    r_iron = pad_rect('IRON')
    r_rope = pad_rect('ROPE')

    # Chamfered octagonal Nordic stone plinth (Z: 0..12)
    add_lathe(stone, [
        (14.5, 0.0), (14.5, 8.5), (12.0, 11.5), (10.2, 12.0), (0.2, 12.0)
    ], r_stone, seg=8)
    add_lathe(iron, [
        (7.2, 11.2), (7.5, 12.0), (7.5, 14.8), (6.8, 15.2)
    ], r_iron, seg=12)

    # Main carved Nordic timber post (Z: 11..97.5)
    add_lathe(wood, [
        (6.4, 11.0), (6.1, 34.0), (6.9, 35.5), (6.9, 38.0), (5.8, 39.5),
        (5.6, 68.0), (6.7, 69.5), (6.7, 72.0), (5.5, 73.5),
        (5.3, 93.0), (6.4, 94.5), (6.4, 96.5), (5.0, 97.5)
    ], r_wood, seg=12)

    # Horizontal mortise-and-tenon crossbar (X: -27..27, Z: 74..82)
    add_box(wood, (0.0, 0.0, 78.0), (27.0, 4.4, 4.2), r_wood, bevel=1.1)

    # Forged iron cross-bands & bolt heads + end-caps
    add_box(iron, (0.0, 0.0, 78.0), (7.2, 5.2, 5.0), r_iron, bevel=0.5)
    for sy in (-1, 1):
        add_cylinder(iron, (0.0, sy * 4.8, 78.0), (0.0, sy * 6.0, 78.0), 1.3, 0.9, r_iron, seg=8)
    for sx in (-1, 1):
        add_box(iron, (sx * 25.5, 0.0, 78.0), (2.2, 4.8, 4.6), r_iron, bevel=0.5)

    # Twin forged iron tethering rings hanging from eye-bolts at X = ±19
    for sx in (-1, 1):
        ex = sx * 19.0
        add_cylinder(iron, (ex, 0.0, 74.5), (ex, 0.0, 70.5), 1.3, 1.3, r_iron, seg=8)
        th = np.linspace(0, 2 * math.pi, 21)
        ring_path = np.stack([ex + 4.2 * np.cos(th), np.zeros_like(th), 66.5 + 4.2 * np.sin(th)], axis=1)
        add_tube(iron, ring_path, 0.85, r_iron, ring=8, closed=True)

    # Carved Nordic horse-head / prow finial cap (Z: 96..112, facing -Y)
    neck_pts = [
        (0.0,  0.5,  96.5),
        (0.0,  1.2, 101.0),
        (0.0,  0.4, 105.5),
        (0.0, -2.5, 109.2),
        (0.0, -6.8, 109.5),
        (0.0, -10.2, 106.5),
    ]
    neck_r = [4.6, 4.2, 3.8, 3.6, 3.0, 1.8]
    for i in range(len(neck_pts) - 1):
        add_cylinder(wood, neck_pts[i], neck_pts[i + 1], neck_r[i], neck_r[i + 1], r_wood, seg=10)
    add_box(wood, (0.0, 3.4, 103.5), (1.3, 2.2, 5.2), r_wood, rx=0.18, bevel=0.5)
    for sx in (-1, 1):
        add_cylinder(wood, (sx * 1.8, -1.0, 108.5), (sx * 2.5, 1.2, 112.2), 1.1, 0.35, r_wood, seg=6)
    add_lathe(iron, [(5.6, 95.2), (6.3, 95.8), (6.3, 97.4), (5.3, 97.8)], r_iron, seg=12)

    # Coiled hemp rope wrapped 5 turns around post + hanging tail
    t = np.linspace(0, 5.0 * 2 * math.pi, 96)
    coil_r = 6.9
    coil_path = np.stack([
        coil_r * np.cos(t),
        coil_r * np.sin(t),
        48.5 + (t / (5.0 * 2 * math.pi)) * 11.5
    ], axis=1)
    add_tube(rope, coil_path, 1.05, r_rope, ring=8, closed=False)
    tail_path = np.array([
        [0.0, -coil_r, 49.0],
        [1.2, -7.5, 44.5],
        [2.0, -7.8, 39.5],
        [1.5, -7.4, 34.5],
    ])
    add_tube(rope, tail_path, 1.0, r_rope, ring=8, closed=False)

    boxes = [
        HB.Box((0, 0, 6.0), (13.5, 13.5, 6.0), HB.M_STONE),
        HB.Box((0, 0, 62.0), (7.0, 7.0, 50.0), HB.M_WOOD),
        HB.Box((0, 0, 78.0), (27.5, 5.5, 6.5), HB.M_WOOD),
    ]
    return [stone, wood, iron, rope], boxes


def build_missive_board():
    stone = Mesh('BoardPlinth', TEX, spec=True)
    wood = Mesh('BoardTimber', TEX, spec=True)
    iron = Mesh('BoardIron', TEX, spec=True)
    shingle = Mesh('BoardShingles', TEX, spec=True)
    back = Mesh('BoardBack', TEX, spec=True)
    notes = Mesh('BoardNotices', TEX, spec=False)

    r_stone = pad_rect('STONE_RUNE')
    r_wood = pad_rect('WOOD_CARVED')
    r_iron = pad_rect('IRON')
    r_shingle = pad_rect('SHINGLE')
    r_back = pad_rect('BACKBOARD')

    # Compact chamfered stone footing (Z: 0..10, 22w x 18d)
    add_box(stone, (0.0, 0.0, 5.0), (11.0, 9.0, 5.0), r_stone, bevel=1.8)
    add_box(iron, (0.0, 0.0, 11.5), (6.4, 6.4, 2.2), r_iron, bevel=0.35)

    # Single central carved Nordic timber post (Z: 9..124)
    add_box(wood, (0.0, 1.5, 66.5), (5.2, 5.0, 57.5), r_wood, bevel=1.0)
    add_box(wood, (0.0, 1.5, 46.0), (6.3, 6.1, 2.2), r_wood, bevel=0.5)

    # Twin angled knee-braces supporting the notice frame
    for sx in (-1, 1):
        p0 = np.array([sx * 4.5, 0.5, 53.0])
        p1 = np.array([sx * 19.0, 0.5, 69.5])
        mid = (p0 + p1) * 0.5
        d = p1 - p0
        L = np.linalg.norm(d)
        ang_y = sx * math.atan2(abs(d[0]), abs(d[2]))
        add_box(wood, mid, (2.2, 2.4, L * 0.52), r_wood, ry=ang_y, bevel=0.45)

    # Recessed dark oak backing board (X: -25.5..25.5, Z: 71.5..116.5)
    add_box(back, (0.0, -2.0, 94.0), (25.5, 1.8, 22.5), r_back)

    # Chunky beveled Nordic timber outer frame (proud to Y = -5.7)
    add_box(wood, (0.0, -2.5, 70.8), (29.5, 3.2, 2.8), r_wood, bevel=0.7)
    add_box(wood, (0.0, -2.5, 117.2), (29.5, 3.2, 2.8), r_wood, bevel=0.7)
    for sx in (-1, 1):
        add_box(wood, (sx * 27.0, -2.5, 94.0), (2.6, 3.2, 22.5), r_wood, bevel=0.6)

    # Forged dark-iron corner L-brackets & domed rivets
    for sx in (-1, 1):
        for sz, zc in [(-1, 70.8), (1, 117.2)]:
            add_box(iron, (sx * 26.2, -5.8, zc), (4.2, 0.5, 2.0), r_iron, bevel=0.15)
            add_box(iron, (sx * 27.2, -5.8, zc - sz * 2.8), (2.0, 0.5, 3.8), r_iron, bevel=0.15)
            add_cylinder(iron, (sx * 27.2, -5.8, zc), (sx * 27.2, -6.7, zc), 0.9, 0.6, r_iron, seg=8)

    # Small angled cedar-shingle rain hood (Z: 119..136, X: -33..33, Y: -12..11)
    pitch = math.radians(34.0)
    add_box(shingle, (0.0, -6.2, 128.0), (33.0, 8.2, 1.4), r_shingle, rx=pitch, bevel=0.3)
    add_box(shingle, (0.0,  5.2, 128.0), (33.0, 8.2, 1.4), r_shingle, rx=-pitch, bevel=0.3)
    for sx in (-1, 1):
        gx = sx * 29.0
        add_box(wood, (gx, -0.5, 124.5), (1.4, 8.5, 3.8), r_wood, bevel=0.3)
        add_box(wood, (gx, -0.5, 129.8), (1.4, 4.5, 3.0), r_wood, bevel=0.3)
    add_box(iron, (0.0, -0.5, 134.6), (33.4, 1.6, 1.3), r_iron, bevel=0.35)

    # 4 slightly tilted parchment bounty notice slips pinned to the front face
    slips = [
        (-12.5, 103.5, 8.4, 9.6, math.radians(-5.5), 0),
        ( 11.5, 104.2, 8.2, 9.4, math.radians( 4.2), 1),
        (-11.0,  83.8, 8.6, 9.2, math.radians( 3.5), 2),
        ( 12.2,  84.5, 8.0, 9.6, math.radians(-4.8), 3),
    ]
    for cx, cz, hw, hh, ang, idx in slips:
        y_face = -4.25 - idx * 0.08
        ca, sa = math.cos(ang), math.sin(ang)
        corners = [(-hw, -hh), (hw, -hh), (hw, hh), (-hw, hh)]
        pts = [(cx + x * ca - z * sa, y_face, cz + x * sa + z * ca) for x, z in corners]
        add_quad(notes, pts[0], pts[1], pts[2], pts[3], parchment_rect(idx))
        tx = cx - (hh - 1.6) * sa
        tz = cz + (hh - 1.6) * ca
        add_cylinder(iron, (tx, y_face + 0.5, tz), (tx, y_face - 0.85, tz), 0.75, 0.45, r_iron, seg=8)

    boxes = [
        HB.Box((0.0, 0.0, 5.0), (11.0, 9.0, 5.0), HB.M_STONE),
        HB.Box((0.0, 1.5, 42.0), (5.5, 5.5, 32.0), HB.M_WOOD),
        HB.Box((0.0, -2.5, 94.0), (29.5, 4.5, 26.0), HB.M_WOOD),
        HB.Box((0.0, -0.5, 128.0), (33.0, 11.5, 8.0), HB.M_WOOD),
    ]
    return [stone, wood, iron, shingle, back, notes], boxes


def _bounds(meshes):
    V = np.vstack([m.V for m in meshes])
    lo, hi = V.min(0), V.max(0)
    return tuple(int(math.floor(x)) for x in lo) + tuple(int(math.ceil(x)) for x in hi)


def main():
    args = sys.argv[1:]
    png_root = None
    if '--png' in args:
        i = args.index('--png')
        png_root = args[i + 1]
        args = args[:i] + args[i + 2:]
    assets = args[0] if args else os.path.join(HERE, '..', '..', 'assets')
    tex_root = os.path.join(assets, 'textures')
    mesh_dir = os.path.join(assets, 'meshes', 'Renzo', 'Hearthward')
    os.makedirs(mesh_dir, exist_ok=True)

    CT.build(tex_root, png_root=png_root)

    specs = [
        ('CampfireHearth.nif', 'CampfireHearth', build_campfire),
        ('HitchingPost.nif',   'HitchingPost',   build_hitching_post),
        ('MissiveBoard.nif',   'MissiveBoard',   build_missive_board),
    ]
    for fname, root_name, fn in specs:
        meshes, boxes = fn()
        out = os.path.join(mesh_dir, fname)
        F.write(out, root_name, meshes, boxes)
        nv = sum(len(m.V) for m in meshes)
        nt = sum(len(m.T) for m in meshes)
        obnd = _bounds(meshes)
        print(f'wrote {out}: {nv} verts, {nt} tris, {len(boxes)} boxes, OBND={obnd}, {os.path.getsize(out)} bytes')


if __name__ == '__main__':
    main()

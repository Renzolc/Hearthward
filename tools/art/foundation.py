# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.44.0 Hearthward's own round raised foundation (no HearthFires geometry): a fieldstone drum under one closed,
continuous timber ring, the floor inside it flush with the ring's top, and a flight of stairs built into the same mesh
(timber treads, fieldstone risers, fieldstone cheek walls with timber tops) running straight out of the wall.

Local frame: +y is the stairs' direction (down and out), z = 0 is the walking top. The drum and the stairs reach DEPTH
below the top, so no underside shows on a slope. One NIF per size and floor; vanilla Skyrim.esm textures by path only.

Collision: bhkListShape of bhkConvexVerticesShapes (the drum, a ramp over the stair nosings, the two cheek walls), no
MOPP needed. Every step rises STEP_RISE (20 units)."""
import math, os, struct, sys
import numpy as np

HAVOK = 69.99125
SIZES = [435.0, 696.0, 1044.0]
DEPTH = [420.0, 560.0, 760.0]
STAIR_W = [176.0, 208.0, 240.0]
SIZE_NAMES = ['Small', 'Medium', 'Large']
BAND_H = 40.0          # the timber ring's outer face
BAND_OUT = 4.0         # the ring stands this far proud of the stone
BAND_IN = 24.0         # its top's width inside the stone face (floor radius = R - BAND_IN)
STEP_RISE, STEP_RUN, STEPS, TREAD_T, NOSE = 20.0, 32.0, 10, 6.0, 3.0
LANDING = 20.0         # the landing past the ring's outer face
CHEEK_W, CHEEK_UP = 26.0, 12.0
RAMP_DROP = 7.0       # the collision ramp's line under the step nosings
SEG = 192              # angular samples round the ring (stair edges inserted)

T = 'textures\\'
TEX_STONE = (T + 'architecture\\whiterun\\WRstonebase02.dds', T + 'architecture\\whiterun\\WRstonebase02_n.dds')
TEX_TIMBER = (T + 'architecture\\whiterun\\WRWoodFloorINT01.dds', T + 'architecture\\whiterun\\WRWoodFloorINT01_n.dds')
# floor: (diffuse, normal, units per repeat, vertex colour, specular, havok material)
M_STONE, M_WOOD, M_DIRT, M_STAIRS_WOOD = 3741512247, 500811281, 3106094762, 1461712277
FLOORS = {
    'Dirt':   (T + 'landscape\\DirtPath01.dds', T + 'landscape\\DirtPath01_N.dds', 256.0, 0.84, False, M_DIRT),
    'Wood':   (T + 'architecture\\whiterun\\WRFloorBoards01Alt.dds', T + 'architecture\\whiterun\\WRFloorBoards01_n.dds', 256.0, 0.92, True, M_WOOD),
    'Flagstone': (T + 'architecture\\whiterun\\WRSlateFloor01.dds', T + 'architecture\\whiterun\\WRSlateFloor01_n.dds', 256.0, 0.95, True, M_STONE),
    'Dressed': (T + 'architecture\\whiterun\\WRStoneBlocks01.dds', T + 'architecture\\whiterun\\WRStoneBlocks01_n.dds', 256.0, 0.95, True, M_STONE),
    'Nordic': (T + 'dungeons\\RidgedStone02a.dds', T + 'dungeons\\RidgedStoneWall02_n.dds', 384.0, 0.95, True, M_STONE),
    'Cobble': (T + 'architecture\\farmhouse\\StoneWall01.dds', T + 'architecture\\farmhouse\\StoneWall01_n.dds', 224.0, 0.9, True, M_STONE),
}
STONE_C = (0.74, 0.71, 0.69)
TIMBER_C = (0.52, 0.47, 0.42)

# templates from vanilla (byohbyohwrtowerbasek01.nif): a static's rigid body, a lit opaque shader
RIGID_HEX = ('040000000100000020838013014d7a130000000000000000000000800108ffff0008d1130100000020838013000000000100ffff000000'
             '00000000000000000000000000000000000000000000000000ffff7f3f0000000000000000000000000000000000000000000000000000'
             '00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000'
             '000000000000000000000000000000000000000000cc3d00004c3d0000803f0000803f0000003f00000000cdcccc3ecdccd0425c8ffc41'
             'cdcccc3d0501010000000300d5d1cdff7aaceab700e08044000000000000')  # all 250 bytes of the tower base's bhkRigidBody (0.44.1: 0.44.0's copy had lost 4 zero bytes)
assert len(bytes.fromhex(RIGID_HEX)) == 250
SHADER_HEX = ('00000000ffffffff00000000ffffffff010340822180000000000000000000000000803f0000803f090000000000000000000000000000'
              '000000803f030000000000803f000000000000a0420000803f0000803f0000803f0000803f9a99993e00000040')


class Mesh:
    """one textured shape being built: quads/tris with per-vertex position, normal, uv, colour"""
    def __init__(self, name, tex, spec=True, alpha=False, double=False):
        self.name, self.tex, self.spec, self.alpha, self.double = name, tex, spec, alpha, double
        self.V, self.N, self.UV, self.C, self.T = [], [], [], [], []

    def vert(self, p, n, uv, c):
        self.V.append(p); self.N.append(n); self.UV.append(uv); self.C.append(c)
        return len(self.V) - 1

    def quad(self, ps, ns, uvs, cs):
        i = [self.vert(ps[k], ns[k], uvs[k], cs[k]) for k in range(4)]
        self._face(i[0], i[1], i[2]); self._face(i[0], i[2], i[3])

    def _face(self, a, b, c):
        # wind counter-clockwise seen from the normal side
        p = np.array([self.V[a], self.V[b], self.V[c]], float)
        n = np.cross(p[1] - p[0], p[2] - p[0])
        avg = np.array(self.N[a]) + np.array(self.N[b]) + np.array(self.N[c])
        if np.dot(n, avg) < 0:
            b, c = c, b
        if np.linalg.norm(n) > 1e-9:
            self.T.append((a, b, c))

    def flat_quad(self, ps, n, uvf, c):
        """a planar quad; uvf(p) gives its uv"""
        self.quad(ps, [n] * 4, [uvf(np.array(p)) for p in ps], [c] * 4)


def ring_angles(R, half_w):
    """angles (0 at +y, clockwise like the game) round the ring, with the stair edges inserted exactly"""
    a = [2 * math.pi * k / SEG for k in range(SEG)]
    edge = math.asin(min(1.0, half_w / R))
    a += [edge, 2 * math.pi - edge]
    return sorted(set(round(x, 9) for x in a))


def P(r, a, z):
    return (r * math.sin(a), r * math.cos(a), z)


def arc_u(R, a, rep):
    """u round a circle of radius R with a whole number of repeats (so the wrap is seamless)"""
    n = max(1, round(2 * math.pi * R / rep))
    return a / (2 * math.pi) * n, n


def circle_band(mesh, angles, R_for_u, rep, make):
    """walk the closed ring; each texture repeat is its own run (u restarts at 0 so half-float uvs stay exact); the
    runs meet on whole repeats, so the texture is continuous and the ring has no seam"""
    _, n = arc_u(R_for_u, 0, rep)
    pts = list(angles) + [2 * math.pi]
    # split at every whole repeat
    cuts = sorted(set(pts + [2 * math.pi * k / n for k in range(n + 1)]))
    for i in range(len(cuts) - 1):
        a0, a1 = cuts[i], cuts[i + 1]
        if a1 - a0 < 1e-9:
            continue
        u0 = a0 / (2 * math.pi) * n; u1 = a1 / (2 * math.pi) * n
        k = math.floor(u0 + 1e-7)
        make(a0, a1, u0 - k, u1 - k)


def build(size, floor):
    R = SIZES[size]; D = DEPTH[size]; W = STAIR_W[size]; hw = W / 2
    Ro, Rf = R + BAND_OUT, R - BAND_IN
    fl = FLOORS[floor]
    angles = ring_angles(Ro, hw)
    stone = Mesh('Fieldstone', TEX_STONE); timber = Mesh('Timber', TEX_TIMBER)
    floor_m = Mesh('Floor', fl[:2], fl[4])
    sc = lambda z: tuple(np.array(STONE_C) * (0.82 + 0.18 * min(1.0, max(0.0, (-BAND_H - z) / 60.0)))) + (1.0,)
    tc = TIMBER_C + (1.0,)

    # --- the timber ring: top (flush with the floor), outer face, underside; one closed loop
    def ring_piece(a0, a1, u0, u1):
        rep = 192.0
        # top: from the floor's edge to the outer face (planks run round the ring)
        timber.quad([P(Rf, a0, 0), P(Ro, a0, 0), P(Ro, a1, 0), P(Rf, a1, 0)], [(0, 0, 1)] * 4,
                    [(u0, Rf / rep), (u0, Ro / rep), (u1, Ro / rep), (u1, Rf / rep)], [tc] * 4)
        n0 = (math.sin(a0), math.cos(a0), 0); n1 = (math.sin(a1), math.cos(a1), 0)
        timber.quad([P(Ro, a0, 0), P(Ro, a0, -BAND_H), P(Ro, a1, -BAND_H), P(Ro, a1, 0)], [n0, n0, n1, n1],
                    [(u0, 0), (u0, BAND_H / rep), (u1, BAND_H / rep), (u1, 0)], [tc] * 4)
        timber.quad([P(R, a0, -BAND_H), P(Ro, a0, -BAND_H), P(Ro, a1, -BAND_H), P(R, a1, -BAND_H)], [(0, 0, -1)] * 4,
                    [(u0, R / rep), (u0, Ro / rep), (u1, Ro / rep), (u1, R / rep)], [tc] * 4)
    circle_band(timber, angles, Ro, 192.0, ring_piece)

    # --- the fieldstone drum under it, down to DEPTH
    def wall_piece(a0, a1, u0, u1):
        n0 = (math.sin(a0), math.cos(a0), 0); n1 = (math.sin(a1), math.cos(a1), 0)
        zs = [-BAND_H, -BAND_H - 60, -D]
        for j in range(2):
            za, zb = zs[j], zs[j + 1]
            stone.quad([P(R, a0, za), P(R, a0, zb), P(R, a1, zb), P(R, a1, za)], [n0, n0, n1, n1],
                       [(u0 * 2, -za / 180), (u0 * 2, -zb / 180), (u1 * 2, -zb / 180), (u1 * 2, -za / 180)],
                       [sc(za), sc(zb), sc(zb), sc(za)])
    circle_band(stone, angles, R, 360.0, wall_piece)

    # --- the floor: a disc to Rf on the ring's own angles (shared edge: no gap, no overlap)
    rep = fl[2]; fc = (fl[3],) * 3 + (1.0,)
    rings = np.linspace(0, Rf, max(3, int(Rf / 110)) + 1)
    uvf = lambda p: (p[0] / rep, -p[1] / rep)
    for j in range(len(rings) - 1):
        r0, r1 = rings[j], rings[j + 1]
        for i in range(len(angles)):
            a0 = angles[i]; a1 = angles[(i + 1) % len(angles)]
            ps = [P(r0, a0, 0), P(r1, a0, 0), P(r1, a1, 0), P(r0, a1, 0)]
            if r0 == 0:
                tri = [ps[0], ps[1], ps[2]]
                ii = [floor_m.vert(q, (0, 0, 1), uvf(q), fc) for q in tri]
                floor_m._face(*ii)
            else:
                floor_m.flat_quad(ps, (0, 0, 1), uvf, fc)

    # --- the stairs: landing, treads with nosings, fieldstone risers, cheek walls; all down to DEPTH
    yArc = lambda x, r=Ro: math.sqrt(max(0.0, r * r - x * x))
    yL = Ro + LANDING
    tuv = lambda p: (p[0] / 192.0, p[1] / 192.0)
    # landing: from the ring's outer edge (its own vertices) to yL
    edge = [a for a in angles if a <= math.asin(hw / Ro) + 1e-9] + [a for a in angles if a >= 2 * math.pi - math.asin(hw / Ro) - 1e-9]
    xs = sorted(set(round(Ro * math.sin(a), 6) for a in edge))
    xs = [x for x in xs if -hw - 1e-6 <= x <= hw + 1e-6]
    for i in range(len(xs) - 1):
        x0, x1 = xs[i], xs[i + 1]
        timber.flat_quad([(x0, yArc(x0), 0), (x0, yL, 0), (x1, yL, 0), (x1, yArc(x1), 0)], (0, 0, 1), tuv, tc)
    yEnd = yL + STEPS * STEP_RUN
    for k in range(1, STEPS + 1):
        zt, zp = -STEP_RISE * k, -STEP_RISE * (k - 1)
        ya, yb = yL + STEP_RUN * (k - 1) - NOSE, yL + STEP_RUN * k
        timber.flat_quad([(-hw, ya, zt), (-hw, yb, zt), (hw, yb, zt), (hw, ya, zt)], (0, 0, 1), tuv, tc)          # tread
        timber.flat_quad([(-hw, ya, zt), (hw, ya, zt), (hw, ya, zt - TREAD_T), (-hw, ya, zt - TREAD_T)], (0, -1, 0),
                         lambda p: (p[0] / 192.0, -p[2] / 192.0), tc)                                               # nosing
        timber.flat_quad([(-hw, ya, zt - TREAD_T), (hw, ya, zt - TREAD_T), (hw, ya + NOSE, zt - TREAD_T), (-hw, ya + NOSE, zt - TREAD_T)],
                         (0, 0, -1), tuv, tc)
        yr = ya + NOSE  # the riser under the step above
        stone.quad([(-hw, yr, zp), (hw, yr, zp), (hw, yr, zt - TREAD_T), (-hw, yr, zt - TREAD_T)], [(0, -1, 0)] * 4,
                   [(-hw / 360 * 2 + 0.5, -zp / 180), (hw / 360 * 2 + 0.5, -zp / 180), (hw / 360 * 2 + 0.5, -(zt - TREAD_T) / 180),
                    (-hw / 360 * 2 + 0.5, -(zt - TREAD_T) / 180)], [sc(zp), sc(zp), sc(zt), sc(zt)])
    # the foot: the last tread's end straight down
    zb = -STEP_RISE * STEPS
    stone.flat_quad([(-hw, yEnd, zb), (hw, yEnd, zb), (hw, yEnd, -D), (-hw, yEnd, -D)], (0, 1, 0),
                    lambda p: (p[0] / 180.0, -p[2] / 180.0), sc(-D))
    # cheeks: top line flat at CHEEK_UP to yL, then down past every nosing by CHEEK_UP
    def ctop(y):
        return CHEEK_UP if y <= yL else CHEEK_UP - (y - yL) * STEP_RISE / STEP_RUN
    cheek_boxes = []
    for sgn in (-1, 1):
        xi, xo = sgn * hw, sgn * (hw + CHEEK_W)
        y0 = min(yArc(xi), yArc(xo)) - 2.0  # starts inside the ring's outer face (hidden joint)
        ys = [y0, yL] + [yL + STEP_RUN * k for k in range(1, STEPS + 1)]
        for i in range(len(ys) - 1):
            ya, yb = ys[i], ys[i + 1]
            # top (timber)
            timber.flat_quad([(xi, ya, ctop(ya)), (xi, yb, ctop(yb)), (xo, yb, ctop(yb)), (xo, ya, ctop(ya))], (0, 0, 1),
                             lambda p: (p[1] / 192.0, p[0] / 192.0), tc)
            for x, nx in ((xi, -sgn), (xo, sgn)):
                stone.flat_quad([(x, ya, ctop(ya)), (x, yb, ctop(yb)), (x, yb, -D), (x, ya, -D)], (nx, 0, 0),
                                lambda p: (p[1] / 180.0, -p[2] / 180.0), sc(-D))
        # the inner end (seen from the platform: it stands CHEEK_UP over the ring's top)
        stone.flat_quad([(xi, y0, ctop(y0)), (xo, y0, ctop(y0)), (xo, y0, -BAND_H), (xi, y0, -BAND_H)], (0, -1, 0),
                        lambda p: (p[0] / 180.0, -p[2] / 180.0), sc(0))
        ye = ys[-1]
        stone.flat_quad([(xi, ye, ctop(ye)), (xo, ye, ctop(ye)), (xo, ye, -D), (xi, ye, -D)], (0, 1, 0),
                        lambda p: (p[0] / 180.0, -p[2] / 180.0), sc(-D))
        pts = []
        for y in ys:
            for x in (xi, xo):
                pts += [(x, y, ctop(y)), (x, y, -D)]
        cheek_boxes.append(pts)

    # --- collision (game units here; written in havok units)
    n = 48; rc = Ro / math.cos(math.pi / n)
    drum = [P(rc, 2 * math.pi * k / n, z) for k in range(n) for z in (0.0, -D)]
    yin = yArc(hw) - 30.0
    ramp = []
    for x in (-hw, hw):
        # the walking ramp runs RAMP_DROP under the nosings (so a foot over a tread never hovers more than run*slope-RAMP_DROP)
        y0r = yL - RAMP_DROP * STEP_RUN / STEP_RISE
        ramp += [(x, yin, 0.0), (x, y0r, 0.0), (x, yEnd, -STEP_RISE * STEPS - RAMP_DROP), (x, yin, -D), (x, yEnd, -D)]
    shapes = [(drum, fl[5], 'drum'), (ramp, M_STAIRS_WOOD, 'hull')] + [(c, M_STONE, 'hull') for c in cheek_boxes]
    meshes = [m for m in (floor_m, timber, stone)]
    return meshes, shapes, dict(R=R, Ro=Ro, Rf=Rf, D=D, W=W, yL=yL, yEnd=yEnd)


# ---------------------------------------------------------------- writing
def _sized(s):
    b = s.encode('latin1'); return struct.pack('<I', len(b)) + b


def _short(s):
    b = s.encode('latin1') + b'\0'; return struct.pack('<B', len(b)) + b


def _avobj(name_idx, flags, extra=(), coll=-1):
    out = struct.pack('<II', name_idx, len(extra)) + b''.join(struct.pack('<i', r) for r in extra)
    out += struct.pack('<iI3f9ff', -1, flags, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1.0) + struct.pack('<i', coll)
    return out


def _pack_unit(v):
    return np.clip(np.round((np.asarray(v) + 1.0) * 0.5 * 255.0), 0, 255).astype(np.uint8)


def tangents(V, N, UV, Tri):
    tu = np.zeros_like(V); tv = np.zeros_like(V)
    for a, b, c in Tri:
        e1, e2 = V[b] - V[a], V[c] - V[a]; d1, d2 = UV[b] - UV[a], UV[c] - UV[a]
        det = d1[0] * d2[1] - d2[0] * d1[1]
        if abs(det) < 1e-12:
            continue
        dPdu = (e1 * d2[1] - e2 * d1[1]) / det; dPdv = (e2 * d1[0] - e1 * d2[0]) / det
        for i in (a, b, c):
            tu[i] += dPdu; tv[i] += dPdv
    def ortho(t):
        t = t - N * np.sum(t * N, 1)[:, None]
        l = np.linalg.norm(t, axis=1)[:, None]; l[l < 1e-9] = 1
        return t / l
    return ortho(tv), ortho(tu)   # stored tangent = dP/dv, bitangent = dP/du (checked on the vanilla tower base)


def trishape_bytes(m, name_idx, shader_ref, alpha_ref=-1):
    V = np.array(m.V, np.float32); N = np.array(m.N, np.float32); N /= np.linalg.norm(N, axis=1)[:, None]
    UV = np.array(m.UV, np.float32); C = np.array(m.C, np.float32); Tri = np.array(m.T, np.uint16)
    Tn, Bn = tangents(V.astype(float), N.astype(float), UV.astype(float), Tri)
    nv, nt = len(V), len(Tri)
    assert nv < 65536
    desc = 0x3b00007650408
    vb = np.zeros((nv, 32), np.uint8)
    pos = np.zeros((nv, 4), np.float32); pos[:, :3] = V; pos[:, 3] = Bn[:, 0]
    vb[:, 0:16] = pos.view(np.uint8).reshape(nv, 16)
    vb[:, 16:20] = UV.astype(np.float16).view(np.uint8).reshape(nv, 4)
    vb[:, 20:23] = _pack_unit(N); vb[:, 23] = _pack_unit(Bn[:, 1])
    vb[:, 24:27] = _pack_unit(Tn); vb[:, 27] = _pack_unit(Bn[:, 2])
    vb[:, 28:32] = np.clip(np.round(C * 255), 0, 255).astype(np.uint8)
    ctr = (V.min(0) + V.max(0)) / 2; r = float(np.max(np.linalg.norm(V - ctr, axis=1))) * 1.001
    head = _avobj(name_idx, 0x0008000E) + struct.pack('<4f', *ctr, r) + struct.pack('<iii', -1, shader_ref, alpha_ref)
    data = vb.tobytes() + Tri.astype('<u2').tobytes()
    return head + struct.pack('<QHHI', desc, nt, nv, len(data)) + data + struct.pack('<I', 0)


def shader_bytes(m, texset_ref):
    b = bytearray(bytes.fromhex(SHADER_HEX))
    struct.pack_into('<I', b, 40, texset_ref)
    if not m.spec:
        struct.pack_into('<I', b, 16, 0x82400300)
    f2 = 0x8021 | (0x10 if m.double else 0)   # no soft lighting, no rim / back lighting, never emissive
    struct.pack_into('<I', b, 20, f2)
    return bytes(b)


def texset_bytes(m):
    tex = [m.tex[0], m.tex[1]] + [''] * 7
    return struct.pack('<I', 9) + b''.join(_sized(t) for t in tex)


def hull(points):
    """the half spaces of a convex point set (brute force: fine for a few hundred points)"""
    P_ = np.unique(np.round(np.array(points, float), 4), axis=0)
    planes = []
    n = len(P_)
    c = P_.mean(0)
    for i in range(n):
        for j in range(i + 1, n):
            for k in range(j + 1, n):
                nrm = np.cross(P_[j] - P_[i], P_[k] - P_[i]); l = np.linalg.norm(nrm)
                if l < 1e-6:
                    continue
                nrm /= l
                if np.dot(nrm, c - P_[i]) > 0:
                    nrm = -nrm
                d = -np.dot(nrm, P_[i])
                if np.all(P_ @ nrm + d <= 1e-3):
                    if not any(np.allclose(nrm, q[:3], atol=1e-4) and abs(d - q[3]) < 1e-3 for q in planes):
                        planes.append(np.array([*nrm, d]))
    return P_, planes


def prism_planes(points):
    """faster hull for our shapes: a prism along x (ramp, cheeks) or z (drum): use the generic hull on few points"""
    return hull(points)


def convex_bytes(points, material, kind='hull'):
    Pg = np.array(points, float) / HAVOK
    if kind == 'drum':  # an n-gon prism round z: its planes are known
        P_ = np.unique(np.round(Pg, 5), axis=0)
        top = Pg[:, 2].max(); bot = Pg[:, 2].min()
        ring = sorted({(round(p[0], 5), round(p[1], 5)) for p in Pg}, key=lambda q: math.atan2(q[0], q[1]))
        planes = [np.array([0, 0, 1, -top]), np.array([0, 0, -1, bot])]
        for i in range(len(ring)):
            a, b = np.array(ring[i]), np.array(ring[(i + 1) % len(ring)])
            m = (a + b) / 2; nrm = np.array([m[0], m[1], 0]); nrm /= np.linalg.norm(nrm)
            planes.append(np.array([*nrm, -np.dot(nrm[:2], m)]))
    else:
        P_, planes = hull(Pg)
    P_ = P_[np.lexsort((P_[:, 2], P_[:, 1], P_[:, 0]))]
    out = struct.pack('<If', material, 0.01)
    out += struct.pack('<III', 0, 0, 0x80000000) * 2
    out += struct.pack('<I', len(P_)) + b''.join(struct.pack('<4f', *p, 0.0) for p in P_)
    out += struct.pack('<I', len(planes)) + b''.join(struct.pack('<4f', *q) for q in planes)
    return out, P_, planes


# 0.44.3 DIAGNOSTIC: 0.44.0-0.44.2 crashed on Set up Camp inside the engine's Havok loader (bhkRigidBody/bhkListShape/
# bhkConvexVerticesShape on the stack, model HWFoundationSmallDirt.nif) although the files parse and round-trip byte-identical in
# nifly. To confirm the cause in one test, the foundations and the Trophy Board ship with no collision at all (no bhk* blocks,
# BSXFlags 0). Set to False to write the convex collision again.
DIAG_NO_COLLISION = True


def write(path, root_name, meshes, shapes):
    if DIAG_NO_COLLISION:
        shapes = []
    types = ['BSFadeNode', 'BSXFlags', 'BSTriShape', 'BSLightingShaderProperty', 'BSShaderTextureSet',
             'bhkCollisionObject', 'bhkRigidBody', 'bhkListShape', 'bhkConvexVerticesShape', 'NiAlphaProperty']
    strings = [root_name, 'BSX'] + [m.name for m in meshes]
    nm = len(meshes)
    starts = []; k = 2
    for m in meshes:
        starts.append(k); k += 4 if m.alpha else 3
    col = k
    blocks = []
    root = _avobj(0, 0x0008000E, extra=(1,), coll=col if shapes else -1)
    root += struct.pack('<I', nm) + b''.join(struct.pack('<i', st) for st in starts) + struct.pack('<I', 0)
    blocks.append((0, root))
    blocks.append((1, struct.pack('<II', 1, 0x82 if shapes else 0)))
    for i, m in enumerate(meshes):
        b = starts[i]
        blocks.append((2, trishape_bytes(m, 2 + i, b + 1, b + 3 if m.alpha else -1)))
        blocks.append((3, shader_bytes(m, b + 2)))
        blocks.append((4, texset_bytes(m)))
        if m.alpha:  # alpha test (no blending): the hide's ragged edge
            blocks.append((9, struct.pack('<IIiHB', 0xFFFFFFFF, 0, -1, 0x12EC, 128)))
    if shapes:
        blocks.append((5, struct.pack('<iHi', 0, 0x81, col + 1)))
        rb = bytearray(bytes.fromhex(RIGID_HEX)); struct.pack_into('<i', rb, 0, col + 2)
        blocks.append((6, bytes(rb)))
        subs = [col + 3 + i for i in range(len(shapes))]
        ls = struct.pack('<I', len(subs)) + b''.join(struct.pack('<i', s) for s in subs) + struct.pack('<I', M_STONE)
        ls += struct.pack('<III', 0, 0, 0x80000000) * 2 + struct.pack('<I', len(subs)) + b'\0' * (4 * len(subs))
        blocks.append((7, ls))
        for pts, mat, kind in shapes:
            blocks.append((8, convex_bytes(pts, mat, kind)[0]))
    # 0.44.2: declare only the block types this file uses (vanilla files never list unused types)
    used = sorted({t for t, _ in blocks}); remap = {t: i for i, t in enumerate(used)}
    types = [types[t] for t in used]; blocks = [(remap[t], d) for t, d in blocks]
    out = b'Gamebryo File Format, Version 20.2.0.7\n'
    out += struct.pack('<IBII', 0x14020007, 1, 12, len(blocks)) + struct.pack('<I', 100)
    out += _short('Renzo') + _short('') + _short('')
    out += struct.pack('<H', len(types)) + b''.join(_sized(t) for t in types)
    out += b''.join(struct.pack('<H', t) for t, _ in blocks) + b''.join(struct.pack('<I', len(d)) for _, d in blocks)
    out += struct.pack('<II', len(strings), max(len(s) for s in strings)) + b''.join(_sized(s) for s in strings)
    out += struct.pack('<I', 0) + b''.join(d for _, d in blocks) + struct.pack('<Ii', 1, 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(out)


SHIP_FLOORS = ['Dirt', 'Wood', 'Flagstone', 'Dressed', 'Nordic']  # esp/build_menu_records.py FOUND_MESH_FLOORS


def main(outdir):
    for s in range(3):
        for f in SHIP_FLOORS:
            meshes, shapes, info = build(s, f)
            p = os.path.join(outdir, 'meshes', 'Renzo', 'Hearthward', 'Foundation', f'HWFoundation{SIZE_NAMES[s]}{f}.nif')
            write(p, f'HWFoundation{SIZE_NAMES[s]}{f}', meshes, shapes)
            print(p, sum(len(m.V) for m in meshes), 'verts', sum(len(m.T) for m in meshes), 'tris', len(shapes), 'convex')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', 'assets'))

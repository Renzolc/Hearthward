# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.52.0 the Hunter's Trophy Rack: the pre-built stand every camp comes with (quest giver, progress board, trophy display).

Frame: solid timber boxes built here, textured from vanilla furniture\\noble\\NobleFurnBed01 (the carved scroll band on the
front of the top beam, the crossbars and the shelf apron; the plain plank strip everywhere else), vanilla dragon-head finials
(furniture\\noble\\noblehead.nif geometry) on post caps, vanilla Whiterun stone feet. Every joint is seated: beam, bars, shelf
and apron run 1 unit into the posts; the brackets lie on the front plane the posts, beam and bars share (y = FRONT).
Own art (textures\\Renzo\\Hearthward\\TrophyRack.dds + _n, tools/art/rack_textures.py): riveted iron corner brackets, iron
hooks, round iron-rimmed shield plaques, the apprentice's heater shield, six carved totem tablets, a leather thong.
Trophies: vanilla geometry (clutter\\pelts\\pelthanging01, clutter\\deadanimals\\wallmountedwolf01's head,
clutter\\bones\\deerskullhornsstatic, clutter\\ingredients\\sabrecattooth) placed so each one touches what holds it
(tools/art/rack_contact.py measures it).
Every slot node (HW_Slot_<name>) ships hidden (APP_CULLED); the DLL shows the mounted ones (co-save) when the rack's 3D loads.
Front is -y, z = 0 is the ground. Collision: vanilla stair-chain boxes (havok_boxes.py).
Regenerate: HW_VANILLA=<extracted vanilla meshes root> python3 tools/art/trophyrack.py [outdir]"""
import math, os, struct, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import foundation as F
import havok_boxes as HB
import nif
import rack_textures as RT

VROOT = os.environ.get('HW_VANILLA', '/workspace/hw0520/vanilla/meshes')
T = 'textures\\'
TEX_BED = (T + 'furniture\\noble\\NobleFurnBed01.dds', T + 'furniture\\noble\\NobleFurnBed01_n.dds')
TEX_OWN = (T + 'Renzo\\Hearthward\\TrophyRack.dds', T + 'Renzo\\Hearthward\\TrophyRack_n.dds')
TEX_STONE = F.TEX_STONE
UV_CARVE2 = (0.0244, 0.0381, 0.4683, 0.2411)     # NobleFurnBed01: the two-row scroll band
UV_CARVE1 = (0.0244, 0.0381, 0.4683, 0.1400)     # its upper row
UV_STRIP = (0.6100, 0.1900, 0.6970, 0.9380)      # the long plain plank

# ---- dimensions (game units) ----
POST_X = 118.0; POST_H = 12.0                    # post centres, half width
FRONT = -12.0                                    # the shared front plane (posts, beam, bars)
FOOT_H = 14.0; FOOT = (22.0, 28.0)               # stone feet: height, half extents x, y
POST_TOP = 300.0
CAP_H = 4.0; CAP = 15.0                          # post cap: height, half width
IN = POST_X - POST_H                             # 106: the posts' inner faces
SEAT = 1.0                                       # how far beams, bars and shelf run into the posts
BEAM_Z = (248.0, 292.0); BEAM_Y = (FRONT, 5.0); ARCH = 18.0
BARS = (200.0, 136.0); BAR_HALF = 8.5; BAR_Y = (FRONT, -1.5)
SHELF_TOP = 58.0; SHELF_Y = (-24.0, 12.0); SHELF_T = 4.0
APRON_Z = (26.0, SHELF_TOP - SHELF_T); APRON_Y = (-24.0, FRONT + SEAT)
PLATE = 1.2                                      # bracket plate thickness (in front of FRONT)
HOOKS = [(-86.0, BARS[0]), (-44.0, BARS[0]), (0.0, BARS[1])]
PEG = 0.9; PEG_Y = (FRONT - 8.0, FRONT + 1.0); PRONG_H = 6.0
TABLET_W, TABLET_H, TABLET_Y = 30.0, 40.0, (-4.0, 1.0)
TOTEMS = ['Hearth', 'Ward', 'Alchemy', 'Forge', 'Ancestors', 'Wanderer']     # cell order in rack_textures (flame .. raven)
TOTEM_X = [-87.5, -52.5, -17.5, 17.5, 52.5, 87.5]
CONTACTS = []   # (part, mesh, first tri, last tri, targets): filled by build(), measured by tools/art/rack_contact.py
SLOTS = ['Orphans', 'Beast', 'WhiteStag', 'SabreCat', 'Apprentice'] + ['Totem' + t for t in TOTEMS]


def load(m):
    return nif.meshes(os.path.join(VROOT, m.replace('\\', '/')))


def rotz(d):
    a = math.radians(d); c, s = math.cos(a), math.sin(a); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.0]])


def rotx(d):
    a = math.radians(d); c, s = math.cos(a), math.sin(a); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def part(shape, R=np.eye(3), s=1.0, t=(0, 0, 0)):
    """a whole vanilla shape: v' = R @ (s v) + t"""
    V = (R @ (shape['V'] * s).T).T + np.array(t)
    N = shape['N'] if shape['N'] is not None else np.tile([0, 0, 1.0], (len(V), 1))
    N = (R @ N.T).T; N = N / np.maximum(np.linalg.norm(N, axis=1)[:, None], 1e-9)
    return dict(V=V, N=N, UV=shape['UV'], C=shape['C'], T=shape['T'])


def add(mesh, p, tint=None):
    base = len(mesh.V)
    C = p['C'] if tint is None else np.clip(p['C'] * np.array(tint), 0, 1)
    mesh.V += [tuple(v) for v in p['V']]; mesh.N += [tuple(n) for n in p['N']]; mesh.UV += [tuple(u) for u in p['UV']]
    mesh.C += [tuple(c) for c in C]; mesh.T += [tuple(int(i) + base for i in tri) for tri in p['T']]


WHITE = (1.0, 1.0, 1.0, 1.0)


def lerp_uv(r, a, b):
    return (r[0] + (r[2] - r[0]) * a, r[1] + (r[3] - r[1]) * b)


def box(m, lo, hi, faces, c=WHITE):
    """an axis box; faces maps '-y','+y','-x','+x','+z','-z' to a uv rect (u0, v0, u1, v1) or None (face left out);
    the rect's u runs along the face's longer side unless the key ends in '!' handling is not needed: u follows x for
    y-faces and top/bottom, y for x-faces; v runs down z (top of the face = v0)"""
    x0, y0, z0 = lo; x1, y1, z1 = hi
    P = lambda x, y, z: (x, y, z)
    spec = {
        '-y': ([P(x0, y0, z1), P(x1, y0, z1), P(x1, y0, z0), P(x0, y0, z0)], (0, -1, 0)),
        '+y': ([P(x1, y1, z1), P(x0, y1, z1), P(x0, y1, z0), P(x1, y1, z0)], (0, 1, 0)),
        '-x': ([P(x0, y1, z1), P(x0, y0, z1), P(x0, y0, z0), P(x0, y1, z0)], (-1, 0, 0)),
        '+x': ([P(x1, y0, z1), P(x1, y1, z1), P(x1, y1, z0), P(x1, y0, z0)], (1, 0, 0)),
        '+z': ([P(x0, y1, z1), P(x1, y1, z1), P(x1, y0, z1), P(x0, y0, z1)], (0, 0, 1)),
        '-z': ([P(x0, y0, z0), P(x1, y0, z0), P(x1, y1, z0), P(x0, y1, z0)], (0, 0, -1)),
    }
    for k, (ps, n) in spec.items():
        r = faces.get(k, faces.get('*'))
        if r is None: continue
        rot = len(r) == 5 and r[4] == 'rot'       # strip rect laid along the face's width (long beams on a vertical strip)
        uvs = [(r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])]
        if rot: uvs = [(r[0], r[3]), (r[0], r[1]), (r[2], r[1]), (r[2], r[3])]
        m.quad(ps, [n] * 4, uvs, [c] * 4)


def strip_rot(r):
    return (r[0], r[1], r[2], r[3], 'rot')


def arched_beam(m, x0, x1, y0, y1, z0, z1, rise, seg=24):
    """a box beam bent into an arch (both ends level, the middle raised by `rise`); the front carries the carved band"""
    xs = np.linspace(x0, x1, seg + 1); half = (x1 - x0) / 2; mid = (x0 + x1) / 2
    lift = lambda x: rise * (1 - ((x - mid) / half) ** 2)
    slope = lambda x: -2 * rise * (x - mid) / half ** 2
    for i in range(seg):
        a, b = xs[i], xs[i + 1]; la, lb = lift(a), lift(b); ua, ub = (a - x0) / (x1 - x0), (b - x0) / (x1 - x0)
        r = UV_CARVE2
        # front (-y)
        m.quad([(a, y0, z1 + la), (b, y0, z1 + lb), (b, y0, z0 + lb), (a, y0, z0 + la)], [(0, -1, 0)] * 4,
               [lerp_uv(r, ua, 0), lerp_uv(r, ub, 0), lerp_uv(r, ub, 1), lerp_uv(r, ua, 1)], [WHITE] * 4)
        s = UV_STRIP
        m.quad([(b, y1, z1 + lb), (a, y1, z1 + la), (a, y1, z0 + la), (b, y1, z0 + lb)], [(0, 1, 0)] * 4,
               [(s[0], s[1] + (s[3] - s[1]) * ub), (s[0], s[1] + (s[3] - s[1]) * ua), (s[2], s[1] + (s[3] - s[1]) * ua),
                (s[2], s[1] + (s[3] - s[1]) * ub)], [WHITE] * 4)
        for z, nz in ((z1, 1), (z0, -1)):
            na = np.array([-slope(a) * nz, 0, nz]); nb = np.array([-slope(b) * nz, 0, nz])
            na /= np.linalg.norm(na); nb /= np.linalg.norm(nb)
            m.quad([(a, y0, z + la), (b, y0, z + lb), (b, y1, z + lb), (a, y1, z + la)], [tuple(na), tuple(nb), tuple(nb), tuple(na)],
                   [(s[0], s[1] + (s[3] - s[1]) * ua), (s[0], s[1] + (s[3] - s[1]) * ub), (s[2], s[1] + (s[3] - s[1]) * ub),
                    (s[2], s[1] + (s[3] - s[1]) * ua)], [WHITE] * 4)
    # end faces are inside the posts: left out


def own_rect(name):
    return RT.REGIONS[name]


def iron_box(m, lo, hi):
    box(m, lo, hi, {'*': own_rect('IRON')})


def rivet(m, x, z, y_face, r=1.3, h=1.0):
    """a square rivet head (frustum) on a plate whose front is y_face (front is -y)"""
    s = own_rect('IRON'); uv = (s[0] + 0.01, s[1] + 0.01, s[0] + 0.03, s[1] + 0.03)
    t = r * 0.45; yb, yt = y_face + 0.1, y_face - h     # base 0.1 into the plate
    base = [(x - r, yb, z + r), (x + r, yb, z + r), (x + r, yb, z - r), (x - r, yb, z - r)]
    top = [(x - t, yt, z + t), (x + t, yt, z + t), (x + t, yt, z - t), (x - t, yt, z - t)]
    m.quad(top, [(0, -1, 0)] * 4, [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])], [WHITE] * 4)
    for i in range(4):
        j = (i + 1) % 4
        n = np.cross(np.subtract(top[i], base[i]), np.subtract(base[j], base[i])); n = n / np.linalg.norm(n)
        if np.dot(n, np.subtract(base[i], (x, yb, z))) < 0: n = -n
        m.quad([top[i], top[j], base[j], base[i]], [tuple(n)] * 4, [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])], [WHITE] * 4)


def bracket(m, sx, zc, legs):
    """an L of iron plate on the front plane: horizontal leg along the beam or bar, vertical leg down/up the post, rivets"""
    (hx0, hx1, hz0, hz1), (vx0, vx1, vz0, vz1) = legs
    y0, y1 = FRONT - PLATE, FRONT
    X = lambda a, b: (min(sx * a, sx * b), max(sx * a, sx * b))
    a, b = X(hx0, hx1); iron_box(m, (a, y0, hz0), (b, y1, hz1))
    a, b = X(vx0, vx1); iron_box(m, (a, y0, vz0), (b, y1, vz1))
    hm = (hz0 + hz1) / 2; vm = (vx0 + vx1) / 2
    for x, z in ((hx0 + 4, hm), ((hx0 + vx0) / 2, hm), (vm, hm), (vm, (vz0 + vz1) / 2), (vm, (vz0 if abs(vz0 - hm) > abs(vz1 - hm) else vz1) + (4 if vz0 < hm and abs(vz0 - hm) > abs(vz1 - hm) else -4))):
        rivet(m, sx * x, z, y0)


def hook(m, x, z):
    """an iron hook: a square peg from inside the bar out to the front, a prong standing up at its end"""
    iron_box(m, (x - PEG, PEG_Y[0], z - PEG), (x + PEG, PEG_Y[1], z + PEG))
    iron_box(m, (x - PEG, PEG_Y[0], z + PEG), (x + PEG, PEG_Y[0] + 2 * PEG, z + PEG + PRONG_H))


def nail(m, x, z, y_face):
    """a nail head on a plaque front"""
    iron_box(m, (x - 1.6, y_face - 1.0, z - 1.6), (x + 1.6, y_face + 0.1, z + 1.6))


def prism(m, outline, y0, y1, front_uv, side_rect, back_rect=None, rim=None):
    """an extruded outline (x, z points, counter-clockwise seen from the front) between y0 (front) and y1 (back);
    front_uv(x, z) gives the front's uv; sides and back use plain rects"""
    P = np.array(outline, float); n = len(P); c = P.mean(0)
    fi = [m.vert((c[0], y0, c[1]), (0, -1, 0), front_uv(*c), WHITE)] + [m.vert((p[0], y0, p[1]), (0, -1, 0), front_uv(*p), WHITE) for p in P]
    for i in range(n): m._face(fi[0], fi[1 + i], fi[1 + (i + 1) % n])
    if back_rect is not None:
        br = back_rect; bu = lambda p: (br[0] + (br[2] - br[0]) * ((p[0] - P[:, 0].min()) / np.ptp(P[:, 0])),
                                        br[1] + (br[3] - br[1]) * ((P[:, 1].max() - p[1]) / np.ptp(P[:, 1])))
        bi = [m.vert((c[0], y1, c[1]), (0, 1, 0), bu(c), WHITE)] + [m.vert((p[0], y1, p[1]), (0, 1, 0), bu(p), WHITE) for p in P]
        for i in range(n): m._face(bi[0], bi[1 + (i + 1) % n], bi[1 + i])
    L = np.r_[0, np.cumsum(np.linalg.norm(np.roll(P, -1, 0) - P, axis=1))]; tot = L[-1]
    s = side_rect
    for i in range(n):
        a, b = P[i], P[(i + 1) % n]; d = b - a; nn = np.array([d[1], 0, -d[0]]); nn /= np.linalg.norm(nn)
        if np.dot(nn[[0, 2]], (a + b) / 2 - c) < 0: nn = -nn
        u0 = s[0] + (s[2] - s[0]) * L[i] / tot; u1 = s[0] + (s[2] - s[0]) * L[i + 1] / tot
        m.quad([(a[0], y0, a[1]), (b[0], y0, b[1]), (b[0], y1, b[1]), (a[0], y1, a[1])], [tuple(nn)] * 4,
               [(u0, s[1]), (u1, s[1]), (u1, s[3]), (u0, s[3])], [WHITE] * 4)


def ring(m, cx, cz, r_out, r_in, y0, y1, seg=32):
    """an iron rim: an annulus extruded between y0 and y1"""
    s = own_rect('IRON'); a = np.linspace(0, 2 * math.pi, seg + 1)
    for i in range(seg):
        for (r, sgn) in ((r_out, 1), (r_in, -1)):
            p = [(cx + r * math.cos(a[k]), cz + r * math.sin(a[k])) for k in (i, i + 1)]
            n = [(sgn * math.cos(a[k]), 0, sgn * math.sin(a[k])) for k in (i, i, i + 1, i + 1)]
            m.quad([(p[0][0], y0, p[0][1]), (p[0][0], y1, p[0][1]), (p[1][0], y1, p[1][1]), (p[1][0], y0, p[1][1])],
                   [n[0], n[1], n[2], n[3]], [(s[0], s[1]), (s[0], s[3]), (s[2], s[3]), (s[2], s[1])], [WHITE] * 4)
        q = [(cx + r_out * math.cos(a[i]), cz + r_out * math.sin(a[i])), (cx + r_out * math.cos(a[i + 1]), cz + r_out * math.sin(a[i + 1])),
             (cx + r_in * math.cos(a[i + 1]), cz + r_in * math.sin(a[i + 1])), (cx + r_in * math.cos(a[i]), cz + r_in * math.sin(a[i]))]
        m.quad([(x, y0, z) for x, z in q], [(0, -1, 0)] * 4, [(s[0], s[1]), (s[2], s[1]), (s[2], s[3]), (s[0], s[3])], [WHITE] * 4)


def round_shield(wood, iron, cx, cz, r, seg=32):
    """a round plank shield, back on the front plane, with an iron rim a little proud of it"""
    y0, y1 = FRONT - 3.0, FRONT
    pts = [(cx + r * 0.97 * math.cos(a), cz + r * 0.97 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, seg, endpoint=False)]
    pr = own_rect('PLANKS')
    fu = lambda x, z: (pr[0] + (pr[2] - pr[0]) * (0.5 + (x - cx) / (2 * r)), pr[1] + (pr[3] - pr[1]) * (0.5 - (z - cz) / (2 * r)))
    prism(wood, pts, y0, y1, fu, own_rect('WOOD'), own_rect('WOOD'))
    band_in = r * 0.97 - 0.8                                # the band wraps the edge 0.8 deep
    ring(iron, cx, cz, r, band_in, y0 - 0.6, y1 - 0.2, seg)
    ring(iron, cx, cz, band_in, r * 0.86, y0 - 0.6, y0, seg)   # its lip lies on the boards' face
    return y0


def tablet_outline(w, h, seg=16):
    r = w / 2; pts = [(r, 0.0), (r, h - r)]
    for a in np.linspace(0, math.pi, seg + 1)[1:-1]:
        pts.append((r * math.cos(a), h - r + r * math.sin(a)))
    pts += [(-r, h - r), (-r, 0.0)]
    return pts


def heater_outline(w, h):
    """cell-local outline of rack_textures.heater_outline, scaled to w x h (z up, origin at the top middle)"""
    cell = [(0.10, 0.04), (0.90, 0.04), (0.90, 0.48), (0.5, 0.97), (0.10, 0.48)]
    sx = w / 0.8; sz = h / 0.93
    return [((u - 0.5) * sx, -(v - 0.04) * sz) for u, v in cell][::-1], (sx, sz)


def surface_points(V, Tr, step=0.5):
    out = [V]
    for a, b, c in Tr:
        A, Bp, C = V[a], V[b], V[c]
        n = int(min(60, max(1, np.ceil(max(np.linalg.norm(Bp - A), np.linalg.norm(C - A)) / step))))
        i, j = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); k = (i + j) <= n
        out.append(A + np.outer(i[k] / n, Bp - A) + np.outer(j[k] / n, C - A))
    return np.vstack(out)


def seat_shape(p, axis, value, side, pen=0.4):
    """translate a placed part so its extreme along `axis` (side +1 max, -1 min) sits `pen` past `value`"""
    ext = p['V'][:, axis].max() if side > 0 else p['V'][:, axis].min()
    d = (value + side * pen) - ext
    p['V'] = p['V'].copy(); p['V'][:, axis] += d
    return p


def mark(m):
    return len(m.T)


def track(name, m, t0, targets, t1=None):
    """record a part (the mesh's triangles t0..t1) and what holds it: ('box', lo, hi), ('disc', cx, cz, r, y0, y1), ('ground',)"""
    CONTACTS.append(dict(name=name, mesh=m, t0=t0, t1=len(m.T) if t1 is None else t1, targets=targets))


def B(lo, hi):
    return ('box', tuple(lo), tuple(hi))


def build():
    CONTACTS.clear()
    head = load('furniture\\noble\\noblehead.nif')[0]
    wolfm = load('clutter\\deadanimals\\wallmountedwolf01.nif')
    skull = load('clutter\\bones\\deerskullhornsstatic.nif')[0]
    pelt = load('clutter\\pelts\\pelthanging01.nif')[0]
    tooth = load('clutter\\ingredients\\sabrecattooth.nif')[0]
    tex = lambda s: tuple(s['sh']['tex'][:2])
    frame = F.Mesh('RackFrame', TEX_BED, False)
    finials = F.Mesh('RackFinials', tex(head), True)
    stone = F.Mesh('RackFeet', TEX_STONE, False)
    irons = F.Mesh('RackIron', TEX_OWN, True)
    S = UV_STRIP
    post = {}; foot = {}; cap = {}
    for sx in (-1, 1):
        cx = sx * POST_X; side = 'left' if sx < 0 else 'right'
        foot[sx] = B((cx - FOOT[0], -FOOT[1], 0), (cx + FOOT[0], FOOT[1], FOOT_H))
        post[sx] = B((cx - POST_H, -POST_H, FOOT_H), (cx + POST_H, POST_H, POST_TOP))
        cap[sx] = B((cx - CAP, -CAP, POST_TOP), (cx + CAP, CAP, POST_TOP + CAP_H))
        t0 = mark(stone); box(stone, *foot[sx][1:], {'*': (0, 0, 0.7, 0.2), '-z': None}); track(f'frame: {side} stone foot -> ground', stone, t0, [('ground',)])
        t0 = mark(frame); box(frame, *post[sx][1:], {'*': S, '-z': None, '+z': (S[0], S[1], S[2], S[1] + 0.05)})
        track(f'frame: {side} post -> its foot', frame, t0, [foot[sx]])
        t0 = mark(frame); box(frame, *cap[sx][1:], {'*': (S[0], S[1], S[2], S[1] + 0.04)}); track(f'frame: {side} post cap -> post', frame, t0, [post[sx]])
        # finial: the dragon head's flat foot (z 131.1) seated on the cap, the head looking outward
        p = part(head, R=rotz(90 * sx), s=1.3)
        ft = p['V'][head['V'][:, 2] < 131.2]
        c = ft.mean(0); p['V'] = p['V'] + np.array([cx - c[0], -c[1], POST_TOP + CAP_H - 0.4 - ft[:, 2].min()])
        t0 = mark(finials); add(finials, p); track(f'frame: {side} dragon finial -> post cap', finials, t0, [cap[sx]])
    # top beam (arched), crossbars, shelf board and carved apron: all run SEAT into the posts
    t0 = mark(frame); arched_beam(frame, -IN - SEAT, IN + SEAT, BEAM_Y[0], BEAM_Y[1], BEAM_Z[0], BEAM_Z[1], ARCH)
    track('frame: top beam -> left post', frame, t0, [post[-1]]); track('frame: top beam -> right post', frame, t0, [post[1]])
    bar = {}
    for z in BARS:
        bar[z] = B((-IN - SEAT, BAR_Y[0], z - BAR_HALF), (IN + SEAT, BAR_Y[1], z + BAR_HALF))
        t0 = mark(frame); box(frame, *bar[z][1:], {'-y': UV_CARVE1, '+y': strip_rot(S), '+z': strip_rot(S), '-z': strip_rot(S)})
        nm = 'upper' if z == BARS[0] else 'lower'
        track(f'frame: {nm} crossbar -> left post', frame, t0, [post[-1]]); track(f'frame: {nm} crossbar -> right post', frame, t0, [post[1]])
    shelf = B((-IN - SEAT, SHELF_Y[0], SHELF_TOP - SHELF_T), (IN + SEAT, SHELF_Y[1], SHELF_TOP))
    t0 = mark(frame); box(frame, *shelf[1:], {'*': strip_rot(S), '-x': None, '+x': None, '-y': (S[0], S[1], S[2], S[1] + 0.03)})
    track('frame: shelf board -> left post', frame, t0, [post[-1]]); track('frame: shelf board -> right post', frame, t0, [post[1]])
    apron = B((-IN - SEAT, APRON_Y[0], APRON_Z[0]), (IN + SEAT, APRON_Y[1], APRON_Z[1]))
    t0 = mark(frame); box(frame, *apron[1:], {'-y': UV_CARVE2, '+y': strip_rot(S), '-z': strip_rot(S), '-x': (S[0], S[1], S[2], S[1] + 0.03),
                                          '+x': (S[0], S[1], S[2], S[1] + 0.03)})
    track('frame: shelf apron -> shelf board', frame, t0, [shelf]); track('frame: shelf apron -> left post', frame, t0, [post[-1]])
    track('frame: shelf apron -> right post', frame, t0, [post[1]])
    beam_end = {sx: B((sx * IN - SEAT if sx > 0 else -IN - SEAT, BEAM_Y[0], BEAM_Z[0]), (IN + SEAT if sx > 0 else -IN + SEAT, BEAM_Y[1], BEAM_Z[1]))
                for sx in (-1, 1)}
    beam_box = B((-IN, BEAM_Y[0], BEAM_Z[0]), (IN, BEAM_Y[1], BEAM_Z[1]))
    # iron corner brackets (horizontal leg on the beam/bar, vertical leg on the post), riveted
    for sx in (-1, 1):
        side = 'left' if sx < 0 else 'right'
        for z, nm, legs, held in [(BEAM_Z[0], 'beam', ((IN - 26, POST_X + 2, BEAM_Z[0] + 3, BEAM_Z[0] + 12), (POST_X - 7, POST_X + 2, BEAM_Z[0] - 30, BEAM_Z[0] + 3)), beam_box)] + \
                [(z, 'upper bar' if z == BARS[0] else 'lower bar', ((IN - 22, POST_X + 2, z - 4.5, z + 4.5), (POST_X - 7, POST_X + 2, z - 30, z - 4.5)), bar[z]) for z in BARS]:
            t0 = mark(irons); bracket(irons, sx, z, legs)
            # the plates are the first 24 triangles (two boxes), the rivets after
            track(f'frame: {side} {nm} bracket plate -> {nm}', irons, t0, [held], t0 + 12)
            track(f'frame: {side} {nm} bracket plate -> post', irons, t0 + 12, [post[sx]], t0 + 24)
            (hx0, hx1, hz0, hz1), (vx0, vx1, vz0, vz1) = legs
            X = lambda a, b: (min(sx * a, sx * b), max(sx * a, sx * b))
            plates = [B((X(hx0, hx1)[0], FRONT - PLATE, hz0), (X(hx0, hx1)[1], FRONT, hz1)), B((X(vx0, vx1)[0], FRONT - PLATE, vz0), (X(vx0, vx1)[1], FRONT, vz1))]
            track(f'frame: {side} {nm} bracket rivets -> plate', irons, t0 + 24, plates)
    hookbox = {}
    for x, z in HOOKS:
        t0 = mark(irons); hook(irons, x, z)
        peg = B((x - PEG, PEG_Y[0], z - PEG), (x + PEG, PEG_Y[1], z + PEG))
        prong = B((x - PEG, PEG_Y[0], z + PEG), (x + PEG, PEG_Y[0] + 2 * PEG, z + PEG + PRONG_H))
        hookbox[(x, z)] = (peg, prong)
        track(f'frame: hook peg at x {x:+.0f} -> {"upper" if z == BARS[0] else "lower"} bar', irons, t0, [bar[z]], t0 + 12)
        track(f'frame: hook prong at x {x:+.0f} -> peg', irons, t0 + 12, [peg])
    base = [frame, finials, stone, irons]

    slots = {}
    wolfhead = [s for s in wolfm if s['name'] == 'Wolf'][0]
    # Orphans of the Pack: a grey pelt pinned on the two left hooks of the upper bar, hanging against both bars
    m = F.Mesh('SlotOrphansPelt', tex(pelt), False, alpha=True, double=True)
    p = part(pelt, R=np.diag([0.36, 0.12, 0.56]))
    p['V'] = p['V'] + np.array([-65.0 - p['V'][:, 0].mean(), 0, 0])
    p = seat_shape(p, 1, FRONT, 1, 0.0)                    # its back on the bars' front plane
    p['V'][:, 1] -= 0.3                                    # 0.3 in front of it
    # the hide's top edge is ragged: hang it so that over each peg there are 4 units of hide above the peg
    Ps = surface_points(p['V'], p['T'])
    tops = [Ps[np.abs(Ps[:, 0] - hx) < PEG, 2].max() for hx, _ in HOOKS[:2]]
    p['V'][:, 2] += (HOOKS[0][1] + PEG + 4.0) - min(tops)
    t0 = mark(m); add(m, p, tint=(0.86, 0.86, 0.9, 1)); slots['Orphans'] = [m]
    track('Orphans: pelt -> the two hooks', m, t0, list(hookbox[HOOKS[0]]) + list(hookbox[HOOKS[1]]))
    track('Orphans: pelt -> crossbars (rests against)', m, t0, [bar[BARS[0]], bar[BARS[1]]])
    def shield_slot(key, cx, cz, r):
        wood = F.Mesh(f'Slot{key}Shield', TEX_OWN, False); iron = F.Mesh(f'Slot{key}Iron', TEX_OWN, True)
        t0 = mark(wood); yf = round_shield(wood, iron, cx, cz, r)
        disc = ('disc', cx, cz, r * 0.97, yf, FRONT)
        track(f'{key}: shield back -> upper bar', wood, t0, [bar[BARS[0]]])
        track(f'{key}: iron rim -> shield', iron, 0, [disc])
        t0 = mark(iron); nail(iron, cx, cz + r - 6, yf); track(f'{key}: nail head -> shield', iron, t0, [disc])
        return wood, iron, yf, disc
    # Beast of the Hunt: the wolf's head on a round shield, the shield's back on the upper bar
    cx, cz, r = 70.0, BARS[0], 24.0
    wood, iron, yf, disc = shield_slot('Beast', cx, cz, r)
    hm = F.Mesh('SlotBeastHead', tex(wolfhead), True, alpha=True)
    p = part(wolfhead, s=0.95); c = (p['V'].min(0) + p['V'].max(0)) / 2
    p['V'] = p['V'] + np.array([cx - c[0], 0, cz - 2 - c[2]])
    p = seat_shape(p, 1, yf, 1, 0.4)
    add(hm, p, tint=(0.82, 0.82, 0.86, 1)); slots['Beast'] = [wood, iron, hm]
    track('Beast: wolf head -> shield', hm, 0, [disc])
    # The White Stag: a bleached skull on a bigger round shield, centre of the upper bar
    cx, cz, r = 0.0, BARS[0] + 8.0, 30.0
    wood, iron, yf, disc = shield_slot('Stag', cx, cz, r)
    sm = F.Mesh('SlotStagSkull', tex(skull), True)
    p = part(skull, R=rotx(40) @ rotz(-90), s=1.15)
    sk = p['V']; near = np.hypot(sk[:, 0], sk[:, 2] - np.median(sk[:, 2])) < 12          # the cranium, not the antlers
    back = near & (sk[:, 1] > np.percentile(sk[near, 1], 85))
    c = sk[back].mean(0); p['V'] = sk + np.array([cx - c[0], 0, cz - 4 - c[2]])
    # seat on the cranium's back (antler tips may not set the depth)
    d = (yf + 0.4) - p['V'][near, 1].max(); p['V'][:, 1] += d
    over = p['V'][:, 1] > FRONT - 0.3        # nothing may go through the shield into the bar
    if over.any(): p['V'][:, 1] -= (p['V'][:, 1].max() - (FRONT - 0.3)) if p['V'][:, 1].max() > FRONT - 0.3 else 0
    add(sm, p, tint=(1.22, 1.22, 1.18, 1)); slots['WhiteStag'] = [wood, iron, sm]
    track('WhiteStag: stag skull -> shield', sm, 0, [disc])
    # The Sabre Cat Pair: a sabre tooth on a leather thong looped over the lower middle hook's peg
    lm = F.Mesh('SlotSabreThong', TEX_OWN, False); tm = F.Mesh('SlotSabreTooth', tex(tooth), True)
    hx, hz = HOOKS[2]; ly = (PEG_Y[0] + 2 * PEG + 0.6, PEG_Y[0] + 2 * PEG + 2.0)   # just behind the prong
    lr = own_rect('LEATHER'); L = {'*': lr}
    peg = hookbox[HOOKS[2]][0]
    t0 = mark(lm)
    box(lm, (hx - PEG - 0.8, ly[0], hz + PEG), (hx + PEG + 0.8, ly[1], hz + PEG + 0.8), L)     # over the peg
    box(lm, (hx - PEG - 0.8, ly[0], hz - PEG), (hx - PEG, ly[1], hz + PEG), L)                # down its sides
    box(lm, (hx + PEG, ly[0], hz - PEG), (hx + PEG + 0.8, ly[1], hz + PEG), L)
    box(lm, (hx - PEG - 0.8, ly[0], hz - PEG - 0.8), (hx + PEG + 0.8, ly[1], hz - PEG), L)    # under it
    track('SabreCat: thong loop -> hook peg', lm, t0, [peg])
    tz = hz - PEG - 0.8 - 6.0                                                                 # the thong's end
    strand = B((hx - 0.5, ly[0] + 0.2, tz), (hx + 0.5, ly[1] - 0.2, hz - PEG - 0.8))
    t0 = mark(lm); box(lm, *strand[1:], L)
    track('SabreCat: thong strand -> loop', lm, t0, [B((hx - PEG - 0.8, ly[0], hz - PEG - 0.8), (hx + PEG + 0.8, ly[1], hz - PEG))])
    p = part(tooth, R=rotx(90), s=2.6)
    top = p['V'][:, 2] > p['V'][:, 2].max() - 1.0
    c = p['V'][top].mean(0); p['V'] = p['V'] + np.array([hx - c[0], (ly[0] + ly[1]) / 2 - c[1], tz + 0.4 - p['V'][:, 2].max()])
    add(tm, p); slots['SabreCat'] = [lm, tm]
    track('SabreCat: tooth -> thong strand', tm, 0, [strand])
    # The Hunter's Apprentice: a carved heater shield on the lower bar, right, on a nail
    wood = F.Mesh('SlotApprenticeShield', TEX_OWN, False); iron = F.Mesh('SlotApprenticeIron', TEX_OWN, True)
    W, H = 34.0, 42.0; cx, ctop = 68.0, BARS[1] + 16.0
    out, (ssx, ssz) = heater_outline(W, H)
    pts = [(cx + x, ctop + z) for x, z in out]
    cr = RT.cell_rect(6)
    fu = lambda x, z: (cr[0] + (cr[2] - cr[0]) * (0.5 + (x - cx) / ssx), cr[1] + (cr[3] - cr[1]) * (0.04 + (ctop - z) / ssz))
    y0 = FRONT - 3.0
    prism(wood, pts, y0, FRONT, fu, own_rect('WOOD'), own_rect('WOOD'))
    track('Apprentice: heater shield back -> lower bar', wood, 0, [bar[BARS[1]]])
    P = np.array(pts); n = len(P)
    hbox = ('prism', tuple(map(tuple, P)), y0, FRONT)
    for i in range(n):                                   # iron edging along the outline, a little proud
        a, b = P[i], P[(i + 1) % n]; d = b - a; Lh = np.linalg.norm(d)
        k = max(1, int(Lh / 3))
        for j in range(k):
            q0 = a + d * j / k; q1 = a + d * (j + 1) / k; mid = (q0 + q1) / 2
            nrm = np.array([-d[1], d[0]]) / Lh
            if np.dot(nrm, mid - P.mean(0)) > 0: nrm = -nrm
            in0, in1 = q0 + nrm * 1.8, q1 + nrm * 1.8
            s_ = own_rect('IRON')
            iron.quad([(q0[0], y0 - 0.6, q0[1]), (q1[0], y0 - 0.6, q1[1]), (in1[0], y0 - 0.6, in1[1]), (in0[0], y0 - 0.6, in0[1])],
                      [(0, -1, 0)] * 4, [(s_[0], s_[1]), (s_[2], s_[1]), (s_[2], s_[3]), (s_[0], s_[3])], [WHITE] * 4)
            iron.quad([(q0[0], y0 - 0.6, q0[1]), (q1[0], y0 - 0.6, q1[1]), (q1[0], FRONT - 0.2, q1[1]), (q0[0], FRONT - 0.2, q0[1])],
                      [(-nrm[0], 0, -nrm[1])] * 4, [(s_[0], s_[1]), (s_[2], s_[1]), (s_[2], s_[3]), (s_[0], s_[3])], [WHITE] * 4)
    track('Apprentice: iron edging -> heater shield', iron, 0, [hbox])
    t0 = mark(iron); nail(iron, cx, ctop - 4.0, y0); track('Apprentice: nail head -> heater shield', iron, t0, [hbox])
    slots['Apprentice'] = [wood, iron]
    # six carved totem tablets standing on the shelf
    for i, (name, x) in enumerate(zip(TOTEMS, TOTEM_X)):
        m = F.Mesh(f'SlotTotem{name}', TEX_OWN, False)
        out = [(x + px, SHELF_TOP + pz) for px, pz in tablet_outline(TABLET_W, TABLET_H)][::-1]
        cr = RT.cell_rect(i); tu = RT.TAB_U
        fu = lambda px, pz, x=x, cr=cr, tu=tu: (cr[0] + (cr[2] - cr[0]) * (tu[0] + (tu[1] - tu[0]) * ((px - x) / TABLET_W + 0.5)),
                                               cr[1] + (cr[3] - cr[1]) * (1 - (pz - SHELF_TOP) / TABLET_H))
        prism(m, out, TABLET_Y[0], TABLET_Y[1], fu, own_rect('WOOD'), own_rect('WOOD'))
        slots['Totem' + name] = [m]
        track(f'Totem{name}: tablet -> shelf board', m, 0, [shelf])

    boxes = []
    for sx in (-1, 1):
        cx = sx * POST_X
        boxes.append(HB.aabb((cx - FOOT[0], -FOOT[1], 0), (cx + FOOT[0], FOOT[1], FOOT_H), HB.M_STONE))
        boxes.append(HB.aabb((cx - POST_H, -POST_H, FOOT_H), (cx + POST_H, POST_H, POST_TOP + CAP_H), HB.M_WOOD))
    boxes.append(HB.aabb((-IN, BEAM_Y[0], BEAM_Z[0]), (IN, BEAM_Y[1], BEAM_Z[1] + ARCH * 0.6), HB.M_WOOD))
    for z in BARS:
        boxes.append(HB.aabb((-IN, BAR_Y[0], z - BAR_HALF), (IN, BAR_Y[1], z + BAR_HALF), HB.M_WOOD))
    boxes.append(HB.aabb((-IN, SHELF_Y[0], APRON_Z[0]), (IN, SHELF_Y[1], SHELF_TOP), HB.M_WOOD))
    return base, slots, boxes


def _node(name_idx, children, hidden):
    return F._avobj(name_idx, 0x0008000E | (1 if hidden else 0)) + struct.pack('<I', len(children)) + \
        b''.join(struct.pack('<i', c) for c in children) + struct.pack('<I', 0)


def write(path, root_name, base, slots, boxes, slots_hidden=True, only=None):
    """root BSFadeNode: BSXFlags, collision chain, the base shapes, then one NiNode per slot (HW_Slot_<name>) with its shapes"""
    order = [s for s in SLOTS if s in slots and (only is None or s in only)]
    strings = [root_name, 'BSX'] + [m.name for m in base] + [f'HW_Slot_{s}' for s in order] + [m.name for s in order for m in slots[s]]
    blocks = [None, None]
    col = -1
    if boxes:
        ch, col = HB.chain(2, boxes); blocks += ch
    def shape_blocks(m, name_idx):
        b = len(blocks)
        blocks.append(('BSTriShape', F.trishape_bytes(m, name_idx, b + 1, b + 3 if m.alpha else -1)))
        blocks.append(('BSLightingShaderProperty', F.shader_bytes(m, b + 2)))
        blocks.append(('BSShaderTextureSet', F.texset_bytes(m)))
        if m.alpha:
            blocks.append(('NiAlphaProperty', struct.pack('<IIiHB', 0xFFFFFFFF, 0, -1, 0x12EC, 128)))
        return b
    kids = []
    for i, m in enumerate(base):
        kids.append(shape_blocks(m, 2 + i))
    si = 2 + len(base); mi = si + len(order)
    for s in order:
        ni = len(blocks); blocks.append(None); kids.append(ni)
        ch = []
        for m in slots[s]:
            ch.append(shape_blocks(m, mi)); mi += 1
        blocks[ni] = ('NiNode', _node(si, ch, slots_hidden)); si += 1
    root = F._avobj(0, 0x0008000E, extra=(1,), coll=col)
    root += struct.pack('<I', len(kids)) + b''.join(struct.pack('<i', k) for k in kids) + struct.pack('<I', 0)
    blocks[0] = ('BSFadeNode', root)
    blocks[1] = ('BSXFlags', struct.pack('<II', 1, 0x82 if boxes else 0))
    types = []
    for t, _ in blocks:
        if t not in types: types.append(t)
    out = b'Gamebryo File Format, Version 20.2.0.7\n'
    out += struct.pack('<IBII', 0x14020007, 1, 12, len(blocks)) + struct.pack('<I', 100)
    out += F._short('Renzo') + F._short('') + F._short('')
    out += struct.pack('<H', len(types)) + b''.join(F._sized(t) for t in types)
    out += b''.join(struct.pack('<H', types.index(t)) for t, _ in blocks) + b''.join(struct.pack('<I', len(d)) for _, d in blocks)
    out += struct.pack('<II', len(strings), max(len(s) for s in strings)) + b''.join(F._sized(s) for s in strings)
    out += struct.pack('<I', 0) + b''.join(d for _, d in blocks) + struct.pack('<Ii', 1, 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(out)


def tri_count(base, slots):
    return sum(len(m.T) for m in base), {k: sum(len(m.T) for m in v) for k, v in slots.items()}


def main(outdir):
    base, slots, boxes = build()
    p = os.path.join(outdir, 'meshes', 'Renzo', 'Hearthward', 'TrophyRack.nif')
    write(p, 'HWTrophyRack', base, slots, boxes)
    b, s = tri_count(base, slots)
    print(p, 'tris: frame', b, 'slots', s, 'total', b + sum(s.values()), len(boxes), 'boxes')
    return p


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'assets'))

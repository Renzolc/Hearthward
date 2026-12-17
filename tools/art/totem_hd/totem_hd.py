# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
r"""Hunter's Totem HD redesign (all custom art): a carved Nordic hunter's pole that grows one carved tier per finished Ledger quest.
Same nodes and heights as tools/art/totempole.py (HW_Slot_<quest>, HW_Slot_WhiteStagSpared, HW_Slot_Totem<t>, HW_Crown_0..5;
stump top 70, tiers 52, collar 9) and the same box collision (footing drum, pole drum to 104, a box per standing stone).
  pole: each section a displaced 256-sided log (radius 20) carved from its own height field (pole_art.py): a raised braided collar
        at its top, a recessed beaded front panel where the trophy hangs, a sunken side panel with the quest's carving (mirrored
        left and right) and carved feather scales round the back; the stump flares into roots and carries the Hunter's Mark
  trophies (all modelled here): a grey wolf pelt nailed up (Orphans), a painted round shield with a snarling wolf's head (Beast),
        a stag skull with antlers / two shed antlers bound crossed (White Stag), two sabre fangs on a leather thong from an iron peg
        (Sabre Cat Pair), Elsa's painted heater shield (Apprentice); shields sit on cleats shaped to the log
  crown: a carved end-grain cap and a prow-style dragon's head; base: a dressed-stone footing and six carved runestones
Textures: textures\Renzo\Hearthward\Totem\TotemPole (4096), TotemTrophies (4096), TotemStone (2048), each with _n (specular in alpha).
usage: totem_hd.py <outdir>"""
import os, sys, math
import numpy as np, cv2
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import lib_hd as L
import totem_cfg as C
import pole_art as A
import foundation as F
import havok_boxes as HB
import totempole as TP
import trophyrack as TR

R = C.R; PX = C.PX
WHITE = (1.0, 1.0, 1.0, 1.0)
ART = None; HG = {}
CONTACTS = []   # dict(name, mesh, t0, t1, holder): holder ('pole',) | ('ground',) | ('mesh', mesh, t0, t1)
CLEAR = []      # (name, mesh, t0, t1): must not go into the pole anywhere


def track(name, m, t0, holder, kind='rest'):
    CONTACTS.append(dict(name=name, mesh=m, t0=t0, t1=len(m.T), holder=holder, kind=kind))


def rect(reg, S):
    return C.uvrect(reg, S)


TPR = lambda n: rect(C.TROPHY_REG[n], C.TROPHY_S)
SPR = lambda n: rect(C.STONE_REG[n], C.STONE_S)
PPR = lambda n: rect(C.POLE_REG[n], C.POLE_S)


# ---------------- the pole's height (geometry) ----------------
def load_art():
    global ART
    ART = dict(np.load(os.path.join(HERE, 'work', 'pole_art.npz')))
    for k in C.SECTIONS:
        H = ART[k].astype(np.float32)
        p = 12; Hp = np.concatenate([H[:, -p:], H, H[:, :p]], 1)
        HG[k] = cv2.GaussianBlur(Hp, (0, 0), 2.5)[:, p:-p]


def sec_of(z):
    if z < C.STUMP_TOP: return 'Stump', C.STUMP_TOP
    k = min(5, int((z - C.STUMP_TOP) // C.TIER_H) + 1)
    return C.QUESTS[k - 1], C.top_of(k)


def remap(img, x, y):
    """bilinear sample at texel coordinates (x wraps, y clamps)"""
    x = np.asarray(x, np.float32); y = np.asarray(y, np.float32); sh = x.shape
    x = x.ravel(); y = y.ravel(); n = len(x); w = 1024; pad = (-n) % w
    xp = np.concatenate([x, np.zeros(pad, np.float32)]).reshape(-1, w); yp = np.concatenate([y, np.zeros(pad, np.float32)]).reshape(-1, w)
    out = np.concatenate([cv2.remap(img.astype(np.float32), xp[i:i + 16000], yp[i:i + 16000], cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP).ravel()
                          for i in range(0, len(xp), 16000)])
    return out[:n].reshape(sh)


def surf_r(th, z):
    """the carved log's radius at angle th (0 = front, towards +x) and height z (the mesh's own geometry)"""
    th = np.atleast_1d(np.asarray(th, float)); z = np.atleast_1d(np.asarray(z, float)); out = np.full(th.shape, R)
    for k in C.SECTIONS:
        z1 = C.STUMP_TOP if k == 'Stump' else C.top_of(C.QUESTS.index(k) + 1); z0 = z1 - C.SEC_HU[k]
        m = (z >= z0 - 1e-6) & (z <= z1 + 1e-6)
        if not m.any(): continue
        u = ((th[m] / (2 * math.pi) + 0.5) % 1.0) * C.SEC_W - 0.5
        v = np.clip((z1 - z[m]) * PX - 0.5, 0, HG[k].shape[0] - 1)
        out[m] = R + remap(HG[k], u, v)
    return out


def pole_point(a, z, off):
    """a: arc units from the front at the bare radius; a point off units out from the carved surface"""
    th = np.asarray(a, float) / R
    r = surf_r(th, z) + off
    return np.stack([r * np.sin(th), -r * np.cos(th), np.asarray(z, float) * np.ones_like(th)], -1)


def pole_section(key):
    z1 = C.STUMP_TOP if key == 'Stump' else C.top_of(C.QUESTS.index(key) + 1); hu = C.SEC_HU[key]
    NC = 112; NR = int(round(hu / 1.25))  # Dec 17 slim pass (was 256 x 0.5): the carving the mesh drops goes into the normal map below
    j = np.arange(NC + 1); i = np.arange(NR + 1)
    th = 2 * math.pi * (j / NC - 0.5); zt = i * hu / NR
    TH, ZT = np.meshgrid(th, zt)
    G = remap(HG[key], (j / NC * C.SEC_W - 0.5)[None, :] * np.ones((NR + 1, 1)), np.clip(ZT * PX - 0.5, 0, HG[key].shape[0] - 1))
    if key == 'Stump':
        G[-1] = np.maximum(G[-1], 0)
    r = R + G
    P = np.stack([r * np.sin(TH), -r * np.cos(TH), z1 - ZT], -1)
    x0, y0 = C.SEC_ORIGIN[key]; S = C.POLE_S
    uv = np.stack([(x0 + 8 + j[None, :] / NC * C.SEC_W) / S * np.ones((NR + 1, 1)), (y0 + ZT * PX) / S], -1)
    V, UV, T = L.grid_mesh(P, uv)
    Nr = np.stack([np.sin(TH), -np.cos(TH), np.zeros_like(TH)], -1).reshape(-1, 3)
    T = L.orient(V, T, Nr)
    N = L.vnormals(V, T).reshape(NR + 1, NC + 1, 3)
    avg = N[:, 0] + N[:, -1]; avg /= np.linalg.norm(avg, axis=1)[:, None]; N[:, 0] = avg; N[:, -1] = avg
    m = L.Mesh(('TotemStump' if key == 'Stump' else f'Tier{C.QUESTS.index(key) + 1}{key}Log'), C.TEX_POLE, True)
    m.add(V, N.reshape(-1, 3), UV, WHITE, T)
    # the normal map: what the mesh cannot follow (H minus the mesh's own bilinear height) plus the fine detail
    h = ART[key].shape[0]
    gx = (np.arange(C.SEC_W) + 0.5) / C.SEC_W * NC; gy = (np.arange(h) + 0.5) / PX / (hu / NR)
    GX, GY = np.meshgrid(gx, gy)
    Gup = cv2.remap(G.astype(np.float32), GX.astype(np.float32), GY.astype(np.float32), cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)
    D = ART[key].astype(np.float32) - Gup + ART[key + '_detail'].astype(np.float32)
    return m, D


# ---------------- generic shapes ----------------
def lathe(m, prof, uvf, seg=128, th0=0.0, th1=2 * math.pi, centre=(0, 0, 0), col=WHITE):
    """revolve prof [(r, z)] (top to bottom) between th0 and th1; uvf(t_round 0..1, s_profile 0..1, r, th) -> uv"""
    prof = np.array(prof, float); n = len(prof)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))]); s /= max(s[-1], 1e-9)
    ths = np.linspace(th0, th1, seg + 1)
    TH, Ri = np.meshgrid(ths, prof[:, 0]); _, Zi = np.meshgrid(ths, prof[:, 1]); _, Si = np.meshgrid(ths, s)
    P = np.stack([Ri * np.sin(TH) + centre[0], -Ri * np.cos(TH) + centre[1], Zi + centre[2]], -1)
    Tt = (TH - th0) / (th1 - th0)
    uv = np.stack(uvf(Tt, Si, Ri, TH), -1)
    V, UV, T = L.grid_mesh(P, uv)
    # outward/up reference for winding: the profile's own normal
    dz = np.gradient(prof[:, 1]); dr = np.gradient(prof[:, 0])
    nr, nz_ = -dz, dr
    nr = np.where(np.abs(nr) + np.abs(nz_) < 1e-9, 0, nr)
    Nref = np.stack([nr[:, None] * np.sin(TH), -nr[:, None] * np.cos(TH), nz_[:, None] * np.ones_like(TH)], -1).reshape(-1, 3)
    # profiles run top to bottom on the outside: their normal is (+dz?, ...): orient by the radial reference
    T = L.orient(V, T, Nref)
    N = L.vnormals(V, T)
    return m.add(V, N, UV, col, T)


def tube(m, path, radii, uv_rect, ring=12, side=None, flat=1.0, col=WHITE, cap=True, closed=False):
    """a swept tube along path (n x 3) with radii (n); flat squashes the cross-section along side; u along, v round"""
    P = np.asarray(path, float); n = len(P); rad = np.broadcast_to(np.asarray(radii, float), (n,))
    Tg = np.gradient(P, axis=0); Tg /= np.maximum(np.linalg.norm(Tg, axis=1)[:, None], 1e-9)
    ref = np.array(side if side is not None else (0.3, 0.2, 0.93), float)
    Nn = np.zeros_like(P); Bn = np.zeros_like(P)
    prev = None
    for i in range(n):
        if prev is None:
            a = np.cross(Tg[i], ref)
            if np.linalg.norm(a) < 1e-6: a = np.cross(Tg[i], (1, 0, 0))
        else:
            a = prev - Tg[i] * np.dot(prev, Tg[i])
        a /= np.linalg.norm(a); Nn[i] = a; Bn[i] = np.cross(Tg[i], a); prev = a
    if side is not None:
        for i in range(n):
            s_ = np.array(side, float) - Tg[i] * np.dot(side, Tg[i]); s_ /= max(np.linalg.norm(s_), 1e-9)
            Nn[i] = s_; Bn[i] = np.cross(Tg[i], s_)
    ang = np.linspace(0, 2 * math.pi, ring + 1)
    L_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); t = L_ / max(L_[-1], 1e-9)
    ca, sa = np.cos(ang), np.sin(ang)
    Q = P[:, None, :] + rad[:, None, None] * (ca[None, :, None] * Nn[:, None, :] * flat + sa[None, :, None] * Bn[:, None, :])
    u0, v0, u1, v1 = uv_rect
    uv = np.stack([u0 + (u1 - u0) * t[:, None] * np.ones((1, ring + 1)), v0 + (v1 - v0) * (ang / (2 * math.pi))[None, :] * np.ones((n, 1))], -1)
    V, UV, T = L.grid_mesh(Q, uv)
    Nref = (ca[None, :, None] * Nn[:, None, :] / max(flat, 1e-3) + sa[None, :, None] * Bn[:, None, :]).reshape(-1, 3)
    T = L.orient(V, T, Nref)
    N = L.vnormals(V, T).reshape(n, ring + 1, 3)
    avg = N[:, 0] + N[:, -1]; avg /= np.maximum(np.linalg.norm(avg, axis=1)[:, None], 1e-9); N[:, 0] = avg; N[:, -1] = avg
    if closed:
        avg = N[0] + N[-1]; avg /= np.maximum(np.linalg.norm(avg, axis=1)[:, None], 1e-9); N[0] = avg; N[-1] = avg
    o = m.add(V, N.reshape(-1, 3), UV, col, T)
    if cap and not closed:
        for end, sgn in ((0, -1), (n - 1, 1)):
            if rad[end] < 0.02: continue
            c = P[end]; ring_pts = Q[end, :-1]
            Vc = np.vstack([c, ring_pts]); Nc = np.tile(Tg[end] * sgn, (ring + 1, 1))
            UVc = np.tile([(u0 + u1) / 2 if end else u0, (v0 + v1) / 2], (ring + 1, 1))
            Tc = np.array([[0, 1 + k, 1 + (k + 1) % ring] for k in range(ring)])
            Tc = L.orient(Vc, Tc, Nc)
            m.add(Vc, Nc, UVc, col, Tc)
    return o


def cyl(m, p0, p1, r, uv_rect, ring=16, col=WHITE):
    p0 = np.array(p0, float); p1 = np.array(p1, float)
    return tube(m, np.linspace(p0, p1, 2), [r, r], uv_rect, ring=ring, col=col)


def sdf_part(m, fn, lo, hi, step, classify, rects, col_fn=None, local=None, box=None):
    """marching cubes of fn, UVs by per-triangle class: classify(centroids, face normals) -> class id; rects[id] = (uv rect,
    axes (u_axis, v_axis, flip_u), lo, hi)"""
    V, N, T = L.sdf_mesh(fn, lo, hi, step)
    fnm = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); fnm /= np.maximum(np.linalg.norm(fnm, axis=1)[:, None], 1e-12)
    cen = V[T].mean(1)
    cls = classify(cen, fnm)
    keys = T * 64 + cls[:, None]
    uniq, inv = np.unique(keys.ravel(), return_inverse=True)
    vi = uniq // 64; vc = uniq % 64
    V2, N2 = V[vi], N[vi]; UV = np.zeros((len(vi), 2))
    for cid, (r_, ua, va, lo_, hi_) in rects.items():
        mm = vc == cid
        if not mm.any(): continue
        q = (V2[mm] - np.array(lo_)) / np.maximum(np.array(hi_) - np.array(lo_), 1e-6)
        UV[mm, 0] = r_[0] + (r_[2] - r_[0]) * np.clip(q[:, ua], 0, 1)
        UV[mm, 1] = r_[1] + (r_[3] - r_[1]) * np.clip(1 - q[:, va], 0, 1)
    Cc = col_fn(V2, vc) if col_fn else WHITE
    T2 = inv.reshape(-1, 3)
    return m.add(V2, N2, UV, Cc, T2)


def axis_class(base=0):
    """dominant axis of the face normal: 0 x, 1 y, 2 z (+ base)"""
    return lambda cen, fn: base + np.argmax(np.abs(fn), 1)


# ---------------- SDF primitives ----------------
def sd_sph(P, c, r): return np.linalg.norm(P - np.array(c), axis=1) - r


def sd_ell(P, c, r):
    q = (P - np.array(c)) / np.array(r); k0 = np.linalg.norm(q, axis=1); k1 = np.linalg.norm(q / np.array(r), axis=1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-9)


def sd_cone(P, a, b, ra, rb):
    a = np.array(a, float); b = np.array(b, float); ba = b - a
    t = np.clip(((P - a) @ ba) / (ba @ ba), 0, 1)
    return np.linalg.norm(P - (a + t[:, None] * ba), axis=1) - (ra + (rb - ra) * t)


def sd_chain(P, pts, rads):
    d = None
    for i in range(len(pts) - 1):
        e = sd_cone(P, pts[i], pts[i + 1], rads[i], rads[i + 1]); d = e if d is None else smin(d, e, 0.6)
    return d


def sd_box(P, c, h, rnd=0.0):
    q = np.abs(P - np.array(c)) - (np.array(h) - rnd)
    return np.linalg.norm(np.maximum(q, 0), axis=1) + np.minimum(q.max(1), 0) - rnd


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def smax(a, b, k): return -smin(-a, -b, k)


def sines(P, seed, amp, freq, n=7):
    r = np.random.default_rng(seed); out = np.zeros(len(P))
    for i in range(n):
        d = r.normal(0, 1, 3); d /= np.linalg.norm(d); f = freq * (1.6 ** (i % 4)) * r.uniform(0.7, 1.3)
        out += amp / (1 + i * 0.6) * np.sin(P @ d * f + r.uniform(0, 6.28))
    return out


# ---------------- the crown: cap and dragon ----------------
def dragon_sdf(P):
    neck_p = [(0, 2.0, 0.6), (0, 2.6, 6), (0, 1.6, 13), (0, -0.8, 19), (0, -3.0, 24), (0, -5.0, 28)]
    d = sd_chain(P, neck_p, [6.4, 5.5, 4.9, 4.5, 4.2, 4.3])
    d = smin(d, sd_cone(P, (0, 2.0, -0.4), (0, 2.0, 1.6), 8.0, 7.0), 1.5)                         # the foot on the cap
    d = smin(d, sd_ell(P, (0, -6.0, 30.5), (4.8, 6.0, 4.4)), 1.2)                                 # skull
    d = smin(d, sd_cone(P, (0, -9.0, 30.6), (0, -19.5, 29.9), 3.4, 2.1), 1.0)                     # upper snout
    d = smin(d, sd_sph(P, (0, -19.9, 30.9), 2.0), 0.8)                                             # curled nose
    d = smin(d, sd_cone(P, (0, -7.0, 26.4), (0, -17.0, 24.2), 2.6, 1.3), 1.0)                     # lower jaw
    d = smax(d, -sd_cone(P, (0, -9.5, 28.0), (0, -22.0, 26.6), 0.9, 1.6), 0.4)                    # open mouth
    for sx in (-1, 1):
        d = smin(d, sd_ell(P, (sx * 3.3, -8.6, 33.0), (1.8, 2.8, 1.3)), 0.8)                     # brow
        d = smax(d, -sd_sph(P, (sx * 3.6, -9.6, 31.7), 1.5), 0.3)                                 # socket
        d = np.minimum(d, sd_sph(P, (sx * 3.2, -9.5, 31.7), 1.05))                                # eye
        d = smax(d, -sd_sph(P, (sx * 1.1, -20.6, 31.6), 0.65), 0.2)                               # nostril
        d = smin(d, sd_chain(P, [(sx * 2.6, -4.0, 33.4), (sx * 3.8, 0.0, 36.6), (sx * 4.6, 5.0, 37.6), (sx * 4.6, 9.5, 35.6),
                                 (sx * 3.9, 11.5, 32.8)], [1.5, 1.2, 0.9, 0.55, 0.2]), 0.5)        # horns
        d = smin(d, sd_ell(P, (sx * 4.3, -2.5, 28.6), (0.9, 3.4, 2.6)), 0.6)                      # cheek frill
        for k in range(5):
            y = -11.0 - k * 1.7
            d = smin(d, sd_cone(P, (sx * 1.9, y, 28.2), (sx * 1.9, y - 0.2, 26.7), 0.42, 0.05), 0.1)   # upper teeth
            d = smin(d, sd_cone(P, (sx * 1.5, y + 0.8, 25.4 - k * 0.15), (sx * 1.5, y + 0.6, 26.6 - k * 0.15), 0.34, 0.05), 0.1)
    for k, (yb, zb) in enumerate([(7.2, 4.5), (7.0, 9.0), (6.2, 13.5), (4.6, 17.5), (2.4, 21.5), (0.2, 25.2), (-1.8, 29.0)]):
        Pq = P.copy(); Pq[:, 0] *= 2.6                                                              # mane fins: thin
        d = smin(d, sd_cone(Pq, (0, yb - 2.5, zb - 1.0), (0, yb + 2.4, zb + 2.8), 1.6, 0.12), 0.5)
    d = d + 0.12 * sines(P, 7, 0.6, 1.3, 5)
    return np.maximum(d, -(P[:, 2] + 0.3))


DRAGON = None
DRAGON_SCALE = 1.3


def crown(k):
    global DRAGON
    z = C.top_of(k)
    cap = L.Mesh(f'Crown{k}Cap', C.TEX_POLE, True)
    eg = PPR('ENDGRAIN'); cs = PPR('CAPSIDE')
    rr = R + C.CAP_W
    def uv_top(t, s, r, th):
        x = r * np.sin(th) / rr; y = -r * np.cos(th) / rr
        return eg[0] + (eg[2] - eg[0]) * (0.5 + 0.47 * x), eg[1] + (eg[3] - eg[1]) * (0.5 + 0.47 * y)
    t0 = len(cap.T)
    lathe(cap, [(0.0, z + C.CAP_H), (rr - 2.2, z + C.CAP_H)], uv_top)
    lathe(cap, [(rr - 2.2, z + C.CAP_H), (rr - 0.6, z + C.CAP_H - 0.25), (rr, z + C.CAP_H - 1.1), (rr, z + 1.2), (rr - 0.5, z + 0.35), (R + 0.6, z)],
          lambda t, s, r, th: (cs[0] + (cs[2] - cs[0]) * t, cs[1] + (cs[3] - cs[1]) * s))
    lathe(cap, [(R + 0.6, z), (0.0, z)], uv_top)
    track(f'crown {k}: cap -> top of level {k}', cap, t0, ('pole',))
    dr = L.Mesh(f'Crown{k}Dragon', C.TEX_POLE, True)
    if DRAGON is None:
        tmp = L.Mesh('tmp', C.TEX_POLE, True)
        lo, hi = (-9, -24, -0.6), (9, 14, 41)
        rg = PPR('DRAGON')
        rects = {0: (rg, 1, 2, lo, hi), 1: (rg, 0, 2, lo, hi), 2: (rg, 0, 1, lo, hi)}
        sdf_part(tmp, dragon_sdf, lo, hi, 0.34, axis_class(), rects)
        DRAGON = tmp
    o = dr.add(DRAGON.V * DRAGON_SCALE + np.array([0, 0, z + C.CAP_H]), DRAGON.N, DRAGON.UV, DRAGON.C, DRAGON.T)
    track(f'crown {k}: dragon head -> cap', dr, 0, ('mesh', cap, 0, len(cap.T)))
    CLEAR.append((f'crown {k}: dragon', dr, 0, len(dr.T)))
    return [cap, dr]


# ---------------- trophies ----------------
def body(k):
    z1 = C.top_of(k); z0 = z1 - C.TIER_H
    return z0, z1, z0 + 1.6, z1 - C.COLLAR_H - 1.0


def nail(m, a, z, out_len=1.4, head_r=0.75, depth=1.0, base_off=0.0, holder=None, name='nail'):
    """an iron nail driven into the log at arc a, height z: shank depth units in, head proud by out_len"""
    th = a / R; n = np.array([math.sin(th), -math.cos(th), 0.0])
    s = surf_r([th], [z])[0]
    c = n * s; c[2] = z
    t0 = len(m.T)
    cyl(m, c - n * depth, c + n * (base_off + out_len), 0.28, TPR('IRON'), ring=8)
    cyl(m, c + n * (base_off + out_len - 0.45), c + n * (base_off + out_len), head_r, TPR('IRON'), ring=14)
    track(name + ' -> log', m, t0, ('pole',))
    return c, n


def pelt_tier():
    k = 1; z0, z1, zb, zt = body(k)
    hide = L.Mesh('Tier1Hide', C.TEX_TROPHY, True, alpha=True, double=True)
    irons = L.Mesh('Tier1Iron', C.TEX_TROPHY, True)
    ztop = zt - 1.0
    import tex_all as TX
    from PIL import Image, ImageDraw
    step = 0.66  # Dec 17 slim pass (was 0.33)
    A_ = np.arange(-C.PELT_W / 2, C.PELT_W / 2 + 1e-6, step); Dd = np.arange(0, C.PELT_H + 1e-6, step)
    AA, DD = np.meshgrid(A_, Dd)
    fold = 0.55 * (0.5 + 0.5 * np.sin(AA * 0.75 + 1.2)) * A.smooth(3.0, 9.0, DD) + 0.25 * A.smooth(26, 34, DD) * (np.abs(AA) < 3)
    P = pole_point(AA.ravel(), (ztop - DD).ravel(), (0.24 + fold).ravel()).reshape(AA.shape + (3,))
    pr = TPR('PELT')
    uv = np.stack([pr[0] + (pr[2] - pr[0]) * (AA + C.PELT_W / 2) / C.PELT_W, pr[1] + (pr[3] - pr[1]) * DD / C.PELT_H], -1)
    V, UV, T = L.grid_mesh(P, uv)
    im = Image.new('L', (len(A_) * 4, len(Dd) * 4), 0); d = ImageDraw.Draw(im)
    d.polygon([((x + C.PELT_W / 2) / step * 4, y / step * 4) for x, y in TX.pelt_shape()], fill=255)
    msk = np.asarray(im.resize((len(A_), len(Dd)), Image.BILINEAR)) > 0
    msk = cv2.dilate(msk.astype(np.uint8), np.ones((3, 3), np.uint8)).ravel() > 0
    keep = msk[T].any(1); T = T[keep]
    th = np.arctan2(V[:, 0], -V[:, 1]); Nr = np.stack([np.sin(th), -np.cos(th), 0 * th], 1)
    T = L.orient(V, T, Nr)
    used = np.unique(T); remapi = -np.ones(len(V), int); remapi[used] = np.arange(len(used))
    V, UV, T = V[used], UV[used], remapi[T]
    N = L.vnormals(V, T)
    hide.add(V, N, UV, WHITE, T)
    track('Orphans: grey pelt -> log (hangs on it)', hide, 0, ('pole',))
    for sx in (-1, 1):
        c, n = nail(irons, sx * 10.8, ztop - 3.2, base_off=0.24 + 0.55 * (0.5 + 0.5 * math.sin(sx * 10.8 * 0.75 + 1.2)) * 0.0 + 0.3, name=f'Orphans: nail {"right" if sx > 0 else "left"}')
    CLEAR.append(('Orphans: pelt', hide, 0, len(hide.T)))
    return [hide, irons]


def cleat(m, zc, half_w, half_h, front):
    """a wooden block shaped to the log on its back, flat in front at y = front (negative)"""
    rr = surf_r([0.0], [zc])[0] - 0.3
    fn = lambda P: np.maximum(sd_box(P, (0, (front - 12) / 2 + 0.0, zc), (half_w, abs(front + 12) / 2 + 0.0, half_h), 0.6),
                              rr - np.hypot(P[:, 0], P[:, 1]))
    fn2 = lambda P: np.maximum(np.maximum(sd_box(P, (0, (front - 10.0) / 2, zc), (half_w, (10.0 - front) / 2 if False else abs(front + 10.0) / 2, half_h), 0.5),
                                          rr - np.hypot(P[:, 0], P[:, 1])), P[:, 1] - (-10.0))
    wt = TPR('WOODTILE'); lo = (-half_w - 1, front - 1, zc - half_h - 1); hi = (half_w + 1, -10, zc + half_h + 1)
    rects = {0: (wt, 1, 2, lo, hi), 1: (wt, 0, 2, lo, hi), 2: (wt, 0, 1, lo, hi)}
    def fnc(P):
        y0 = front; y1 = -12.0
        box = sd_box(P, (0, (y0 + y1) / 2, zc), (half_w, (y1 - y0) / 2, half_h), 0.5)
        return np.maximum(box, rr - np.hypot(P[:, 0], P[:, 1]))
    t0 = len(m.T)
    sdf_part(m, fnc, (-half_w - 1, front - 1, zc - half_h - 1), (half_w + 1, -11, zc + half_h + 1), 0.3, axis_class(), rects)
    return t0


def wolf_sdf(P):
    """a snarling wolf's head (local: shield face at y = 0, the head out along -y)"""
    d = sd_ell(P, (0, -1.4, 0.4), (6.6, 2.6, 7.6))                                    # neck ruff on the mount
    d = smin(d, sd_ell(P, (0, -5.0, 1.6), (5.0, 5.4, 4.6)), 1.4)                     # cranium
    d = smin(d, sd_cone(P, (0, -8.0, 0.6), (0, -16.8, -0.9), 3.0, 1.45), 1.2)        # muzzle
    d = smin(d, sd_ell(P, (0, -17.0, -0.3), (1.05, 0.9, 0.85)), 0.5)                 # nose
    d = smin(d, sd_cone(P, (0, -6.6, -2.4), (0, -15.0, -3.9), 2.2, 1.1), 0.9)        # lower jaw
    d = smax(d, -sd_cone(P, (0, -8.6, -1.9), (0, -17.0, -2.6), 0.45, 0.95), 0.25)    # the snarl
    for sx in (-1, 1):
        d = smin(d, sd_cone(P, (sx * 3.0, -3.6, 5.0), (sx * 4.3, -2.4, 10.6), 2.0, 0.25), 0.8)   # ears
        d = smax(d, -sd_ell(P, (sx * 3.3, -4.6, 6.6), (0.9, 0.5, 2.0)), 0.2)
        d = smin(d, sd_ell(P, (sx * 4.6, -3.6, -1.4), (2.6, 3.2, 3.4)), 1.0)        # cheek ruff
        d = smin(d, sd_ell(P, (sx * 2.5, -8.6, 3.4), (1.6, 1.6, 0.9)), 0.6)         # brow
        d = smax(d, -sd_sph(P, (sx * 2.6, -9.2, 2.4), 1.0), 0.25)
        d = np.minimum(d, sd_sph(P, (sx * 2.45, -8.9, 2.4), 0.78))                   # eye
        d = np.minimum(d, sd_cone(P, (sx * 1.25, -13.6, -1.7), (sx * 1.15, -13.9, -3.4), 0.42, 0.05))   # fangs
        d = np.minimum(d, sd_cone(P, (sx * 1.1, -12.6, -3.6), (sx * 1.05, -12.8, -2.2), 0.34, 0.05))
    d = d + 0.10 * sines(P, 3, 0.6, 1.5, 5)
    return np.maximum(d, P[:, 1] - 0.3)


def wolf_cls(cen, fn):
    ax = np.argmax(np.abs(fn), 1)
    c = ax.copy()
    nose = np.linalg.norm(cen - np.array([0, -17.0, -0.3]), axis=1) < 1.15
    c[nose] = 3
    for sx in (-1, 1):
        c[np.linalg.norm(cen - np.array([sx * 2.45, -8.9, 2.4]), axis=1) < 0.85] = 4
        for p in ((sx * 1.2, -13.75, -2.5), (sx * 1.07, -12.7, -2.9)):
            c[np.linalg.norm(cen - np.array(p), axis=1) < 0.95] = 5
    mouth = (np.abs(cen[:, 0]) < 1.0) & (cen[:, 1] < -8.8) & (cen[:, 2] < -1.4) & (cen[:, 2] > -3.2) & (c < 3)
    c[mouth] = 6
    return c


def wolf_col(V, cls):
    C_ = np.ones((len(V), 4))
    shade = np.clip(0.75 + 0.06 * (V[:, 2]) , 0.55, 1.15)
    C_[:, :3] = (np.array([0.92, 0.9, 0.86])[None] * shade[:, None])
    C_[V[:, 2] < -1.8, :3] *= np.array([1.18, 1.16, 1.12])
    C_[cls == 3, :3] = (0.09, 0.08, 0.08); C_[cls == 4, :3] = (0.85, 0.55, 0.12); C_[cls == 5, :3] = (0.98, 0.94, 0.84)
    C_[cls == 6, :3] = (0.42, 0.14, 0.13)
    return np.clip(C_, 0, 1)


def beast_tier():
    k = 2; z0, z1, zb, zt = body(k)
    zc = (zb + zt) / 2
    front = -(R - 0.9) - 3.6                                 # the cleat's flat front (the shield's back)
    wood = L.Mesh('Tier2Shield', C.TEX_TROPHY, True); irons = L.Mesh('Tier2Iron', C.TEX_TROPHY, True)
    head = L.Mesh('Tier2WolfHead', C.TEX_TROPHY, True)
    t0 = cleat(wood, zc, 4.5, 9.0, front)
    track('Beast: cleat -> log', wood, t0, ('pole',)); tc = (t0, len(wood.T))
    SR = C.SHIELD_R; th_ = 2.2; yb = front; yf = front - th_
    rs = TPR('ROUNDSHIELD'); wt = TPR('WOODTILE')
    t1 = len(wood.T)
    # front disc (painted), edge and back
    def disc_uv(t, s, r, th):
        return rs[0] + (rs[2] - rs[0]) * (0.5 + r * np.sin(th) / (2 * SR)), rs[1] + (rs[3] - rs[1]) * (0.5 - r * np.cos(th) / (2 * SR))
    def place(V):   # lathe makes discs in xy; turn them to face -y: (x, y, z) -> (x, yplane, z)
        return V
    # build the disc in the x-z plane by lathing about y: do it with a local lathe and swap axes
    tmp = L.Mesh('tmp', C.TEX_TROPHY, True)
    lathe(tmp, [(0.0, 0.0), (SR, 0.0)], disc_uv, seg=96)
    lathe(tmp, [(SR, 0.0), (SR, -th_)], lambda t, s, r, th: (wt[0] + (wt[2] - wt[0]) * t, wt[1] + (wt[3] - wt[1]) * s * 0.1), seg=96)
    lathe(tmp, [(SR, -th_), (0.0, -th_)], lambda t, s, r, th: (wt[0] + (wt[2] - wt[0]) * (0.5 + r * np.sin(th) / (2 * SR)), wt[1] + (wt[3] - wt[1]) * (0.5 - r * np.cos(th) / (2 * SR))), seg=96)
    def swap(V, N):
        # local (x, y, z) with the disc normal +z -> world (x, -z + yf, -y + zc)... the front faces -y
        W = np.stack([V[:, 0], -V[:, 2] + yf, -V[:, 1] + zc], 1); M = np.stack([N[:, 0], -N[:, 2], -N[:, 1]], 1)
        return W, M
    Vw, Nw = swap(tmp.V, tmp.N)
    T = tmp.T.copy()
    T = L.orient(Vw, T, Nw)
    wood.add(Vw, Nw, tmp.UV, WHITE, T)
    track('Beast: round shield -> cleat', wood, t1, ('mesh', wood, tc[0], tc[1]))
    # iron rim and studs
    ang = np.linspace(0, 2 * math.pi, 97)
    t2 = len(irons.T)
    rim = np.stack([SR * np.sin(ang), np.full_like(ang, yf + th_ / 2), zc + SR * np.cos(ang)], 1)
    tube(irons, rim, 1.45, TPR('IRON'), ring=12, flat=0.6, side=None, closed=True, cap=False)
    track('Beast: iron rim -> shield edge', irons, t2, ('mesh', wood, t1, len(wood.T)), 'through')
    for i in range(10):
        a = 2 * math.pi * (i + 0.5) / 10; x = (SR - 2.2) * math.sin(a); z = zc + (SR - 2.2) * math.cos(a)
        t3 = len(irons.T); cyl(irons, (x, yf + 0.3, z), (x, yf - 0.45, z), 0.55, TPR('IRON'), ring=10)
        if i == 0: track('Beast: shield studs -> shield face', irons, t3, ('mesh', wood, t1, len(wood.T)))
    # the head
    lo, hi = (-8.5, -18.5, -9.0), (8.5, 0.6, 12.0)
    fr = TPR('FURTILE'); sm = TPR('SMOOTH')
    rects = {0: (fr, 1, 2, lo, hi), 1: (fr, 0, 2, lo, hi), 2: (fr, 0, 1, lo, hi), 3: (sm, 0, 2, lo, hi), 4: (sm, 0, 2, lo, hi), 5: (sm, 0, 2, lo, hi), 6: (sm, 0, 2, lo, hi)}
    tmp = L.Mesh('tmp', C.TEX_TROPHY, True)
    sdf_part(tmp, wolf_sdf, lo, hi, 0.24, wolf_cls, rects, col_fn=wolf_col)
    head.add(tmp.V + np.array([0, yf, zc + 0.5]), tmp.N, tmp.UV, tmp.C, tmp.T)
    track('Beast: wolf head -> shield face', head, 0, ('mesh', wood, t1, len(wood.T)), 'through')
    for m_ in (wood, irons, head): CLEAR.append(('Beast: ' + m_.name, m_, 0, len(m_.T)))
    return [wood, irons, head]


def skull_sdf(P):
    """a stag's skull (local: the log's face near y = 0, nose down, the face out along -y)"""
    d = sd_ell(P, (0, -3.6, 6.0), (5.0, 3.8, 5.2))                                    # cranium
    d = smin(d, sd_cone(P, (0, -4.6, 2.0), (0, -6.4, -12.0), 3.7, 1.5), 1.6)          # face and nasal bones
    d = smin(d, sd_cone(P, (0, -2.6, 1.0), (0, -3.6, -11.0), 3.0, 1.3), 1.4)          # maxilla
    for sx in (-1, 1):
        d = smin(d, sd_ell(P, (sx * 3.5, -4.6, 2.4), (1.5, 1.9, 1.8)), 0.9)          # orbit rims
        d = smax(d, -sd_sph(P, (sx * 3.9, -5.9, 2.4), 1.35), 0.35)                    # sockets
        d = smin(d, sd_cone(P, (sx * 2.2, -4.0, 9.8), (sx * 3.0, -4.6, 12.2), 1.5, 1.25), 0.6)   # pedicles
        d = smax(d, -sd_ell(P, (sx * 1.2, -6.4, -6.0), (0.6, 0.8, 2.6)), 0.3)        # nasal openings
    d = smax(d, -sd_ell(P, (0, -6.9, -10.6), (1.0, 1.0, 2.0)), 0.3)
    d = d + 0.06 * sines(P, 11, 0.6, 2.0, 5)
    return d


def antler3d(m, base, sx, scale=1.0, wrap=None, name='antler'):
    """a stag's antler: main beam up and out with four tines; wrap(points) maps local to world (for the shed pair)"""
    s = scale; ar = TPR('ANTLER')
    t = np.linspace(0, 1, 40)
    X = sx * s * 12.5 * (t ** 0.8) * (1 - 0.25 * t ** 2)
    Z = s * 25.0 * t
    Y = -s * 3.5 * np.sin(math.pi * t) + s * 1.2 * t
    beam = np.stack([X, Y, Z], 1) + np.array(base)
    rad = s * (1.35 - 0.95 * t ** 0.9) + 0.05
    pts = [beam]; rads = [rad]
    for tt, length, dirv in ((0.10, 6.5, (0.25, -0.8, 0.55)), (0.32, 7.5, (0.15, -0.65, 0.75)), (0.58, 6.5, (0.1, -0.55, 0.85)), (0.84, 4.5, (-0.25, -0.4, 0.9))):
        i = int(tt * 39); p0 = beam[i]; dv = np.array(dirv) * np.array([sx, 1, 1]); dv /= np.linalg.norm(dv)
        tt2 = np.linspace(0, 1, 14)[:, None]
        path = p0 + dv * length * s * tt2 + np.array([0, 0, 1.6]) * s * tt2 ** 2
        pts.append(path); rads.append(rad[i] * 0.75 * (1 - 0.85 * tt2[:, 0]) + 0.04)
    burr_t = np.linspace(0, 1, 3)[:, None]
    out = []
    for i, (pp, rr_) in enumerate(zip(pts, rads)):
        q = wrap(pp) if wrap else pp
        o0 = len(m.T)
        tube(m, q, rr_, ar, ring=10)
        out.append((o0, len(m.T)))
    # the burr: a knobbly ring at the base
    q = np.array([beam[0], beam[0] + (beam[2] - beam[0]) * 0.5])
    o0 = len(m.T)
    tube(m, wrap(q) if wrap else q, [rad[0] * 1.35, rad[0] * 1.25], ar, ring=14)
    out.append((o0, len(m.T)))
    return out


def stag_tier(spared):
    k = 3; z0, z1, zb, zt = body(k)
    key = 'WhiteStagSpared' if spared else 'WhiteStag'
    if not spared:
        sk = L.Mesh('Tier3Skull', C.TEX_TROPHY, True); an = L.Mesh('Tier3Antlers', C.TEX_TROPHY, True)
        zc = zb + 17.0
        rr = surf_r([0.0], [zc])[0] - 0.35
        lo, hi = (-7.5, -10.5, -13.5), (7.5, 0.5, 13.5)
        br = TPR('BONE'); rects = {0: (br, 1, 2, lo, hi), 1: (br, 0, 2, lo, hi), 2: (br, 0, 1, lo, hi)}
        yoff = -rr - 0.0
        def fn(P):
            Q = P.copy(); Q[:, 1] -= yoff; Q[:, 2] -= zc
            d = skull_sdf(Q)
            return np.maximum(d, rr - np.hypot(P[:, 0], P[:, 1]))
        def col(V, c):
            Q = V - np.array([0, yoff, zc]); C_ = np.ones((len(V), 4))
            dk = np.zeros(len(V))
            for sx in (-1, 1):
                dk = np.maximum(dk, np.clip(1.4 - np.linalg.norm(Q - np.array([sx * 3.9, -5.9, 2.4]), axis=1), 0, 1))
                dk = np.maximum(dk, np.clip(1.0 - np.linalg.norm((Q - np.array([sx * 1.2, -6.4, -6.0])) / np.array([0.8, 1.0, 2.8]), axis=1), 0, 1))
            C_[:, :3] = 1 - 0.65 * dk[:, None]
            return C_
        sdf_part(sk, fn, (lo[0], yoff + lo[1], zc + lo[2]), (hi[0], yoff + hi[1], zc + hi[2]), 0.22, axis_class(), {
            i: (r_[0], r_[1], r_[2], (lo[0], yoff + lo[1], zc + lo[2]), (hi[0], yoff + hi[1], zc + hi[2])) for i, r_ in rects.items()}, col_fn=col)
        track('WhiteStag: skull -> log (shaped to it)', sk, 0, ('pole',))
        for sx in (-1, 1):
            base = np.array([sx * 3.0, yoff - 4.6, zc + 12.0])
            parts = antler3d(an, base, sx)
            track(f'WhiteStag: {"right" if sx > 0 else "left"} antler burr -> pedicle', an, parts[-1][0], ('mesh', sk, 0, len(sk.T)), 'through')
        CLEAR.append(('WhiteStag: skull', sk, 0, len(sk.T))); CLEAR.append(('WhiteStag: antlers', an, 0, len(an.T)))
        return [sk, an]
    an = L.Mesh('Tier3ShedAntlers', C.TEX_TROPHY, True); lm = L.Mesh('Tier3Binding', C.TEX_TROPHY, True); irons = L.Mesh('Tier3Iron', C.TEX_TROPHY, True)
    zc = zb + 15.0
    # local frame on the log's face: x = arc, y = out from the surface (negative = out), z up; each antler flat against it
    def wrapper(rad_fn):
        def w(pp):
            pp = np.asarray(pp, float)
            return pole_point(pp[:, 0], pp[:, 2], -pp[:, 1])
        return w
    w = wrapper(None)
    ant_parts = []
    for sx, rot in ((1, 32.0), (-1, -32.0)):
        tmp_pts = []
        # build in (x, out, z) and turn about the out axis so the two cross
        class Rot:
            pass
        c_, s_ = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        def wr(pp, c_=c_, s_=s_, sx=sx):
            pp = np.asarray(pp, float); x = pp[:, 0]; z = pp[:, 2] - 12.0
            xr = x * c_ - z * s_; zr = x * s_ + z * c_
            out = -pp[:, 1]
            return w(np.stack([xr, -out, zr + zc], 1))
        # flatten: in this local frame y is 'out' (negative y = away); the beam lies flat: its Y offset is its radius
        o = len(an.T)
        s = 0.95; t = np.linspace(0, 1, 40)
        X = sx * s * 4.0 * np.sin(math.pi * t * 0.9); Z = s * 25.0 * t
        rad = s * (1.35 - 0.95 * t ** 0.9) + 0.05
        Y = -(rad + 0.12)
        beam = np.stack([X - sx * 2.0, Y, Z], 1)
        tube(an, wr(beam), rad, TPR('ANTLER'), ring=10)
        for tt, length in ((0.12, 5.5), (0.35, 6.5), (0.6, 5.5), (0.85, 4.0)):
            i = int(tt * 39); p0 = beam[i]
            tt2 = np.linspace(0, 1, 12)[:, None]
            dv = np.array([sx * 0.45, -0.3, 0.85]); dv /= np.linalg.norm(dv)
            path = p0 + dv * length * tt2 + np.array([0, 0, 1.2]) * tt2 ** 2
            tube(an, wr(path), rad[i] * 0.75 * (1 - 0.85 * tt2[:, 0]) + 0.04, TPR('ANTLER'), ring=8)
        q = np.array([beam[0], beam[1]]); q[:, 1] = -(rad[0] * 1.3 + 0.12)
        tube(an, wr(q), [rad[0] * 1.3, rad[0] * 1.2], TPR('ANTLER'), ring=12)
        track(f'WhiteStagSpared: shed antler {"right" if sx > 0 else "left"} -> log (lies against it)', an, o, ('pole',))
    # leather binding round the crossing and an iron spike through it
    zx = zc + 0.0
    t0 = len(lm.T)
    ring_pts = np.array([[x, -1.6, zx + 0.0] for x in np.linspace(-3.4, 3.4, 12)])
    for dz in (-1.0, 0.0, 1.0):
        q = ring_pts.copy(); q[:, 2] += dz; q[:, 1] = -(2.2 + 0.4 * np.cos(np.linspace(-1.5, 1.5, 12)))
        tube(lm, w(q), 0.55, TPR('LEATHER'), ring=8)
    track('WhiteStagSpared: binding -> antlers', lm, t0, ('mesh', an, 0, len(an.T)))
    nail(irons, 0.0, zx, out_len=3.6, head_r=0.9, name='WhiteStagSpared: iron spike')
    CLEAR.append(('WhiteStagSpared: antlers', an, 0, len(an.T)))
    return [an, lm, irons]


def sabre_tier():
    k = 4; z0, z1, zb, zt = body(k)
    irons = L.Mesh('Tier4Iron', C.TEX_TROPHY, True); lm = L.Mesh('Tier4Thong', C.TEX_TROPHY, True)
    teeth = L.Mesh('Tier4Fangs', C.TEX_TROPHY, True)
    pz = zt - 4.0
    th = 0.0; s = surf_r([0.0], [pz])[0]
    t0 = len(irons.T)
    cyl(irons, (0, -s + 1.0, pz), (0, -s - 7.5, pz), 0.75, TPR('IRON'), ring=12)
    cyl(irons, (0, -s - 7.2, pz), (0, -s - 8.0, pz), 1.3, TPR('IRON'), ring=16)
    track('SabreCat: iron peg -> log', irons, t0, ('pole',))
    py = -s - 5.5
    pr = []
    for sx, drop, tint in ((-1, 5.5, (0.96, 0.9, 0.8, 1)), (1, 8.0, (1.0, 1.0, 0.98, 1))):
        rx = sx * 4.4; rz = pz - 1.0 - drop
        # thong: from over the peg down to the fang's binding
        a = np.array([sx * 0.35, py, pz + 0.5]); b = np.array([rx, py, rz + 1.4])
        mid = (a + b) / 2 + np.array([sx * 0.3, 0, 0.6])
        path = np.array([(1 - t) ** 2 * a + 2 * (1 - t) * t * mid + t ** 2 * b for t in np.linspace(0, 1, 20)])
        o = len(lm.T); tube(lm, path, 0.36, TPR('LEATHER'), ring=8)
        track(f'SabreCat: thong {"right" if sx > 0 else "left"} -> peg', lm, o, ('mesh', irons, t0, len(irons.T)))
        # binding wrap round the fang's root
        o2 = len(lm.T)
        tube(lm, np.array([[rx, py, rz + 1.6], [rx, py - 0.2, rz - 0.6]]), [1.55, 1.5], TPR('LEATHER'), ring=14)
        # the fang: lens section, curving forward
        t = np.linspace(0, 1, 36)
        path = np.stack([np.full_like(t, rx) + sx * 0.6 * t ** 2, py - 0.0 - 6.0 * t ** 2, rz + 1.2 - 17.0 * t], 1)
        rad = 1.7 * (1 - t) ** 0.55 + 0.04
        o3 = len(teeth.T)
        tube(teeth, path, rad, TPR('BONE'), ring=14, side=(1, 0, 0), flat=0.62, col=tint)
        track(f'SabreCat: {"snowy " if sx > 0 else ""}sabre fang -> binding', teeth, o3, ('mesh', lm, o2, len(lm.T)), 'through')
        track(f'SabreCat: binding {"right" if sx > 0 else "left"} -> thong', lm, o2, ('mesh', lm, o, o2), 'through')
    CLEAR.append(('SabreCat: fangs', teeth, 0, len(teeth.T))); CLEAR.append(('SabreCat: thong', lm, 0, len(lm.T)))
    return [irons, lm, teeth]


def apprentice_tier():
    k = 5; z0, z1, zb, zt = body(k)
    wood = L.Mesh('Tier5Shield', C.TEX_TROPHY, True); irons = L.Mesh('Tier5Iron', C.TEX_TROPHY, True)
    W_, H_ = C.HEATER_W, C.HEATER_H
    ctop = zt + 0.2
    zc = ctop - H_ * 0.42
    front = -(R - 0.9) - 3.2
    t0 = cleat(wood, zc, 4.5, 8.0, front)
    track('Apprentice: cleat -> log', wood, t0, ('pole',)); tc = (t0, len(wood.T))
    out, (ssx, ssz) = TR.heater_outline(W_, H_)
    O = np.array(out, float)     # (x, z) offsets from the top centre, z negative down
    th_ = 2.4; yb = front; yf = front - th_
    hr = TPR('HEATER'); wt = TPR('WOODTILE')
    cen = O.mean(0)
    def fuv(x, z):
        return hr[0] + (hr[2] - hr[0]) * (0.5 + x / W_), hr[1] + (hr[3] - hr[1]) * (-z / H_)
    t1 = len(wood.T)
    n = len(O)
    for yplane, nrm, uvf in ((yf, -1, fuv), (yb, 1, lambda x, z: (wt[0] + (wt[2] - wt[0]) * (0.5 + x / W_), wt[1] + (wt[3] - wt[1]) * (-z / H_)))):
        Vv = [(cen[0], yplane, ctop + cen[1])] + [(x, yplane, ctop + z) for x, z in O]
        UVv = [uvf(*cen)] + [uvf(x, z) for x, z in O]
        Tt = np.array([[0, 1 + i, 1 + (i + 1) % n] for i in range(n)])
        Nv = np.tile([0, nrm, 0], (n + 1, 1)).astype(float)
        Tt = L.orient(np.array(Vv), Tt, Nv)
        wood.add(Vv, Nv, UVv, WHITE, Tt)
    for i in range(n):
        a, b = O[i], O[(i + 1) % n]; e = b - a; nn = np.array([e[1], -e[0]]); nn /= max(np.linalg.norm(nn), 1e-9)
        if np.dot(nn, (a + b) / 2 - cen) < 0: nn = -nn
        Vq = [(a[0], yf, ctop + a[1]), (b[0], yf, ctop + b[1]), (b[0], yb, ctop + b[1]), (a[0], yb, ctop + a[1])]
        Nq = np.tile([nn[0], 0, nn[1]], (4, 1))
        UVq = [(wt[0], wt[1]), (wt[0] + 0.02, wt[1]), (wt[0] + 0.02, wt[1] + 0.01), (wt[0], wt[1] + 0.01)]
        wood.add(Vq, Nq, UVq, WHITE, L.orient(np.array(Vq), np.array([[0, 1, 2], [0, 2, 3]]), Nq))
    track('Apprentice: heater shield -> cleat', wood, t1, ('mesh', wood, tc[0], tc[1]))
    t2 = len(irons.T)
    rim = np.array([(x, (yf + yb) / 2, ctop + z) for x, z in np.vstack([O, O[:1]])])
    # densify the rim so the tube follows the curve
    dense = []
    for i in range(len(rim) - 1):
        for f in np.linspace(0, 1, 4, endpoint=False): dense.append(rim[i] * (1 - f) + rim[i + 1] * f)
    dense.append(rim[0]); dense = np.array(dense)
    tube(irons, dense, 1.5, TPR('IRON'), ring=10, flat=0.5, closed=True, cap=False)
    track('Apprentice: iron edging -> shield', irons, t2, ('mesh', wood, t1, len(wood.T)), 'through')
    for f in np.linspace(0.08, 0.92, 7):
        p = dense[int(f * (len(dense) - 1))]; d_ = p[[0, 2]] - np.array([cen[0], ctop + cen[1]]); d_ /= np.linalg.norm(d_)
        q = p.copy(); q[0] -= d_[0] * 2.2; q[2] -= d_[1] * 2.2
        cyl(irons, (q[0], yf + 0.3, q[2]), (q[0], yf - 0.45, q[2]), 0.5, TPR('IRON'), ring=10)
    t3 = len(irons.T)
    cyl(irons, (0, yf + 2.0, ctop - 3.2), (0, yf - 0.6, ctop - 3.2), 0.3, TPR('IRON'), ring=8)
    cyl(irons, (0, yf - 0.2, ctop - 3.2), (0, yf - 0.75, ctop - 3.2), 0.95, TPR('IRON'), ring=14)
    track('Apprentice: nail -> shield', irons, t3, ('mesh', wood, t1, len(wood.T)), 'through')
    for m_ in (wood, irons): CLEAR.append(('Apprentice: ' + m_.name, m_, 0, len(m_.T)))
    return [wood, irons]


# ---------------- base: footing, runestones, dormant tablets ----------------
def footing():
    m = L.Mesh('TotemFooting', C.TEX_STONE, True)
    fr = SPR('FOOT'); ft = SPR('FOOTTOP')
    for th0, th1 in ((0.0, math.pi), (math.pi, 2 * math.pi)):
        lathe(m, [(C.FOOT_R - 1.8, C.FOOT_H), (C.FOOT_R - 0.6, C.FOOT_H - 0.4), (C.FOOT_R, C.FOOT_H - 1.4), (C.FOOT_R, 0.0)],
              lambda t, s, r, th: (fr[0] + (fr[2] - fr[0]) * t, fr[1] + (fr[3] - fr[1]) * s), seg=64, th0=th0, th1=th1)
    def tuv(t, s, r, th):
        return ft[0] + (ft[2] - ft[0]) * (0.5 + 0.5 * r * np.sin(th) / C.FOOT_R), ft[1] + (ft[3] - ft[1]) * (0.5 - 0.5 * r * np.cos(th) / C.FOOT_R)
    lathe(m, [(0.0, C.FOOT_H), (C.FOOT_R - 1.8, C.FOOT_H)], tuv, seg=128)
    track('base: footing -> ground', m, 0, ('ground',))
    return m


def stone_sdf(h, seed):
    def fn(P):
        d = sd_box(P, (0, 0, (h - 6) / 2), (8.0, 4.4, (h + 6) / 2), 2.8)
        d = smin(d, sd_ell(P, (0, 0, h - 5.0), (6.8, 3.6, 6.0)), 1.0) if False else d
        top = sd_ell(P, (0, 0, h - 7.5), (8.0, 4.4, 7.5))
        d = np.where(P[:, 2] > h - 6.5, np.maximum(d, top), d)
        d = d + 0.35 * sines(P, seed, 1.0, 0.22, 6) + 0.05 * sines(P, seed + 50, 1.0, 1.2, 4)
        return d
    return fn


def stones_and_tablets():
    meshes = []; cur = L.Mesh('TotemStones', C.TEX_STONE, True); info = []
    tabs = {}
    for i, (ang, h) in enumerate(zip(C.STONE_ANG, C.STONE_H)):
        a = math.radians(ang)
        cx, cy = C.STONE_RX * math.sin(a), -C.STONE_RY * math.cos(a)
        phi = math.atan2(-cx, cy)
        c_, s_ = math.cos(phi), math.sin(phi); Rz = np.array([[c_, -s_, 0], [s_, c_, 0], [0, 0, 1]])
        lo, hi = (-10.0, -6.5, -6.5), (10.0, 6.5, h + 1.5)
        fn = stone_sdf(h, 40 + i)
        fc = SPR('FACE%d' % i); sd_ = SPR('SIDE'); tp = SPR('TOP')
        flo, fhi = (-8.6, -5.5, -6.0), (8.6, 5.5, h)
        rects = {0: (sd_, 1, 2, (-8, -4.5, -6), (8, 4.5, h + 1)), 1: (fc, 0, 2, flo, fhi), 2: (tp, 0, 1, (-8, -4.5, -6), (8, 4.5, h + 1)),
                 3: (sd_, 0, 2, (-8, -4.5, -6), (8, 4.5, h + 1))}
        def cls(cen, fnm):
            ax = np.argmax(np.abs(fnm), 1); c = ax.copy(); c[(ax == 1) & (fnm[:, 1] > 0)] = 3; return c
        tmp = L.Mesh('tmp', C.TEX_STONE, True)
        sdf_part(tmp, fn, lo, hi, 0.6, cls, rects)
        Vw = tmp.V @ Rz.T + np.array([cx, cy, 0]); Nw = tmp.N @ Rz.T
        if len(cur.V) + len(Vw) > 65000:
            meshes.append(cur); cur = L.Mesh('TotemStones%d' % (len(meshes) + 1), C.TEX_STONE, True)
        o = len(cur.T); cur.add(Vw, Nw, tmp.UV, WHITE, tmp.T)
        track(f'base: runestone {i + 1} -> ground (root buried)', cur, o, ('buried',))
        info.append(dict(V=Vw, T=tmp.T, Vl=tmp.V, ang=math.degrees(phi), centre=(cx, cy), h=h, Rz=Rz, mesh=cur, t0=o, t1=len(cur.T)))
    meshes.append(cur)
    # the six dormant tablets (never shown yet): carved boards standing against each stone's inner face
    for i, name in enumerate(TP.TOTEMS):
        st = info[i]; m = L.Mesh(f'Totem{name}Tablet', C.TEX_TROPHY, True)
        Vl = st['Vl']; band = (np.abs(Vl[:, 0]) < 6.0) & (Vl[:, 2] > 0) & (Vl[:, 2] < 18)
        yface = Vl[band, 1].min() - 0.05
        tw_, th2 = 12.0, 18.0; y0 = yface - 2.6; y1 = yface
        tr_ = TPR('TABLET%d' % i); wt = TPR('WOODTILE')
        Vb = []
        boxV = np.array([[x, y, z] for x in (-tw_ / 2, tw_ / 2) for y in (y0, y1) for z in (0.0, th2)])
        faces = [((0, 4, 6, 2), (-1, 0, 0)), ((1, 3, 7, 5), (1, 0, 0)), ((0, 1, 5, 4), (0, 0, -1)), ((2, 6, 7, 3), (0, 0, 1)),
                 ((0, 2, 3, 1), (0, -1, 0)), ((4, 5, 7, 6), (0, 1, 0))]
        for idx, nn in faces:
            q = boxV[list(idx)]; Nq = np.tile(nn, (4, 1)).astype(float)
            if nn == (0, -1, 0):
                UVq = [(tr_[0] + (tr_[2] - tr_[0]) * (0.5 + p[0] / tw_), tr_[1] + (tr_[3] - tr_[1]) * (1 - p[2] / th2)) for p in q]
            else:
                UVq = [(wt[0] + 0.05 * (p[0] / tw_ + 0.5), wt[1] + 0.05 * p[2] / th2) for p in q]
            Vw = q @ st['Rz'].T + np.array([*st['centre'], 0]); Nw = Nq @ st['Rz'].T
            m.add(Vw, Nw, UVq, WHITE, L.orient(Vw, np.array([[0, 1, 2], [0, 2, 3]]), Nw))
        track(f'Totem{name}: tablet -> runestone {i + 1}', m, 0, ('mesh', st['mesh'], st['t0'], st['t1']))
        tabs['Totem' + name] = [m]
    return meshes, info, tabs


def build():
    CONTACTS.clear(); CLEAR.clear()
    if ART is None: load_art()
    D = {}
    stump, D['Stump'] = pole_section('Stump')
    track('base: stump -> footing', stump, 0, ('mesh_z', C.FOOT_H))
    foot = footing()
    stone_meshes, stones, tabs = stones_and_tablets()
    base = [foot, stump] + stone_meshes
    slots = {}
    logs = {}
    for q in C.QUESTS:
        logs[q], D[q] = pole_section(q)
    slots['Orphans'] = [logs['Orphans']] + pelt_tier()
    slots['Beast'] = [logs['Beast']] + beast_tier()
    slots['WhiteStag'] = [logs['WhiteStag']] + stag_tier(False)
    sp = L.Mesh('Tier3WhiteStagSparedLog', C.TEX_POLE, True); sp.extend(logs['WhiteStag'])
    slots['WhiteStagSpared'] = [sp] + stag_tier(True)
    slots['SabreCat'] = [logs['SabreCat']] + sabre_tier()
    slots['Apprentice'] = [logs['Apprentice']] + apprentice_tier()
    slots.update(tabs)
    crowns = [crown(k) for k in range(6)]
    RA = R * math.cos(math.pi / 16)
    boxes = HB.drum(C.FOOT_R * math.cos(math.pi / 16), 0.0, C.FOOT_H, HB.M_STONE)
    boxes += HB.drum(RA, C.FOOT_H, C.POLE_COL_TOP, HB.M_WOOD, k=8, theta=0.2)
    for st in stones:
        Vl = st['Vl']; up = Vl[Vl[:, 2] >= 0]
        lo, hi = up.min(0), up.max(0); hc = (hi - lo) / 2 * 0.8; cl = (lo + hi) / 2
        cw = st['Rz'] @ np.array([cl[0], cl[1], 0.0]) + np.array([*st['centre'], 0.0])
        boxes.append(HB.Box((cw[0], cw[1], hi[2] / 2), (hc[0], hc[1], hi[2] / 2), HB.M_STONE, rz=math.radians(st['ang'])))
    return base, slots, crowns, boxes, stones, D


def fix_normals(m):
    l = np.linalg.norm(m.N, axis=1); bad = ~(l > 1e-6)
    m.N[bad] = (0, 0, 1); m.N[~bad] /= l[~bad][:, None]
    return m


def split(m):
    fix_normals(m)
    if len(m.V) < 65000 and len(m.T) < 65000: return [m]
    out = []
    def chunks(T):
        if len(T) == 0: return []
        if len(T) < 60000 and len(np.unique(T)) < 64000: return [T]
        h = len(T) // 2
        return chunks(T[:h]) + chunks(T[h:])
    for part, Tc in enumerate(chunks(m.T)):
        idx = np.unique(Tc); remap_ = -np.ones(len(m.V), int); remap_[idx] = np.arange(len(idx))
        p = L.Mesh(m.name if part == 0 else f'{m.name}{part + 1}', m.tex, m.spec, m.alpha, m.double)
        p.add(m.V[idx], m.N[idx], m.UV[idx], m.C[idx], remap_[Tc])
        out.append(p)
    return out


def finish_pole_normals(D, out, png):
    import tex_all as TX
    col = ART['col'].astype(np.float32); nrm = ART['nrm'].astype(np.float32); spec = ART['spec'].astype(np.float32)
    for k, d in D.items():
        x0, y0 = C.SEC_ORIGIN[k]; h = d.shape[0]
        n = TX.normals(d, PX)
        n = np.concatenate([n[:, -8:], n, n[:, :8]], 1)
        nrm[y0:y0 + h, x0:x0 + 2048] = n
        nrm[y0 - 8:y0, x0:x0 + 2048] = n[:1]; nrm[y0 + h:y0 + h + 8, x0:x0 + 2048] = n[-1:]
        spec[y0 - 8:y0, x0:x0 + 2048] = spec[y0:y0 + 1, x0:x0 + 2048]; spec[y0 + h:y0 + h + 8, x0:x0 + 2048] = spec[y0 + h - 1:y0 + h, x0:x0 + 2048]
    TX.save(out, png, 'TotemPole', np.dstack([col, np.full(col.shape[:2], 255.0)]), np.dstack([nrm, np.clip(spec, 0, 1) * 255]), 'BC1')


def main(out, png, write_tex=True):
    global WRITE

    base, slots, crowns, boxes, stones, D = build()
    if write_tex: finish_pole_normals(D, out, png)
    base2 = [p for m in base for p in split(m)]
    slots2 = {k: [p for m in v for p in split(m)] for k, v in slots.items()}
    crowns2 = [[p for m in c for p in split(m)] for c in crowns]
    p = os.path.join(out, 'meshes', 'Renzo', 'Hearthward', 'HuntersTotem.nif')
    TP.write(p, 'HWHuntersTotem', base2, slots2, crowns2, boxes)
    tris = lambda ms: sum(len(m.T) for m in ms)
    print(p, 'tris: base', tris(base2), {k: tris(v) for k, v in slots2.items() if not k.startswith('Totem')}, 'crown', tris(crowns2[0]), len(boxes), 'boxes')
    return base2, slots2, crowns2, boxes


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'work', 'pngroot'), write_tex='--no-tex' not in sys.argv)

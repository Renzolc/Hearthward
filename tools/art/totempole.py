# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
r"""0.53.0 the Hunter's Totem: the pre-built stand every camp comes with (it replaces the 0.52.0 Trophy Rack and keeps its
form, HW_TrophyRack 0xF0F). It offers the Hunter's Ledger quests one at a time, in order, and grows: it starts as a short
carved stump in a ring of six standing stones, and every finished quest adds a carved tier on top with that quest's trophy.

Built from Skyrim's own art:
  pole, stump and tiers: a 16-sided log, textures\architecture\whiterun\WRWoodBeam01 (the Whiterun city-wall totem's wood);
  collars: the carved knotwork band of WRTrims01 (v 0.555-0.855), the drum tops its end grain;
  footing: Whiterun fieldstone (foundation.TEX_STONE);
  standing stones: the six stones of meshes\dlc02\clutter\misc\dlc2stonecircle01.nif (SovngardePlinth_d, Skyrim - Meshes1.bsa);
  crown: the carved dragon head of furniture\noble\noblehead.nif on an end-grain cap;
  trophies: clutter\pelts\pelthanging01, clutter\deadanimals\wallmountedwolf01 (the head), clutter\bones\deerskullhornsstatic,
  clutter\ingredients\bigantlers, clutter\ingredients\sabrecattooth;
  own art (textures\Renzo\Hearthward\TrophyRack.dds, unchanged from 0.52.0): iron pegs and nails, the plank shields, the
  apprentice's heater shield, the leather thong, the six totem tablets.
Nodes (all but the base ship hidden, APP_CULLED; the DLL shows them):
  HW_Slot_<quest>   tier k (k = 1..5 in the Ledger order: Orphans, Beast, WhiteStag, SabreCat, Apprentice): its log section,
                    collar, peg and trophy. HW_Slot_WhiteStagSpared is the same tier with shed antlers (the stag was spared).
  HW_Slot_Totem<t>  a carved tablet on one of the standing stones (no totem quests yet: never shown).
  HW_Crown_<k>      the cap and dragon head on top of level k (0 = the stump); the DLL shows the one for the current height.
Front is -y, z = 0 is the ground; the footing sits on it. Collision: vanilla stair-chain boxes (havok_boxes.py): the footing
and the pole (full height) as drums, a box per stone.
Regenerate: HW_VANILLA=<extracted vanilla meshes root> python3 tools/art/totempole.py [outdir]
Contact check: python3 tools/art/totem_contact.py"""
import math, os, struct, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE); sys.path.insert(0, os.path.join(HERE, '..', 'preview'))
import foundation as F
import havok_boxes as HB
import nif
import rack_textures as RT
import trophyrack as TR

VROOT = os.environ.get('HW_VANILLA', '/workspace/hwtotem/assets/meshes')
T = 'textures\\'
TEX_WOOD = (T + 'architecture\\whiterun\\WRWoodBeam01.dds', T + 'architecture\\whiterun\\WRWoodBeam01_n.dds')
TEX_TRIM = (T + 'architecture\\whiterun\\WRTrims01.dds', T + 'architecture\\whiterun\\WRTrims01_n.dds')
TEX_OWN = TR.TEX_OWN
TEX_STONE = F.TEX_STONE
UV_KNOT = (0.0, 0.555, 1.0, 0.855)        # WRTrims01: the dark carved knotwork band
UV_GRAIN = (0.008, 0.37, 0.212, 0.49)     # WRTrims01: a log end (tree rings)
WHITE = TR.WHITE
WOOD_C = (0.80, 0.73, 0.64, 1.0)           # the weathered Whiterun wood, a little darker and warmer

# ---- dimensions (game units) ----
NSIDE = 16
R = 20.0                                  # the pole's corner radius
RA = R * math.cos(math.pi / NSIDE)        # its face distance (the front face is the plane y = -RA)
FOOT_R, FOOT_H = 32.0, 8.0                # fieldstone footing (corner radius, height)
STUMP_TOP = 70.0                          # level 0 (the stump)
TIER_H = 52.0                             # each quest's tier
COLLAR_H, COLLAR_W = 9.0, 2.5             # knotwork collar at the top of every level (height, how far it stands out)
CAP_H, CAP_W = 4.0, 4.0                   # crown cap
QUESTS = ['Orphans', 'Beast', 'WhiteStag', 'SabreCat', 'Apprentice']        # the Ledger order, bottom to top
TOTEMS = TR.TOTEMS
SLOTS = QUESTS + ['Totem' + t for t in TOTEMS]
# 0.53.0: the ring is an ellipse, wide across and shallow front to back (it was a circle of radius 62, which reached 77 behind the
# pole): a stone at a sits at (STONE_RX sin a, -STONE_RY cos a), turned to face the pole; the front stays open
STONE_RX, STONE_RY = 64.0, 38.0
STONE_ANG = [66.0, 108.0, 146.0, 214.0, 252.0, 294.0]
POLE_COL_TOP = 104.0     # 0.53.0: the pole's collision stops here (over the stump and the first tier's foot; above jumping reach),
                         # so a short totem has no invisible collision over it (a STAT's hidden nodes keep their collision)
TOOTH_PATCH = (0.486, 0.096, 0.544, 0.154)   # DeerSkull.dds: a clean bone patch (the sabre tooth's own texture is orange-yellow)
STONE_H = [50.0, 42.0, 56.0, 48.0, 40.0, 52.0]
CONTACTS = []    # dict(name, mesh, t0, t1, targets): measured by tools/art/totem_contact.py


def top_of(k):
    return STUMP_TOP + TIER_H * k


def load(m):
    return nif.meshes(os.path.join(VROOT, m.replace('\\', '/')))


def poly(r):
    """the 16-gon's corners (x, y), a face centred on the front (-y)"""
    a0 = -math.pi / 2 + math.pi / NSIDE
    return [(r * math.cos(a0 + 2 * math.pi * k / NSIDE), r * math.sin(a0 + 2 * math.pi * k / NSIDE)) for k in range(NSIDE)]


def mark(m):
    return len(m.T)


def track(name, m, t0, targets, t1=None, kind='rest'):
    CONTACTS.append(dict(name=name, mesh=m, t0=t0, t1=len(m.T) if t1 is None else t1, targets=targets, kind=kind))


def PZ(r, z0, z1):
    """holder: a 16-gon prism of corner radius r between z0 and z1"""
    return ('polyz', tuple(poly(r)), z0, z1)


def B(lo, hi):
    return ('box', tuple(lo), tuple(hi))


def drum(m, r, z0, z1, side_uv, u_rep, v_len, top_uv=None, bottom=False, top=True, col=None):
    """a 16-sided prism; side_uv(u, v) maps the unrolled side (u 0..u_rep round, v from z1 down in units of v_len)"""
    P = poly(r); C = col or WHITE
    for k in range(NSIDE):
        a, b = P[k], P[(k + 1) % NSIDE]
        mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2); n = np.array([mid[0], mid[1], 0.0]); n /= np.linalg.norm(n)
        ua, ub = u_rep * k / NSIDE, u_rep * (k + 1) / NSIDE
        va, vb = 0.0, (z1 - z0) / v_len
        m.quad([(a[0], a[1], z1), (b[0], b[1], z1), (b[0], b[1], z0), (a[0], a[1], z0)], [tuple(n)] * 4,
               [side_uv(ua, va), side_uv(ub, va), side_uv(ub, vb), side_uv(ua, vb)], [C] * 4)
    for z, nz, on in ((z1, 1.0, top), (z0, -1.0, bottom)):
        if not on:
            continue
        g = top_uv or UV_GRAIN
        uv = lambda x, y: (g[0] + (g[2] - g[0]) * (0.5 + x / (2 * r)), g[1] + (g[3] - g[1]) * (0.5 - y / (2 * r)))
        c = m.vert((0.0, 0.0, z), (0, 0, nz), uv(0, 0), C)
        idx = [m.vert((x, y, z), (0, 0, nz), uv(x, y), C) for x, y in P]
        for k in range(NSIDE):
            m._face(c, idx[k], idx[(k + 1) % NSIDE])


def annulus_top(m, r_in, r_out, z, uvrect, nz=1.0):
    Pi, Po = poly(r_in), poly(r_out)
    for k in range(NSIDE):
        j = (k + 1) % NSIDE
        m.quad([(*Pi[k], z), (*Po[k], z), (*Po[j], z), (*Pi[j], z)], [(0, 0, nz)] * 4,
               [(uvrect[0], uvrect[1]), (uvrect[2], uvrect[1]), (uvrect[2], uvrect[3]), (uvrect[0], uvrect[3])], [WHITE] * 4)


def wood_uv(u, v):
    return (u, v)


def knot_uv(u, v):
    return (u, UV_KNOT[1] + (UV_KNOT[3] - UV_KNOT[1]) * min(1.0, v))


def level_section(wood, trim, z0, z1, name):
    """one level's log section (z0..z1) with its knotwork collar at the top; tracks contacts"""
    t0 = mark(wood)
    drum(wood, R, z0, z1, lambda u, v: (u, v + z0 / 128.0), 1.0, 128.0, top=True, col=WOOD_C)
    track(f'{name}: log section -> the level below', wood, t0, [PZ(R, z0 - 50, z0)] if z0 > FOOT_H else [B((-FOOT_R, -FOOT_R, 0), (FOOT_R, FOOT_R, FOOT_H))])
    t0 = mark(trim)
    rc = R + COLLAR_W
    drum(trim, rc, z1 - COLLAR_H, z1, knot_uv, 5.0, COLLAR_H, top=False, bottom=False)
    annulus_top(trim, R, rc, z1, (UV_GRAIN[0], UV_GRAIN[1], UV_GRAIN[2], UV_GRAIN[1] + 0.02))
    annulus_top(trim, R, rc, z1 - COLLAR_H, (UV_GRAIN[0], UV_GRAIN[1], UV_GRAIN[2], UV_GRAIN[1] + 0.02), nz=-1.0)
    track(f'{name}: knotwork collar -> log', trim, t0, [PZ(R, z0, z1)])


def peg(irons, z, name, holder, y_out=8.0, prong=True):
    """an iron peg driven 1 unit into the front face, a prong standing up at its end"""
    x0, x1 = -0.9, 0.9
    t0 = mark(irons); TR.iron_box(irons, (x0, -RA - y_out, z - 0.9), (x1, -RA + 1.0, z + 0.9))
    track(f'{name}: iron peg -> log', irons, t0, [holder])
    pegb = B((x0, -RA - y_out, z - 0.9), (x1, -RA + 1.0, z + 0.9))
    if prong:
        t0 = mark(irons); TR.iron_box(irons, (x0, -RA - y_out, z + 0.9), (x1, -RA - y_out + 1.8, z + 6.9))
        track(f'{name}: peg prong -> peg', irons, t0, [pegb])
    return pegb


def wrap_on_pole(V, gap=0.3):
    """bend a flat part (x across, y depth, z up; its back at its largest y) round the 16-gon: x becomes the distance round
    the perimeter from the front face's centre (+x towards +x), depth becomes the distance out from the faces"""
    P = np.array(poly(R)); edges = [(P[k], P[(k + 1) % NSIDE]) for k in range(NSIDE)]
    L = float(np.linalg.norm(P[1] - P[0]))
    fi = int(np.argmin([((a + b) / 2)[1] for a, b in edges]))      # the front face (its edge runs from -x to +x)
    back = V[:, 1].max(); out = V.copy(); N = np.zeros_like(V)
    for i, (x, y, z) in enumerate(V):
        d = gap + (back - y)
        g = 0.5 + x / L; k = (fi + int(math.floor(g))) % NSIDE; t = g - math.floor(g)
        a, b = edges[k]
        p = a + (b - a) * t; e = (b - a) / L; n = np.array([e[1], -e[0]])
        if np.dot(n, (a + b) / 2) < 0: n = -n
        out[i] = (p[0] + n[0] * d, p[1] + n[1] * d, z); N[i] = (n[0], n[1], 0.0)
    return out, N


def shield(key, z, r, wood, iron):
    """a round plank shield, back on the front face, iron rim, nail; returns its front y and the disc holder"""
    TR.FRONT = -RA
    t0 = mark(wood); yf = TR.round_shield(wood, iron, 0.0, z, r)
    disc = ('disc', 0.0, z, r * 0.97, yf, -RA)
    track(f'{key}: shield back -> front face', wood, t0, [PZ(R, z - r, z + r)])
    track(f'{key}: iron rim -> shield', iron, 0, [disc])
    t0 = mark(iron); TR.nail(iron, 0.0, z + r - 6, yf); track(f'{key}: nail head -> shield', iron, t0, [disc])
    return yf, disc


def seat_y(p, y_target, pen=0.4, mask=None):
    """move a part along y so its back (largest y, of the masked vertices) is pen behind y_target"""
    V = p['V'] if mask is None else p['V'][mask]
    p['V'] = p['V'].copy(); p['V'][:, 1] += (y_target + pen) - V[:, 1].max()
    return p


def build():
    CONTACTS.clear()
    head = load('furniture\\noble\\noblehead.nif')[0]
    wolfm = load('clutter\\deadanimals\\wallmountedwolf01.nif')
    skull = load('clutter\\bones\\deerskullhornsstatic.nif')[0]
    pelt = load('clutter\\pelts\\pelthanging01.nif')[0]
    tooth = load('clutter\\ingredients\\sabrecattooth.nif')[0]
    antl = load('clutter\\ingredients\\bigantlers.nif')[0]
    stones_src = load('dlc02\\clutter\\misc\\dlc2stonecircle01.nif')
    tex = lambda s: tuple(s['sh']['tex'][:2])

    # ---- base: footing, stump, standing stones ----
    foot = F.Mesh('TotemFooting', TEX_STONE, False)
    wood0 = F.Mesh('TotemStump', TEX_WOOD, False)
    trim0 = F.Mesh('TotemStumpCollar', TEX_TRIM, False)
    stonem = F.Mesh('TotemStones', tex(stones_src[0]), False)
    t0 = mark(foot)
    drum(foot, FOOT_R, 0.0, FOOT_H, lambda u, v: (u, 0.1 + v * 0.3), 3.0, 30.0, top_uv=(0.1, 0.1, 0.6, 0.6))
    track('base: fieldstone footing -> ground', foot, t0, [('ground',)])
    level_section(wood0, trim0, FOOT_H, STUMP_TOP, 'base: stump')
    stones = []
    for i, (ang, h) in enumerate(zip(STONE_ANG, STONE_H)):
        s = stones_src[[0, 1, 2, 1, 0, 2][i]]               # the three tall stones (the short three are mostly buried)
        V = np.array(s['V'], float)
        above = V[:, 2] >= 0
        c = V[above].mean(0); V = V - np.array([c[0], c[1], 0.0])
        sc = h / V[:, 2].max()
        a = math.radians(ang)
        cx_, cy_ = STONE_RX * math.sin(a), -STONE_RY * math.cos(a)
        ang = math.degrees(math.atan2(cx_, -cy_))               # it faces the pole
        Rz = TR.rotz(-ang)
        p = TR.part(dict(V=V, N=s['N'], UV=s['UV'], C=s['C'], T=s['T']), R=Rz, s=sc, t=(cx_, cy_, 0.0))
        t0 = mark(stonem); TR.add(stonem, p)
        track(f'base: standing stone {i + 1} -> ground (vanilla ground line, root buried)', stonem, t0, [('ground',)], kind='buried')
        stones.append(dict(V=p['V'], T=np.array(p['T'], int), ang=ang, h=h, centre=(cx_, cy_)))
    base = [foot, wood0, trim0, stonem]

    slots = {}
    # ---- the five quest tiers ----
    whead = [s for s in wolfm if s['name'] == 'Wolf'][0]
    def tier(k, key):
        z0, z1 = top_of(k - 1), top_of(k)
        wood = F.Mesh(f'Tier{k}{key}Log', TEX_WOOD, False); trim = F.Mesh(f'Tier{k}{key}Collar', TEX_TRIM, False)
        level_section(wood, trim, z0, z1, f'{key}: tier {k}')
        return wood, trim, z0, z1
    face = lambda z0, z1: PZ(R, z0, z1)

    # 1 Orphans of the Pack: a grey hide hung on a peg, wrapped round the log
    wood, trim, z0, z1 = tier(1, 'Orphans')
    irons = F.Mesh('Tier1Iron', TEX_OWN, True)
    pz = z1 - COLLAR_H - 5.0
    pb = peg(irons, pz, 'Orphans', face(z0, z1), y_out=4.0, prong=False)
    m = F.Mesh('Tier1Hide', tex(pelt), False, alpha=True, double=True)
    p = TR.part(pelt, R=np.eye(3))
    V = p['V']; w, h = np.ptp(V[:, 0]), np.ptp(V[:, 2])
    # 0.53.0: hung flat from its peg in front of the log, its sides curling back to touch the log (0.52.0 wrapped it round the
    # 16-gon, which tore its alpha edge into ragged strips)
    hw_ = 17.0
    p = TR.part(pelt, R=np.diag([2 * hw_ / w, 0.06, 36.0 / h]))
    p['V'] = p['V'] - np.array([p['V'][:, 0].mean(), 0, 0])
    Ps = TR.surface_points(p['V'], p['T']); top_mid = Ps[np.abs(Ps[:, 0]) < 1.5, 2].max()
    p['V'][:, 2] += (pz + 0.9 + 2.0) - top_mid
    back = p['V'][:, 1].max()
    yback = -RA - 0.3                                        # its back against the log's front face (the peg goes through it)
    curl = 2.0                                               # its sides bow back a little round the log
    xr = np.clip(p['V'][:, 0] / hw_, -1, 1)
    p['V'][:, 1] = p['V'][:, 1] - back + yback + curl * xr ** 2 + 0.3
    N = np.zeros_like(p['V']); N[:, 0] = 2 * curl * xr / hw_; N[:, 1] = -1.0
    p['N'] = N / np.linalg.norm(N, axis=1)[:, None]
    t0 = mark(m); TR.add(m, p, tint=(0.9, 0.9, 0.94, 1))
    track('Orphans: hide -> log (rests on its front face)', m, t0, [face(z0, z1)])
    track('Orphans: hide -> peg (hung on it)', m, t0, [pb])
    slots['Orphans'] = [wood, trim, irons, m]

    # 2 Beast of the Hunt: Greymantle's head on a round shield
    wood, trim, z0, z1 = tier(2, 'Beast')
    sw = F.Mesh('Tier2Shield', TEX_OWN, False); si = F.Mesh('Tier2Iron', TEX_OWN, True)
    zc = z0 + (TIER_H - COLLAR_H) / 2 + 0.5
    yf, disc = shield('Beast', zc, 20.0, sw, si)
    hm = F.Mesh('Tier2WolfHead', tex(whead), True, alpha=True)
    p = TR.part(whead, s=0.72); c = (p['V'].min(0) + p['V'].max(0)) / 2
    p['V'] = p['V'] + np.array([-c[0], 0, zc - 2 - c[2]]); p = seat_y(p, yf, 0.4)
    t0 = mark(hm); TR.add(hm, p, tint=(0.82, 0.82, 0.86, 1)); track('Beast: wolf head -> shield', hm, t0, [disc])
    slots['Beast'] = [wood, trim, sw, si, hm]

    # 3 The White Stag (hunted): the bleached skull on a shield; (spared): shed antlers on the same shield
    for key in ('WhiteStag', 'WhiteStagSpared'):
        wood, trim, z0, z1 = tier(3, key)
        sw = F.Mesh(f'Tier3{key}Shield', TEX_OWN, False); si = F.Mesh(f'Tier3{key}Iron', TEX_OWN, True)
        zc = z0 + (TIER_H - COLLAR_H) / 2
        yf, disc = shield(key, zc, 20.0, sw, si)
        if key == 'WhiteStag':
            sm = F.Mesh('Tier3Skull', tex(skull), True)
            p = TR.part(skull, R=TR.rotx(40) @ TR.rotz(-90), s=0.74)
            sk = p['V']; near = np.hypot(sk[:, 0], sk[:, 2] - np.median(sk[:, 2])) < 10
            backm = near & (sk[:, 1] > np.percentile(sk[near, 1], 85))
            c = sk[backm].mean(0); p['V'] = sk + np.array([-c[0], 0, zc - 3 - c[2]])
            p = seat_y(p, yf, 0.4, near)
            t0 = mark(sm); TR.add(sm, p, tint=(1.22, 1.22, 1.18, 1)); track('WhiteStag: skull -> shield', sm, t0, [disc])
            slots[key] = [wood, trim, sw, si, sm]
        else:
            am = F.Mesh('Tier3Antlers', tex(antl), True)
            p = TR.part(antl, R=TR.rotx(90))
            V = p['V']; sc = 30.0 / np.ptp(V[:, 0]); p = TR.part(antl, R=TR.rotx(90), s=sc)
            c = (p['V'].min(0) + p['V'].max(0)) / 2; p['V'] = p['V'] + np.array([-c[0], 0, zc - c[2]])
            p = seat_y(p, yf, 0.4)
            t0 = mark(am); TR.add(am, p, tint=(1.1, 1.08, 1.0, 1)); track('WhiteStagSpared: shed antlers -> shield', am, t0, [disc])
            slots[key] = [wood, trim, sw, si, am]

    # 4 The Sabre Cat Pair: two sabre teeth (one bleached for the snowy mate) on a leather thong from a peg
    wood, trim, z0, z1 = tier(4, 'SabreCat')
    irons = F.Mesh('Tier4Iron', TEX_OWN, True); lm = F.Mesh('Tier4Thong', TEX_OWN, False)
    tm = F.Mesh('Tier4Tooth', tex(skull), True); tw = F.Mesh('Tier4ToothSnowy', tex(skull), True)   # 0.53.0: bone, not the yellow tooth texture
    pz = z1 - COLLAR_H - 8.0
    pb = peg(irons, pz, 'SabreCat', face(z0, z1), y_out=8.0, prong=True)
    L = {'*': TR.own_rect('LEATHER')}
    ly = (-RA - 8.0 + 1.8 + 0.6, -RA - 8.0 + 1.8 + 2.0)
    t0 = mark(lm)
    TR.box(lm, (-1.7, ly[0], pz + 0.9), (1.7, ly[1], pz + 1.7), L)
    TR.box(lm, (-1.7, ly[0], pz - 0.9), (-0.9, ly[1], pz + 0.9), L)
    TR.box(lm, (0.9, ly[0], pz - 0.9), (1.7, ly[1], pz + 0.9), L)
    under = B((-4.5, ly[0], pz - 1.7), (4.5, ly[1], pz - 0.9))
    TR.box(lm, *under[1:], L)
    track('SabreCat: thong loop -> peg', lm, t0, [pb])
    teeth = []
    for sx, drop, mesh, tint, nm in ((-1, 7.0, tm, (0.92, 0.86, 0.76, 1), 'sabre'), (1, 10.0, tw, (1.0, 1.0, 1.0, 1), 'snowy sabre')):
        x = sx * 3.6
        strand = B((x - 0.5, ly[0] + 0.2, pz - 1.7 - drop), (x + 0.5, ly[1] - 0.2, pz - 1.7))
        t0 = mark(lm); TR.box(lm, *strand[1:], L); track(f'SabreCat: {nm} strand -> loop', lm, t0, [under])
        p = TR.part(tooth, R=TR.rotx(90) @ TR.rotz(sx * 12), s=2.0)
        uv = np.array(p['UV'], float); lo_, hi_ = uv.min(0), uv.max(0)
        p['UV'] = np.column_stack([TOOTH_PATCH[0] + (uv[:, 0] - lo_[0]) / (hi_[0] - lo_[0]) * (TOOTH_PATCH[2] - TOOTH_PATCH[0]),
                                   TOOTH_PATCH[1] + (uv[:, 1] - lo_[1]) / (hi_[1] - lo_[1]) * (TOOTH_PATCH[3] - TOOTH_PATCH[1])])
        topm = p['V'][:, 2] > p['V'][:, 2].max() - 1.0
        c = p['V'][topm].mean(0)
        p['V'] = p['V'] + np.array([x - c[0], (ly[0] + ly[1]) / 2 - c[1], (pz - 1.7 - drop) + 0.4 - p['V'][:, 2].max()])
        t0 = mark(mesh); TR.add(mesh, p, tint=tint); track(f'SabreCat: {nm} tooth -> strand', mesh, t0, [strand])
    slots['SabreCat'] = [wood, trim, irons, lm, tm, tw]

    # 5 The Hunter's Apprentice: Elsa's carved heater shield on a nail
    wood, trim, z0, z1 = tier(5, 'Apprentice')
    sw = F.Mesh('Tier5Shield', TEX_OWN, False); si = F.Mesh('Tier5Iron', TEX_OWN, True)
    W, H = 30.0, 36.0; ctop = z1 - COLLAR_H - 2.5
    out, (ssx, ssz) = TR.heater_outline(W, H)
    pts = [(x, ctop + z) for x, z in out]
    cr = RT.cell_rect(6)
    fu = lambda x, z: (cr[0] + (cr[2] - cr[0]) * (0.5 + x / ssx), cr[1] + (cr[3] - cr[1]) * (0.04 + (ctop - z) / ssz))
    y0 = -RA - 3.0
    t0 = mark(sw); TR.prism(sw, pts, y0, -RA, fu, TR.own_rect('WOOD'), TR.own_rect('WOOD'))
    track('Apprentice: heater shield back -> front face', sw, t0, [face(z0, z1)])
    Pp = np.array(pts); hbox = ('prism', tuple(map(tuple, Pp)), y0, -RA)
    s_ = TR.own_rect('IRON'); n = len(Pp)
    for i in range(n):
        a, b = Pp[i], Pp[(i + 1) % n]; d = b - a; Lh = np.linalg.norm(d); kk = max(1, int(Lh / 3))
        for j in range(kk):
            q0 = a + d * j / kk; q1 = a + d * (j + 1) / kk; mid = (q0 + q1) / 2
            nrm = np.array([-d[1], d[0]]) / Lh
            if np.dot(nrm, mid - Pp.mean(0)) > 0: nrm = -nrm
            in0, in1 = q0 + nrm * 1.8, q1 + nrm * 1.8
            si.quad([(q0[0], y0 - 0.6, q0[1]), (q1[0], y0 - 0.6, q1[1]), (in1[0], y0 - 0.6, in1[1]), (in0[0], y0 - 0.6, in0[1])],
                    [(0, -1, 0)] * 4, [(s_[0], s_[1]), (s_[2], s_[1]), (s_[2], s_[3]), (s_[0], s_[3])], [WHITE] * 4)
            si.quad([(q0[0], y0 - 0.6, q0[1]), (q1[0], y0 - 0.6, q1[1]), (q1[0], -RA - 0.2, q1[1]), (q0[0], -RA - 0.2, q0[1])],
                    [(-nrm[0], 0, -nrm[1])] * 4, [(s_[0], s_[1]), (s_[2], s_[1]), (s_[2], s_[3]), (s_[0], s_[3])], [WHITE] * 4)
    track('Apprentice: iron edging -> heater shield', si, 0, [hbox])
    t0 = mark(si); TR.nail(si, 0.0, ctop - 4.0, y0); track('Apprentice: nail head -> heater shield', si, t0, [hbox])
    slots['Apprentice'] = [wood, trim, sw, si]

    # ---- the six totem tablets (dormant): each stands against the inner face of a standing stone ----
    for i, name in enumerate(TOTEMS):
        st = stones[i]; m = F.Mesh(f'Totem{name}Tablet', TEX_OWN, False)
        tw_, th_ = 14.0, 19.0; ang = st['ang']
        # local frame: the tablet faces the pole (local -y towards the centre), its back at local y = 0
        Rl = TR.rotz(ang + 180.0)             # local -> world turn (local -y points at the pole)
        cx, cy = st['centre']
        Vl = (TR.surface_points(st['V'], st['T'], 0.5) - np.array([cx, cy, 0.0])) @ Rl   # the stone's surface, world -> local
        band = (np.abs(Vl[:, 0]) < tw_ / 2) & (Vl[:, 2] > 0.0) & (Vl[:, 2] < th_)
        yface = Vl[band, 1].min()                               # the stone's surface nearest the pole within the tablet
        zb = 0.0                                                # it stands on the ground
        out = [(px, zb + pz) for px, pz in TR.tablet_outline(tw_, th_)][::-1]
        cr = RT.cell_rect(i); tu = RT.TAB_U
        fu = lambda px, pz, cr=cr, tu=tu: (cr[0] + (cr[2] - cr[0]) * (tu[0] + (tu[1] - tu[0]) * (px / tw_ + 0.5)),
                                          cr[1] + (cr[3] - cr[1]) * (1 - (pz - zb) / th_))
        tmp = F.Mesh('tmp', TEX_OWN, False)
        TR.prism(tmp, out, yface - 3.0, yface + 0.3, fu, TR.own_rect('WOOD'), TR.own_rect('WOOD'))
        Vt = np.array(tmp.V, float) @ Rl.T + np.array([cx, cy, 0.0]); Nt = np.array(tmp.N, float) @ Rl.T
        t0 = mark(m)
        TR.add(m, dict(V=Vt, N=Nt, UV=np.array(tmp.UV), C=np.array(tmp.C), T=np.array(tmp.T)))
        track(f'Totem{name}: tablet -> standing stone {i + 1} (leans on it)', m, t0, [('mesh', i)], kind='stone')
        CONTACTS[-1]['local'] = dict(Rl=Rl, c=(cx, cy), poly=tuple(map(tuple, np.array(out))), y0=yface - 3.0, y1=yface + 0.3)
        track(f'Totem{name}: tablet -> ground (stands on it)', m, t0, [('ground',)])
        slots['Totem' + name] = [m]

    # ---- crowns: an end-grain cap and the carved dragon head, one per height ----
    crowns = []
    for k in range(6):
        z = top_of(k)
        cap = F.Mesh(f'Crown{k}Cap', TEX_TRIM, False); fin = F.Mesh(f'Crown{k}Dragon', tex(head), True)
        t0 = mark(cap)
        drum(cap, R + CAP_W, z, z + CAP_H, lambda u, v: (u, 0.505 + 0.04 * v), 4.0, CAP_H, top=True, bottom=True)
        track(f'crown {k}: cap -> top of level {k}', cap, t0, [PZ(R + COLLAR_W, z - COLLAR_H, z)])
        p = TR.part(head, s=1.0)
        ft = p['V'][head['V'][:, 2] < 131.2]
        c = ft.mean(0); p['V'] = p['V'] + np.array([-c[0], -c[1], z + CAP_H - 0.4 - ft[:, 2].min()])
        t0 = mark(fin); TR.add(fin, p); track(f'crown {k}: dragon head -> cap', fin, t0, [PZ(R + CAP_W, z, z + CAP_H)])
        crowns.append([cap, fin])

    boxes = HB.drum(FOOT_R * math.cos(math.pi / NSIDE), 0.0, FOOT_H, HB.M_STONE)
    boxes += HB.drum(RA, FOOT_H, POLE_COL_TOP, HB.M_WOOD, k=8, theta=0.2)
    for st in stones:
        V = st['V']; up = V[V[:, 2] >= 0]
        Rl = TR.rotz(-st['ang']); Vl = (up - np.array([*st['centre'], 0.0])) @ Rl
        lo, hi = Vl.min(0), Vl.max(0); hc = (hi - lo) / 2 * 0.8; cl = (lo + hi) / 2
        cw = Rl @ np.array([cl[0], cl[1], 0.0]) + np.array([*st['centre'], 0.0])
        boxes.append(HB.Box((cw[0], cw[1], hc[2] if False else (hi[2]) / 2), (hc[0], hc[1], hi[2] / 2), HB.M_STONE, rz=math.radians(-st['ang'])))
    return base, slots, crowns, boxes, stones


def _node(name_idx, children, hidden):
    return F._avobj(name_idx, 0x0008000E | (1 if hidden else 0)) + struct.pack('<I', len(children)) + \
        b''.join(struct.pack('<i', c) for c in children) + struct.pack('<I', 0)


NODE_ORDER = QUESTS[:2] + ['WhiteStag', 'WhiteStagSpared'] + QUESTS[3:] + ['Totem' + t for t in TOTEMS]


def write(path, root_name, base, slots, crowns, boxes, shown=(), crown_shown=None):
    """root BSFadeNode: BSXFlags, collision, base shapes, a NiNode per slot (HW_Slot_<name>) and per crown (HW_Crown_<k>);
    shown: the slot names left visible; crown_shown: the visible crown (None: all hidden, which is how the game file ships)"""
    order = [s for s in NODE_ORDER if s in slots]
    strings = [root_name, 'BSX'] + [m.name for m in base] + [f'HW_Slot_{s}' for s in order] + [f'HW_Crown_{k}' for k in range(len(crowns))]
    strings += [m.name for s in order for m in slots[s]] + [m.name for c in crowns for m in c]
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
    si = 2 + len(base); mi = si + len(order) + len(crowns)
    groups = [(f'HW_Slot_{s}', slots[s], s not in shown) for s in order] + \
             [(f'HW_Crown_{k}', c, crown_shown != k) for k, c in enumerate(crowns)]
    for nm, ms, hidden in groups:
        ni = len(blocks); blocks.append(None); kids.append(ni)
        ch = []
        for m in ms:
            ch.append(shape_blocks(m, mi)); mi += 1
        blocks[ni] = ('NiNode', _node(si, ch, hidden)); si += 1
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


def bounds(base, slots, crowns):
    V = np.vstack([np.array(m.V) for m in base] + [np.array(m.V) for ms in slots.values() for m in ms] + [np.array(m.V) for c in crowns for m in c])
    V = V[V[:, 2] >= 0]
    return tuple(int(math.floor(v)) for v in V.min(0)) + tuple(int(math.ceil(v)) for v in V.max(0))


def tri_count(base, slots, crowns):
    return sum(len(m.T) for m in base), {k: sum(len(m.T) for m in v) for k, v in slots.items()}, sum(len(m.T) for c in crowns for m in c)


def main(outdir):
    base, slots, crowns, boxes, _ = build()
    p = os.path.join(outdir, 'meshes', 'Renzo', 'Hearthward', 'HuntersTotem.nif')
    write(p, 'HWHuntersTotem', base, slots, crowns, boxes)
    b, s, c = tri_count(base, slots, crowns)
    print(p, 'tris: base', b, 'tiers', s, 'crowns', c, len(boxes), 'boxes; bounds', bounds(base, slots, crowns))
    return p


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'assets'))

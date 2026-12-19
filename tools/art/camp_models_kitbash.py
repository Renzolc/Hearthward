# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Vanilla-NIF kitbash builder for Hearthward's three camp props:
  1. assets/meshes/Renzo/Hearthward/MissiveBoard.nif    (~68w x 38d x 136h, notices facing +Y)
  2. assets/meshes/Renzo/Hearthward/CampfireHearth.nif  (~148 dia, ~96 open inner pit, ~22h rim, zero logs)
  3. assets/meshes/Renzo/Hearthward/HitchingPost.nif    (~56w x 32d x 104h)

Every BSTriShape is composed strictly from real vanilla Skyrim SE geometry extracted from
Skyrim - Meshes0.bsa / Skyrim - Meshes1.bsa, preserving real vanilla texture paths
(textures\\architecture\\..., textures\\clutter\\..., textures\\landscape\\..., textures\\dungeons\\...)
so Immersive 2026 texture/normal/parallax replacers apply automatically in-game.
Collision uses proven 250-byte bhkRigidBody + bhkBoxShape via tools/art/havok_boxes.py.
"""
import math, os, struct, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
for p in (HERE, os.path.join(HERE, '..', 'preview'), os.path.join(HERE, 'totem_hd')):
    if p not in sys.path:
        sys.path.insert(0, p)

import nif
import foundation as F
import havok_boxes as HB
import lib_hd as L  # installs vectorized F.tangents = tangents_fast

VANILLA_ROOT = '/tmp/hw-vanilla-nifs'


class VanillaMesh:
    """Mesh container compatible with foundation.write, preserving vanilla shader parameters & texture paths."""
    def __init__(self, name, tex, spec=True, alpha=False, double=False, gloss=25.0, spec_str=0.45):
        self.name = name
        self.tex = list(tex)
        self.spec = spec
        self.alpha = alpha
        self.double = double
        self.gloss = gloss
        self.spec_str = spec_str
        self.V = np.zeros((0, 3), float)
        self.N = np.zeros((0, 3), float)
        self.UV = np.zeros((0, 2), float)
        self.C = np.zeros((0, 4), float)
        self.T = np.zeros((0, 3), np.int64)

    def add(self, V, N, UV, C, T):
        off = len(self.V)
        self.V = np.vstack([self.V, V]) if len(self.V) else V.copy()
        self.N = np.vstack([self.N, N]) if len(self.N) else N.copy()
        self.UV = np.vstack([self.UV, UV]) if len(self.UV) else UV.copy()
        self.C = np.vstack([self.C, C]) if len(self.C) else C.copy()
        self.T = np.vstack([self.T, T + off]) if len(self.T) else T.copy()


_orig_shader_bytes = F.shader_bytes
def _kitbash_shader_bytes(m, texset_ref):
    b = bytearray(_orig_shader_bytes(m, texset_ref))
    gloss = getattr(m, 'gloss', 25.0)
    spec_str = getattr(m, 'spec_str', 0.45)
    struct.pack_into('<f', b, 72, float(gloss))
    struct.pack_into('<f', b, 88, float(spec_str))
    return bytes(b)
F.shader_bytes = _kitbash_shader_bytes

def _kitbash_texset_bytes(m):
    tex = list(m.tex[:9]) + [''] * max(0, 9 - len(m.tex))
    return struct.pack('<I', 9) + b''.join(F._sized(t) for t in tex)
F.texset_bytes = _kitbash_texset_bytes


def _rot_x(deg):
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]], float)

def _rot_y(deg):
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]], float)

def _rot_z(deg):
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]], float)


_CACHE = {}
def load_vanilla_shape(rel_path, shape_idx=0):
    key = (rel_path, shape_idx)
    if key not in _CACHE:
        full = os.path.join(VANILLA_ROOT, rel_path)
        shapes = nif.meshes(full)
        s = shapes[shape_idx]
        V = s['V'].astype(float).copy()
        T = s['T'].astype(np.int64).copy()
        UV = s['UV'].astype(float).copy() if s.get('UV') is not None else np.zeros((len(V), 2), float)
        N = s['N'].astype(float).copy() if s.get('N') is not None else L.vnormals(V, T)
        C = s['C'].astype(float).copy() if s.get('C') is not None else np.ones((len(V), 4), float)
        sh = s.get('sh', {})
        tex = list(sh.get('tex', []))
        f1 = sh.get('f1', 0x82400301)
        f2 = sh.get('f2', 0x8021)
        _CACHE[key] = dict(
            V=V, N=N, UV=UV, C=C, T=T,
            tex=tex,
            spec=bool(f1 & 1),
            double=bool(f2 & 0x10),
            alpha=bool(s.get('alpha', False)),
            name=s.get('name', 'Part'),
        )
    return _CACHE[key]


def place_part(src, *, target_size=None, scale=None, rot_xyz=(0, 0, 0), pos=(0, 0, 0),
               anchor='center', color_mul=(1.0, 1.0, 1.0)):
    V = src['V'].copy()
    N = src['N'].copy()
    UV = src['UV'].copy()
    C = src['C'].copy()
    T = src['T'].copy()

    mn, mx = V.min(0), V.max(0)
    if anchor == 'center':
        V -= 0.5 * (mn + mx)
    elif anchor == 'bottom':
        V[:, 0] -= 0.5 * (mn[0] + mx[0])
        V[:, 1] -= 0.5 * (mn[1] + mx[1])
        V[:, 2] -= mn[2]

    cur = mx - mn
    if target_size is not None:
        sx, sy, sz = target_size
        spec_scales = [t / max(c, 1e-6) for t, c in zip((sx, sy, sz), cur) if t is not None]
        avg_s = sum(spec_scales) / len(spec_scales) if spec_scales else 1.0
        sv = np.array([
            (sx / max(cur[0], 1e-6)) if sx is not None else avg_s,
            (sy / max(cur[1], 1e-6)) if sy is not None else avg_s,
            (sz / max(cur[2], 1e-6)) if sz is not None else avg_s,
        ], float)
    elif scale is not None:
        sv = np.array(scale, float) if hasattr(scale, '__len__') else np.array([scale, scale, scale], float)
    else:
        sv = np.ones(3, float)

    V *= sv
    inv_sv = np.where(np.abs(sv) > 1e-9, 1.0 / sv, 1.0)
    N *= inv_sv
    if sv[0] * sv[1] * sv[2] < 0:
        T = T[:, [0, 2, 1]]

    rx, ry, rz = rot_xyz
    R = _rot_z(rz) @ _rot_y(ry) @ _rot_x(rx)
    V = (R @ V.T).T
    N = (R @ N.T).T
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    V += np.array(pos, float)

    C[:, 0] = np.clip(C[:, 0] * color_mul[0], 0.0, 1.0)
    C[:, 1] = np.clip(C[:, 1] * color_mul[1], 0.0, 1.0)
    C[:, 2] = np.clip(C[:, 2] * color_mul[2], 0.0, 1.0)
    return V, N, UV, C, T


def merge_by_material(parts):
    groups = {}
    order = []
    for label, src, geom, gloss, spec_str in parts:
        tex_key = tuple(t.lower() for t in src['tex'][:9])
        key = (tex_key, src['spec'], src['alpha'], src['double'], gloss, spec_str)
        if key not in groups:
            m = VanillaMesh(label, src['tex'], spec=src['spec'], alpha=src['alpha'],
                            double=src['double'], gloss=gloss, spec_str=spec_str)
            groups[key] = m
            order.append(m)
        groups[key].add(*geom)
    return order


def make_beam(src, p0, p1, width, depth, color_mul=(1.0, 1.0, 1.0)):
    p0 = np.array(p0, float); p1 = np.array(p1, float)
    d = p1 - p0
    length = float(np.linalg.norm(d))
    u = d / length
    ref = np.array([0.0, 1.0, 0.0]) if abs(u[1]) < 0.9 else np.array([1.0, 0.0, 0.0])
    x_ax = np.cross(ref, u); x_ax /= np.linalg.norm(x_ax)
    y_ax = np.cross(u, x_ax)
    R = np.column_stack([x_ax, y_ax, u])

    V = src['V'].copy(); N = src['N'].copy(); UV = src['UV'].copy(); C = src['C'].copy(); T = src['T'].copy()
    mn, mx = V.min(0), V.max(0); cur = mx - mn
    V[:, 0] -= 0.5 * (mn[0] + mx[0])
    V[:, 1] -= 0.5 * (mn[1] + mx[1])
    V[:, 2] -= mn[2]
    sv = np.array([width / max(cur[0], 1e-6), depth / max(cur[1], 1e-6), length / max(cur[2], 1e-6)], float)
    V *= sv
    N /= sv
    V = (R @ V.T).T + p0
    N = (R @ N.T).T
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    C[:, 0] = np.clip(C[:, 0] * color_mul[0], 0.0, 1.0)
    C[:, 1] = np.clip(C[:, 1] * color_mul[1], 0.0, 1.0)
    C[:, 2] = np.clip(C[:, 2] * color_mul[2], 0.0, 1.0)
    return V, N, UV, C, T


# ==============================================================================
# 1. CAMPFIRE HEARTH (~148u outer dia, ~96u open inner pit, ~22u rim, ZERO logs)
# ==============================================================================
def build_campfire_hearth(out_nif):
    rock1 = load_vanilla_shape('meshes/landscape/rocks/rocks01.nif', 0)
    rock2 = load_vanilla_shape('meshes/landscape/rocks/rocks02.nif', 0)
    rock3 = load_vanilla_shape('meshes/landscape/rocks/rocks03.nif', 0)
    dirt = load_vanilla_shape('meshes/clutter/woodfires/campfire01landoff.nif', 1)  # Dirt02.dds opaque base
    ash = load_vanilla_shape('meshes/architecture/farmhouse/interior/farmintlhfirepit01.nif', 3)  # Ash01.dds
    rocks = [rock2, rock3, rock1]

    parts = []
    # 16 snug, organic fieldstones around R_center = 60.5u -> ~96u open inner pit, ~148u outer diameter
    rng = np.random.default_rng(20261219)
    n_main = 16
    for i in range(n_main):
        ang = (2.0 * math.pi * i) / n_main + rng.uniform(-0.03, 0.03)
        r_mid = 60.5 + rng.uniform(-1.2, 1.2)
        cx, cy = r_mid * math.cos(ang), r_mid * math.sin(ang)
        src = rocks[i % 3]
        tang_w = rng.uniform(31.0, 35.0)
        rad_t = rng.uniform(24.0, 27.0)
        h = rng.uniform(19.5, 24.0)
        yaw = math.degrees(ang) + 90.0 + rng.uniform(-12.0, 12.0)
        pitch = rng.uniform(-8.0, 8.0)
        roll = rng.uniform(-9.0, 9.0)
        tint = rng.uniform(0.70, 0.85)
        geom = place_part(
            src,
            target_size=(tang_w, rad_t, h),
            rot_xyz=(pitch, roll, yaw),
            pos=(cx, cy, -2.5),
            anchor='bottom',
            color_mul=(tint, tint * 0.98, tint * 0.96),
        )
        parts.append(('HearthStones', src, geom, 22.0, 0.35))

    # 8 smaller chinking stones tucked into outer crevices so zero gaps appear from any low angle
    for i in range(8):
        ang = (2.0 * math.pi * (i + 0.5)) / 8.0 + rng.uniform(-0.05, 0.05)
        r_mid = 63.5 + rng.uniform(-1.0, 1.0)
        cx, cy = r_mid * math.cos(ang), r_mid * math.sin(ang)
        src = rocks[(i + 1) % 3]
        geom = place_part(
            src,
            target_size=(rng.uniform(18.0, 22.0), rng.uniform(15.0, 18.0), rng.uniform(12.0, 15.5)),
            rot_xyz=(rng.uniform(-10, 10), rng.uniform(-10, 10), math.degrees(ang) + rng.uniform(-30, 30)),
            pos=(cx, cy, -2.0),
            anchor='bottom',
            color_mul=(0.74, 0.72, 0.70),
        )
        parts.append(('HearthStones', src, geom, 22.0, 0.35))

    # Solid charred earth pit floor (Dirt02.dds, opaque) so grass never pokes through the ash bed
    dirt_geom = place_part(
        dirt,
        target_size=(124.0, 124.0, 3.0),
        rot_xyz=(0, 0, 0),
        pos=(0.0, 0.0, -0.5),
        anchor='bottom',
        color_mul=(0.44, 0.41, 0.38),
    )
    parts.append(('HearthCharredEarth', dirt, dirt_geom, 14.0, 0.15))

    # Real vanilla ash & ember layer resting cleanly over the charred earth
    ash_geom = place_part(
        ash,
        target_size=(110.0, 110.0, 3.8),
        rot_xyz=(0, 0, 17.0),
        pos=(0.0, 0.0, 1.8),
        anchor='bottom',
        color_mul=(0.78, 0.76, 0.74),
    )
    parts.append(('HearthAshBed', ash, ash_geom, 14.0, 0.15))

    meshes = merge_by_material(parts)
    boxes = []
    for k in range(10):
        a = 2.0 * math.pi * k / 10.0
        cx, cy = 60.5 * math.cos(a), 60.5 * math.sin(a)
        boxes.append(HB.Box((cx, cy, 10.0), (14.0, 21.0, 10.0), HB.M_STONE, rz=a))

    F.write(out_nif, 'CampfireHearth', meshes, boxes)
    allV = np.vstack([m.V for m in meshes])
    print(f"CampfireHearth: {len(meshes)} shapes, {len(allV)} verts, {sum(len(m.T) for m in meshes)} tris, "
          f"bounds={allV.min(0).round(1)}..{allV.max(0).round(1)}")


# ==============================================================================
# 2. MISSIVE BOARD (~68w x 38d x 136h, front notices facing +Y inward toward camp)
# ==============================================================================
def build_missive_board(out_nif):
    post_wood = load_vanilla_shape('meshes/clutter/signage/whiterun/signwrpost01.nif', 1)
    post_solid = load_vanilla_shape('meshes/clutter/stockade/stockadefreewallbeam01.nif', 0)
    post_iron = load_vanilla_shape('meshes/clutter/signage/whiterun/signwrpost01.nif', 0)
    roof_slope = load_vanilla_shape('meshes/architecture/shackkit/shackroofside01.nif', 0)
    rock2 = load_vanilla_shape('meshes/landscape/rocks/rocks02.nif', 0)
    rock3 = load_vanilla_shape('meshes/landscape/rocks/rocks03.nif', 0)
    note1 = load_vanilla_shape('meshes/clutter/books/note01.nif', 0)
    note2 = load_vanilla_shape('meshes/clutter/books/note02.nif', 1)  # +Z inked side
    note3 = load_vanilla_shape('meshes/clutter/books/note03.nif', 1)  # +Z inked side
    note4 = load_vanilla_shape('meshes/clutter/books/note04.nif', 0)
    torn = load_vanilla_shape('meshes/clutter/books/notetornpaper.nif', 1)  # TornPageText.dds (+Z side)
    nail = load_vanilla_shape('meshes/_byoh/clutter/house crafting/nail01.nif', 0)

    parts = []
    # Two vertical timber posts at X = +/-25.5, Z = -2..121
    for sx in (-1, 1):
        px = sx * 25.5
        parts.append(('BoardUprights', post_solid,
                      make_beam(post_solid, (px, 0, -2), (px, 0, 121), 7.4, 7.4, (0.88, 0.86, 0.84)),
                      22.0, 0.35))
        # Snug forged iron joint bands hugging the post/sill junction
        parts.append(('BoardIron', post_iron,
                      place_part(post_iron, target_size=(7.5, 7.5, 5.5), pos=(px, 0, 45.0), anchor='center'),
                      30.0, 0.55))
        # Diagonal knee braces tucked cleanly into the roof underside
        parts.append(('BoardPosts', post_wood,
                      make_beam(post_wood, (px, 0, 103), (px, 12.5, 119.0), 3.8, 3.8, (0.84, 0.82, 0.80)),
                      22.0, 0.35))
        parts.append(('BoardPosts', post_wood,
                      make_beam(post_wood, (px, 0, 103), (px, -12.5, 119.0), 3.8, 3.8, (0.84, 0.82, 0.80)),
                      22.0, 0.35))
        # Grounded stone footings at post bases
        src_r = rock2 if sx < 0 else rock3
        parts.append(('BoardStoneBase', src_r,
                      place_part(src_r, target_size=(16.5, 18.0, 11.5),
                                 rot_xyz=(0, 0, 22 if sx < 0 else -35),
                                 pos=(px, 0.0, -1.5), anchor='bottom',
                                 color_mul=(0.82, 0.81, 0.79)),
                      20.0, 0.30))

    # Horizontal lower sill (Z=45), upper header (Z=113), and ridge beam (Z=133.5)
    parts.append(('BoardPosts', post_wood,
                  make_beam(post_wood, (-29.5, 0, 45.0), (29.5, 0, 45.0), 6.2, 6.8, (0.84, 0.82, 0.80)),
                  22.0, 0.35))
    parts.append(('BoardPosts', post_wood,
                  make_beam(post_wood, (-30.0, 0, 113.0), (30.0, 0, 113.0), 6.2, 6.8, (0.84, 0.82, 0.80)),
                  22.0, 0.35))
    parts.append(('BoardPosts', post_wood,
                  make_beam(post_wood, (-34.0, 0, 133.5), (34.0, 0, 133.5), 5.0, 5.0, (0.80, 0.78, 0.76)),
                  22.0, 0.35))

    # Solid 6-plank weathered Nordic backing panel built from real vanilla StockadeFreewallBeam01 timbers
    # Each plank is 10.6u tall x 4.4u thick x 49.0u wide -> 100% solid front & back with crisp horizontal board seams!
    plank_tints = [0.80, 0.88, 0.76, 0.85, 0.78, 0.84]
    for pi, pt in enumerate(plank_tints):
        pz = 52.3 + pi * 10.5
        parts.append(('BoardPlanks', post_solid,
                      make_beam(post_solid, (-24.5, 0.0, pz), (24.5, 0.0, pz), 10.8, 4.0, (pt, pt * 0.98, pt * 0.95)),
                      20.0, 0.30))

    # Overhanging gabled wooden roof (ShackRoofSide01:32, ShipRoof01.dds)
    parts.append(('BoardRoof', roof_slope,
                  place_part(roof_slope, target_size=(68.0, 19.5, 20.5), rot_xyz=(0, 0, 0),
                             pos=(0.0, 9.75, 125.0), anchor='center', color_mul=(0.84, 0.82, 0.80)),
                  22.0, 0.35))
    parts.append(('BoardRoof', roof_slope,
                  place_part(roof_slope, target_size=(68.0, 19.5, 20.5), rot_xyz=(0, 0, 180),
                             pos=(0.0, -9.75, 125.0), anchor='center', color_mul=(0.84, 0.82, 0.80)),
                  22.0, 0.35))

    # Crisp gable fascia rafters framing both roof ends
    for sx in (-1, 1):
        gx = sx * 31.8
        parts.append(('BoardPosts', post_wood,
                      make_beam(post_wood, (gx, 0, 133.5), (gx, 18.8, 114.8), 3.2, 3.6, (0.82, 0.80, 0.78)),
                      22.0, 0.35))
        parts.append(('BoardPosts', post_wood,
                      make_beam(post_wood, (gx, 0, 133.5), (gx, -18.8, 114.8), 3.2, 3.6, (0.82, 0.80, 0.78)),
                      22.0, 0.35))

    # Five real vanilla parchment notices pinned onto the +Y front face (Y = +2.75..+3.0)
    notes_layout = [
        (note1, 'Note1', -12.8, 92.5, (0.82, 0.92),  4.0, True),
        (torn,  'Note2',   1.5, 93.0, (0.72, 0.76), -3.0, False),
        (note3, 'Note3',  14.8, 90.0, (0.80, 0.90),  5.5, True),
        (note2, 'Note4', -10.5, 68.0, (0.88, 0.95), -4.5, False),
        (note4, 'Note5',  10.2, 67.5, (0.86, 0.92),  3.0, False),
    ]
    for idx, (nsrc, nname, nx, nz, (su, sv_), tilt, portrait) in enumerate(notes_layout):
        y_off = 2.65 + idx * 0.06
        z_spin = (90.0 if portrait else 0.0) + tilt
        V, N, UV, C, T = place_part(
            nsrc,
            scale=(su, sv_, 1.0),
            rot_xyz=(0, 0, z_spin),
            pos=(0, 0, 0),
            anchor='center',
            color_mul=(0.95, 0.93, 0.88),
        )
        R_up = _rot_x(-90.0)
        V = (R_up @ V.T).T + np.array([nx, y_off, nz])
        N = (R_up @ N.T).T
        parts.append((nname, nsrc, (V, N, UV, C, T), 16.0, 0.15))

        nail_z = nz + (6.6 if portrait else (7.4 if nsrc is torn else 4.6))
        parts.append(('BoardNails', nail,
                      place_part(nail, scale=(0.55, 0.55, 0.55), rot_xyz=(0, 0, 90),
                                 pos=(nx, y_off + 0.35, nail_z), anchor='center'),
                      30.0, 0.50))

    meshes = merge_by_material(parts)
    boxes = [
        HB.aabb((-34.0, -19.0, 112.0), (34.0, 19.0, 136.0), HB.M_WOOD),
        HB.aabb((-29.5, -5.0, 42.0), (29.5, 5.0, 114.0), HB.M_WOOD),
        HB.aabb((-29.5, -8.0, 0.0), (-21.0, 8.0, 44.0), HB.M_WOOD),
        HB.aabb((21.0, -8.0, 0.0), (29.5, 8.0, 44.0), HB.M_WOOD),
    ]
    F.write(out_nif, 'MissiveBoard', meshes, boxes)
    allV = np.vstack([m.V for m in meshes])
    print(f"MissiveBoard: {len(meshes)} shapes, {len(allV)} verts, {sum(len(m.T) for m in meshes)} tris, "
          f"bounds={allV.min(0).round(1)}..{allV.max(0).round(1)}")


# ==============================================================================
# 3. HITCHING POST (~56w x 32d x 102h, sturdy Skyrim stable hitching rail)
# ==============================================================================
def build_hitching_post(out_nif):
    post_beam = load_vanilla_shape('meshes/clutter/stockade/stockadefreewallbeam01.nif', 0)
    post_cap = load_vanilla_shape('meshes/clutter/stockade/stockadefreewallbeam01.nif', 1)
    rail_wood = load_vanilla_shape('meshes/clutter/signage/whiterun/signwrpost01.nif', 1)
    iron_collar = load_vanilla_shape('meshes/clutter/signage/whiterun/signwrpost01.nif', 0)
    iron_ring = load_vanilla_shape('meshes/architecture/solitude/clutter/sropefestivalring.nif', 0)  # closed forged iron ring
    rope = load_vanilla_shape('meshes/architecture/farmhouse/farmwell01.nif', 5)  # Rope01.dds
    rock2 = load_vanilla_shape('meshes/landscape/rocks/rocks02.nif', 0)
    rock3 = load_vanilla_shape('meshes/landscape/rocks/rocks03.nif', 0)

    parts = []
    # Two sturdy rough-hewn timber posts at X = +/-21.0, Z = -2..102
    for sx in (-1, 1):
        px = sx * 21.0
        parts.append(('HitchPosts', post_beam,
                      make_beam(post_beam, (px, 0, -2), (px, 0, 102), 9.4, 9.4, (0.86, 0.84, 0.82)),
                      22.0, 0.35))
        parts.append(('HitchPostCaps', post_cap,
                      place_part(post_cap, target_size=(9.4, 9.4, 1.0), pos=(px, 0, 102.0), anchor='center'),
                      20.0, 0.30))
        # Forged iron collar band near top of each post
        parts.append(('HitchIron', iron_collar,
                      place_part(iron_collar, target_size=(9.8, 9.8, 7.0), pos=(px, 0, 93.0), anchor='center'),
                      30.0, 0.55))
        # Grounded base stones around each post
        r_src = rock2 if sx < 0 else rock3
        parts.append(('HitchStones', r_src,
                      place_part(r_src, target_size=(15.5, 16.5, 11.0),
                                 rot_xyz=(0, 0, 30 if sx < 0 else -25),
                                 pos=(px + sx * 1.0, 2.5, -1.5), anchor='bottom',
                                 color_mul=(0.82, 0.81, 0.79)),
                      20.0, 0.30))
        r_src2 = rock3 if sx < 0 else rock2
        parts.append(('HitchStones', r_src2,
                      place_part(r_src2, target_size=(12.5, 13.5, 8.5),
                                 rot_xyz=(0, 0, -40 if sx < 0 else 50),
                                 pos=(px - sx * 2.0, -5.0, -1.5), anchor='bottom',
                                 color_mul=(0.80, 0.79, 0.77)),
                      20.0, 0.30))

    # Heavy horizontal top crossbar (X = -28..+28, Z = 80)
    parts.append(('HitchCrossbar', rail_wood,
                  make_beam(rail_wood, (-28.5, 0, 80.0), (28.5, 0, 80.0), 8.2, 8.2, (0.85, 0.83, 0.81)),
                  22.0, 0.35))
    # Lower brace rail (X = -21..+21, Z = 34)
    parts.append(('HitchCrossbar', rail_wood,
                  make_beam(rail_wood, (-21.0, 0, 34.0), (21.0, 0, 34.0), 5.6, 5.6, (0.84, 0.82, 0.80)),
                  22.0, 0.35))
    # Two angled diagonal knee braces under the top crossbar
    for sx in (-1, 1):
        parts.append(('HitchCrossbar', rail_wood,
                      make_beam(rail_wood, (sx * 19.5, 0, 61.0), (sx * 8.0, 0, 78.5), 4.6, 4.6, (0.84, 0.82, 0.80)),
                      22.0, 0.35))

    # Real vanilla coiled rope (FarmWell01:18, Rope01.dds) hugging the center of the top crossbar tightly
    parts.append(('HitchRope', rope,
                  place_part(rope, target_size=(12.5, 9.6, 9.6), rot_xyz=(0, 0, 0),
                             pos=(0.0, 0.0, 80.0), anchor='center', color_mul=(0.88, 0.86, 0.82)),
                  18.0, 0.20))

    # Two real closed forged iron hitching rings (SRopefestivalRing:48, SGrate.dds) hanging from iron mounts on +Y face
    for sx in (-1, 1):
        rx_pos = sx * 12.0
        # Iron strap collar around the crossbar where each ring attaches
        parts.append(('HitchIron', iron_collar,
                      place_part(iron_collar, target_size=(8.8, 8.8, 3.2), rot_xyz=(0, 90, 0),
                                 pos=(rx_pos, 0.0, 80.0), anchor='center'),
                      30.0, 0.55))
        # Closed iron ring hanging cleanly on the +Y side of the strap
        parts.append(('HitchRings', iron_ring,
                      place_part(iron_ring, target_size=(7.6, 7.6, 1.8), rot_xyz=(82, 0, 0),
                                 pos=(rx_pos, 4.8, 76.2), anchor='center',
                                 color_mul=(0.75, 0.75, 0.78)),
                      32.0, 0.55))

    meshes = merge_by_material(parts)
    boxes = [
        HB.aabb((-28.5, -7.0, 72.0), (28.5, 8.0, 88.0), HB.M_WOOD),
        HB.aabb((-26.0, -9.0, 0.0), (-15.5, 9.0, 103.0), HB.M_WOOD),
        HB.aabb((15.5, -9.0, 0.0), (26.0, 9.0, 103.0), HB.M_WOOD),
        HB.aabb((-20.5, -4.0, 30.0), (20.5, 4.0, 38.0), HB.M_WOOD),
    ]
    F.write(out_nif, 'HitchingPost', meshes, boxes)
    allV = np.vstack([m.V for m in meshes])
    print(f"HitchingPost: {len(meshes)} shapes, {len(allV)} verts, {sum(len(m.T) for m in meshes)} tris, "
          f"bounds={allV.min(0).round(1)}..{allV.max(0).round(1)}")


def main():
    mesh_dir = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward')
    build_campfire_hearth(os.path.join(mesh_dir, 'CampfireHearth.nif'))
    build_missive_board(os.path.join(mesh_dir, 'MissiveBoard.nif'))
    build_hitching_post(os.path.join(mesh_dir, 'HitchingPost.nif'))


if __name__ == '__main__':
    main()

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""5-Layer Progressive Runic Ward Totem mesh builder for Hearthward.
Outputs: assets/meshes/Renzo/Hearthward/RunicWardTotem.nif
Structure (matches HuntersTotem.nif SetAppCulled pattern):
  - Always-visible Base: Stepped carved Nordic stone plinth + foundation ring (z = 0..30)
  - HW_RW_Tier_1 (Awakened Stone): Lower carved runic stone shaft + cyan rune inlays (z = 30..76)
  - HW_RW_Tier_2 (Herbalist's Circle): Bronze/stone mid-collar + engraved botanical ring band (z = 76..118)
  - HW_RW_Tier_3 (Arcane Conduit): Upper obelisk segment + twin glowing arcane conduit rings (z = 118..158)
  - HW_RW_Tier_4 (Sanctum of Sigils): Flanking bracketed sigil tablets + outer ward ring (z = 158..194)
  - HW_RW_Tier_5 (Archmage's Wardstone): Radiant floating crystal/wardstone crown + rune halos (z = 194..242)
  - HW_Crown_0..HW_Crown_5: Clean cap for each level (only HW_Crown_<level> visible)
  - Proven 250-byte bhkRigidBody + bhkBoxShape collision via tools/art/havok_boxes.py
  - Structured BSLightingShaderProperty via tools/art/foundation.py (zero raw byte-offset hacks)
"""
import math, os, struct, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
for p in (HERE, os.path.join(HERE, 'totem_hd')):
    if p not in sys.path:
        sys.path.insert(0, p)

import foundation as F
import havok_boxes as HB
try:
    import lib_hd
except Exception:
    pass


TEX_PLINTH = [r'textures\architecture\whiterun\WRstonebase02.dds',
              r'textures\architecture\whiterun\WRstonebase02_n.dds']
TEX_STONE  = [r'textures\dungeons\RidgedStone02a.dds',
              r'textures\dungeons\RidgedStoneWall02_n.dds']
TEX_GLOW   = [r'textures\Renzo\Hearthward\DomeHex.dds',
              r'textures\dungeons\RidgedStoneWall02_n.dds']


class WardMesh:
    """Mesh container compatible with foundation.shader_bytes / trishape_bytes."""
    def __init__(self, name, tex, spec=True, alpha=False, double=False,
                 emissive=None, emissive_mult=1.0, gloss=28.0, spec_str=0.45):
        self.name = name
        self.tex = list(tex)
        self.spec = spec
        self.alpha = alpha
        self.double = double
        self.emissive = emissive
        self.emissive_mult = emissive_mult
        self.gloss = gloss
        self.spec_str = spec_str
        self.V = np.zeros((0, 3), float)
        self.N = np.zeros((0, 3), float)
        self.UV = np.zeros((0, 2), float)
        self.C = np.zeros((0, 4), float)
        self.T = np.zeros((0, 3), np.int64)

    def add_quad(self, p0, p1, p2, p3, uv_scale=0.02, color=(1.0, 1.0, 1.0, 1.0)):
        p0, p1, p2, p3 = [np.asarray(p, float) for p in (p0, p1, p2, p3)]
        e1 = p1 - p0
        e2 = p3 - p0
        n = np.cross(e1, e2)
        ln = np.linalg.norm(n)
        n = n / ln if ln > 1e-9 else np.array([0.0, 0.0, 1.0])
        u_len = np.linalg.norm(e1) * uv_scale
        v_len = np.linalg.norm(e2) * uv_scale
        V = np.array([p0, p1, p2, p3], float)
        N = np.tile(n, (4, 1))
        UV = np.array([[0.0, 0.0], [u_len, 0.0], [u_len, v_len], [0.0, v_len]], float)
        C = np.tile(np.asarray(color, float), (4, 1))
        T = np.array([[0, 1, 2], [0, 2, 3]], np.int64)
        self._append(V, N, UV, C, T)

    def add_tri(self, p0, p1, p2, uv_scale=0.025, color=(1.0, 1.0, 1.0, 1.0)):
        p0, p1, p2 = [np.asarray(p, float) for p in (p0, p1, p2)]
        e1 = p1 - p0
        e2 = p2 - p0
        n = np.cross(e1, e2)
        ln = np.linalg.norm(n)
        n = n / ln if ln > 1e-9 else np.array([0.0, 0.0, 1.0])
        V = np.array([p0, p1, p2], float)
        N = np.tile(n, (3, 1))
        UV = np.array([[0.0, 0.0], [np.linalg.norm(e1) * uv_scale, 0.0],
                       [0.5 * np.linalg.norm(e1) * uv_scale, np.linalg.norm(e2) * uv_scale]], float)
        C = np.tile(np.asarray(color, float), (3, 1))
        T = np.array([[0, 1, 2]], np.int64)
        self._append(V, N, UV, C, T)

    def _append(self, V, N, UV, C, T):
        off = len(self.V)
        self.V = np.vstack([self.V, V]) if len(self.V) else V.copy()
        self.N = np.vstack([self.N, N]) if len(self.N) else N.copy()
        self.UV = np.vstack([self.UV, UV]) if len(self.UV) else UV.copy()
        self.C = np.vstack([self.C, C]) if len(self.C) else C.copy()
        self.T = np.vstack([self.T, T + off]) if len(self.T) else T.copy()


def add_prism(mesh, r_bot, r_top, z0, z1, cx=0.0, cy=0.0, sides=8, rot_deg=22.5,
              color=(1.0, 1.0, 1.0, 1.0), uv_scale=0.015, cap_top=True, cap_bot=True):
    ang = [math.radians(rot_deg + 360.0 * i / sides) for i in range(sides)]
    bot = [[cx + r_bot * math.cos(a), cy + r_bot * math.sin(a), z0] for a in ang]
    top = [[cx + r_top * math.cos(a), cy + r_top * math.sin(a), z1] for a in ang]
    for i in range(sides):
        j = (i + 1) % sides
        mesh.add_quad(bot[i], bot[j], top[j], top[i], uv_scale=uv_scale, color=color)
    if cap_top:
        c = [cx, cy, z1]
        for i in range(sides):
            j = (i + 1) % sides
            mesh.add_tri(c, top[i], top[j], uv_scale=uv_scale, color=color)
    if cap_bot:
        c = [cx, cy, z0]
        for i in range(sides):
            j = (i + 1) % sides
            mesh.add_tri(c, bot[j], bot[i], uv_scale=uv_scale, color=color)


def add_box(mesh, cx, cy, cz, hx, hy, hz, rot_z=0.0, tilt_x=0.0, tilt_y=0.0,
            color=(1.0, 1.0, 1.0, 1.0), uv_scale=0.03):
    czr, szr = math.cos(math.radians(rot_z)), math.sin(math.radians(rot_z))
    cxr, sxr = math.cos(math.radians(tilt_x)), math.sin(math.radians(tilt_x))
    cyr, syr = math.cos(math.radians(tilt_y)), math.sin(math.radians(tilt_y))
    R = (np.array([[czr, -szr, 0], [szr, czr, 0], [0, 0, 1]])
         @ np.array([[cyr, 0, syr], [0, 1, 0], [-syr, 0, cyr]])
         @ np.array([[1, 0, 0], [0, cxr, -sxr], [0, sxr, cxr]]))
    pts = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                pts.append(R @ np.array([sx * hx, sy * hy, sz * hz]) + np.array([cx, cy, cz]))
    for a, b, c, d in [(4, 6, 7, 5), (2, 0, 1, 3), (6, 2, 3, 7), (0, 4, 5, 1), (1, 5, 7, 3), (0, 2, 6, 4)]:
        mesh.add_quad(pts[a], pts[b], pts[c], pts[d], uv_scale=uv_scale, color=color)


def add_ring(mesh, radius, tube_w, tube_h, cz, sides=16, tilt_x=0.0, tilt_y=0.0,
             color=(1.0, 1.0, 1.0, 1.0), uv_scale=0.04):
    cxr, sxr = math.cos(math.radians(tilt_x)), math.sin(math.radians(tilt_x))
    cyr, syr = math.cos(math.radians(tilt_y)), math.sin(math.radians(tilt_y))
    R = (np.array([[cyr, 0, syr], [0, 1, 0], [-syr, 0, cyr]])
         @ np.array([[1, 0, 0], [0, cxr, -sxr], [0, sxr, cxr]]))
    r_in = radius - tube_w * 0.5
    r_out = radius + tube_w * 0.5
    hz = tube_h * 0.5
    rings = []
    for i in range(sides):
        a = 2.0 * math.pi * i / sides
        ca, sa = math.cos(a), math.sin(a)
        rings.append([
            R @ np.array([r_in * ca, r_in * sa, -hz]) + np.array([0, 0, cz]),
            R @ np.array([r_out * ca, r_out * sa, -hz]) + np.array([0, 0, cz]),
            R @ np.array([r_out * ca, r_out * sa, hz]) + np.array([0, 0, cz]),
            R @ np.array([r_in * ca, r_in * sa, hz]) + np.array([0, 0, cz]),
        ])
    for i in range(sides):
        j = (i + 1) % sides
        for k in range(4):
            kn = (k + 1) % 4
            mesh.add_quad(rings[i][k], rings[j][k], rings[j][kn], rings[i][kn], uv_scale=uv_scale, color=color)


def add_crystal(mesh, cz, radius, half_h, sides=6, color=(0.75, 0.96, 1.0, 1.0)):
    top = [0.0, 0.0, cz + half_h]
    bot = [0.0, 0.0, cz - half_h]
    mid = [[radius * math.cos(2.0 * math.pi * i / sides),
            radius * math.sin(2.0 * math.pi * i / sides), cz] for i in range(sides)]
    for i in range(sides):
        j = (i + 1) % sides
        mesh.add_tri(mid[i], mid[j], top, uv_scale=0.05, color=color)
        mesh.add_tri(mid[j], mid[i], bot, uv_scale=0.05, color=color)


def _node(name_idx, children, hidden):
    return (F._avobj(name_idx, 0x0008000E | (1 if hidden else 0))
            + struct.pack('<I', len(children))
            + b''.join(struct.pack('<i', c) for c in children)
            + struct.pack('<I', 0))


def write_layered_nif(path, root_name, base, tier_groups, crown_groups, boxes,
                      shown_tiers=(), crown_shown=0):
    """Write BSFadeNode with always-visible base shapes + named NiNode tier & crown branches."""
    strings = ([root_name, 'BSX']
               + [m.name for m in base]
               + [nm for nm, _ in tier_groups]
               + [f'HW_Crown_{k}' for k in range(len(crown_groups))]
               + [m.name for _, ms in tier_groups for m in ms]
               + [m.name for c in crown_groups for m in c])
    blocks = [None, None]
    col = -1
    if boxes:
        ch, col = HB.chain(2, boxes)
        blocks += ch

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

    si = 2 + len(base)
    mi = si + len(tier_groups) + len(crown_groups)
    groups = ([(nm, ms, nm not in shown_tiers) for nm, ms in tier_groups]
              + [(f'HW_Crown_{k}', c, crown_shown != k) for k, c in enumerate(crown_groups)])
    for nm, ms, hidden in groups:
        ni = len(blocks)
        blocks.append(None)
        kids.append(ni)
        ch = []
        for m in ms:
            ch.append(shape_blocks(m, mi))
            mi += 1
        blocks[ni] = ('NiNode', _node(si, ch, hidden))
        si += 1

    root = F._avobj(0, 0x0008000E, extra=(1,), coll=col)
    root += struct.pack('<I', len(kids)) + b''.join(struct.pack('<i', k) for k in kids) + struct.pack('<I', 0)
    blocks[0] = ('BSFadeNode', root)
    blocks[1] = ('BSXFlags', struct.pack('<II', 1, 0x82 if boxes else 0))

    types = []
    for t, _ in blocks:
        if t not in types:
            types.append(t)
    out = b'Gamebryo File Format, Version 20.2.0.7\n'
    out += struct.pack('<IBII', 0x14020007, 1, 12, len(blocks)) + struct.pack('<I', 100)
    out += F._short('Renzo') + F._short('') + F._short('')
    out += struct.pack('<H', len(types)) + b''.join(F._sized(t) for t in types)
    out += b''.join(struct.pack('<H', types.index(t)) for t, _ in blocks)
    out += b''.join(struct.pack('<I', len(d)) for _, d in blocks)
    out += struct.pack('<II', len(strings), max(len(s) for s in strings)) + b''.join(F._sized(s) for s in strings)
    out += struct.pack('<I', 0) + b''.join(d for _, d in blocks) + struct.pack('<Ii', 1, 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(out)


def _stone(name, gloss=22.0, spec_str=0.35):
    return WardMesh(name, TEX_STONE, gloss=gloss, spec_str=spec_str)


def _plinth_mat(name):
    return WardMesh(name, TEX_PLINTH, gloss=18.0, spec_str=0.25)


def _bronze(name):
    return WardMesh(name, TEX_STONE, gloss=48.0, spec_str=0.72)


def _glow(name, mult=2.6):
    return WardMesh(name, TEX_GLOW, spec=True, double=False,
                    emissive=(0.20, 0.85, 1.0), emissive_mult=mult, gloss=60.0, spec_str=0.90)


def build_parts():
    c_stone  = (0.76, 0.80, 0.86, 1.0)
    c_stone2 = (0.70, 0.75, 0.82, 1.0)
    c_bronze = (0.64, 0.52, 0.34, 1.0)
    c_cyan   = (0.55, 0.94, 1.00, 1.0)
    c_cyan_hi = (0.78, 0.98, 1.00, 1.0)

    # --- BASE (Level 0, always visible): Stepped carved stone plinth + foundation ring (z = 0..30) ---
    base_plinth = _plinth_mat('RW_BasePlinth')
    add_prism(base_plinth, 36.0, 34.0, 0.0, 12.0, sides=8, rot_deg=22.5, color=(0.80, 0.83, 0.88, 1.0))
    add_prism(base_plinth, 30.5, 26.5, 12.0, 23.0, sides=8, rot_deg=22.5, color=(0.84, 0.87, 0.92, 1.0))
    add_prism(base_plinth, 24.5, 23.0, 23.0, 30.0, sides=8, rot_deg=22.5, color=(0.88, 0.90, 0.95, 1.0))
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(base_plinth, 29.0 * math.cos(a), 29.0 * math.sin(a), 12.0, 5.5, 4.2, 11.5, rot_z=deg, color=(0.76, 0.79, 0.84, 1.0))
    base_ring = _bronze('RW_BaseRing')
    add_ring(base_ring, 24.0, 2.2, 2.6, 29.2, sides=16, color=c_bronze)
    base = [base_plinth, base_ring]

    # --- TIER 1 (Awakened Stone, z = 30..76): Lower carved runic stone shaft + faint cyan rune inlays ---
    t1_stone = _stone('RW_T1_Shaft')
    add_prism(t1_stone, 21.0, 18.8, 30.0, 72.0, sides=8, rot_deg=22.5, color=c_stone)
    add_prism(t1_stone, 20.5, 20.2, 72.0, 76.0, sides=8, rot_deg=22.5, color=c_stone2)
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        add_box(t1_stone, 19.6 * math.cos(a), 19.6 * math.sin(a), 51.0, 2.0, 2.6, 20.0, rot_z=deg, color=c_stone2)
    t1_rune = _glow('RW_T1_Runes', mult=1.8)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        r = 19.0
        add_box(t1_rune, r * math.cos(a), r * math.sin(a), 52.0, 1.1, 1.6, 13.5, rot_z=deg, color=c_cyan)
        add_box(t1_rune, r * math.cos(a), r * math.sin(a), 56.0, 1.1, 5.2, 1.4, rot_z=deg, color=c_cyan)

    # --- TIER 2 (Herbalist's Circle, z = 76..118): Bronze/stone mid-collar + engraved botanical ring band ---
    t2_stone = _stone('RW_T2_Shaft')
    add_prism(t2_stone, 18.6, 16.8, 76.0, 114.0, sides=8, rot_deg=22.5, color=c_stone)
    add_prism(t2_stone, 18.8, 18.2, 114.0, 118.0, sides=8, rot_deg=22.5, color=c_stone2)
    t2_bronze = _bronze('RW_T2_Collar')
    add_prism(t2_bronze, 21.8, 21.4, 76.0, 84.0, sides=8, rot_deg=22.5, color=c_bronze)
    add_ring(t2_bronze, 19.6, 2.6, 4.0, 96.0, sides=16, color=c_bronze)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        # Carved botanical leaf/mortar bosses
        add_box(t2_bronze, 20.6 * math.cos(a), 20.6 * math.sin(a), 88.0, 2.4, 4.2, 6.0, rot_z=deg, color=c_bronze)
        add_box(t2_bronze, 18.6 * math.cos(a), 18.6 * math.sin(a), 104.0, 2.0, 5.0, 3.0, rot_z=deg, color=c_bronze)
    t2_rune = _glow('RW_T2_Runes', mult=2.1)
    add_ring(t2_rune, 20.4, 1.3, 1.6, 80.0, sides=16, color=c_cyan)
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        add_box(t2_rune, 17.6 * math.cos(a), 17.6 * math.sin(a), 98.0, 1.1, 2.4, 8.5, rot_z=deg, color=c_cyan)

    # --- TIER 3 (Arcane Conduit, z = 118..158): Upper obelisk segment + twin glowing arcane conduit rings ---
    t3_stone = _stone('RW_T3_Shaft')
    add_prism(t3_stone, 16.6, 14.2, 118.0, 154.0, sides=8, rot_deg=22.5, color=c_stone)
    add_prism(t3_stone, 16.4, 15.8, 154.0, 158.0, sides=8, rot_deg=22.5, color=c_stone2)
    t3_rune = _glow('RW_T3_Conduit', mult=2.6)
    add_ring(t3_rune, 18.2, 2.0, 2.4, 128.0, sides=16, color=c_cyan)
    add_ring(t3_rune, 17.2, 2.0, 2.4, 146.0, sides=16, color=c_cyan)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        r = 15.2
        add_box(t3_rune, r * math.cos(a), r * math.sin(a), 137.0, 1.2, 1.8, 16.5, rot_z=deg, color=c_cyan_hi)
        add_box(t3_rune, r * math.cos(a), r * math.sin(a), 137.0, 1.2, 5.0, 1.6, rot_z=deg, color=c_cyan_hi)

    # --- TIER 4 (Sanctum of Sigils, z = 158..194): Flanking bracketed sigil tablets + outer ward ring ---
    t4_stone = _stone('RW_T4_Sanctum')
    add_prism(t4_stone, 14.2, 12.6, 158.0, 186.0, sides=8, rot_deg=22.5, color=c_stone)
    add_prism(t4_stone, 12.6, 15.8, 186.0, 194.0, sides=8, rot_deg=22.5, color=c_stone2)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        # Bracket arm + vertical floating-style carved sigil tablet
        add_box(t4_stone, 16.0 * math.cos(a), 16.0 * math.sin(a), 172.0, 4.5, 2.0, 2.0, rot_z=deg, color=c_stone2)
        add_box(t4_stone, 22.0 * math.cos(a), 22.0 * math.sin(a), 174.0, 2.2, 5.8, 13.0, rot_z=deg, color=c_stone)
    t4_bronze = _bronze('RW_T4_WardRing')
    add_ring(t4_bronze, 23.0, 2.4, 2.8, 174.0, sides=20, color=c_bronze)
    t4_rune = _glow('RW_T4_Sigils', mult=2.8)
    add_ring(t4_rune, 24.4, 1.4, 1.6, 174.0, sides=20, color=c_cyan_hi)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(t4_rune, 23.8 * math.cos(a), 23.8 * math.sin(a), 174.0, 1.0, 3.2, 9.0, rot_z=deg, color=c_cyan_hi)

    # --- TIER 5 (Archmage's Wardstone, z = 194..242): Spire prongs + floating octahedral crystal + twin rune halos ---
    t5_stone = _stone('RW_T5_Prongs')
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        add_box(t5_stone, 12.0 * math.cos(a), 12.0 * math.sin(a), 204.0, 2.2, 2.2, 12.0,
                rot_z=deg, tilt_y=-14.0, color=c_stone2)
    t5_rune = _glow('RW_T5_Wardstone', mult=3.2)
    add_crystal(t5_rune, cz=219.0, radius=10.5, half_h=22.0, sides=6, color=c_cyan_hi)
    add_ring(t5_rune, 21.5, 2.2, 2.2, 219.0, sides=20, tilt_x=22.0, tilt_y=-14.0, color=c_cyan)
    add_ring(t5_rune, 17.5, 1.8, 1.8, 219.0, sides=20, tilt_x=-24.0, tilt_y=18.0, color=c_cyan_hi)

    tiers = [
        ('HW_RW_Tier_1', [t1_stone, t1_rune]),
        ('HW_RW_Tier_2', [t2_stone, t2_bronze, t2_rune]),
        ('HW_RW_Tier_3', [t3_stone, t3_rune]),
        ('HW_RW_Tier_4', [t4_stone, t4_bronze, t4_rune]),
        ('HW_RW_Tier_5', [t5_stone, t5_rune]),
    ]

    # --- CROWNS (HW_Crown_0..5): Clean cap for each height ---
    c0_s = _stone('RW_Crown0_Stone')
    add_prism(c0_s, 22.0, 14.0, 30.0, 38.0, sides=8, rot_deg=22.5, color=c_stone2)
    c0_g = _glow('RW_Crown0_Gem', mult=1.2)
    add_crystal(c0_g, cz=40.5, radius=3.5, half_h=4.0, sides=6, color=c_cyan)

    c1_s = _stone('RW_Crown1_Stone')
    add_prism(c1_s, 19.6, 11.0, 76.0, 86.0, sides=8, rot_deg=22.5, color=c_stone2)
    c1_g = _glow('RW_Crown1_Gem', mult=1.8)
    add_crystal(c1_g, cz=89.0, radius=4.2, half_h=5.2, sides=6, color=c_cyan)

    c2_s = _bronze('RW_Crown2_Cap')
    add_prism(c2_s, 17.8, 10.5, 118.0, 128.0, sides=8, rot_deg=22.5, color=c_bronze)
    c2_g = _glow('RW_Crown2_Gem', mult=2.1)
    add_crystal(c2_g, cz=131.5, radius=4.8, half_h=6.0, sides=6, color=c_cyan)

    c3_s = _stone('RW_Crown3_Cap')
    add_prism(c3_s, 15.6, 9.0, 158.0, 169.0, sides=8, rot_deg=22.5, color=c_stone2)
    c3_g = _glow('RW_Crown3_Gem', mult=2.6)
    add_crystal(c3_g, cz=173.0, radius=5.6, half_h=7.2, sides=6, color=c_cyan_hi)

    c4_s = _stone('RW_Crown4_Cap')
    add_prism(c4_s, 15.2, 8.5, 194.0, 204.0, sides=8, rot_deg=22.5, color=c_stone2)
    c4_g = _glow('RW_Crown4_Gem', mult=2.8)
    add_crystal(c4_g, cz=208.5, radius=6.2, half_h=8.0, sides=6, color=c_cyan_hi)

    c5_b = _bronze('RW_Crown5_Collar')
    add_ring(c5_b, 14.5, 2.4, 2.6, 195.5, sides=16, color=c_bronze)
    c5_g = _glow('RW_Crown5_Apex', mult=3.2)
    add_ring(c5_g, 11.5, 1.4, 1.4, 197.5, sides=16, color=c_cyan_hi)

    crowns = [
        [c0_s, c0_g],
        [c1_s, c1_g],
        [c2_s, c2_g],
        [c3_s, c3_g],
        [c4_s, c4_g],
        [c5_b, c5_g],
    ]

    boxes = [
        HB.Box((0.0, 0.0, 15.0), (34.0, 34.0, 15.0), mat=HB.M_STONE),
        HB.Box((0.0, 0.0, 108.0), (20.0, 20.0, 82.0), mat=HB.M_STONE),
        HB.Box((0.0, 0.0, 214.0), (22.0, 22.0, 26.0), mat=HB.M_STONE),
    ]
    return base, tiers, crowns, boxes


def build(out_path=None):
    base, tiers, crowns, boxes = build_parts()
    if out_path is None:
        out_path = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward', 'RunicWardTotem.nif')
    write_layered_nif(out_path, 'RunicWardTotem', base, tiers, crowns, boxes,
                      shown_tiers=(), crown_shown=0)
    all_m = base + [m for _, ms in tiers for m in ms] + [m for c in crowns for m in c]
    all_v = np.vstack([m.V for m in all_m])
    mn, mx = all_v.min(0), all_v.max(0)
    print(f"Wrote {out_path} ({os.path.getsize(out_path):,} bytes)")
    print(f"Bounds: X=[{mn[0]:.1f}, {mx[0]:.1f}] Y=[{mn[1]:.1f}, {mx[1]:.1f}] Z=[{mn[2]:.1f}, {mx[2]:.1f}]")
    print(f"Tiers: {[nm for nm, _ in tiers]}, Crowns: HW_Crown_0..{len(crowns)-1}, Total tris: {sum(len(m.T) for m in all_m)}")


if __name__ == '__main__':
    build()

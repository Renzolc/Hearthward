# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""HD Vanilla-Skyrim Kitbash Builder for Hearthward's Runic Ward & Wayfarer 5-Layer Totems.

Builds:
  - assets/meshes/Renzo/Hearthward/RunicWardTotem.nif
      Base (always visible) + HW_RW_Tier_1..5 + HW_Crown_0..5 (all APP_CULLED)
  - assets/meshes/Renzo/Hearthward/WayfarerTotem.nif
      Base (always visible) + HW_WF_Tier_1..5 + HW_Crown_0..5 (all APP_CULLED)

Every BSTriShape is composed strictly from real vanilla Skyrim SE geometry & pure vanilla
Skyrim.esm / Dawnguard / Dragonborn texture paths so Immersive 2026 texture/normal/parallax
replacers apply automatically in-game and zero missing textures ever occur.
Collision uses proven 250-byte bhkRigidBody + bhkBoxShape via tools/art/havok_boxes.py.
"""
import math, os, struct, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ART_DIR = os.path.dirname(HERE)
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
for p in (HERE, ART_DIR, os.path.join(REPO, 'tools', 'preview')):
    if p not in sys.path:
        sys.path.insert(0, p)

import nif
import foundation as F
import havok_boxes as HB
import lib_hd as L  # installs vectorized F.tangents = tangents_fast

MESH_ROOTS = ['/workspace/hw-art/cat/meshes', '/tmp/hw-vanilla-nifs/meshes']
FORBIDDEN_TEX = ('!_rudy', 'smim', 'pbr\\', '/pbr/', 'jiffymm', 'skyking', 'wintersun', 'high poly', 'praedyth')


class VanillaMesh:
    """Mesh container compatible with foundation.trishape_bytes / shader_bytes / texset_bytes."""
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

    def add(self, V, N, UV, C, T):
        off = len(self.V)
        self.V = np.vstack([self.V, V]) if len(self.V) else V.copy()
        self.N = np.vstack([self.N, N]) if len(self.N) else N.copy()
        self.UV = np.vstack([self.UV, UV]) if len(self.UV) else UV.copy()
        self.C = np.vstack([self.C, C]) if len(self.C) else C.copy()
        self.T = np.vstack([self.T, T + off]) if len(self.T) else T.copy()


# foundation.shader_bytes & foundation.texset_bytes natively support emissive, gloss, spec_str!

def _rot_x(deg):
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]], float)

def _rot_y(deg):
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]], float)

def _rot_z(deg):
    r = math.radians(deg); c, s = math.cos(r), math.sin(r)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]], float)


def _find_nif(rel_path):
    for root in MESH_ROOTS:
        full = os.path.join(root, rel_path)
        if os.path.exists(full):
            return full
    raise FileNotFoundError(f"Vanilla NIF not found: {rel_path}")


_CACHE = {}

def load_shape(rel_path, shape_idx=0):
    """Load one shape from a vanilla NIF and assert pure-vanilla Skyrim textures."""
    key = (rel_path, shape_idx)
    if key not in _CACHE:
        full = _find_nif(rel_path)
        shapes = nif.meshes(full)
        s = shapes[shape_idx]
        name = s.get('name', '')
        assert 'editormarker' not in name.lower(), f"Refusing EditorMarker shape in {rel_path}[{shape_idx}]"
        raw_tex = list((s.get('sh') or {}).get('tex') or [])
        assert raw_tex and raw_tex[0], f"Empty diffuse texture in {rel_path}[{shape_idx}]"
        tex = []
        for idx, t in enumerate(raw_tex[:9]):
            tl = (t or '').lower()
            for bad in FORBIDDEN_TEX:
                assert bad not in tl, f"Non-vanilla texture '{t}' in {rel_path}[{shape_idx}]"
            tex.append(t if idx in (0, 1) else '')
        tex += [''] * max(0, 9 - len(tex))

        V = s['V'].astype(float).copy()
        T = s['T'].astype(np.int64).copy()
        UV = s['UV'].astype(float).copy() if s.get('UV') is not None else np.zeros((len(V), 2), float)
        N = s['N'].astype(float).copy() if s.get('N') is not None else L.vnormals(V, T)
        if s.get('C') is not None and len(s['C']) == len(V):
            C = s['C'].astype(float).copy()
            if C.shape[1] == 3:
                C = np.hstack([C, np.ones((len(V), 1), float)])
        else:
            C = np.ones((len(V), 4), float)
        C[:, 3] = 1.0
        _CACHE[key] = dict(V=V, N=N, UV=UV, C=C, T=T, tex=tex,
                           alpha=bool(s.get('alpha', False)), double=False, spec=True)
    return _CACHE[key]


def place(rel_path, shape_idx=0, *, target_size=None, scale=None, rot=(0, 0, 0),
          pos=(0, 0, 0), center_xy=True, ground_z=True, tint=(1.0, 1.0, 1.0),
          emissive=None, emissive_mult=1.5, gloss=28.0, spec_str=0.45, label=None):
    """Transform a vanilla shape into world space and return a kitbash part tuple."""
    src = load_shape(rel_path, shape_idx)
    V = src['V'].copy()
    N = src['N'].copy()
    UV = src['UV'].copy()
    C = src['C'].copy()
    T = src['T'].copy()

    mn, mx = V.min(0), V.max(0)
    if center_xy:
        V[:, 0] -= 0.5 * (mn[0] + mx[0])
        V[:, 1] -= 0.5 * (mn[1] + mx[1])
    if ground_z:
        V[:, 2] -= mn[2]

    cur = mx - mn
    if target_size is not None:
        sx, sy, sz = target_size
        specs = [t / max(c, 1e-6) for t, c in zip((sx, sy, sz), cur) if t is not None]
        avg_s = sum(specs) / len(specs) if specs else 1.0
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

    rx, ry, rz = rot
    R = _rot_z(rz) @ _rot_y(ry) @ _rot_x(rx)
    V = (R @ V.T).T
    N = (R @ N.T).T
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    V += np.array(pos, float)

    C[:, 0] = np.clip(C[:, 0] * tint[0], 0.0, 1.0)
    C[:, 1] = np.clip(C[:, 1] * tint[1], 0.0, 1.0)
    C[:, 2] = np.clip(C[:, 2] * tint[2], 0.0, 1.0)
    C[:, 3] = 1.0

    tag = label or os.path.splitext(os.path.basename(rel_path))[0]
    return (tag, src, (V, N, UV, C, T), emissive, emissive_mult, gloss, spec_str)


def place_multi(rel_path, shape_indices, **kwargs):
    """Place multiple shapes from the same NIF as a single cohesive unit using shared bounds."""
    loaded = [load_shape(rel_path, i) for i in shape_indices]
    all_v = np.vstack([s['V'] for s in loaded])
    mn, mx = all_v.min(0), all_v.max(0)
    cur = mx - mn

    target_size = kwargs.pop('target_size', None)
    scale = kwargs.pop('scale', None)
    rot = kwargs.pop('rot', (0, 0, 0))
    pos = kwargs.pop('pos', (0, 0, 0))
    center_xy = kwargs.pop('center_xy', True)
    ground_z = kwargs.pop('ground_z', True)
    tint = kwargs.pop('tint', (1.0, 1.0, 1.0))
    emissive = kwargs.pop('emissive', None)
    emissive_mult = kwargs.pop('emissive_mult', 1.5)
    gloss = kwargs.pop('gloss', 28.0)
    spec_str = kwargs.pop('spec_str', 0.45)
    label = kwargs.pop('label', None) or os.path.splitext(os.path.basename(rel_path))[0]

    if target_size is not None:
        sx, sy, sz = target_size
        specs = [t / max(c, 1e-6) for t, c in zip((sx, sy, sz), cur) if t is not None]
        avg_s = sum(specs) / len(specs) if specs else 1.0
        sv = np.array([
            (sx / max(cur[0], 1e-6)) if sx is not None else avg_s,
            (sy / max(cur[1], 1e-6)) if sy is not None else avg_s,
            (sz / max(cur[2], 1e-6)) if sz is not None else avg_s,
        ], float)
    elif scale is not None:
        sv = np.array(scale, float) if hasattr(scale, '__len__') else np.array([scale, scale, scale], float)
    else:
        sv = np.ones(3, float)

    rx, ry, rz = rot
    R = _rot_z(rz) @ _rot_y(ry) @ _rot_x(rx)
    inv_sv = np.where(np.abs(sv) > 1e-9, 1.0 / sv, 1.0)
    out = []
    for idx, src in zip(shape_indices, loaded):
        V = src['V'].copy()
        N = src['N'].copy()
        UV = src['UV'].copy()
        C = src['C'].copy()
        T = src['T'].copy()
        if center_xy:
            V[:, 0] -= 0.5 * (mn[0] + mx[0])
            V[:, 1] -= 0.5 * (mn[1] + mx[1])
        if ground_z:
            V[:, 2] -= mn[2]
        V *= sv
        N *= inv_sv
        if sv[0] * sv[1] * sv[2] < 0:
            T = T[:, [0, 2, 1]]
        V = (R @ V.T).T
        N = (R @ N.T).T
        N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        V += np.array(pos, float)
        C[:, 0] = np.clip(C[:, 0] * tint[0], 0.0, 1.0)
        C[:, 1] = np.clip(C[:, 1] * tint[1], 0.0, 1.0)
        C[:, 2] = np.clip(C[:, 2] * tint[2], 0.0, 1.0)
        C[:, 3] = 1.0
        out.append((f"{label}_{idx}", src, (V, N, UV, C, T), emissive, emissive_mult, gloss, spec_str))
    return out


def merge_parts(prefix, parts):
    """Merge kitbash parts by identical material/shader into clean VanillaMesh objects."""
    groups = {}
    order = []
    for label, src, geom, em, em_mult, gloss, spec_str in parts:
        tex_key = tuple(t.lower() for t in src['tex'][:9])
        em_key = tuple(round(x, 3) for x in em) if em is not None else None
        key = (tex_key, src['spec'], src['alpha'], src['double'], em_key, round(em_mult, 2), round(gloss, 1), round(spec_str, 2))
        if key not in groups:
            nm = f"{prefix}_{len(order)}_{label}"
            m = VanillaMesh(nm, src['tex'], spec=src['spec'], alpha=src['alpha'], double=src['double'],
                            emissive=em, emissive_mult=em_mult, gloss=gloss, spec_str=spec_str)
            groups[key] = m
            order.append(m)
        groups[key].add(*geom)
    return order


def _node(name_idx, children, hidden):
    return (F._avobj(name_idx, 0x0008000E | (1 if hidden else 0))
            + struct.pack('<I', len(children))
            + b''.join(struct.pack('<i', c) for c in children)
            + struct.pack('<I', 0))


def write_layered_nif(path, root_name, base, tier_groups, crown_groups, boxes,
                      shown_tiers=(), crown_shown=-1):
    """Write BSFadeNode with always-visible base + named NiNode tier & crown branches."""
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


# ==============================================================================
# 1. RUNIC WARD TOTEM — Nordic Arcane & Alchemical Monolith (5 Progressive Tiers)
# ==============================================================================
def build_runic_ward_parts():
    CYAN_GLOW = (0.25, 0.85, 1.0)
    BLUE_TINT = (0.78, 0.94, 1.0)
    STONE_TINT = (0.92, 0.94, 0.98)

    # --- BASE (Z = 0..42): Eye of Magnus dais + Sovngarde plinth + 4 Standing-Stone runestones ---
    base_parts = []
    base_parts += place_multi('clutter/eyeofmagnus/eyeofmagnusdias01.nif', [0, 1],
                              target_size=(112, 112, 18), pos=(0, 0, 0), tint=STONE_TINT,
                              gloss=24, spec_str=0.35, label='RW_Dais')
    base_parts.append(place('architecture/sovengarde/sovngardeplinth01.nif', 0,
                            target_size=(54, 54, 34), pos=(0, 0, 10), tint=STONE_TINT,
                            gloss=26, spec_str=0.38, label='RW_Plinth'))
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        r = 44.0
        base_parts.append(place('clutter/powershrines/powershrine01/powshrine01.nif', 1,
                                target_size=(20, 15, 34), rot=(0, 0, deg + 90),
                                pos=(r * math.cos(a), r * math.sin(a), 4), tint=STONE_TINT,
                                gloss=22, spec_str=0.32, label='RW_RuneStone'))
    base = merge_parts('RW_Base', base_parts)

    # --- TIER 1 (Awakened Stone, Z = 38..96): Carved Nordic Puzzle Pillar + 4 Soul Gem Holders & Grand Soul Gems ---
    t1_parts = []
    t1_parts.append(place('clutter/ruins/pillar/ruinspuzzlepillar01.nif', 0,
                          target_size=(46, 46, 58), pos=(0, 0, 38), tint=STONE_TINT,
                          gloss=26, spec_str=0.40, label='RW_T1_Pillar'))
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        r = 24.0
        t1_parts.append(place('clutter/soulgem/soulgemholder01.nif', 0,
                              target_size=(11, 11, 13), rot=(0, 0, deg),
                              pos=(r * math.cos(a), r * math.sin(a), 42),
                              gloss=48, spec_str=0.70, label='RW_T1_Holder'))
        t1_parts.append(place('clutter/soulgem/soulgemgrand01.nif', 0,
                              target_size=(7.5, 8.5, 13.5), rot=(0, 0, deg),
                              pos=(r * math.cos(a), r * math.sin(a), 50),
                              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=1.8,
                              gloss=70, spec_str=0.95, label='RW_T1_SoulGem'))
    t1 = merge_parts('RW_T1', t1_parts)

    # --- TIER 2 (Herbalist's Circle, Z = 90..138): Dwemer bronze collar + Symmetrical Carved Nordic Drum + Alchemical Mortars & Gem Bowls ---
    t2_parts = []
    t2_parts += place_multi('dungeons/dwemer/clutter/dweclutterbowlshape01.nif', [0, 1],
                            target_size=(58, 58, 16), pos=(0, 0, 90),
                            gloss=46, spec_str=0.68, label='RW_T2_Collar')
    # Symmetrical carved Sovngarde plinth drum + High Hrothgar column trim (clean flat top at Z=138!)
    t2_parts.append(place('architecture/sovengarde/sovngardeplinth01.nif', 0,
                          target_size=(38, 38, 42), rot=(0, 0, 45), pos=(0, 0, 96), tint=STONE_TINT,
                          gloss=26, spec_str=0.38, label='RW_T2_Drum'))
    t2_parts += place_multi('architecture/highhrothgar/hhcolumn01.nif', [0, 1],
                            target_size=(30, 30, 40), pos=(0, 0, 98), tint=STONE_TINT,
                            gloss=24, spec_str=0.36, label='RW_T2_Trim')
    # Carved stone alchemical mortar on front & back of the flared bronze collar
    for deg in (0, 180):
        a = math.radians(deg)
        t2_parts.append(place('clutter/quest/giantmortar.nif', 0,
                              target_size=(15, 15, 10), rot=(0, 0, deg),
                              pos=(23.0 * math.cos(a), 23.0 * math.sin(a), 98),
                              gloss=28, spec_str=0.40, label='RW_T2_Mortar'))
    # Full soul-gem offering bowls on left & right of collar
    for deg in (90, 270):
        a = math.radians(deg)
        t2_parts.append(place('dlc01/clutter/dlc01soulgembowlfull.nif', 0,
                              target_size=(15, 15, 9), rot=(0, 0, deg),
                              pos=(23.0 * math.cos(a), 23.0 * math.sin(a), 98),
                              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=1.3,
                              gloss=55, spec_str=0.75, label='RW_T2_GemBowl'))
    t2 = merge_parts('RW_T2', t2_parts)

    # --- TIER 3 (Arcane Conduit, Z = 134..184): Whiterun bronze brazier collar + Meridia Crystal Pedestal + 4 Ruins Lamps & Azura Shards ---
    t3_parts = []
    t3_parts.append(place('architecture/whiterun/wrclutter/wrbrazierbowl01.nif', 0,
                          target_size=(46, 46, 17), pos=(0, 0, 134),
                          gloss=50, spec_str=0.72, label='RW_T3_Brazier'))
    t3_parts.append(place('clutter/dawnbreakerpedestal/crystalpedestal.nif', 3,
                          target_size=(36, 34, 44), pos=(0, 0, 142), tint=STONE_TINT,
                          gloss=34, spec_str=0.52, label='RW_T3_Pedestal'))
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        r = 18.5
        t3_parts += place_multi('clutter/ruins/ruinsfloorcandlelampsmon.nif', [1, 2],
                                target_size=(11, 11, 12), rot=(0, 0, deg),
                                pos=(r * math.cos(a), r * math.sin(a), 144),
                                gloss=44, spec_str=0.65, label='RW_T3_Sconce')
        t3_parts.append(place('dungeons/azurasstar/azuralargecrystal01.nif', 2,
                              target_size=(6.5, 6.5, 21), rot=(10, 0, deg - 90),
                              pos=((r + 1.0) * math.cos(a), (r + 1.0) * math.sin(a), 152),
                              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.2,
                              gloss=80, spec_str=0.95, label='RW_T3_Shard'))
    t3 = merge_parts('RW_T3', t3_parts)

    # --- TIER 4 (Sanctum of Sigils, Z = 178..222): Sovngarde brazier collar + Carved Nordic Sigil Pillar + Flanking Elder Scrolls ---
    t4_parts = []
    t4_parts.append(place('architecture/sovengarde/sovbrazier01.nif', 0,
                          target_size=(40, 40, 16), pos=(0, 0, 178),
                          gloss=48, spec_str=0.70, label='RW_T4_Collar'))
    t4_parts.append(place('clutter/ruins/pillar/ruinspuzzlepillar01.nif', 0,
                          target_size=(34, 34, 38), rot=(0, 0, 45), pos=(0, 0, 184), tint=STONE_TINT,
                          gloss=28, spec_str=0.42, label='RW_T4_SigilPillar'))
    # Twin vertical Elder Scrolls flanking left & right
    for sx in (-1, 1):
        t4_parts.append(place('clutter/elderscroll/1stpersonelderscrollfurled.nif', 0,
                              target_size=(40, 6.5, 6.5), rot=(0, 90, 0),
                              pos=(sx * 18.5, 0.0, 184.0),
                              gloss=58, spec_str=0.82, label='RW_T4_Scroll'))
    # Front & back angled arcane ward crystal fins
    for sy, rx in ((-1, -18), (1, 18)):
        t4_parts.append(place('dungeons/azurasstar/azuralargecrystal01.nif', 2,
                              target_size=(6, 6, 19), rot=(rx, 0, 0),
                              pos=(0.0, sy * 17.5, 190.0),
                              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.2,
                              gloss=80, spec_str=0.95, label='RW_T4_Fin'))
    t4 = merge_parts('RW_T4', t4_parts)

    # --- TIER 5 (Archmage's Wardstone, Z = 216..272): Meridia Crystal Holder + Tall Azura Spire + Blackreach Cluster + 4 Orbiting Soul Gems ---
    t5_parts = []
    t5_parts.append(place('clutter/dawnbreakerpedestal/crystalholder.nif', 0,
                          target_size=(26, 26, 24), pos=(0, 0, 214),
                          gloss=52, spec_str=0.78, label='RW_T5_Cradle'))
    t5_parts.append(place('dungeons/azurasstar/azuraepiccrystal02.nif', 2,
                          target_size=(15, 15, 48), pos=(0, 0, 224),
                          tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.6,
                          gloss=85, spec_str=1.0, label='RW_T5_MainCrystal'))
    t5_parts.append(place('clutter/blackreach/blackreachcrystalm01.nif', 1,
                          target_size=(26, 20, 18), pos=(0, 0, 220),
                          tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.2,
                          gloss=80, spec_str=0.95, label='RW_T5_Cluster'))
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        r = 17.5
        t5_parts.append(place('clutter/soulgem/soulgemgrand01.nif', 0,
                              target_size=(7.5, 8.5, 15), rot=(24, 0, deg - 90),
                              pos=(r * math.cos(a), r * math.sin(a), 236),
                              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.4,
                              gloss=80, spec_str=0.95, label='RW_T5_OrbGem'))
    t5 = merge_parts('RW_T5', t5_parts)

    # --- CROWNS (HW_Crown_0..HW_Crown_5) ---
    c0 = merge_parts('RW_C0', [
        place('clutter/soulgem/soulgemholder01.nif', 0, target_size=(18, 18, 14), pos=(0, 0, 42), gloss=48, spec_str=0.72),
        place('clutter/soulgem/soulgemgrand01.nif', 0, target_size=(11, 12, 18), pos=(0, 0, 50),
              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=1.8, gloss=75, spec_str=0.95),
    ])
    c1 = merge_parts('RW_C1', [
        place('clutter/dawnbreakerpedestal/crystalholder.nif', 0, target_size=(20, 20, 18), pos=(0, 0, 94), gloss=50, spec_str=0.75),
        place('clutter/dawnbreakerpedestal/crystalpedestal.nif', 2, target_size=(11, 11, 16), pos=(0, 0, 102),
              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.0, gloss=80, spec_str=0.95),
    ])
    c2 = merge_parts('RW_C2', [
        place('dlc01/clutter/dlc01soulgembowlfull.nif', 0, target_size=(24, 24, 13), pos=(0, 0, 136),
              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=1.5, gloss=55, spec_str=0.75),
    ])
    c3 = merge_parts('RW_C3', [
        place('clutter/dawnbreakerpedestal/crystalholder.nif', 0, target_size=(18, 18, 16), pos=(0, 0, 182), gloss=50, spec_str=0.75),
        place('dungeons/azurasstar/azuralargecrystal01.nif', 2, target_size=(9, 9, 18), pos=(0, 0, 190),
              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.2, gloss=80, spec_str=0.95),
    ])
    c4 = merge_parts('RW_C4', [
        place('architecture/whiterun/wrclutter/wrbrazierbowl01.nif', 0, target_size=(24, 24, 12), pos=(0, 0, 218), gloss=50, spec_str=0.72),
        place('clutter/soulgem/soulgemgrand01.nif', 0, target_size=(10, 11, 16), pos=(0, 0, 224),
              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.2, gloss=80, spec_str=0.95),
    ])
    c5 = merge_parts('RW_C5', [
        place('dungeons/azurasstar/azuralargecrystal01.nif', 2, target_size=(7.5, 7.5, 16), pos=(0, 0, 266),
              tint=BLUE_TINT, emissive=CYAN_GLOW, emissive_mult=2.8, gloss=85, spec_str=1.0),
    ])

    tiers = [
        ('HW_RW_Tier_1', t1),
        ('HW_RW_Tier_2', t2),
        ('HW_RW_Tier_3', t3),
        ('HW_RW_Tier_4', t4),
        ('HW_RW_Tier_5', t5),
    ]
    crowns = [c0, c1, c2, c3, c4, c5]
    boxes = [
        HB.Box((0.0, 0.0, 16.0), (48.0, 48.0, 16.0), mat=HB.M_STONE),
        HB.Box((0.0, 0.0, 124.0), (22.0, 22.0, 108.0), mat=HB.M_STONE),
    ]
    return base, tiers, crowns, boxes


# ==============================================================================
# 2. WAYFARER TOTEM — Skyrim Roadwarden Milestone & Lantern Post (5 Progressive Tiers)
# ==============================================================================
def build_wayfarer_parts():
    AMBER_GLOW = (1.0, 0.72, 0.22)
    AMBER_TINT = (1.0, 0.84, 0.42)
    WOOD_TINT = (0.95, 0.90, 0.84)

    # --- BASE (Z = 0..48): Skyrim Fieldstone Boulder Cairn + Nordic Carved Stone Hitching/Milestone Plinth ---
    base_parts = []
    base_parts += place_multi('landscape/rocks/rockpiles02.nif', [0, 1],
                              target_size=(106, 106, 26), pos=(0, 0, 0),
                              gloss=18, spec_str=0.22, label='WF_RocksA')
    base_parts += place_multi('landscape/rocks/rockpiles01.nif', [0, 1],
                              target_size=(94, 94, 22), rot=(0, 0, 62), pos=(0, 0, 0),
                              gloss=18, spec_str=0.22, label='WF_RocksB')
    base_parts += place_multi('dungeons/nordic/clutter/norhitchpost01.nif', [0, 1],
                              target_size=(38, 38, 48), pos=(0, 0, 6),
                              gloss=26, spec_str=0.38, label='WF_StoneBase')
    base = merge_parts('WF_Base', base_parts)

    # --- TIER 1 (Milestone Lit, Z = 42..102): Sturdy Farmhouse Timber Post + Stockade Braces + Flush Forged Iron Collars ---
    t1_parts = []
    t1_parts.append(place('architecture/farmhouse/interior/basement/farmbcolumn01.nif', 0,
                          target_size=(22, 22, 60), pos=(0, 0, 42), tint=WOOD_TINT,
                          gloss=22, spec_str=0.28, label='WF_T1_Post'))
    # 4 angled timber braces seating post into the stone plinth & cairn
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        t1_parts += place_multi('clutter/stockade/stockadepike01.nif', [0, 1],
                                target_size=(8, 8, 34), rot=(20, 0, deg - 90),
                                pos=(15.5 * math.cos(a), 15.5 * math.sin(a), 24), tint=WOOD_TINT,
                                gloss=22, spec_str=0.28, label='WF_T1_Brace')
    # Flush forged iron Nordic ring collars hugging the timber post
    t1_parts.append(place('dungeons/nordic/clutter/norhitchpost01.nif', 1,
                          target_size=(26, 26, 10), pos=(0, 0, 50),
                          gloss=52, spec_str=0.78, label='WF_T1_IronLow'))
    t1_parts.append(place('dungeons/nordic/clutter/norhitchpost01.nif', 1,
                          target_size=(25, 25, 10), rot=(0, 0, 45), pos=(0, 0, 88),
                          gloss=52, spec_str=0.78, label='WF_T1_IronHigh'))
    t1 = merge_parts('WF_T1', t1_parts)

    # --- TIER 2 (Tinker's Bench, Z = 98..146): Mid Timber Post + Road Signpost Arm + Connected Knee Brace + Strapped Satchel + Sconce ---
    t2_parts = []
    t2_parts.append(place('architecture/farmhouse/interior/basement/farmbcolumn01.nif', 0,
                          target_size=(20, 20, 48), pos=(0, 0, 98), tint=WOOD_TINT,
                          gloss=22, spec_str=0.28, label='WF_T2_Post'))
    # Cantilevered Winterhold iron-and-wood signpost crossarm extending to +X
    t2_parts.append(place('architecture/winterhold/winterholdbannerpost01.nif', 0,
                          target_size=(58, 12, 8), pos=(24, 0, 126),
                          gloss=36, spec_str=0.52, label='WF_T2_SignArm'))
    # Diagonal timber knee-brace connecting post (x=6, z=104) cleanly into underside of arm (x=28, z=128)
    t2_parts += place_multi('clutter/stockade/stockadefreewallbeam01.nif', [0, 1],
                            target_size=(5.8, 5.8, 37), rot=(0, 46, 0),
                            pos=(4.5, 0.0, 104.0), tint=WOOD_TINT,
                            gloss=22, spec_str=0.28, label='WF_T2_KneeBrace')
    # Traveler's leather satchel strapped snugly against the front-left face of the timber post
    t2_parts += place_multi('clutter/containers/satchel.nif', [0, 1],
                            target_size=(17, 17, 8.5), rot=(85, 0, -35),
                            pos=(-9.8, -6.5, 104),
                            gloss=30, spec_str=0.40, label='WF_T2_Satchel')
    # Iron torch sconce bracket flush on the -X face
    t2_parts.append(place('clutter/common/removabletorchsconce01.nif', 0,
                          target_size=(7, 12, 22), rot=(0, 0, 90),
                          pos=(-12.0, 0, 110),
                          gloss=52, spec_str=0.78, label='WF_T2_Sconce'))
    t2 = merge_parts('WF_T2', t2_parts)

    # --- TIER 3 (Bounty & Road, Z = 142..188): Upper Post + Crossed Signpost Arm + Hanging Warm Amber Road Lantern ---
    t3_parts = []
    t3_parts.append(place('dungeons/nordic/clutter/norhitchpost01.nif', 1,
                          target_size=(25, 25, 10), pos=(0, 0, 142),
                          gloss=50, spec_str=0.74, label='WF_T3_IronCollar'))
    t3_parts.append(place('architecture/farmhouse/interior/basement/farmbcolumn01.nif', 0,
                          target_size=(18, 18, 46), pos=(0, 0, 142), tint=WOOD_TINT,
                          gloss=22, spec_str=0.28, label='WF_T3_Post'))
    t3_parts.append(place('architecture/winterhold/winterholdbannerpost01.nif', 0,
                          target_size=(56, 11, 8), rot=(0, 0, -90), pos=(0, -24, 168),
                          gloss=36, spec_str=0.52, label='WF_T3_CrossArm'))
    # Hanging road lantern (Nordic iron lamp + hood + warm amber candle core!) suspended below -Y arm tip
    t3_parts += place_multi('clutter/ruins/ruinsfloorcandlelampsmon.nif', [1, 2],
                            target_size=(16, 16, 18), pos=(0, -44, 146),
                            gloss=48, spec_str=0.72, label='WF_T3_LanternBody')
    t3_parts.append(place('architecture/whiterun/wrclutter/wrbrazierbowl01.nif', 0,
                          target_size=(18, 18, 10), rot=(180, 0, 0), pos=(0, -44, 170),
                          gloss=50, spec_str=0.75, label='WF_T3_LanternHood'))
    t3_parts.append(place('clutter/imperial/impcandle01.nif', 0,
                          target_size=(9.5, 9.5, 14), pos=(0, -44, 151),
                          tint=AMBER_TINT, emissive=AMBER_GLOW, emissive_mult=2.8,
                          gloss=75, spec_str=0.95, label='WF_T3_LanternGlow'))
    t3 = merge_parts('WF_T3', t3_parts)

    # --- TIER 4 (Waystone Network, Z = 182..226): Sky Haven Carved Hold-Waystone Pillar + Snug Twin Side Lantern Sconces ---
    t4_parts = []
    t4_parts += place_multi('architecture/skyhaventemple/clutter/skyhaventorchpillar01.nif', [0, 1, 2, 3],
                            target_size=(34, 34, 46), pos=(0, 0, 182),
                            gloss=28, spec_str=0.40, label='WF_T4_Waystone')
    for sx, rz in ((-1, 90), (1, -90)):
        t4_parts.append(place('clutter/common/removabletorchsconce01.nif', 0,
                              target_size=(7, 13, 22), rot=(0, 0, rz),
                              pos=(sx * 18.5, 0, 192),
                              gloss=52, spec_str=0.78, label='WF_T4_SideBracket'))
        t4_parts += place_multi('clutter/ruins/ruinsfloorcandlelampsmon.nif', [1, 2],
                                target_size=(11, 11, 12), pos=(sx * 21.5, 0, 204),
                                gloss=48, spec_str=0.72, label='WF_T4_SideLamp')
        t4_parts.append(place('clutter/imperial/impcandle01.nif', 0,
                              target_size=(6.5, 6.5, 10), pos=(sx * 21.5, 0, 211),
                              tint=AMBER_TINT, emissive=AMBER_GLOW, emissive_mult=2.5,
                              gloss=75, spec_str=0.95, label='WF_T4_SideGlow'))
    t4 = merge_parts('WF_T4', t4_parts)

    # --- TIER 5 (Master Wayfarer, Z = 222..266): Grand Whiterun Beacon Brazier + Warm Beacon + Nordic Metal Dragon Crest ---
    t5_parts = []
    t5_parts.append(place('architecture/whiterun/wrclutter/wrbrazier01.nif', 0,
                          target_size=(28, 28, 24), pos=(0, 0, 220),
                          gloss=52, spec_str=0.76, label='WF_T5_BeaconBrazier'))
    t5_parts.append(place('dungeons/nordic/ruinsdragonstatuemetal01.nif', 0,
                          target_size=(28, 28, 32), rot=(0, 0, 145), pos=(0, 0, 232),
                          gloss=58, spec_str=0.84, label='WF_T5_DragonCrest'))
    t5_parts.append(place('clutter/imperial/impcandle01.nif', 0,
                          target_size=(11, 11, 15), pos=(0, 0, 236),
                          tint=AMBER_TINT, emissive=AMBER_GLOW, emissive_mult=3.0,
                          gloss=80, spec_str=0.98, label='WF_T5_BeaconCore'))
    t5 = merge_parts('WF_T5', t5_parts)

    # --- CROWNS (HW_Crown_0..HW_Crown_5) ---
    c0 = merge_parts('WF_C0', place_multi('clutter/ruins/ruinsfloorcandlelampsmon.nif', [1, 2],
                                          target_size=(18, 18, 16), pos=(0, 0, 50), gloss=46, spec_str=0.70))
    c1 = merge_parts('WF_C1', [
        place('architecture/whiterun/wrclutter/wrbrazierbowl01.nif', 0, target_size=(24, 24, 13), pos=(0, 0, 98), gloss=50, spec_str=0.74),
    ])
    c2 = merge_parts('WF_C2', place_multi('clutter/ruins/ruinsfloorcandlelampsmon.nif', [1, 2],
                                          target_size=(18, 18, 16), pos=(0, 0, 144), gloss=48, spec_str=0.72) + [
        place('clutter/imperial/impcandle01.nif', 0, target_size=(7.5, 7.5, 11), pos=(0, 0, 153),
              tint=AMBER_TINT, emissive=AMBER_GLOW, emissive_mult=2.2, gloss=75, spec_str=0.95),
    ])
    c3 = merge_parts('WF_C3', [
        place('architecture/sovengarde/sovbrazier01.nif', 0, target_size=(24, 24, 16), pos=(0, 0, 184), gloss=48, spec_str=0.72),
    ])
    c4 = merge_parts('WF_C4', [
        place('architecture/whiterun/wrclutter/wrbrazierbowl01.nif', 0, target_size=(28, 28, 14), pos=(0, 0, 224), gloss=50, spec_str=0.74),
        place('clutter/imperial/impcandle01.nif', 0, target_size=(9, 9, 13), pos=(0, 0, 232),
              tint=AMBER_TINT, emissive=AMBER_GLOW, emissive_mult=2.5, gloss=75, spec_str=0.95),
    ])
    c5 = merge_parts('WF_C5', [
        place('clutter/imperial/impcandle01.nif', 0, target_size=(14, 14, 12), pos=(0, 0, 232),
              tint=AMBER_TINT, emissive=AMBER_GLOW, emissive_mult=3.2, gloss=85, spec_str=1.0),
    ])

    tiers = [
        ('HW_WF_Tier_1', t1),
        ('HW_WF_Tier_2', t2),
        ('HW_WF_Tier_3', t3),
        ('HW_WF_Tier_4', t4),
        ('HW_WF_Tier_5', t5),
    ]
    crowns = [c0, c1, c2, c3, c4, c5]
    boxes = [
        HB.Box((0.0, 0.0, 18.0), (46.0, 46.0, 18.0), mat=HB.M_STONE),
        HB.Box((0.0, 0.0, 132.0), (16.0, 16.0, 114.0), mat=HB.M_WOOD),
    ]
    return base, tiers, crowns, boxes


def _uncull_hunters_totem_l5(src_nif, dst_nif):
    """Create a temporary Level-5 copy of HuntersTotem.nif by clearing APP_CULLED on the 5 quest slots + HW_Crown_5."""
    data = bytearray(open(src_nif, 'rb').read())
    nl = data.index(b'\n')
    off = nl + 1
    ver, end, uver, nblk = struct.unpack_from('<IBII', data, off); off += 13
    off += 4  # uver2
    for _ in range(3):
        off += 1 + data[off]
    ntypes = struct.unpack_from('<H', data, off)[0]; off += 2
    types = []
    for _ in range(ntypes):
        ln = struct.unpack_from('<I', data, off)[0]; off += 4
        types.append(data[off:off + ln].decode('latin1')); off += ln
    tidx = struct.unpack_from(f'<{nblk}H', data, off); off += nblk * 2
    bsz = struct.unpack_from(f'<{nblk}I', data, off); off += nblk * 4
    nstr, _maxl = struct.unpack_from('<II', data, off); off += 8
    strs = []
    for _ in range(nstr):
        ln = struct.unpack_from('<I', data, off)[0]; off += 4
        strs.append(data[off:off + ln].decode('latin1')); off += ln
    ngrp = struct.unpack_from('<I', data, off)[0]; off += 4
    off += ngrp * 4

    show_names = {
        'HW_Slot_Orphans', 'HW_Slot_Beast', 'HW_Slot_WhiteStag',
        'HW_Slot_SabreCat', 'HW_Slot_Apprentice', 'HW_Crown_5',
    }
    hide_names = {f'HW_Crown_{k}' for k in range(5)} | {'HW_Slot_WhiteStagSpared'}

    pos = off
    for bi in range(nblk):
        t = types[tidx[bi]]
        sz = bsz[bi]
        if t == 'NiNode':
            sidx = struct.unpack_from('<i', data, pos)[0]
            nm = strs[sidx] if 0 <= sidx < len(strs) else ''
            # NiAVObject: name(4), numExtra(4), extra(4*n), controller(4), flags(4)
            nex = struct.unpack_from('<I', data, pos + 4)[0]
            fl_off = pos + 8 + 4 * nex + 4
            fl = struct.unpack_from('<I', data, fl_off)[0]
            if nm in show_names:
                struct.pack_into('<I', data, fl_off, fl & ~1)
            elif nm in hide_names:
                struct.pack_into('<I', data, fl_off, fl | 1)
        pos += sz

    with open(dst_nif, 'wb') as f:
        f.write(data)


def _ensure_totem_pngs(png_root):
    """Decode Hearthward's Totem DDS textures to PNGs so render_hd.py renders HuntersTotem in full HD."""
    from PIL import Image
    src_dir = os.path.join(REPO, 'assets', 'textures', 'Renzo', 'Hearthward', 'Totem')
    dst_dir = os.path.join(png_root, 'textures', 'renzo', 'hearthward', 'totem')
    os.makedirs(dst_dir, exist_ok=True)
    for fn in os.listdir(src_dir):
        if fn.lower().endswith('.dds'):
            out_png = os.path.join(dst_dir, fn[:-4].lower() + '.png')
            if not os.path.exists(out_png):
                Image.open(os.path.join(src_dir, fn)).convert('RGBA').save(out_png)


def build_all(render_previews=True):
    mesh_dir = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward')
    rw_path = os.path.join(mesh_dir, 'RunicWardTotem.nif')
    wf_path = os.path.join(mesh_dir, 'WayfarerTotem.nif')

    rw_base, rw_tiers, rw_crowns, rw_boxes = build_runic_ward_parts()
    write_layered_nif(rw_path, 'RunicWardTotem', rw_base, rw_tiers, rw_crowns, rw_boxes,
                      shown_tiers=(), crown_shown=-1)
    rw_tris = sum(len(m.T) for m in rw_base + [m for _, ms in rw_tiers for m in ms] + [m for c in rw_crowns for m in c])
    print(f"Wrote {rw_path} ({os.path.getsize(rw_path):,} bytes, {rw_tris:,} tris)")

    wf_base, wf_tiers, wf_crowns, wf_boxes = build_wayfarer_parts()
    write_layered_nif(wf_path, 'WayfarerTotem', wf_base, wf_tiers, wf_crowns, wf_boxes,
                      shown_tiers=(), crown_shown=-1)
    wf_tris = sum(len(m.T) for m in wf_base + [m for _, ms in wf_tiers for m in ms] + [m for c in wf_crowns for m in c])
    print(f"Wrote {wf_path} ({os.path.getsize(wf_path):,} bytes, {wf_tris:,} tris)")

    if render_previews:
        render_all(rw_base, rw_tiers, rw_crowns, rw_boxes, wf_base, wf_tiers, wf_crowns, wf_boxes)


def render_all(rw_base, rw_tiers, rw_crowns, rw_boxes, wf_base, wf_tiers, wf_crowns, wf_boxes):
    import render_hd as RD
    from PIL import Image, ImageDraw, ImageFont

    out_dir = '/workspace/hearthward-gpl/renders'
    os.makedirs(out_dir, exist_ok=True)
    tmp_dir = '/tmp/hw-totem-hd-stages'
    os.makedirs(tmp_dir, exist_ok=True)
    png_root = '/tmp/hw-totem-pngroot'
    _ensure_totem_pngs(png_root)
    if png_root not in RD.ROOTS:
        RD.ROOTS.insert(0, png_root)

    try:
        font_title = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 30)
        font_sub = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 20)
        font_sm = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 16)
    except Exception:
        font_title = font_sub = font_sm = ImageFont.load_default()

    # 1. Progression render (2 rows x 5 cols: Runic Ward L1..L5 top, Wayfarer L1..L5 bottom)
    cell_w, cell_h = 460, 620
    hdr_h = 68
    row_hdr = 44
    W = cell_w * 5
    H = hdr_h + 2 * (row_hdr + cell_h)
    prog = Image.new('RGB', (W, H), (18, 22, 30))
    d = ImageDraw.Draw(prog)
    d.text((28, 16), "Hearthward — High-Definition 5-Layer Totem Progression (Levels 1 to 5)",
           fill=(242, 232, 206), font=font_title)

    rw_names = ['L1: Awakened Stone', "L2: Herbalist's Circle", 'L3: Arcane Conduit', 'L4: Sanctum of Sigils', "L5: Archmage's Wardstone"]
    wf_names = ['L1: Milestone Lit', "L2: Tinker's Bench", 'L3: Bounty & Road', 'L4: Waystone Network', 'L5: Master Wayfarer']

    for row_idx, (title, root_nm, base, tiers, crowns, boxes, names, accent) in enumerate([
        ("Runic Ward Totem — Nordic Arcane & Alchemical Monolith", "RunicWardTotem",
         rw_base, rw_tiers, rw_crowns, rw_boxes, rw_names, (115, 222, 255)),
        ("Wayfarer Totem — Skyrim Roadwarden Milestone & Lantern Post", "WayfarerTotem",
         wf_base, wf_tiers, wf_crowns, wf_boxes, wf_names, (255, 198, 102)),
    ]):
        ry = hdr_h + row_idx * (row_hdr + cell_h)
        d.rectangle([0, ry, W, ry + row_hdr], fill=(26, 31, 42))
        d.text((24, ry + 10), title, fill=accent, font=font_sub)
        for lvl in range(1, 6):
            shown = tuple(nm for nm, _ in tiers[:lvl])
            sp = os.path.join(tmp_dir, f'{root_nm}_L{lvl}.nif')
            write_layered_nif(sp, root_nm, base, tiers, crowns, boxes,
                              shown_tiers=shown, crown_shown=lvl)
            parts = RD.load_parts(sp)
            # Generous fixed framing across all 5 levels so full base + spire show with zero cropping!
            im = RD.render(parts, (255, -360, 178), (0, 0, 134), size=(cell_w, cell_h), fov=38,
                           bg_top=(0.14, 0.18, 0.25), bg_bot=(0.24, 0.27, 0.33))
            cx = (lvl - 1) * cell_w
            prog.paste(im, (cx, ry + row_hdr))
            d.rectangle([cx, ry + row_hdr + cell_h - 38, cx + cell_w, ry + row_hdr + cell_h], fill=(16, 20, 28))
            d.text((cx + 14, ry + row_hdr + cell_h - 29), names[lvl - 1], fill=(238, 232, 218), font=font_sm)

    prog_path = os.path.join(out_dir, 'totem_hd_progression.png')
    prog.save(prog_path)
    print(f"Rendered {prog_path} ({prog.size})")

    # 2. Trio render at Level 5: Hunting Totem + Runic Ward Totem + Wayfarer Totem side-by-side
    ht_src = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward', 'HuntersTotem.nif')
    ht_l5 = os.path.join(tmp_dir, 'HuntersTotem_L5.nif')
    _uncull_hunters_totem_l5(ht_src, ht_l5)

    rw_l5 = os.path.join(tmp_dir, 'RunicWardTotem_L5.nif')
    wf_l5 = os.path.join(tmp_dir, 'WayfarerTotem_L5.nif')

    tw, th = 720, 960
    trio = Image.new('RGB', (tw * 3, th + 100), (16, 20, 28))
    dt = ImageDraw.Draw(trio)
    dt.text((34, 22), "Hearthward — All Three Camp Totems at Level 5 (HD Skyrim Assets)",
            fill=(245, 236, 212), font=font_title)

    specs = [
        ("Hunting Totem (Level 5)", "Carved Nordic Timber & Trophies", ht_l5, (375, -530, 240), (0, 0, 195), (240, 202, 138)),
        ("Runic Ward Totem (Level 5)", "Nordic Arcane & Alchemical Monolith", rw_l5, (255, -360, 178), (0, 0, 136), (115, 222, 255)),
        ("Wayfarer Totem (Level 5)", "Skyrim Roadwarden Milestone & Lantern", wf_l5, (255, -360, 178), (0, 0, 136), (255, 198, 102)),
    ]
    for idx, (name, sub, npth, eye, tgt, accent) in enumerate(specs):
        parts = RD.load_parts(npth)
        im = RD.render(parts, eye, tgt, size=(tw, th), fov=38,
                       bg_top=(0.14, 0.18, 0.25), bg_bot=(0.24, 0.27, 0.33))
        x0 = idx * tw
        trio.paste(im, (x0, 74))
        dt.rectangle([x0, th + 18, x0 + tw, th + 100], fill=(16, 20, 28))
        dt.text((x0 + 24, th + 28), name, fill=accent, font=font_sub)
        dt.text((x0 + 24, th + 58), sub, fill=(195, 200, 212), font=font_sm)

    trio_path = os.path.join(out_dir, 'hearthward_totems_hd_trio.png')
    trio.save(trio_path)
    print(f"Rendered {trio_path} ({trio.size})")


if __name__ == '__main__':
    build_all(render_previews=('--no-render' not in sys.argv))

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Custom magical Runic Stone Ward Totem mesh builder for Hearthward.
Outputs: assets/meshes/Renzo/Hearthward/RunicWardTotem.nif
  - Stepped carved Nordic stone plinth (minZ = 0.0, sits flush & level on camp pads)
  - Tapered chamfered standing runestone obelisk with real vanilla Nordic stone textures
  - Glowing emissive arcane runes, ward bands, floating rune halo, and levitating arcane crystal
  - Proven 250-byte bhkRigidBody + bhkBoxShape collision via tools/art/havok_boxes.py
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
    import lib_hd  # vectorized tangents if available
except Exception:
    pass


class WardMesh:
    """Mesh container compatible with foundation.write, with optional arcane emissive glow."""
    def __init__(self, name, tex, spec=True, alpha=False, double=False,
                 emissive=None, emissive_mult=1.0, gloss=28.0, spec_str=0.45):
        self.name = name
        self.tex = list(tex)
        self.spec = spec
        self.alpha = alpha
        self.double = double
        self.emissive = emissive  # (r, g, b) or None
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
        UV = np.array([[0.0, 0.0], [np.linalg.norm(e1) * uv_scale, 0.0], [0.5 * np.linalg.norm(e1) * uv_scale, np.linalg.norm(e2) * uv_scale]], float)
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


_orig_shader_bytes = F.shader_bytes
def _ward_shader_bytes(m, texset_ref):
    b = bytearray(_orig_shader_bytes(m, texset_ref))
    # BSLightingShaderProperty layout (verified from foundation.py SHADER_HEX):
    # offset 16: shaderFlags1 (uint32)
    # offset 20: shaderFlags2 (uint32)
    # offset 56..68: emissiveColor (3x float)
    # offset 68: emissiveMultiple (float)
    # offset 72: glossiness (float)
    # offset 88: specularStrength (float)
    struct.pack_into('<f', b, 72, float(getattr(m, 'gloss', 28.0)))
    struct.pack_into('<f', b, 88, float(getattr(m, 'spec_str', 0.45)))
    em = getattr(m, 'emissive', None)
    if em is not None:
        f1 = struct.unpack_from('<I', b, 16)[0]
        f1 |= 0x00400000  # SLSF1_Own_Emit
        struct.pack_into('<I', b, 16, f1)
        struct.pack_into('<3f', b, 56, float(em[0]), float(em[1]), float(em[2]))
        struct.pack_into('<f', b, 68, float(getattr(m, 'emissive_mult', 2.4)))
    return bytes(b)
F.shader_bytes = _ward_shader_bytes


def add_prism(mesh, r_bot, r_top, z0, z1, sides=8, rot_deg=22.5,
              color=(1.0, 1.0, 1.0, 1.0), uv_scale=0.015, cap_top=True, cap_bot=True):
    ang = [math.radians(rot_deg + 360.0 * i / sides) for i in range(sides)]
    bot = [[r_bot * math.cos(a), r_bot * math.sin(a), z0] for a in ang]
    top = [[r_top * math.cos(a), r_top * math.sin(a), z1] for a in ang]
    for i in range(sides):
        j = (i + 1) % sides
        mesh.add_quad(bot[i], bot[j], top[j], top[i], uv_scale=uv_scale, color=color)
    if cap_top:
        c = [0.0, 0.0, z1]
        for i in range(sides):
            j = (i + 1) % sides
            mesh.add_tri(c, top[i], top[j], uv_scale=uv_scale, color=color)
    if cap_bot:
        c = [0.0, 0.0, z0]
        for i in range(sides):
            j = (i + 1) % sides
            mesh.add_tri(c, bot[j], bot[i], uv_scale=uv_scale, color=color)


def add_box(mesh, cx, cy, cz, hx, hy, hz, rot_z=0.0, tilt_x=0.0, tilt_y=0.0,
            color=(1.0, 1.0, 1.0, 1.0), uv_scale=0.03):
    czr, szr = math.cos(math.radians(rot_z)), math.sin(math.radians(rot_z))
    cxr, sxr = math.cos(math.radians(tilt_x)), math.sin(math.radians(tilt_x))
    cyr, syr = math.cos(math.radians(tilt_y)), math.sin(math.radians(tilt_y))
    Rz = np.array([[czr, -szr, 0], [szr, czr, 0], [0, 0, 1]])
    Rx = np.array([[1, 0, 0], [0, cxr, -sxr], [0, sxr, cxr]])
    Ry = np.array([[cyr, 0, syr], [0, 1, 0], [-syr, 0, cyr]])
    R = Rz @ Ry @ Rx
    pts = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                v = R @ np.array([sx * hx, sy * hy, sz * hz]) + np.array([cx, cy, cz])
                pts.append(v)
    # indices: 0(-,-,-) 1(-,-,+) 2(-,+,-) 3(-,+,+) 4(+,-,-) 5(+,-,+) 6(+,+,-) 7(+,+,+)
    faces = [
        (4, 6, 7, 5),  # +X
        (2, 0, 1, 3),  # -X
        (6, 2, 3, 7),  # +Y
        (0, 4, 5, 1),  # -Y
        (1, 5, 7, 3),  # +Z
        (0, 2, 6, 4),  # -Z
    ]
    for a, b, c, d in faces:
        mesh.add_quad(pts[a], pts[b], pts[c], pts[d], uv_scale=uv_scale, color=color)


def add_ring(mesh, radius, tube_w, tube_h, cz, sides=16, tilt_x=14.0, tilt_y=-10.0,
             color=(1.0, 1.0, 1.0, 1.0), uv_scale=0.04):
    cxr, sxr = math.cos(math.radians(tilt_x)), math.sin(math.radians(tilt_x))
    cyr, syr = math.cos(math.radians(tilt_y)), math.sin(math.radians(tilt_y))
    R = np.array([[cyr, 0, syr], [0, 1, 0], [-syr, 0, cyr]]) @ np.array([[1, 0, 0], [0, cxr, -sxr], [0, sxr, cxr]])
    r_in = radius - tube_w * 0.5
    r_out = radius + tube_w * 0.5
    hz = tube_h * 0.5
    rings = []
    for i in range(sides):
        a = 2.0 * math.pi * i / sides
        ca, sa = math.cos(a), math.sin(a)
        # 4 profile corners: inner-bot, outer-bot, outer-top, inner-top
        prof = [
            R @ np.array([r_in * ca, r_in * sa, -hz]) + np.array([0, 0, cz]),
            R @ np.array([r_out * ca, r_out * sa, -hz]) + np.array([0, 0, cz]),
            R @ np.array([r_out * ca, r_out * sa, hz]) + np.array([0, 0, cz]),
            R @ np.array([r_in * ca, r_in * sa, hz]) + np.array([0, 0, cz]),
        ]
        rings.append(prof)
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


def build():
    # 1. Stepped Nordic stone plinth (base z = 0..34)
    plinth = WardMesh(
        'RunicWardPlinth',
        [r'textures\architecture\whiterun\WRstonebase02.dds',
         r'textures\architecture\whiterun\WRstonebase02_n.dds'],
        gloss=18.0, spec_str=0.25,
    )
    add_prism(plinth, 36.0, 34.0, 0.0, 14.0, sides=8, rot_deg=22.5, color=(0.82, 0.84, 0.88, 1.0))
    add_prism(plinth, 31.0, 27.0, 14.0, 26.0, sides=8, rot_deg=22.5, color=(0.86, 0.88, 0.92, 1.0))
    add_prism(plinth, 24.5, 22.5, 26.0, 34.0, sides=8, rot_deg=22.5, color=(0.90, 0.92, 0.96, 1.0))

    # 2. Carved Nordic runestone obelisk shaft + stepped crown (z = 34..166)
    obelisk = WardMesh(
        'RunicWardObelisk',
        [r'textures\dungeons\RidgedStone02a.dds',
         r'textures\dungeons\RidgedStoneWall02_n.dds'],
        gloss=22.0, spec_str=0.35,
    )
    # Main tapered 8-sided chamfered standing stone monolith
    add_prism(obelisk, 20.5, 16.5, 34.0, 118.0, sides=8, rot_deg=22.5, color=(0.76, 0.80, 0.86, 1.0))
    add_prism(obelisk, 16.5, 13.5, 118.0, 152.0, sides=8, rot_deg=22.5, color=(0.78, 0.82, 0.88, 1.0))
    # Flared stone collar & pointed obelisk cap
    add_prism(obelisk, 15.5, 17.5, 152.0, 160.0, sides=8, rot_deg=22.5, color=(0.82, 0.86, 0.92, 1.0))
    add_prism(obelisk, 17.5, 8.0, 160.0, 170.0, sides=8, rot_deg=22.5, color=(0.84, 0.88, 0.94, 1.0))
    # Four corner stone buttress fins gripping the lower monolith
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        add_box(obelisk, 21.0 * math.cos(a), 21.0 * math.sin(a), 54.0,
                4.0, 3.2, 22.0, rot_z=deg, color=(0.72, 0.76, 0.82, 1.0))

    # 3. Glowing Arcane Runes, Ward Bands, Orbiting Halo, & Levitating Crystal
    runes = WardMesh(
        'RunicWardArcaneGlow',
        [r'textures\Renzo\Hearthward\DomeHex.dds',
         r'textures\dungeons\RidgedStoneWall02_n.dds'],
        spec=True, double=False,
        emissive=(0.18, 0.82, 1.0), emissive_mult=2.8,
        gloss=48.0, spec_str=0.85,
    )
    cyan = (0.45, 0.95, 1.0, 1.0)
    bright = (0.72, 0.98, 1.0, 1.0)

    # Glowing ward collar rings around the monolith
    add_prism(runes, 21.2, 21.0, 35.0, 39.5, sides=8, rot_deg=22.5, color=cyan, cap_top=True, cap_bot=True)
    add_prism(runes, 17.3, 17.1, 116.0, 120.0, sides=8, rot_deg=22.5, color=cyan, cap_top=True, cap_bot=True)
    add_prism(runes, 18.0, 17.8, 155.0, 158.5, sides=8, rot_deg=22.5, color=bright, cap_top=True, cap_bot=True)

    # Glowing geometric arcane rune glyphs inlaid proud on all 4 cardinal faces
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        ca, sa = math.cos(a), math.sin(a)
        # Central vertical rune spine (tapers with monolith)
        for zc, r_face, hh in ((62.0, 18.2, 16.0), (96.0, 16.9, 14.0), (136.0, 14.7, 12.0)):
            add_box(runes, r_face * ca, r_face * sa, zc, 1.1, 1.3, hh, rot_z=deg, color=cyan)
        # Diagonal rune chevrons & cross-bars (Nordic-arcane sigil silhouette)
        for zc, r_face, tx in ((56.0, 18.5, 38.0), (70.0, 17.9, -38.0),
                               (92.0, 17.1, 42.0), (104.0, 16.6, -42.0),
                               (134.0, 14.9, 36.0), (144.0, 14.4, -36.0)):
            add_box(runes, r_face * ca, r_face * sa, zc, 1.0, 5.2, 1.2, rot_z=deg, tilt_x=tx, color=bright)
        # Small glowing rune diamonds flanking the central spine
        for zc, r_face in ((80.0, 17.5), (126.0, 15.3)):
            add_box(runes, r_face * ca, r_face * sa, zc, 1.2, 3.0, 3.0, rot_z=deg, tilt_x=45.0, color=bright)

    # Floating tilted arcane rune halo ring hovering around the crystal
    add_ring(runes, radius=21.5, tube_w=3.2, tube_h=2.8, cz=191.0, sides=16, tilt_x=18.0, tilt_y=-12.0, color=cyan)
    add_ring(runes, radius=16.0, tube_w=2.0, tube_h=2.0, cz=191.0, sides=12, tilt_x=-22.0, tilt_y=15.0, color=bright)

    # Levitating faceted arcane ward crystal at the crown (z = 175..215)
    add_crystal(runes, cz=195.0, radius=9.5, half_h=20.0, sides=6, color=bright)

    # Clean box collision (250-byte bhkRigidBody + bhkBoxShape, HB.M_STONE)
    boxes = [
        HB.Box((0.0, 0.0, 17.0), (34.0, 34.0, 17.0), mat=HB.M_STONE),   # stepped plinth
        HB.Box((0.0, 0.0, 102.0), (19.0, 19.0, 68.0), mat=HB.M_STONE),  # obelisk shaft
        HB.Box((0.0, 0.0, 192.0), (20.0, 20.0, 22.0), mat=HB.M_STONE),  # floating arcane crown
    ]

    out_path = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward', 'RunicWardTotem.nif')
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    F.write(out_path, 'RunicWardTotem', [plinth, obelisk, runes], boxes)

    all_v = np.vstack([m.V for m in (plinth, obelisk, runes)])
    mn, mx = all_v.min(0), all_v.max(0)
    print(f"Wrote {out_path} ({os.path.getsize(out_path):,} bytes)")
    print(f"Bounds: X=[{mn[0]:.1f}, {mx[0]:.1f}] Y=[{mn[1]:.1f}, {mx[1]:.1f}] Z=[{mn[2]:.1f}, {mx[2]:.1f}]")
    print(f"Meshes: plinth={len(plinth.T)} tris, obelisk={len(obelisk.T)} tris, runes={len(runes.T)} tris")


if __name__ == '__main__':
    build()

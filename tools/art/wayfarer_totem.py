# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""Custom carved Nordic Lantern Waystone (Wayfarer Totem) mesh builder for Hearthward.
Outputs: assets/meshes/Renzo/Hearthward/WayfarerTotem.nif
  - Stepped Nordic milestone plinth (minZ = 0.0, sits flush & level on camp pads)
  - Carved tapered waystone pillar with directional milestone bands & stone cap finial
  - Forged dark-iron crossarm lantern bracket projecting from the upper waystone
  - Warm glowing amber hanging wayfarer lantern with iron cage bars & pitched cap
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
    import lib_hd
except Exception:
    pass


class WayfarerMesh:
    """Mesh container compatible with foundation.write, with optional warm lantern glow."""
    def __init__(self, name, tex, spec=True, alpha=False, double=False,
                 emissive=None, emissive_mult=1.0, gloss=24.0, spec_str=0.40):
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
        e1 = p1 - p0; e2 = p3 - p0
        n = np.cross(e1, e2); ln = np.linalg.norm(n)
        n = n / ln if ln > 1e-9 else np.array([0.0, 0.0, 1.0])
        V = np.array([p0, p1, p2, p3], float)
        N = np.tile(n, (4, 1))
        UV = np.array([[0.0, 0.0], [np.linalg.norm(e1)*uv_scale, 0.0],
                       [np.linalg.norm(e1)*uv_scale, np.linalg.norm(e2)*uv_scale],
                       [0.0, np.linalg.norm(e2)*uv_scale]], float)
        C = np.tile(np.asarray(color, float), (4, 1))
        T = np.array([[0, 1, 2], [0, 2, 3]], np.int64)
        self._append(V, N, UV, C, T)

    def add_tri(self, p0, p1, p2, uv_scale=0.025, color=(1.0, 1.0, 1.0, 1.0)):
        p0, p1, p2 = [np.asarray(p, float) for p in (p0, p1, p2)]
        e1 = p1 - p0; e2 = p2 - p0
        n = np.cross(e1, e2); ln = np.linalg.norm(n)
        n = n / ln if ln > 1e-9 else np.array([0.0, 0.0, 1.0])
        V = np.array([p0, p1, p2], float)
        N = np.tile(n, (3, 1))
        UV = np.array([[0.0, 0.0], [np.linalg.norm(e1)*uv_scale, 0.0],
                       [0.5*np.linalg.norm(e1)*uv_scale, np.linalg.norm(e2)*uv_scale]], float)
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
def _wayfarer_shader_bytes(m, texset_ref):
    b = bytearray(_orig_shader_bytes(m, texset_ref))
    struct.pack_into('<f', b, 72, float(getattr(m, 'gloss', 24.0)))
    struct.pack_into('<f', b, 88, float(getattr(m, 'spec_str', 0.40)))
    em = getattr(m, 'emissive', None)
    if em is not None:
        f1 = struct.unpack_from('<I', b, 16)[0]
        f1 |= 0x00400000  # SLSF1_Own_Emit
        struct.pack_into('<I', b, 16, f1)
        struct.pack_into('<3f', b, 56, float(em[0]), float(em[1]), float(em[2]))
        struct.pack_into('<f', b, 68, float(getattr(m, 'emissive_mult', 2.6)))
    return bytes(b)
F.shader_bytes = _wayfarer_shader_bytes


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
    for a, b, c, d in [(4,6,7,5), (2,0,1,3), (6,2,3,7), (0,4,5,1), (1,5,7,3), (0,2,6,4)]:
        mesh.add_quad(pts[a], pts[b], pts[c], pts[d], uv_scale=uv_scale, color=color)


def build():
    stone = WayfarerMesh(
        'WayfarerStone',
        [r'textures\architecture\whiterun\WRstonebase02.dds',
         r'textures\architecture\whiterun\WRstonebase02_n.dds'],
        gloss=18.0, spec_str=0.28,
    )
    add_prism(stone, 32.0, 30.0, 0.0, 14.0, sides=8, rot_deg=22.5, color=(0.86, 0.84, 0.80, 1.0))
    add_prism(stone, 25.0, 22.0, 14.0, 28.0, sides=8, rot_deg=22.5, color=(0.88, 0.86, 0.82, 1.0))
    add_prism(stone, 18.0, 14.5, 28.0, 148.0, sides=8, rot_deg=22.5, color=(0.82, 0.80, 0.76, 1.0))
    add_prism(stone, 16.5, 19.0, 148.0, 158.0, sides=8, rot_deg=22.5, color=(0.86, 0.84, 0.80, 1.0))
    add_prism(stone, 19.0, 12.0, 158.0, 174.0, sides=8, rot_deg=22.5, color=(0.88, 0.86, 0.82, 1.0))
    add_prism(stone, 12.0, 2.5, 174.0, 192.0, sides=8, rot_deg=22.5, color=(0.90, 0.88, 0.84, 1.0))
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(stone, 18.5 * math.cos(a), 18.5 * math.sin(a), 94.0, 4.5, 2.6, 5.0, rot_z=deg, color=(0.80, 0.78, 0.74, 1.0))

    iron = WayfarerMesh(
        'WayfarerIron',
        [r'textures\dungeons\RidgedStone02a.dds',
         r'textures\dungeons\RidgedStoneWall02_n.dds'],
        gloss=42.0, spec_str=0.65,
    )
    dark = (0.22, 0.23, 0.26, 1.0)
    add_prism(iron, 18.4, 18.2, 32.0, 36.0, sides=8, rot_deg=22.5, color=dark)
    add_prism(iron, 15.6, 15.5, 132.0, 137.0, sides=8, rot_deg=22.5, color=dark)
    add_box(iron, 0.0, 26.0, 134.5, 2.2, 16.0, 2.4, color=dark)
    add_box(iron, 0.0, 21.0, 123.5, 1.8, 12.0, 1.8, tilt_x=42.0, color=dark)
    ly = 39.0
    add_box(iron, 0.0, ly, 128.0, 1.2, 1.2, 5.5, color=dark)
    add_prism(iron, 9.5, 2.5, 118.0, 124.5, cx=0.0, cy=ly, sides=6, rot_deg=30.0, color=dark)
    add_prism(iron, 9.0, 9.0, 98.0, 100.5, cx=0.0, cy=ly, sides=6, rot_deg=30.0, color=dark)
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        add_box(iron, 7.6 * math.cos(a), ly + 7.6 * math.sin(a), 109.2, 0.9, 0.9, 9.2, color=dark)

    glow = WayfarerMesh(
        'WayfarerLanternGlow',
        [r'textures\Renzo\Hearthward\DomeHex.dds',
         r'textures\dungeons\RidgedStoneWall02_n.dds'],
        spec=True, double=False,
        emissive=(1.0, 0.68, 0.22), emissive_mult=2.8,
        gloss=50.0, spec_str=0.80,
    )
    amber = (1.0, 0.84, 0.45, 1.0)
    add_prism(glow, 6.8, 6.8, 100.5, 118.0, cx=0.0, cy=ly, sides=6, rot_deg=30.0, color=amber)
    for sy in (-1, 1):
        add_box(glow, 0.0, sy * 16.5, 68.0, 1.2, 0.9, 12.0, color=amber)
        add_box(glow, 0.0, sy * 16.5, 68.0, 7.5, 0.9, 1.2, color=amber)
        add_box(glow, 0.0, sy * 16.5, 68.0, 3.8, 1.0, 3.8, tilt_y=45.0, color=amber)

    boxes = [
        HB.Box((0.0, 0.0, 14.0), (30.0, 30.0, 14.0), mat=HB.M_STONE),
        HB.Box((0.0, 0.0, 106.0), (17.0, 17.0, 80.0), mat=HB.M_STONE),
        HB.Box((0.0, 34.0, 116.0), (11.0, 15.0, 20.0), mat=HB.M_STONE),
    ]

    out_path = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward', 'WayfarerTotem.nif')
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    F.write(out_path, 'WayfarerTotem', [stone, iron, glow], boxes)

    all_v = np.vstack([m.V for m in (stone, iron, glow)])
    mn, mx = all_v.min(0), all_v.max(0)
    print(f"Wrote {out_path} ({os.path.getsize(out_path):,} bytes)")
    print(f"Bounds: X=[{mn[0]:.1f}, {mx[0]:.1f}] Y=[{mn[1]:.1f}, {mx[1]:.1f}] Z=[{mn[2]:.1f}, {mx[2]:.1f}]")
    print(f"Meshes: stone={len(stone.T)} tris, iron={len(iron.T)} tris, glow={len(glow.T)} tris")


if __name__ == '__main__':
    build()

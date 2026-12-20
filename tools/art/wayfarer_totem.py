# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""5-Layer Progressive Wayfarer Totem mesh builder for Hearthward.
Outputs: assets/meshes/Renzo/Hearthward/WayfarerTotem.nif
Structure (matches HuntersTotem.nif SetAppCulled pattern):
  - Always-visible Base: Hewn stone milestone plinth + lower iron socket (z = 0..28)
  - HW_WF_Tier_1 (Milestone Lit): Lower carved timber/stone post + first iron bracket (z = 28..74)
  - HW_WF_Tier_2 (Tinker's Bench): Iron-banded mid-post + forged directional signpost arm (z = 74..114)
  - HW_WF_Tier_3 (Bounty & Road): Crossed second signpost arm + bounty ring + hanging warm lantern (z = 114..152)
  - HW_WF_Tier_4 (Waystone Network): Carved hold-waystone upper collar + compass band + side sconces (z = 152..188)
  - HW_WF_Tier_5 (Master Wayfarer): Crowned iron-and-amber beacon lantern finial + glowing compass crest (z = 188..236)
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
from runic_ward_totem import WardMesh, add_prism, add_box, add_ring, add_crystal, write_layered_nif

TEX_STONE  = [r'textures\architecture\whiterun\WRstonebase02.dds',
              r'textures\architecture\whiterun\WRstonebase02_n.dds']
TEX_TIMBER = [r'textures\architecture\whiterun\WRWoodFloorINT01.dds',
              r'textures\architecture\whiterun\WRWoodFloorINT01_n.dds']
TEX_IRON   = [r'textures\dungeons\RidgedStone02a.dds',
              r'textures\dungeons\RidgedStoneWall02_n.dds']
TEX_GLOW   = [r'textures\Renzo\Hearthward\DomeHex.dds',
              r'textures\dungeons\RidgedStoneWall02_n.dds']


def _stone(name):
    return WardMesh(name, TEX_STONE, gloss=18.0, spec_str=0.28)


def _timber(name):
    return WardMesh(name, TEX_TIMBER, gloss=22.0, spec_str=0.30)


def _iron(name):
    return WardMesh(name, TEX_IRON, gloss=44.0, spec_str=0.68)


def _glow(name, mult=2.6):
    return WardMesh(name, TEX_GLOW, spec=True, double=False,
                    emissive=(1.0, 0.68, 0.22), emissive_mult=mult, gloss=52.0, spec_str=0.82)


def build_parts():
    c_stone  = (0.85, 0.83, 0.78, 1.0)
    c_stone2 = (0.78, 0.76, 0.71, 1.0)
    c_wood   = (0.58, 0.44, 0.30, 1.0)
    c_wood2  = (0.48, 0.36, 0.24, 1.0)
    c_iron   = (0.22, 0.23, 0.26, 1.0)
    c_brass  = (0.74, 0.58, 0.30, 1.0)
    c_amber  = (1.00, 0.84, 0.44, 1.0)
    c_amber_hi = (1.00, 0.92, 0.62, 1.0)

    # --- BASE (Level 0, always visible): Hewn stone milestone plinth + lower iron socket (z = 0..28) ---
    base_stone = _stone('WF_BasePlinth')
    add_prism(base_stone, 32.0, 30.0, 0.0, 13.0, sides=8, rot_deg=22.5, color=c_stone)
    add_prism(base_stone, 25.5, 22.0, 13.0, 26.0, sides=8, rot_deg=22.5, color=c_stone2)
    base_iron = _iron('WF_BaseSocket')
    add_prism(base_iron, 20.5, 19.8, 24.0, 29.0, sides=8, rot_deg=22.5, color=c_iron)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(base_iron, 20.2 * math.cos(a), 20.2 * math.sin(a), 24.0, 2.2, 3.0, 4.5, rot_z=deg, color=c_iron)
    base = [base_stone, base_iron]

    # --- TIER 1 (Milestone Lit, z = 28..74): Lower carved timber/stone post + first iron bracket ---
    t1_post = _timber('WF_T1_Post')
    add_prism(t1_post, 17.5, 15.8, 28.0, 74.0, sides=8, rot_deg=22.5, color=c_wood)
    t1_iron = _iron('WF_T1_Iron')
    add_prism(t1_iron, 17.2, 17.0, 32.0, 37.0, sides=8, rot_deg=22.5, color=c_iron)
    add_prism(t1_iron, 16.4, 16.2, 68.0, 73.0, sides=8, rot_deg=22.5, color=c_iron)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(t1_iron, 16.8 * math.cos(a), 16.8 * math.sin(a), 52.0, 1.4, 2.4, 16.0, rot_z=deg, color=c_iron)
    t1_glow = _glow('WF_T1_Compass', mult=1.8)
    for sy in (-1, 1):
        add_box(t1_glow, 0.0, sy * 16.6, 52.0, 1.2, 0.9, 8.0, color=c_amber)
        add_box(t1_glow, 0.0, sy * 16.6, 52.0, 5.2, 0.9, 1.2, color=c_amber)

    # --- TIER 2 (Tinker's Bench, z = 74..114): Iron-banded mid-post + forged directional signpost arm (+X) ---
    t2_post = _timber('WF_T2_Post')
    add_prism(t2_post, 15.6, 14.4, 74.0, 114.0, sides=8, rot_deg=22.5, color=c_wood)
    # Carved wooden directional signpost plank pointing +X
    add_box(t2_post, 26.0, 0.0, 96.0, 18.0, 2.0, 5.5, color=c_wood2)
    # Pointed arrow tip on +X signpost
    add_box(t2_post, 44.0, 0.0, 96.0, 4.2, 1.8, 4.2, tilt_y=45.0, color=c_wood2)
    t2_iron = _iron('WF_T2_Iron')
    add_prism(t2_iron, 15.4, 15.2, 88.0, 93.0, sides=8, rot_deg=22.5, color=c_iron)
    add_prism(t2_iron, 15.0, 14.8, 108.0, 113.0, sides=8, rot_deg=22.5, color=c_iron)
    # Forged bracket supporting the +X signpost
    add_box(t2_iron, 19.0, 0.0, 90.0, 9.0, 2.6, 1.6, color=c_iron)
    add_box(t2_iron, 19.0, 0.0, 102.0, 9.0, 2.6, 1.6, color=c_iron)
    add_box(t2_iron, 16.5, 0.0, 84.0, 7.5, 1.6, 1.6, tilt_y=-38.0, color=c_iron)

    # --- TIER 3 (Bounty & Road, z = 114..152): Crossed signpost arm + bounty ring + hanging warm lantern (+Y) ---
    t3_post = _stone('WF_T3_Shaft')
    add_prism(t3_post, 14.4, 13.4, 114.0, 152.0, sides=8, rot_deg=22.5, color=c_stone)
    # Second carved wooden signpost pointing -X
    t3_sign = _timber('WF_T3_Sign')
    add_box(t3_sign, -24.0, 0.0, 128.0, 16.0, 2.0, 5.0, color=c_wood2)
    add_box(t3_sign, -40.0, 0.0, 128.0, 3.8, 1.8, 3.8, tilt_y=45.0, color=c_wood2)
    t3_iron = _iron('WF_T3_LanternIron')
    add_prism(t3_iron, 14.6, 14.5, 134.0, 139.0, sides=8, rot_deg=22.5, color=c_iron)
    add_ring(t3_iron, 16.0, 1.8, 2.2, 122.0, sides=16, color=c_iron)  # bounty iron ring
    # Forged lantern crane arm pointing +Y
    add_box(t3_iron, 0.0, 24.0, 136.5, 2.0, 15.0, 2.2, color=c_iron)
    add_box(t3_iron, 0.0, 19.5, 126.0, 1.6, 11.0, 1.6, tilt_x=42.0, color=c_iron)
    ly = 36.5
    add_box(t3_iron, 0.0, ly, 130.5, 1.1, 1.1, 5.0, color=c_iron)
    add_prism(t3_iron, 9.0, 2.4, 121.0, 127.0, cx=0.0, cy=ly, sides=6, rot_deg=30.0, color=c_iron)
    add_prism(t3_iron, 8.6, 8.6, 102.0, 104.5, cx=0.0, cy=ly, sides=6, rot_deg=30.0, color=c_iron)
    for deg in (45, 135, 225, 315):
        a = math.radians(deg)
        add_box(t3_iron, 7.2 * math.cos(a), ly + 7.2 * math.sin(a), 112.8, 0.85, 0.85, 8.6, color=c_iron)
    t3_glow = _glow('WF_T3_LanternGlow', mult=2.8)
    add_prism(t3_glow, 6.4, 6.4, 104.5, 121.0, cx=0.0, cy=ly, sides=6, rot_deg=30.0, color=c_amber)

    # --- TIER 4 (Waystone Network, z = 152..188): Carved hold-waystone upper collar + compass band + side sconces ---
    t4_stone = _stone('WF_T4_Waystone')
    add_prism(t4_stone, 13.8, 17.6, 152.0, 164.0, sides=8, rot_deg=22.5, color=c_stone)
    add_prism(t4_stone, 17.6, 14.2, 164.0, 188.0, sides=8, rot_deg=22.5, color=c_stone2)
    t4_iron = _iron('WF_T4_CompassIron')
    add_ring(t4_iron, 18.6, 2.6, 3.6, 164.0, sides=16, color=c_brass)
    # Twin side sconces (+X and -X)
    for sx in (-1, 1):
        add_box(t4_iron, sx * 20.5, 0.0, 174.0, 6.5, 1.8, 1.8, color=c_iron)
        add_prism(t4_iron, 5.2, 4.0, 174.0, 178.0, cx=sx * 26.0, cy=0.0, sides=6, color=c_iron)
        add_prism(t4_iron, 4.8, 2.0, 186.0, 190.0, cx=sx * 26.0, cy=0.0, sides=6, color=c_iron)
    t4_glow = _glow('WF_T4_Sconces', mult=2.6)
    for sx in (-1, 1):
        add_prism(t4_glow, 3.6, 3.6, 178.0, 186.0, cx=sx * 26.0, cy=0.0, sides=6, color=c_amber)
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(t4_glow, 17.8 * math.cos(a), 17.8 * math.sin(a), 164.0, 1.2, 2.4, 2.4, rot_z=deg, color=c_amber_hi)

    # --- TIER 5 (Master Wayfarer, z = 188..236): Crowned iron-and-amber beacon lantern finial + compass-star crest ---
    t5_iron = _iron('WF_T5_BeaconCage')
    add_prism(t5_iron, 15.0, 13.0, 188.0, 194.0, sides=8, rot_deg=22.5, color=c_iron)
    add_prism(t5_iron, 13.5, 3.5, 220.0, 232.0, sides=8, rot_deg=22.5, color=c_iron)
    for deg in (0, 45, 90, 135, 180, 225, 270, 315):
        a = math.radians(deg)
        add_box(t5_iron, 11.8 * math.cos(a), 11.8 * math.sin(a), 207.0, 1.0, 1.0, 13.5, rot_z=deg, color=c_iron)
    # 4 radial compass-star crest arms
    for deg in (0, 90, 180, 270):
        a = math.radians(deg)
        add_box(t5_iron, 18.0 * math.cos(a), 18.0 * math.sin(a), 207.0, 5.5, 1.6, 2.4, rot_z=deg, color=c_brass)
    t5_glow = _glow('WF_T5_BeaconCore', mult=3.2)
    add_prism(t5_glow, 9.5, 9.5, 194.0, 220.0, sides=8, rot_deg=22.5, color=c_amber_hi)
    add_crystal(t5_glow, cz=207.0, radius=11.0, half_h=12.0, sides=8, color=c_amber_hi)

    tiers = [
        ('HW_WF_Tier_1', [t1_post, t1_iron, t1_glow]),
        ('HW_WF_Tier_2', [t2_post, t2_iron]),
        ('HW_WF_Tier_3', [t3_post, t3_sign, t3_iron, t3_glow]),
        ('HW_WF_Tier_4', [t4_stone, t4_iron, t4_glow]),
        ('HW_WF_Tier_5', [t5_iron, t5_glow]),
    ]

    # --- CROWNS (HW_Crown_0..5) ---
    c0_s = _stone('WF_Crown0_Cap')
    add_prism(c0_s, 19.0, 12.0, 28.0, 35.0, sides=8, rot_deg=22.5, color=c_stone2)

    c1_i = _iron('WF_Crown1_Cap')
    add_prism(c1_i, 16.4, 9.0, 74.0, 82.0, sides=8, rot_deg=22.5, color=c_iron)
    c1_g = _glow('WF_Crown1_Stud', mult=1.8)
    add_crystal(c1_g, cz=84.5, radius=3.2, half_h=3.6, sides=6, color=c_amber)

    c2_i = _iron('WF_Crown2_Cap')
    add_prism(c2_i, 15.0, 8.5, 114.0, 122.0, sides=8, rot_deg=22.5, color=c_iron)
    c2_g = _glow('WF_Crown2_Stud', mult=2.0)
    add_crystal(c2_g, cz=124.5, radius=3.5, half_h=4.0, sides=6, color=c_amber)

    c3_i = _iron('WF_Crown3_Cap')
    add_prism(c3_i, 14.2, 8.0, 152.0, 162.0, sides=8, rot_deg=22.5, color=c_iron)
    c3_g = _glow('WF_Crown3_Stud', mult=2.4)
    add_crystal(c3_g, cz=165.0, radius=4.0, half_h=4.6, sides=6, color=c_amber)

    c4_s = _stone('WF_Crown4_Cap')
    add_prism(c4_s, 14.8, 7.5, 188.0, 198.0, sides=8, rot_deg=22.5, color=c_stone2)
    c4_g = _glow('WF_Crown4_Stud', mult=2.6)
    add_crystal(c4_g, cz=201.0, radius=4.4, half_h=5.2, sides=6, color=c_amber_hi)

    c5_i = _iron('WF_Crown5_Finial')
    add_prism(c5_i, 4.0, 0.8, 231.0, 242.0, sides=8, rot_deg=22.5, color=c_brass)
    c5_g = _glow('WF_Crown5_Star', mult=3.2)
    add_crystal(c5_g, cz=243.5, radius=3.6, half_h=4.8, sides=6, color=c_amber_hi)

    crowns = [
        [c0_s],
        [c1_i, c1_g],
        [c2_i, c2_g],
        [c3_i, c3_g],
        [c4_s, c4_g],
        [c5_i, c5_g],
    ]

    boxes = [
        HB.Box((0.0, 0.0, 14.0), (30.0, 30.0, 14.0), mat=HB.M_STONE),
        HB.Box((0.0, 0.0, 118.0), (18.0, 18.0, 96.0), mat=HB.M_STONE),
        HB.Box((0.0, 32.0, 118.0), (11.0, 15.0, 20.0), mat=HB.M_STONE),
    ]
    return base, tiers, crowns, boxes


def build(out_path=None):
    base, tiers, crowns, boxes = build_parts()
    if out_path is None:
        out_path = os.path.join(REPO, 'assets', 'meshes', 'Renzo', 'Hearthward', 'WayfarerTotem.nif')
    write_layered_nif(out_path, 'WayfarerTotem', base, tiers, crowns, boxes,
                      shown_tiers=(), crown_shown=0)
    all_m = base + [m for _, ms in tiers for m in ms] + [m for c in crowns for m in c]
    all_v = np.vstack([m.V for m in all_m])
    mn, mx = all_v.min(0), all_v.max(0)
    print(f"Wrote {out_path} ({os.path.getsize(out_path):,} bytes)")
    print(f"Bounds: X=[{mn[0]:.1f}, {mx[0]:.1f}] Y=[{mn[1]:.1f}, {mx[1]:.1f}] Z=[{mn[2]:.1f}, {mx[2]:.1f}]")
    print(f"Tiers: {[nm for nm, _ in tiers]}, Crowns: HW_Crown_0..{len(crowns)-1}, Total tris: {sum(len(m.T) for m in all_m)}")


if __name__ == '__main__':
    build()

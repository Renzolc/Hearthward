# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.49.1 (Renzo, 2:07 PM: "the well looks terrible ... floating, doesnt sit well, that added bottom part has weird clipping issues"):
the camp well's footing. The well mesh's own stone plinth (Skyking's farm well replacer, wellbase.dds: a regular octagon, apothem
181.5, 51 units tall, flat bottom at -34.2; the vanilla well's is a square of 192) is cut off flat, so on a slope its downhill
side stands clear of the grass. 0.48.1-0.48.2 put a closed SQUARE wall (half-width 181) under it: its corners at 45 degrees
(radius 256) stood 74 units outside the octagon's flats there, a stepped stone ring poking out round the plinth and into the
stair cheek and fence. The skirt is now the plinth's own octagon, 2.5 units inside it (never coplanar with its wall), going 106
under its bottom; the DLL sinks the well to the lowest ground under it (never more than 28 units into the high side) and this
fills the low side. No collision (the well's own stays); vanilla Skyrim.esm texture by path only, tinted toward the replacer's
darker stone. Placed by the DLL as the well's extra (src/CatalogDefs.inl, Extra{ HW_WellSkirt, ... }): it turns and moves with the well.

    python3 tools/art/wellskirt.py [outdir]  ->  <outdir>/meshes/Renzo/Hearthward/WellSkirt.nif"""
import math, os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import foundation as F

APOTHEM = 179.0    # the plinth's octagon is 181.5 (Skyking); the vanilla square 192 contains this one
TOP = -20.0        # starts up inside the plinth (its bottom is -34.2: Skyking, -32: vanilla)
BOTTOM = -140.0    # 106 under the plinth's bottom
REP = 192.0        # texture repeat in units
TINT = (0.90, 0.86, 0.96)   # the replacer's wellbase.dds averages (0.27, 0.26, 0.26), WRstonebase02 (0.30, 0.30, 0.27)
TEX = (F.T + 'architecture\\whiterun\\WRstonebase02.dds', F.T + 'architecture\\whiterun\\WRstonebase02_n.dds')


def corners():
    r = APOTHEM / math.cos(math.pi / 8)
    return [(r * math.cos(math.radians(22.5 + 45 * k)), r * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]


def build():
    m = F.Mesh('WellSkirt', TEX)
    c = corners()
    vr = (TOP - BOTTOM) / REP
    top = tuple(np.array(F.STONE_C) * np.array(TINT)) + (1.0,)
    bot = tuple(np.array(F.STONE_C) * np.array(TINT) * 0.66) + (1.0,)  # darker with depth, as the foundation's drum
    for k in range(8):
        (x0, y0), (x1, y1) = c[k], c[(k + 1) % 8]
        a = math.radians(45 * k + 45)  # this flat's normal (flats face 0, 45, 90 ... degrees)
        nrm = (math.cos(a), math.sin(a), 0.0)
        u = math.hypot(x1 - x0, y1 - y0) / REP
        ps = [(x0, y0, TOP), (x1, y1, TOP), (x1, y1, BOTTOM), (x0, y0, BOTTOM)]
        m.quad(ps, [nrm] * 4, [(0.0, 0.0), (u, 0.0), (u, vr), (0.0, vr)], [top, top, bot, bot])
    return m


def main(outdir):
    m = build()
    p = os.path.join(outdir, 'meshes', 'Renzo', 'Hearthward', 'WellSkirt.nif')
    F.write(p, 'WellSkirt', [m], [])
    print(p, len(m.V), 'verts', len(m.T), 'tris')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', 'assets'))

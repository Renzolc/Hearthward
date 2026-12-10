# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.48.1 (GGMA-198 #1): the camp well's stone skirt. The well's square grey plinth (the vanilla farm well, FarmWell01.nif, or a
replacer's) is cut off flat at its bottom, so on a slope its downhill side stands clear of the grass. The skirt is a closed
square wall under it, going DEPTH further down, in the well's own frame (z 0 = the well's origin, the plinth's bottom is about
-34). No collision (the well's own stays); vanilla Skyrim.esm texture by path only. Placed by the DLL as the well's extra
(src/CatalogDefs.inl, Extra{ HW_WellSkirt, ... }), it turns and moves with the well.

    python3 tools/art/wellskirt.py [outdir]  ->  <outdir>/meshes/Renzo/Hearthward/WellSkirt.nif"""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import foundation as F

HALF = 181.0       # the plinth's side is at 181.5 (Skyking) / 192 (vanilla): the skirt stands just inside it, hidden up there
TOP = -20.0        # starts up inside the plinth
BOTTOM = -96.0     # 62 under the replacer well plinth's bottom (-34.2), 64 under vanilla's (-32): the brief's 40-64
REP = 192.0        # texture repeat in units
TEX = (F.T + 'architecture\\whiterun\\WRstonebase02.dds', F.T + 'architecture\\whiterun\\WRstonebase02_n.dds')


def build():
    m = F.Mesh('WellSkirt', TEX)
    h = HALF
    sides = [((-h, -h), (h, -h), (0, -1, 0)), ((h, -h), (h, h), (1, 0, 0)), ((h, h), (-h, h), (0, 1, 0)), ((-h, h), (-h, -h), (-1, 0, 0))]
    n_rep = 2  # two quads a side: the corners meet on a texture repeat
    vr = (TOP - BOTTOM) / REP
    top = tuple(np.array(F.STONE_C) * 1.0) + (1.0,)
    bot = tuple(np.array(F.STONE_C) * 0.66) + (1.0,)  # darker with depth, as the foundation's drum
    u = (2 * h / n_rep) / REP
    for (x0, y0), (x1, y1), nrm in sides:
        for k in range(n_rep):
            fa, fb = k / n_rep, (k + 1) / n_rep
            ax, ay = x0 + (x1 - x0) * fa, y0 + (y1 - y0) * fa
            bx, by = x0 + (x1 - x0) * fb, y0 + (y1 - y0) * fb
            ps = [(ax, ay, TOP), (bx, by, TOP), (bx, by, BOTTOM), (ax, ay, BOTTOM)]
            m.quad(ps, [nrm] * 4, [(0.0, 0.0), (u, 0.0), (u, vr), (0.0, vr)], [top, top, bot, bot])
    return m


def main(outdir):
    m = build()
    p = os.path.join(outdir, 'meshes', 'Renzo', 'Hearthward', 'WellSkirt.nif')
    F.write(p, 'WellSkirt', [m], [])
    print(p, len(m.V), 'verts', len(m.T), 'tris')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', 'assets'))

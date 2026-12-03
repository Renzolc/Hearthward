#!/usr/bin/env python3
# Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
# Copyright (C) 2026 Renzo
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
#
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run: HW_ASSETS=<extracted game meshes> python3 tools/walkcheck.py
0.16.3 check on the real havok collision (bhkCompressedMeshShape) of every floor and stair piece of each lair:
compose the collision height map (+ the levelled ground at -70 around it), then walk from the cast spot to the top
of the stairs with a 26-unit riser limit onto a tread (vanilla stair risers are 16-26) and a ~48 degree slope limit. Also report the same walk with no stairs."""
import sys, os, numpy as np, math
from collections import deque
_T = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(_T, 'preview')); sys.path.insert(0, _T)
sys.argv = ['x']
import chm, layouts as Lm
CAT = os.path.join(os.environ.get('HW_ASSETS', '/workspace/hw-art/cat'), 'meshes') + '/'
def path_of(ed):
    return CAT + Lm.model_of(ed).replace('\\', '/').lower()
STEP = 26.0
SLOPE = 4.5
def walk(Z, start, goal):
    n = Z.shape[0]; seen = np.zeros(Z.shape, bool); q = deque([start]); seen[start] = True
    while q:
        r, c = q.popleft()
        if (r, c) == goal: return True
        for dr, dc in ((1,0),(-1,0),(0,1),(0,-1)):
            rr, cc = r+dr, c+dc
            if not (0 <= rr < n and 0 <= cc < n) or seen[rr, cc]:
                continue
            dz = Z[rr, cc] - Z[r, c]
            r2, c2 = min(max(rr + dr, 0), n - 1), min(max(cc + dc, 0), n - 1)
            # a slope up to ~48 deg (4.5 per 4-unit cell), or a riser up to STEP onto a tread (flat next cell)
            if dz <= SLOPE or (dz <= STEP and abs(Z[r2, c2] - Z[rr, cc]) <= SLOPE):
                seen[rr, cc] = True; q.append((rr, cc))
    return False
ok = True
for L in Lm.LAIRS:
    Lm.finish(L)
    parts = [dict(path=path_of(f['ed']), x=f['x'], y=f['y'], z=f.get('z', 0.0), yaw=f['yaw'], scale=f['scale']) for f in L['floor']]
    stairs = [dict(path=path_of(f['ed']), x=f['x'], y=f['y'], z=f['z'], yaw=f['yaw'], scale=f['scale']) for f in L.get('stairs', [])]
    ground = -70.0
    res = {}
    for name, ps in (('with stairs', parts + stairs), ('no stairs', parts)):
        Z = Lm.fill_cracks(chm.heightmap(ps))
        Zc = np.where(np.isnan(Z), ground, np.fmax(Z, ground))
        st = chm.cell(*L['entrance']); gl = chm.cell(*L['landing'])
        res[name] = (walk(Zc, st, gl), float(Zc[gl]), float(Zc[st]))
    # stair collision: largest riser met on the straight walk up the stair centre line
    Z = Lm.fill_cracks(chm.heightmap(parts + stairs)); Zc = np.where(np.isnan(Z), ground, np.fmax(Z, ground))
    line = [float(Zc[chm.cell(0, y)]) for y in np.arange(L['entrance'][1], L['landing'][1], 4.0)]
    riser = max(b - a for a, b in zip(line, line[1:]))
    print(f"{L['id']:12s} cast spot z {res['with stairs'][2]:.0f} -> top of stairs z {res['with stairs'][1]:.0f}: walkable with stairs {res['with stairs'][0]}, "
          f"without {res['no stairs'][0]}; biggest riser on the centre line {riser:.1f}")
    ok &= res['with stairs'][0]
print('WALK_OK' if ok else 'WALK_FAIL')

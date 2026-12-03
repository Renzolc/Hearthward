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
"""0.21.0 (0.22.0: Walls, Keep, the portal stone): check the compound layouts (esp/base_data.py) for every theme, stage and wing variant:
 - nothing inside KEEP_OUT (the host's and the ledger's own pieces reach r 790; measured here from the enabled sites),
 - furniture inside a tent stays inside it, buildings do not overlap each other,
 - every building stands inside its stage's palisade, the gate lane (from the gate to the keep-out circle) is clear,
 - the reference and light budget.
Run: python3 tools/basecheck.py   (prints BASECHECK_OK)"""
import json
import math
import sys
from pathlib import Path

R = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(R / 'esp'))
import base_data as BD  # noqa: E402
import sites_data as SD  # noqa: E402

IDS = json.loads((R / 'esp' / 'base_ids.json').read_text())
SIDS = json.loads((R / 'esp' / 'sites_ids.json').read_text())
TENT_ROLES = {'tent'}
INSIDE = {'bed', 'bed2', 'table'}  # always inside a tent


def corners(p):
    b = IDS[p['ed']]['b']
    s = p['scale']
    out = []
    for dx, dy in ((b[0], b[1]), (b[3], b[1]), (b[3], b[4]), (b[0], b[4])):
        ox, oy = BD.rot(dx * s, dy * s, p['yaw'])
        out.append((p['x'] + ox, p['y'] + oy))
    return out


def inside_obb(pt, p, margin=0.0):
    b = IDS[p['ed']]['b']
    # to piece-local: inverse of rot
    a = math.radians(p['yaw'])
    c, s = math.cos(a), math.sin(a)
    dx, dy = pt[0] - p['x'], pt[1] - p['y']
    lx, ly = dx * c - dy * s, dx * s + dy * c
    return b[0] - margin <= lx <= b[3] + margin and b[1] - margin <= ly <= b[4] + margin


def sat_overlap(a, b):
    """Separating axis test of two rotated rectangles (corner lists)."""
    for poly in (a, b):
        for i in range(4):
            x1, y1 = poly[i]
            x2, y2 = poly[(i + 1) % 4]
            nx, ny = y2 - y1, x1 - x2
            pa = [nx * x + ny * y for x, y in a]
            pb = [nx * x + ny * y for x, y in b]
            if max(pa) < min(pb) or max(pb) < min(pa):
                return False
    return True


def site_reach():
    mx = 0.0
    for k in SD.ENABLED:
        s = SD.site(k)
        for u in s['upgrades']:
            for p in u['pieces']:
                b = SIDS.get(p['ed'], {}).get('b', [0] * 6)
                mx = max(mx, math.hypot(p['x'], p['y']) + math.hypot(max(abs(b[0]), abs(b[3])), max(abs(b[1]), abs(b[4]))))
    return mx


def main():
    bad = []
    reach = site_reach()
    if reach + 20.0 > BD.KEEP_OUT:
        bad.append(f'KEEP_OUT {BD.KEEP_OUT} is inside the site pieces (reach {reach:.0f})')
    for t in range(len(BD.THEMES)):
        for st in range(BD.NSTAGES):
            for variant in (2, 5):
                tag = f'{BD.THEMES[t]["name"]} {BD.STAGES[st]["name"]} {"forge" if variant == 2 else "library"}'
                pieces, beds = BD.compound(t, st, variant)
                allp = pieces + beds['double'] + beds['child'] + beds['follower'] + [BD.portal_piece()]
                ringR = BD.STAGES[st]['ring']
                tents = [p for p in allp if p['role'] in TENT_ROLES]
                free = [p for p in allp if p['role'] not in TENT_ROLES | {'ring'}]
                buildings = list(tents)
                for p in allp:
                    if p['role'] == 'ring':
                        continue
                    rmin = min(math.hypot(x, y) for x, y in corners(p))
                    rmax = max(math.hypot(x, y) for x, y in corners(p))
                    if rmin < BD.KEEP_OUT:
                        bad.append(f'{tag}: {p["ed"]} at r {rmin:.0f} is inside the keep-out circle')
                    if rmax > ringR - 30.0:
                        bad.append(f'{tag}: {p["ed"]} reaches r {rmax:.0f}, the palisade is at {ringR:.0f}')
                for p in free:
                    host = [tp for tp in tents if all(inside_obb(c, tp, 4.0) for c in corners(p))]
                    if p['role'] in INSIDE and not host:
                        bad.append(f'{tag}: {p["ed"]} at ({p["x"]:.0f},{p["y"]:.0f}) is not inside a tent')
                    if not host:
                        buildings.append(p)
                towers = [p for p in pieces if p['role'] == 'ring' and p['ed'] in BD.TOWER_HALF]
                for p in allp:
                    if p['role'] != 'ring':
                        for tw in towers:
                            if sat_overlap(corners(p), corners(tw)):
                                bad.append(f'{tag}: {p["ed"]} overlaps a gate tower')
                for i in range(len(buildings)):
                    for j in range(i + 1, len(buildings)):
                        if sat_overlap(corners(buildings[i]), corners(buildings[j])):
                            bad.append(f'{tag}: {buildings[i]["ed"]} overlaps {buildings[j]["ed"]}')
                # gate lane: a rectangle from the keep-out circle to the palisade, GATE_HALF wide each side
                g = math.radians(BD.GATE_ANGLE)
                ux, uy = math.cos(g), math.sin(g)
                vx, vy = -uy, ux
                lane = [(ux * BD.KEEP_OUT + vx * BD.GATE_HALF, uy * BD.KEEP_OUT + vy * BD.GATE_HALF), (ux * ringR + vx * BD.GATE_HALF, uy * ringR + vy * BD.GATE_HALF),
                        (ux * ringR - vx * BD.GATE_HALF, uy * ringR - vy * BD.GATE_HALF), (ux * BD.KEEP_OUT - vx * BD.GATE_HALF, uy * BD.KEEP_OUT - vy * BD.GATE_HALF)]
                for p in allp:
                    if p['role'] != 'ring' and sat_overlap(corners(p), lane):
                        bad.append(f'{tag}: {p["ed"]} stands in the gate lane')
                ring = [p for p in pieces if p['role'] == 'ring']
                for p in ring:
                    if sat_overlap(corners(p), lane):
                        bad.append(f'{tag}: a palisade segment closes the gate')
                total = len(allp)
                added = len(BD.stage_pieces(t, st, variant)[0]) + len(ring) + (1 if st == 0 else 0)
                if total > BD.BUDGET['refs_total'] or added > BD.BUDGET['refs_per_stage']:
                    bad.append(f'{tag}: {total} refs ({added} placed by this stage) over the budget {BD.BUDGET}')
                if st >= BD.WALL_STAGE and len(towers) != 2:
                    bad.append(f'{tag}: {len(towers)} gate towers')
                print(f'{tag:28s} refs {total:3d} (stage-up {added:3d}), palisade {len(ring)} segments, buildings {len(buildings)}')
    lights = sum(1 for e in BD.EDIDS if IDS[e]['t'] == 'LIGH')
    if lights > BD.BUDGET['lights']:
        bad.append(f'{lights} lights')
    for b in bad:
        print('BAD', b)
    print('BASECHECK_OK' if not bad else f'BASECHECK_FAIL ({len(bad)})')
    return 0 if not bad else 1


if __name__ == '__main__':
    sys.exit(main())

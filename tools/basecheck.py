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
    b = p.get('_b') or IDS[p['ed']]['b']
    s = p['scale']
    out = []
    for dx, dy in ((b[0], b[1]), (b[3], b[1]), (b[3], b[4]), (b[0], b[4])):
        ox, oy = BD.rot(dx * s, dy * s, p['yaw'])
        out.append((p['x'] + ox, p['y'] + oy))
    return out


def inside_obb(pt, p, margin=0.0):
    b = p.get('_b') or IDS[p['ed']]['b']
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


VG = json.loads((R / 'esp' / 'variant_groups.json').read_text())


def apply_v(p, v):
    """Mirror of Variants.inl ApplyV for a base piece (key 'scale')."""
    for g in VG:
        for k, m in enumerate(g['members']):
            if m['ed'] == p['ed']:
                to = g['members'][(k + v) % len(g['members'])]
                dim = lambda q: (max(q['b'][3] - q['b'][0], q['b'][4] - q['b'][1]), max(q['b'][5] - q['b'][2], 1))
                ratio = dim(m)[1] / max(dim(to)[1], 1) if g['fit'] == 'z' else dim(m)[0] / max(dim(to)[0], 1)
                return dict(p, ed=to['ed'], scale=p['scale'] * min(max(ratio, 0.5), 2.5), _b=tuple(to['b']))
    return p


def main(vfn=None, quiet=False):
    """vfn(piece, is_bed) -> piece swaps a variant in (0.24.1); returns the problem list."""
    bad = []
    reach = site_reach()
    if reach + 20.0 > BD.KEEP_OUT:
        bad.append(f'KEEP_OUT {BD.KEEP_OUT} is inside the site pieces (reach {reach:.0f})')
    for t in range(len(BD.THEMES)):
        for st in range(BD.NSTAGES):
            for variant in (2, 5):
                tag = f'{BD.THEMES[t]["name"]} {BD.STAGES[st]["name"]} {"forge" if variant == 2 else "library"}'
                pieces, beds = BD.compound(t, st, variant)
                if vfn:
                    pieces = [p if p['role'] == 'ring' else vfn(p, False) for p in pieces]
                    beds = {k: [vfn(p, True) for p in v] for k, v in beds.items()}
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
                if not quiet:
                    print(f'{tag:28s} refs {total:3d} (stage-up {added:3d}), palisade {len(ring)} segments, buildings {len(buildings)}')
    lights = sum(1 for e in BD.EDIDS if IDS[e]['t'] == 'LIGH')
    if lights > BD.BUDGET['lights']:
        bad.append(f'{lights} lights')
    if vfn:
        return bad
    for b in bad:
        print('BAD', b)
    print('BASECHECK_OK' if not bad else f'BASECHECK_FAIL ({len(bad)})')
    return 0 if not bad else 1


def variants(gen=False):
    """0.24.1: every bed style and every stage-decor variant, per theme. Prints what passes; --gen-safe writes src/VariantSafeBase.inl."""
    stage_ok, bed_ok = [0] * 3, [0] * 3
    for t in range(3):
        for v in range(1, 5):
            def only_t(p, is_bed, v=v):
                return p if is_bed else apply_v(p, v)
            # run all themes but keep only theme t's verdict
            probs = [b for b in main(only_t, True) if b.startswith(BD.THEMES[t]['name'])]
            stage_ok[t] |= 0 if probs else 1 << v
            print(f'{BD.THEMES[t]["name"]} stage decor variant {v}: {"ok" if not probs else str(len(probs)) + " problem(s), e.g. " + probs[0]}')
        for v in range(1, 3):
            def bedv(p, is_bed, v=v):
                return apply_v(p, v) if is_bed else p
            probs = [b for b in main(bedv, True) if b.startswith(BD.THEMES[t]['name'])]
            bed_ok[t] |= 0 if probs else 1 << v
            print(f'{BD.THEMES[t]["name"]} bed style {v}: {"ok" if not probs else str(len(probs)) + " problem(s), e.g. " + probs[0]}')
    if gen:
        (R / 'src' / 'VariantSafeBase.inl').write_text('// generated by tools/basecheck.py --gen-safe: per theme, the stage-decor variants and bed styles that passed (bit v = variant v)\n#pragma once\n\n'
            f'inline constexpr std::uint8_t kSafeStageVar[3] = {{ {", ".join(hex(x) for x in stage_ok)} }};\ninline constexpr std::uint8_t kSafeBedVar[3] = {{ {", ".join(hex(x) for x in bed_ok)} }};\n')
        print('wrote src/VariantSafeBase.inl')
    return 0


if __name__ == '__main__':
    if '--variants' in sys.argv or '--gen-safe' in sys.argv:
        sys.exit(variants('--gen-safe' in sys.argv))
    sys.exit(main())

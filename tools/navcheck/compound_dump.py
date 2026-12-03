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
# 0.21.0 compound gate: dump the havok collision of permanent-base compounds (esp/base_data.py: palisade, tents,
# workshop, wings, beds, chest) on flat ground, plus checkpoints (the yard inside, each bed, the chest). The harness
# starts outside the gate; with --closed the gate gap is filled with one more fence and the yard must NOT be reachable.
# 0.22.0: the Walls and Keep stages (the gate between two towers), the staff beds, the portal stone and its arrival
# mark. Wall and fence collision whose bounds centre sits away from the visual mesh's (the reader ignores the rigid
# body's own transform: WRFenceStr01, WRWallStr01Stockades03, ImpExtWall01) is replaced by the visual triangles.
import sys, os, json, struct, math, numpy as np
T = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); R0 = os.path.dirname(T)
sys.path[:0] = [T, T + '/preview', R0 + '/esp']
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
CLOSED = '--closed' in sys.argv
sys.argv = ['x']
import chm, nif, base_data as BD
CAT = os.path.join(os.environ.get('HW_ASSETS', '/workspace/hw-art/cat'), 'meshes') + '/'
IDS = json.load(open(os.path.join(R0, 'esp', 'base_ids.json')))
CASES = [  # name, theme, stage, site type (forge or library wing)
    ('ImperialHearth', 0, 0, 2), ('ImperialWingsLibrary', 0, 2, 5), ('NordicHall', 1, 1, 4),
    ('NordicWingsForge', 1, 2, 8), ('WildHearth', 2, 0, 7), ('WildWingsForge', 2, 2, 3),
    ('ImperialWalls', 0, 3, 2), ('NordicWallsLibrary', 1, 3, 5), ('ImperialKeepLibrary', 0, 4, 10), ('NordicKeepForge', 1, 4, 8), ('WildKeepForge', 2, 4, 9)]
if CLOSED:
    CASES = [c for c in CASES if c[0] in ('ImperialHearth', 'NordicHall', 'WildWingsForge', 'ImperialWalls', 'NordicWallsLibrary', 'WildKeepForge')]
_vis = {}


def visual(path):
    if path not in _vis:
        ms = nif.meshes(path)
        _vis[path] = np.concatenate([m['V'][np.asarray(m['T'])] for m in ms]) if ms else np.zeros((0, 3, 3))
    return _vis[path]


def tris_for(path, ring):
    """Collision triangles, or (for wall and fence pieces) the visual ones when the collision sits elsewhere (see the
    header). Small furniture keeps its collision as read (as in 0.21.0)."""
    c = chm.tris_of(path)
    v = visual(path) if ring else []
    if len(c) and len(v):
        cc = (c.reshape(-1, 3).min(0) + c.reshape(-1, 3).max(0)) / 2
        vc = (v.reshape(-1, 3).min(0) + v.reshape(-1, 3).max(0)) / 2
        if np.abs(cc - vc).max() > 40.0:
            return v, 'visual'
    return c, 'collision'


def placed(T, p):
    a = math.radians(p['yaw'])
    Rm = np.array([[math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], [0, 0, 1]])
    return (T * p.get('scale', 1.0)) @ Rm.T + np.array([p['x'], p['y'], p.get('z', 0.0)])


def path_of(ed):
    return CAT + IDS[ed]['m'].replace('\\', '/').lower()


def box(p):
    """A palisade segment whose collision is convex (FenceWoven01: the reader handles compressed meshes only) as its
    bounds box, so the gate check still sees a wall."""
    x0, y0, z0, x1, y1, z1 = IDS[p['ed']]['b']
    V = np.array([[x, y, z] for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], dtype=float) * p.get('scale', 1.0)
    F = [(0, 1, 3), (0, 3, 2), (4, 6, 7), (4, 7, 5), (0, 4, 5), (0, 5, 1), (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4), (1, 5, 7), (1, 7, 3)]
    a = math.radians(p['yaw'])
    Rm = np.array([[math.cos(a), math.sin(a), 0], [-math.sin(a), math.cos(a), 0], [0, 0, 1]])
    W = V @ Rm.T + np.array([p['x'], p['y'], p.get('z', 0.0)])
    return np.array([[W[i], W[j], W[k]] for i, j, k in F])


def closer(theme, stage):
    """Fence (wall) segments across the gate gap (the gate shut)."""
    walls = stage >= BD.WALL_STAGE
    ed, length, axis, off = BD.THEMES[theme]['wall' if walls else 'fence']
    R = BD.STAGES[stage]['ring']
    out = []
    span = (BD.WALL_GATE_HALF + 60.0) if walls else (BD.GATE_HALF + length / 2 + 40.0)
    n = math.ceil(2 * span / (length * 0.9))
    for k in range(n):
        th = BD.GATE_ANGLE + math.degrees((-span + (k + 0.5) * 2 * span / n) / R)
        x, y = BD.polar(R, th)
        yaw = BD.tangent_yaw(th, axis)
        out.append(BD.P(ed, x, y, yaw, 'ring', z=BD.THEMES[theme].get('wall_z' if walls else 'fence_z', 0.0)))
    return out


def portal_mark(stone):
    """Where the DLL puts the arrival mark: the stone moved toward the site's centre."""
    r = math.hypot(stone['x'], stone['y'])
    k = (r - BD.PORTAL['mark_out']) / r
    return stone['x'] * k, stone['y'] * k


summary = {}
for name, theme, stage, typ in CASES:
    pieces, bd = BD.compound(theme, stage, typ)
    beds = bd['double'] + bd['child'] + bd['follower']
    stone = BD.portal_piece()
    allp = pieces + beds + [stone] + (closer(theme, stage) if CLOSED else [])
    tris, skipped, boxed, vis = [], set(), set(), set()
    for p in allp:
        path = path_of(p['ed'])
        if not os.path.exists(path):
            skipped.add(p['ed'])
            continue
        try:
            T0, how = tris_for(path, p['role'] == 'ring')
            t = placed(T0, p) if len(T0) else T0
        except Exception:
            skipped.add(p['ed'])
            continue
        if how == 'visual':
            vis.add(p['ed'])
        if len(t):
            tris.append(t)
        elif p['role'] in ('ring', 'keep'):
            tris.append(box(p))
            boxed.add(p['ed'])
        else:
            skipped.add(p['ed'])
    A = np.concatenate(tris).astype(np.float32)
    tag = name + ('-closed' if CLOSED else '')
    open(os.path.join(OUT, tag + '.tri'), 'wb').write(struct.pack('<I', len(A)) + A.tobytes())
    R = BD.STAGES[stage]['ring']
    lines = ['yard_inside 0 0 -10 30 400']
    if not CLOSED:
        for i, b in enumerate(beds):
            lines.append(f"bed{i}_{b['ed']} {b['x']} {b['y']} -10 30 150")
        for i, b in enumerate(p for p in pieces if p['role'] == 'bed' and p['ed'] == 'CommonBed01'):
            lines.append(f"staff_bed{i} {b['x']} {b['y']} -10 30 150")
        if stage >= 4:  # 0.23.0: where the hired staff stand at the Keep
            for i, (x, y) in enumerate(BD.staff_spots()):
                lines.append(f"staff_spot{i} {x:.1f} {y:.1f} -10 30 120")
        c = pieces[0]
        lines.append(f"chest {c['x']} {c['y']} -10 30 120")
        mx, my = portal_mark(stone)
        lines.append(f"portal_mark {mx:.1f} {my:.1f} -10 30 120")
    open(os.path.join(OUT, tag + '.chk'), 'w').write('\n'.join(lines) + '\n')
    summary[tag] = dict(tris=len(A), half=R + 700.0, start_y=-(R + 500.0), skipped=sorted(skipped), boxed=sorted(boxed), visual=sorted(vis), pieces=len(allp))
    print(tag, len(A), 'pieces', len(allp), 'skipped', sorted(skipped), 'as boxes', sorted(boxed), 'visual', sorted(vis))
json.dump(summary, open(os.path.join(OUT, 'compound' + ('-closed' if CLOSED else '') + '.json'), 'w'), indent=1)

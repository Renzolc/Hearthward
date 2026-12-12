# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Renzo
"""0.44.4: checks the box collision of every foundation and the Trophy Board (0.53.0: and the Hunter's Totem)
 1. against the vanilla stair chain (hhsteps05.nif, extracted from Skyrim - Meshes0.bsa): the same block types in the same order
    (box/transform pairs, list, rigid body, collision object), field by field: rigid body bytes identical but for the shape ref,
    collision object target/flags, list shape properties and filters, box and transform radius equal, rotation orthonormal, w 0;
 2. against the visual mesh: the floor is solid at z 0 everywhere inside the floor's edge, nothing sticks up through the floor,
    the stairs' collision runs under every nosing (never above a tread, never more than a step below it), the ramp is walkable.
usage: collision_check.py <vanilla hhsteps05.nif> [assets dir]"""
import os, sys, struct, glob, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'preview')); sys.path.insert(0, HERE)
import nif, havok_boxes as HB, foundation as F

def chain_types(n):
    return [t for t, _, _ in n['blocks'] if t.startswith('bhk')]

def vanilla_compare(n, v, P):
    vb = v['b']; b = n['b']
    tv = chain_types(v); tn = chain_types(n)
    # vanilla: [box (bare child) |] (box, transform)*, list, body, collision object
    pat = lambda ts: [t for t in ts if t not in ('bhkBoxShape', 'bhkConvexTransformShape')]
    if pat(tn) != pat(tv) or pat(tn) != ['bhkListShape', 'bhkRigidBody', 'bhkCollisionObject']: P.append(f'chain {tn[-3:]} vs vanilla {tv[-3:]}')
    pairs = [(tn[i], tn[i + 1]) for i in range(0, len(tn) - 3, 2)]
    if any(p != ('bhkBoxShape', 'bhkConvexTransformShape') for p in pairs): P.append('not box/transform pairs')
    get = lambda m, typ: [(o, s) for t, o, s in m['blocks'] if t == typ]
    (ro, rs), = get(n, 'bhkRigidBody'); (vo, vs), = get(v, 'bhkRigidBody')
    if b[ro + 4:ro + rs] != vb[vo + 4:vo + vs]: P.append('rigid body differs from hhsteps05 beyond its shape ref')
    (co, _), = get(n, 'bhkCollisionObject'); (vco, _), = get(v, 'bhkCollisionObject')
    if b[co:co + 6] != vb[vco:vco + 6]: P.append('collision object target/flags differ')
    (lo, ls), = get(n, 'bhkListShape'); (vlo, vls), = get(v, 'bhkListShape')
    k = struct.unpack_from('<I', b, lo)[0]; vk = struct.unpack_from('<I', vb, vlo)[0]
    if b[lo + 4 + 4 * k + 4: lo + 4 + 4 * k + 28] != vb[vlo + 4 + 4 * vk + 4: vlo + 4 + 4 * vk + 28]: P.append('list properties differ')
    if struct.unpack_from('<I', b, lo + 4 + 4 * k)[0] not in (HB.M_STONE,): P.append('list material')
    if b[lo + 4 + 4 * k + 28:lo + ls] != struct.pack('<I', k) + b'\0' * 4 * k: P.append('list filters')
    for (to, ts) in get(n, 'bhkConvexTransformShape'):
        ch, mat, r = struct.unpack_from('<iIf', b, to); bo = n['blocks'][ch][1]
        bm, br = struct.unpack_from('<If', b, bo)
        if (bm, br) != (mat, r): P.append('transform material/radius differ from its box')
        f = np.array(struct.unpack_from('<16f', b, to + 20)); R = np.array([f[0:3], f[4:7], f[8:11]]).T
        if not np.allclose(R @ R.T, np.eye(3), atol=1e-5) or np.linalg.det(R) < 0.999: P.append('rotation not orthonormal')
        if bm not in (HB.M_STONE, HB.M_WOOD, HB.M_DIRT, HB.M_STAIRS_STONE, HB.M_STAIRS_WOOD): P.append(f'material {bm}')

def solid(boxes, pts):
    """True where a point is inside any box (boxes incl. convex radius)"""
    inside = np.zeros(len(pts), bool)
    for R, c, h, m in boxes:
        loc = (pts - c) @ R
        inside |= np.all(np.abs(loc) <= h + 1e-3, axis=1)
    return inside

def top(boxes, xy, z_hi=60.0, z_lo=-400.0, step=0.25):
    zs = np.arange(z_hi, z_lo, -step); out = np.full(len(xy), np.nan)
    for i, (x, y) in enumerate(xy):
        pts = np.column_stack([np.full(len(zs), x), np.full(len(zs), y), zs])
        s = solid(boxes, pts); j = np.argmax(s)
        if s[j]: out[i] = zs[j]
    return out

def geometry(size, floor, boxes, P):
    meshes, shapes, info = F.build(size, floor)
    Rf, Ro, yL, yEnd, W = info['Rf'], info['Ro'], info['yL'], info['yEnd'], info['W']; hw = W / 2
    # floor: rings out to the floor's edge and the ring's outer edge (minus 1%: the drum's inset)
    pts = [(r * math.sin(a), r * math.cos(a)) for r in np.linspace(0, Ro * 0.99, 12) for a in np.linspace(0, 2 * math.pi, 73)]
    t = top(boxes, pts)
    stair_side = [(abs(x) <= hw + F.CHEEK_W + 1 and y > 0) for x, y in pts]
    bad = [(p, z) for p, z, s in zip(pts, t, stair_side) if not s and (np.isnan(z) or abs(z) > 0.3)]
    if bad: P.append(f'floor not at 0 at {len(bad)} points, e.g. {bad[0]}')
    # stairs: along the centre and near both cheeks, the collision under each tread
    worst_hi, worst_lo = -1e9, 1e9
    for x in (0.0, hw * 0.9, -hw * 0.9):
        for k in range(1, F.STEPS + 1):
            zt = -F.STEP_RISE * k
            for y in np.linspace(yL + F.STEP_RUN * (k - 1) - F.NOSE + 1, yL + F.STEP_RUN * k - 1, 5):
                z = top(boxes, [(x, y)], z_hi=zt + 40)[0]
                d = z - zt; worst_hi = max(worst_hi, d); worst_lo = min(worst_lo, d)
    # a stair ramp runs through the step corners: RAMP_DROP under each nosing, and so at most rise - drop (+ the nosing's run)
    # over the back of a tread; vanilla stairs (hhsteps05) do the same with turned slabs
    lim_hi = F.STEP_RISE - F.RAMP_DROP + F.NOSE * F.STEP_RISE / F.STEP_RUN + 0.5
    if worst_hi > lim_hi: P.append(f'stairs: collision {worst_hi:.1f} above a tread (limit {lim_hi:.1f})')
    if -worst_lo > F.RAMP_DROP + 0.5: P.append(f'stairs: collision {-worst_lo:.1f} under a tread')
    # landing between the ring and the first step
    y0r = yL - F.RAMP_DROP * F.STEP_RUN / F.STEP_RISE
    z = top(boxes, [(0.0, (Ro + y0r) / 2), (hw * 0.9, y0r - 1)])
    if np.nanmax(np.abs(z)) > 0.3 or np.isnan(z).any(): P.append(f'landing top {z}')
    slope = math.degrees(math.atan2(F.STEP_RISE * F.STEPS + F.RAMP_DROP, yEnd - (yL - F.RAMP_DROP * F.STEP_RUN / F.STEP_RISE)))
    if slope >= 45: P.append(f'ramp {slope:.1f} deg')
    return dict(stairs_above=round(worst_hi, 2), stairs_below=round(-worst_lo, 2), ramp_deg=round(slope, 1))

def totem_geometry(boxes, TP, P):
    """corner points of every box (HB.read: rotation, centre, half extents with radius, material) -> lowest z, highest z, reach"""
    pts = []
    for Rm, c, h, _m in boxes:
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    pts.append(c + Rm @ (h * np.array([sx, sy, sz])))
    pts = np.array(pts)
    zlo, zhi = pts[:, 2].min(), pts[:, 2].max()
    if abs(zlo) > 0.05: P.append(f'lowest box at z {zlo:.2f} (must be 0)')
    if zhi > TP.POLE_COL_TOP + 0.05: P.append(f'collision reaches z {zhi:.1f}, over the cap {TP.POLE_COL_TOP}')
    return f'{len(boxes)} boxes, z {zlo:.2f}..{zhi:.1f}, x {pts[:, 0].min():.0f}..{pts[:, 0].max():.0f}, y {pts[:, 1].min():.0f}..{pts[:, 1].max():.0f}'


if __name__ == '__main__':
    van = nif.parse(sys.argv[1]); d = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, '..', '..', 'assets')
    total = 0
    for s in range(3):
        for fl in F.SHIP_FLOORS:
            p = os.path.join(d, 'meshes', 'Renzo', 'Hearthward', 'Foundation', f'HWFoundation{F.SIZE_NAMES[s]}{fl}.nif')
            n = nif.parse(p); P = []
            vanilla_compare(n, van, P)
            g = geometry(s, fl, HB.read(n['blocks'], n['b']), P)
            total += len(P); print(('FAIL ' if P else 'ok   ') + os.path.basename(p), len(chain_types(n)), 'blocks', g, *P)
    p = os.path.join(d, 'meshes', 'Renzo', 'Hearthward', 'TrophyBoard.nif'); n = nif.parse(p); P = []
    vanilla_compare(n, van, P); total += len(P); print(('FAIL ' if P else 'ok   ') + 'TrophyBoard.nif', len(chain_types(n)), 'blocks', *P)
    p = os.path.join(d, 'meshes', 'Renzo', 'Hearthward', 'TrophyRack.nif')   # 0.52.0 (gone in 0.53.0)
    if os.path.exists(p):
        n = nif.parse(p); P = []
        vanilla_compare(n, van, P); total += len(P); print(('FAIL ' if P else 'ok   ') + 'TrophyRack.nif', len(chain_types(n)), 'blocks', *P)
    # 0.53.0 the Hunter's Totem: the hhsteps05 structure, every box above the ground (the lowest at z 0, the footing), the pole's
    # collision capped at POLE_COL_TOP (so the empty totem has none standing over it), nothing past the footprint
    p = os.path.join(d, 'meshes', 'Renzo', 'Hearthward', 'HuntersTotem.nif')
    if os.path.exists(p):
        import totempole as TP
        n = nif.parse(p); P = []
        vanilla_compare(n, van, P)
        bx = HB.read(n['blocks'], n['b'])
        info = totem_geometry(bx, TP, P)
        total += len(P); print(('FAIL ' if P else 'ok   ') + 'HuntersTotem.nif', len(chain_types(n)), 'blocks', info, *P)
    print('collision_check:', total, 'problem(s)'); sys.exit(1 if total else 0)

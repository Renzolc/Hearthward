#!/usr/bin/env python3
# Hearthward 0.36.3: no two preset pieces of the basic camp may intersect.
#
# Every crafted piece has a preset spot (src/Slots.inl SlotGroups) and the basic camp lays a campfire, three hides and the builder
# bench (src/BundleLayouts.h kNeutral). This test places each piece at each of its spots the way the plugin does (camp frame,
# yaw, bottom of the model on the ground, the lean-to's sink from src/Arrange.cpp), using the vanilla meshes' real surfaces
# (tools/piece_geometry.json.gz, refreshed by tools/piece_geometry.py), and fails when two pieces' surfaces touch or two flat
# floors overlap.   python3 tests/test_preset_overlap.py [-v]
import gzip, json, math, re, sys
from collections import defaultdict
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
TOUCH = 2.0        # two surfaces closer than this (game units) touch/intersect
FLAT = 8.0         # a piece no thicker than this is a floor (rug, hide, plank floor)
GROUND = 3.0       # points this low are on the floor (pegs, feet, a bed's legs); the ground contact is not an intersection

# ---- the data ----
GEO = json.loads(gzip.open(ROOT / 'tools' / 'piece_geometry.json.gz', 'rt').read())
MODELS = {m: (np.array(v['p'], dtype=float).reshape(-1, 3), v['b']) for m, v in GEO['models'].items()}


def catalog():
    """label -> (edid, model path)"""
    out = {}
    for line in (ROOT / 'src' / 'CatalogDefs.inl').read_text().splitlines():
        m = re.search(r'Piece\{ 0x[0-9A-Fa-f]+, "([^"]+)".*//\s*(\w+) \((\w+)[^)]*\)\s*(\S+\.nif)?\s*$', line)
        if m:
            out[m.group(1)] = (m.group(2), m.group(4) or GEO['labels'].get(m.group(1)))
    return out


def obnd_floor():
    """edid -> OBND min z where the esp tables have one (the plugin's BottomOffset reads it)"""
    z = {}
    for f in ('catalog_ids', 'sites_ids', 'base_ids'):
        for ed, v in json.loads((ROOT / 'esp' / f'{f}.json').read_text()).items():
            if v.get('b'):
                z[ed] = v['b'][2]
    z['HW_BuilderCamp'] = 0   # 0.49.1: the mesh's own support level (legs at 0; the record's OBND says -34), src/Arrange.cpp KnownMeshZ
    return z


def sink_of(label):
    """crafted-piece sink into the ground (src/Arrange.cpp kLeanToSink), 0 for the rest"""
    if label != 'Hide lean-to':
        return 0.0
    m = re.search(r'kLeanToSink\s*=\s*([0-9.]+)f', (ROOT / 'src' / 'Arrange.cpp').read_text())
    return float(m.group(1)) if m else 0.0


# ---- Slots.inl SlotGroups ----
def split_top(s):
    """split on commas at brace depth 0 (strings kept whole)"""
    parts, depth, cur, q = [], 0, '', False
    for ch in s:
        if ch == '"':
            q = not q
        if not q and ch in '{(':
            depth += 1
        if not q and ch in '})':
            depth -= 1
        if ch == ',' and depth == 0 and not q:
            parts.append(cur.strip()); cur = ''
        else:
            cur += ch
    if cur.strip():
        parts.append(cur.strip())
    return parts


def table(text, start):
    """the rows of the `static const std::vector<X> g{ ... };` that follows `start` (comments dropped)"""
    t = text[text.index(start):]
    t = t[t.index('g{') + 2:]
    t = t[:t.index('    return g;')]
    t = re.sub(r'//[^\n]*', '', t)
    t = t[:t.rindex('}')]
    return [e.strip()[1:-1] for e in split_top(t) if e.strip().startswith('{')]


def spot_of(s):
    v = [None if x == 'nullptr' else float(x) for x in split_top(s.strip()[1:-1])]
    return (v[0], v[1], v[2] if len(v) > 2 else None)


def slot_groups():
    text = (ROOT / 'src' / 'Slots.inl').read_text()
    groups = []
    for ent in table(text, 'const std::vector<SlotGroup>& SlotGroups()'):
        name, where, labels, spots = split_top(ent)
        if spots.startswith('SlotRing'):
            continue  # fence rings: base-only, far from the camp
        groups.append((name.strip('" '), re.findall(r'"([^"]*)"', labels), [spot_of(x) for x in split_top(spots.strip()[1:-1])]))
    return groups


def slot_specials():
    """(group, label|None, shelter|None, spot index, (x, y, yaw))"""
    out = []
    for ent in table((ROOT / 'src' / 'Slots.inl').read_text(), 'const std::vector<SlotSpecial>& SlotSpecials()'):
        g, label, shelter, k, at = split_top(ent)
        q = lambda v: None if v == 'nullptr' else v.strip('"')
        out.append((q(g), q(label), q(shelter), int(k), spot_of(at)))
    return out


def spot_yaw(x, y, yaw):
    return math.radians(yaw) if yaw is not None else math.atan2(-x, -60.0 - y)


# ---- placing ----
class Piece:
    def __init__(self, tag, label, model, x, y, z, yaw, scale=1.0, flat=False):
        self.tag, self.label, self.flat = tag, label, flat
        P = MODELS[model][0] * scale
        c, s = math.cos(yaw), math.sin(yaw)
        X = P[:, 0] * c + P[:, 1] * s
        Y = -P[:, 0] * s + P[:, 1] * c
        self.P = np.stack([X + x, Y + y, P[:, 2] + z], 1)
        self.lo, self.hi = self.P.min(0), self.P.max(0)
        self.Q = self.P[self.P[:, 2] > GROUND]  # everything touches the ground: only what is above it can intersect
        b = MODELS[model][1]
        self.flat = (b[5] - b[2]) * scale <= FLAT


def crafted(label, edid, model, spot, floorz):
    x, y, yaw = spot
    bottom = -(floorz.get(edid, MODELS[model][1][2]))  # OBND where the esp has it, else the mesh's own bottom
    return Piece(f'{label} @({x:g},{y:g})', label, model, x, y, bottom - sink_of(label), spot_yaw(x, y, yaw))


def basic_camp():
    """the basic camp's layout pieces (src/BundleLayouts.h kNeutral kept by campBasicOnly: the fire, the hides, the bench)"""
    text = (ROOT / 'src' / 'BundleLayouts.h').read_text()
    block = text[text.index('inline constexpr Piece kNeutral[]'):]
    block = block[:block.index('};')]
    ids = {}
    for f in ('catalog_ids', 'sites_ids', 'base_ids'):
        ids.update({k: v for k, v in json.loads((ROOT / 'esp' / f'{f}.json').read_text()).items() if v.get('m')})
    out = []
    for m in re.finditer(r'\{ \{ "[^"]+", \w+, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, Role::\w+, Opt::\w+, \w+, "(\w+)" \}', block):
        x, y, z, yaw, sc = (float(m.group(i)) for i in range(1, 6))
        ed = m.group(6)
        if ed not in ('Campfire01Off', 'PeltFloor01', 'PeltFloor02', 'PeltFloor03', 'HW_BuilderCamp'):
            continue
        model = '_BYOH\\Furniture\\CraftingWorkbench01.nif' if ed == 'HW_BuilderCamp' else ids[ed]['m']
        out.append(Piece(f'{ed} (basic camp) @({x:g},{y:g})', ed, model, x, y, z, math.radians(yaw), sc))
    return out


# ---- intersection ----
def touching(a, b, tol):
    """True when some point of a is within tol of some point of b (3D)"""
    lo, hi = np.maximum(a.lo, b.lo) - tol, np.minimum(a.hi, b.hi) + tol
    if (hi < lo).any():
        return None
    A = a.Q[((a.Q >= lo) & (a.Q <= hi)).all(1)]
    B = b.Q[((b.Q >= lo) & (b.Q <= hi)).all(1)]
    if not len(A) or not len(B):
        return None
    cell = max(tol, 1.0)
    grid = defaultdict(list)
    for q in B:
        grid[tuple((q // cell).astype(int))].append(q)
    best = None
    for p in A:
        k = (p // cell).astype(int)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for q in grid.get((k[0] + dx, k[1] + dy, k[2] + dz), ()):
                        d = float(np.linalg.norm(p - q))
                        if d < tol and (best is None or d < best[0]):
                            best = (d, p.round(0))
    return best


def overlap_2d(a, b):
    """two flat floors: some point of one within a few units (in plan) of the other's surface, at the same level"""
    lo, hi = np.maximum(a.lo, b.lo), np.minimum(a.hi, b.hi)
    if (hi[:2] <= lo[:2] + 4).any():
        return None
    A = a.P[((a.P[:, :2] >= lo[:2]) & (a.P[:, :2] <= hi[:2])).all(1)]
    return len(A) if len(A) else None


CORE = {'workbench', 'shelter', 'beds', 'floors', 'storage', 'cooking', 'woodpile', 'seats', 'trophy board', 'wall trophy'}
# pieces that cannot fit together at any spot: (label, label) -> why. The Bed is 178 long and 74 high; the small Imperial tent's
# walls close in below that. (The bedroll fits.) Nothing else is allowed here.
KNOWN = {frozenset(('Imperial tent', 'Bed')): 'the Bed is wider than the small Imperial tent'}


def check():
    cat, floorz, groups, specials = catalog(), obnd_floor(), slot_groups(), slot_specials()
    cat['Builder workbench'] = ('HW_BuilderCamp', '_BYOH\\Furniture\\CraftingWorkbench01.nif')
    shelters = next(l for g, l, _ in groups if g == 'shelter')

    def spot_for(gname, label, k, spots, shelter):
        for g, lab, sh, kk, at in specials:
            if g == gname and kk == k and (lab is None or lab == label) and (sh is None or sh == shelter):
                return at
        return spots[k]

    fixed = basic_camp()
    placed = []  # (group, spot index, needs this shelter, piece)
    for gname, labels, spots in groups:
        for label in labels:
            if label not in cat or cat[label][1] not in MODELS or label == 'Builder workbench':
                continue  # (the crafted workbench is retired: the basic camp's own bench stands at that spot)
            edid, model = cat[label]
            for k in range(len(spots)):
                variants = [None]
                if any(g == gname and kk == k and sh for g, _, sh, kk, _ in specials):
                    variants = shelters  # this spot depends on the shelter standing there
                for sh in variants:
                    placed.append((gname, k, sh, crafted(label, edid, model, spot_for(gname, label, k, spots, sh), floorz)))
    errs, warns = [], []
    n = 0

    def judge(a, b, tag_a, tag_b, core):
        nonlocal n
        n += 1
        if a.flat and b.flat:
            if overlap_2d(a, b):
                (errs if core else warns).append(f'floor overlap: {tag_a}  x  {tag_b}')
        elif not a.flat and not b.flat:
            t = touching(a, b, TOUCH)
            if t:
                if frozenset((a.label, b.label)) in KNOWN:
                    return
                (errs if core else warns).append(f'intersect {t[0]:.1f}u at {t[1]}: {tag_a}  x  {tag_b}')

    for g, k, sh, p in placed:  # crafted vs the basic camp's own pieces
        for f in fixed:
            judge(p, f, p.tag + (f' (shelter: {sh})' if sh else ''), f.tag, g in CORE)
    for i, (g1, k1, sh1, a) in enumerate(placed):  # crafted vs crafted
        for g2, k2, sh2, b in placed[i + 1:]:
            if g1 == g2 and k1 == k2:
                continue  # alternatives for one spot: only one is ever built
            if (sh1 and g2 == 'shelter' and b.label != sh1) or (sh2 and g1 == 'shelter' and a.label != sh2) or (sh1 and sh2 and sh1 != sh2):
                continue  # a shelter-dependent spot is only used with that shelter
            core = g1 in CORE and g2 in CORE and not (g1 == 'beds' and k1) and not (g2 == 'beds' and k2)
            judge(a, b, a.tag + (f' (shelter: {sh1})' if sh1 else ''), b.tag + (f' (shelter: {sh2})' if sh2 else ''), core)
    return errs, warns, n, len(placed), len(fixed)


def check_lean_to():
    """the lean-to's tall open side faces the fire and the bed lies fully under its roof, clear of its logs"""
    cat, floorz, groups, specials = catalog(), obnd_floor(), slot_groups(), slot_specials()
    errs, info = [], []
    sg = next(g for g in groups if g[0] == 'shelter')
    bg = next(g for g in groups if g[0] == 'beds')
    at = next((a for g, l, sh, k, a in specials if g == 'shelter' and l == 'Hide lean-to' and k == 0), sg[2][0])
    ed, model = cat['Hide lean-to']
    L = crafted('Hide lean-to', ed, model, at, floorz)
    # the open side is the tall end: the side of the model whose roof points are highest
    M = MODELS[model][0]
    hi = M[M[:, 2] > M[:, 2].max() - 40]
    tall_local = np.array([hi[:, 0].mean(), hi[:, 1].mean()])
    yaw = spot_yaw(*at)
    c, s_ = math.cos(yaw), math.sin(yaw)
    tall = np.array([tall_local[0] * c + tall_local[1] * s_, -tall_local[0] * s_ + tall_local[1] * c])
    to_fire = np.array([0.0 - at[0], -60.0 - at[1]])
    cosang = float(tall @ to_fire / (np.linalg.norm(tall) * np.linalg.norm(to_fire)))
    info.append(f'lean-to tall open side points {math.degrees(math.acos(max(-1, min(1, cosang)))):.0f} deg off the fire')
    if cosang < 0.9:
        errs.append(f'the lean-to\'s open side does not face the fire (cos {cosang:.2f})')
    for bed in bg[1]:
        if any(g == 'beds' and k == 0 and l == bed and sh is None for g, l, sh, k, a in specials):
            continue  # 0.37.2: the Fine and Noble beds are too wide for the shelter; they stand beside it (their own spot 0), checked as every other spot
        bed_at = next((a for g, l, sh, k, a in specials if g == 'beds' and k == 0 and (l is None or l == bed) and sh == 'Hide lean-to'), bg[2][0])
        edb, mb = cat[bed]
        B = crafted(bed, edb, mb, bed_at, floorz)
        # clearance to the lean-to's logs and roof (never closer than TOUCH, report how much there is)
        clear = next((t for t in (2, 4, 6, 8, 12, 16, 24, 32) if touching(L, B, t)), None)
        info.append(f'{bed} under the lean-to: nearest lean-to surface {"over %d" % 32 if clear is None else "within %d" % clear} units')
        if clear is not None and clear <= TOUCH:
            errs.append(f'the {bed} touches the lean-to ({clear} units)')
        # covered: every part of the bed has the roof above it
        roof = L.Q[L.Q[:, 2] > B.hi[2] + 4]
        grid = defaultdict(float)
        for p in roof:
            k = (int(p[0] // 12), int(p[1] // 12))
            grid[k] = max(grid[k], p[2])
        bad = sum(1 for q in B.P if not any((int(q[0] // 12) + dx, int(q[1] // 12) + dy) in grid for dx in (-1, 0, 1) for dy in (-1, 0, 1)))
        info.append(f'{bed}: {100 * (1 - bad / len(B.P)):.0f}% of its surface has the roof overhead')
        # the lean-to is sized for the bedroll (fully covered); the big Bed (103 wide, 74 high) may overhang its open edge a little
        if bad > (0.01 * len(B.P) if bed == 'Bed' else 0):
            errs.append(f'part of the {bed} lies outside the lean-to\'s roof ({bad} of {len(B.P)} points)')
    return errs, info


if __name__ == '__main__':
    errs, warns, n, np_, nf = check()
    e2, info = check_lean_to()
    errs += e2
    for i in info:
        print('  ' + i)
    print(f'preset overlap: {np_} crafted placements + {nf} basic-camp pieces, {n} pairs checked')
    for w in warns if '-v' in sys.argv else warns[:0]:
        print('  note', w)
    if warns:
        print(f'  ({len(warns)} contacts between outer-ring pieces, not the core camp; run with -v to list)')
    for e in errs:
        print('  FAIL', e)
    if errs:
        sys.exit(1)
    print('preset overlap OK')

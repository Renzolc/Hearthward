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
"""Tier plan images and placement checks for the Site Ledgers (esp/sites_data.py).

usage: sites_layout.py [<out dir>] [site ...] | --variants [site ...] (0.24.1: out dir optional; --variants checks every look set and per-piece variant)
Needs the forms cache (HW_FORMS, default /workspace/hw-forms-cache.json) for the bounds of the existing lair/camp
pieces; new pieces use esp/sites_ids.json. Writes <out>/<Site>/tier-<n>-plan.png and <out>/<Site>/tiers-sheet.png
and prints every overlap / out-of-area problem (exit 1 if any).
"""
import json, math, os, re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))
import sites_data as SD

IDS = json.load(open(R / 'esp' / 'sites_ids.json'))
F = json.load(open(os.environ.get('HW_FORMS', '/workspace/hw-forms-cache.json')))
B = {(f['f'], int(f['id'], 16) & 0xFFFFFF): f['b'] for f in F if 'b' in f}
OWNB = {0x805: (-40, -25, 0, 40, 25, 50), 0xE10: (-19, -26, -28, 18, 29, 41), 0xE11: (-19, -26, -28, 18, 29, 41), 0xE12: (-19, -26, -28, 18, 29, 41),
        0xE13: (-19, -26, -28, 18, 29, 41), 0xE1C: (-18, -16, -16, 16, 16, 98), 0xE15: (-13, -13, 0, 13, 21, 22), 0xE14: (-87, -144, 16, 87, 144, 194),
        0xE1B: (-50, -20, 0, 50, 20, 90), 0xE18: (-40, -25, 0, 40, 25, 50), 0xE19: (-48, -25, 0, 48, 24, 50),
        0xCA2: (-19, -26, -28, 18, 29, 41), 0xCA4: (-34, -22, 0, 34, 22, 36), 0x874: (-72, -10, -34, 81, 75, 64),  # 0.19.0 neutral camp
        0xCCE: (-19, -26, -28, 18, 29, 41), 0xCD3: (0, 0, 0, 0, 0, 0)}  # 0.20.0 Arcane Camp kit, light
for d in json.load(open(R / 'esp' / 'generated.json'))['deco']:
    OWNB[d['id']] = tuple(d['bounds'])
for i in range(6):  # 0.20.0: builders 0x875/0x876 (0x874 is the camp workbench)
    OWNB[0x870 + i if i < 4 else 0x871 + i] = (-60, -35, 0, 60, 35, 90)
    OWNB[0x860 + i] = (0, 0, 0, 0, 0, 0)
ITEM = re.compile(r'\{ "([^"]+)", (?:0x)?([0-9A-Fa-f]+|k\w+), ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, Role::(\w+), Opt::(\w+), (true|false), "([^"]+)" \}')
LAYOUTS = (R / 'src' / 'Layouts.h').read_text()
BL = (R / 'src' / 'BundleLayouts.h').read_text()
KCONST = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'inline constexpr RE::FormID (k\w+) = 0x([0-9A-Fa-f]+);', BL)}
YARD = 110  # the lair clears objects to the widest rim + 20 + footprint margin 35 + object margin 64
LAIR_BLOCK = {'Restoration': 'kRestoration', 'Alteration': 'kAlteration', 'Conjuration': 'kConjuration', 'Dwemer': 'kDwemer',
              'War': 'kWar', 'Roost': 'kRoost', 'Caravan': 'kCaravan',
              'Destruction': 'kDestruction', 'Illusion': 'kIllusion', 'Arcane': 'kArcane'}


def parse_block(text, name):
    m = re.search(r'inline constexpr (?:Item|Piece) ' + name + r'\[\] = \{(.*?)\n    \};', text, re.S)
    out = []
    for line in m.group(1).split('\n'):
        mm = ITEM.search(line)
        if not mm:
            continue
        p, i, x, y, z, yaw, sc, role, opt, optional, ed = mm.groups()
        rest = line[mm.end():]
        m2 = re.match(r'\s*,\s*(true|false)(?:\s*,\s*(-?\d+)\s*,\s*(-?\d+))?', rest)
        up = int(m2.group(2)) if m2 and m2.group(2) else -1
        if up >= 0 or (m2 and m2.group(1) == 'true'):
            continue  # Hunter upgrade pieces / alternates are not part of these camps' tier 0
        id_ = KCONST[i] if i in KCONST else int(i, 16)  # 0.19.0: own pieces named by a BundleLayouts constant count too
        b = OWNB.get(id_) if p == 'Renzo-Hearthward.esp' else B.get((p, id_))
        out.append(dict(ed=ed, x=float(x), y=float(y), z=float(z), yaw=float(yaw), s=float(sc), role=role, opt=opt, b=b))
    return out


def outline(name):
    m = re.search(r'k' + name + r'Outline\[72\] = \{([^}]*)\}', LAYOUTS)
    return [float(v.strip().rstrip('f')) for v in m.group(1).split(',')] if m else None


def rim_at(ol, x, y):
    a = math.degrees(math.atan2(x, y)) % 360
    return ol[int(a // 5) % 72]


def footprint(p, b):
    s = p['s']
    a = math.radians(p['yaw'])
    pts = []
    for bx, by in [(b[0], b[1]), (b[3], b[1]), (b[3], b[4]), (b[0], b[4])]:
        bx *= s
        by *= s
        pts.append((p['x'] + bx * math.cos(a) + by * math.sin(a), p['y'] - bx * math.sin(a) + by * math.cos(a)))
    return pts


def piece_bounds(ed):
    if ed == 'HW_BuilderCamp':
        return (-72, -10, -34, 81, 75, 64)  # 0.19.0: the camp builder workbench (Hearthfire CraftingWorkbench01 bounds)
    e = IDS.get(ed)
    if not e and not any(s['board']['edid'] == ed for s in SD.SITES):
        return None
    if not e or e['t'] == 'OWN':
        for s in SD.SITES:  # own activators borrow the bounds of the model they copy
            for d in [s['board']] + s['stations'] + ([s['chest']] if s.get('chest') else []) + s['trophies']:
                if d['edid'] == ed:
                    mo = d['model_of']
                    if '\\' in mo:
                        return (-40, -16, 0, 40, 16, 80)
                    return IDS[mo]['b']
        return OWNB.get(e['id'])
    return e['b']


def site_pieces(s, tier):
    """Board (tier 0) + upgrade pieces of every upgrade with rank <= tier."""
    bx, by = placed_xy(s, 'board', 0, s['board']['at'])
    out = [dict(s['board']['at'], x=bx, y=by, tag='board', bit=-1)]
    for u in s['upgrades']:
        if u['rank'] <= tier:
            for i, p in enumerate(u['pieces']):
                x, y = placed_xy(s, u['name'], i, p)
                out.append(dict(p, x=x, y=y, tag=u['name'], bit=u['bit']))
    return out


def poly_overlap(a, b):
    from matplotlib.path import Path as MP
    pa, pb = MP(a), MP(b)
    if any(pa.contains_point(q) for q in b) or any(pb.contains_point(q) for q in a):
        return True
    # edge crossings
    def cross(p1, p2, p3, p4):
        d = lambda a, b, c: (c[0] - a[0]) * (b[1] - a[1]) - (b[0] - a[0]) * (c[1] - a[1])
        d1, d2, d3, d4 = d(p3, p4, p1), d(p3, p4, p2), d(p1, p2, p3), d(p1, p2, p4)
        return (d1 * d2 < 0) and (d3 * d4 < 0)
    return any(cross(a[i], a[(i + 1) % 4], b[j], b[(j + 1) % 4]) for i in range(4) for j in range(4))


CAMP_LIMIT = {'War': 540, 'Roost': 500, 'Caravan': 560, 'Arcane': 540}  # Bundles kDefs flatRadius (levelled disk)
PLACED_PATH = R / 'esp' / 'sites_placed.json'
PLACED = json.load(open(PLACED_PATH)) if PLACED_PATH.exists() else {}


def placed_xy(s, tag, i, p):
    k = f"{s['key']}/{tag}/{i}"
    return PLACED.get(k, (p['x'], p['y']))


def site_ok(s, ol, p, fp, solid_base, placed):
    """Problems for one piece at its current position (empty list = fine)."""
    probs = []
    z = p['z'] if p['z'] is not None else 0
    if ol:
        rmax = max(math.hypot(x, y) - rim_at(ol, x, y) for x, y in fp)
        rmin = min(math.hypot(x, y) - rim_at(ol, x, y) for x, y in fp)
        far = max(math.hypot(x, y) for x, y in fp) - max(ol)
        if p.get('yard') and rmin < 8:
            probs.append(f"yard piece reaches onto the floor ({rmin:.0f})")
        if p.get('yard') and far > YARD:
            probs.append(f"beyond the cleared yard ({far:.0f} past the widest rim)")
        if not p.get('yard') and rmax > -10:
            probs.append(f"hangs off the floor ({rmax:.0f})")
    elif max(math.hypot(x, y) for x, y in fp) > CAMP_LIMIT[s['key']]:
        probs.append("beyond the camp clear radius")
    if z < 100:
        for bp, bfp in solid_base:
            if p.get('yard') and 'Stair' in bp['ed']:
                continue  # 0.16.3: stair runs carry on under the ground; yard pieces already keep off the (stair-widened) outline
            if poly_overlap(fp, bfp):
                probs.append(f"overlaps {bp['ed']}")
        for q, qfp in placed:
            if poly_overlap(fp, qfp):
                probs.append(f"overlaps {q['tag']}/{q['ed']}")
    return probs


def solve(s):
    """Move each piece to the nearest spot (spiral from its preferred spot) with no problems; keep radius bands
    for non-yard lair pieces (step heights). Returns {key: (x, y)} and the unsolved problems."""
    base = parse_block(LAYOUTS if s['host'] == 'lair' else BL, LAIR_BLOCK[s['key']])
    ol = outline(s['key']) if s['host'] == 'lair' else None
    solid_base = [(p, footprint(p, p['b'])) for p in base if p['b'] and (p['role'] not in ('kFloor', 'kLight') or 'Stair' in p['ed']) and p['z'] < 100]
    placed, out, probs = [], {}, []
    pieces = [(('board', 0), dict(s['board']['at'], tag='board'))]
    for u in s['upgrades']:
        for i, p in enumerate(u['pieces']):
            pieces.append(((u['name'], i), dict(p, tag=u['name'])))
    for (tag, i), p in pieces:
        b = piece_bounds(p['ed'])
        if not b:
            probs.append(f"{tag}: {p['ed']} has no bounds")
            continue
        r0 = math.hypot(p['x'], p['y'])
        best = None
        for rad in range(0, 420, 10):
            steps = max(1, int(2 * math.pi * rad / 15)) if rad else 1
            for k in range(steps):
                a = 2 * math.pi * k / steps
                q = dict(p, x=round(p['x'] + rad * math.cos(a)), y=round(p['y'] + rad * math.sin(a)))
                if ol and not p.get('yard') and s['key'] == 'Restoration' and abs(math.hypot(q['x'], q['y']) - r0) > 25:
                    continue
                fp = footprint(q, b)
                if not site_ok(s, ol, q, fp, solid_base, placed):
                    best = (q, fp)
                    break
            if best:
                break
        if not best:
            fp = footprint(p, b)
            probs += [f"{tag}: {p['ed']} {m}" for m in site_ok(s, ol, p, fp, solid_base, placed)]
            best = (p, fp)
        q, fp = best
        out[f"{s['key']}/{tag}/{i}"] = (round(q['x']), round(q['y']))
        if (q['z'] if q['z'] is not None else 0) < 100:
            placed.append((q, fp))
    return out, probs


VG = json.load(open(R / 'esp' / 'variant_groups.json'))


def vfind(ed):
    for g in VG:
        for k, m in enumerate(g['members']):
            if m['ed'] == ed:
                return g, k
    return None, None


def apply_v(p, v):
    """Mirror of Variants.inl ApplyV: the piece v places on in its group, rescaled to the original's footprint (or height)."""
    g, k = vfind(p['ed'])
    if v == 0 or g is None:
        return p
    to, fr = g['members'][(k + v) % len(g['members'])], g['members'][k]
    dim = lambda m: (max(m['b'][3] - m['b'][0], m['b'][4] - m['b'][1]), max(m['b'][5] - m['b'][2], 1))
    ratio = dim(fr)[1] / max(dim(to)[1], 1) if g['fit'] == 'z' else dim(fr)[0] / max(dim(to)[0], 1)
    return dict(p, ed=to['ed'], s=p['s'] * min(max(ratio, 0.5), 2.5), _b=tuple(to['b']))


# the look sets (Sites.cpp kBraziers/kCandles/kBoxes): set n uses entry n-1
SETS = {'light': [(['ImpBrazier01', 'WRBrazier01', 'SOVBrazier01'], [1.0, 0.9, 0.55]), (['CandleLanternwithCandle01', 'CandleHornFloor01', 'SovCandleStick03Static'], [3.0, 1.0, 2.2])],
        'box': [(['Barrel02Static', 'CommonCrate01', 'CommonCrate02'], [1.0, 0.8, 1.0])]}


def apply_set(p, kind, n):
    for names, scales in SETS[kind]:
        if p['ed'] in names:
            k = names.index(p['ed'])
            e = IDS[names[n - 1]]
            return dict(p, ed=names[n - 1], s=p['s'] * scales[n - 1] / scales[k], _b=tuple(e['b']))
    return p


def check_variants(s):
    """0.24.1: every look set (lights, containers) and every upgrade's per-piece variants must still fit: same overlap and
    out-of-area rules as the as-built layout, one change at a time."""
    base = parse_block(LAYOUTS if s['host'] == 'lair' else BL, LAIR_BLOCK[s['key']])
    ol = outline(s['key']) if s['host'] == 'lair' else None
    solid_base = [(p, footprint(p, p['b'])) for p in base if p['b'] and (p['role'] not in ('kFloor', 'kLight') or 'Stair' in p['ed']) and p['z'] < 100]
    modes = [(f'{kind} set {n}', (lambda q, kind=kind, n=n: apply_set(q, kind, n))) for kind, n in (('light', 1), ('light', 2), ('light', 3), ('box', 1), ('box', 2), ('box', 3))]
    for u in s['upgrades']:
        for v in range(1, 5):
            modes.append((f"upgrade '{u['name']}' variant {v}", (lambda q, u=u, v=v: apply_v(q, v) if q['tag'] == u['name'] else q)))
    probs, n_checked, bad_modes = [], 0, set()
    for label, fn in modes:
        placed = []
        for p0 in site_pieces(s, 5):
            p = fn(p0)
            if p is p0 and not label.startswith(('light', 'box')) and False:
                continue
            b = p.get('_b') or piece_bounds(p['ed'])
            if not b:
                continue
            fp = footprint(p, b)
            if p is not p0 or label.startswith('upgrade') is False:
                pass
            ms = site_ok(s, ol, p, fp, solid_base, placed)
            if p is not p0:  # only report what the swap itself caused
                probs += [f"[{label}] {p['tag']}: {p0['ed']} -> {p['ed']} {m}" for m in ms]
                if ms:
                    bad_modes.add(label)
                n_checked += 1
            if (p['z'] if p['z'] is not None else 0) < 100:
                placed.append((p, fp))
    check_variants.last_bad = bad_modes
    return probs, n_checked


def write_safe(path):
    """src/VariantSafe.inl: per site, the look sets and per-upgrade variants that passed (the DLL only offers these)."""
    rows = []
    for s in SD.SITES:
        probs, n = check_variants(s)
        bad = check_variants.last_bad
        light = sum(1 << i for i in (1, 2, 3) if f'light set {i}' not in bad)
        box = sum(1 << i for i in (1, 2, 3) if f'box set {i}' not in bad)
        ups = []
        for u in s['upgrades']:
            ups.append(sum(1 << v for v in range(1, 5) if f"upgrade '{u['name']}' variant {v}" not in bad))
        ups += [0] * (12 - len(ups))
        rows.append(f'    {{ "{s["key"]}", 0x{light:X}, 0x{box:X}, {{ ' + ', '.join(f'0x{m:X}' for m in ups[:12]) + ' }, },')
    open(path, 'w').write('// generated by tools/sites_layout.py --gen-safe: the variants that passed the overlap / area checks (bit v = variant v)\n'
                          '#pragma once\n\ninline constexpr SafeRow kSafe[] = {\n' + '\n'.join(rows) + '\n};\n')
    print('wrote', path)


def check(s):
    """Problems with the solved positions (esp/sites_placed.json)."""
    base = parse_block(LAYOUTS if s['host'] == 'lair' else BL, LAIR_BLOCK[s['key']])
    ol = outline(s['key']) if s['host'] == 'lair' else None
    solid_base = [(p, footprint(p, p['b'])) for p in base if p['b'] and (p['role'] not in ('kFloor', 'kLight') or 'Stair' in p['ed']) and p['z'] < 100]
    probs, placed = [], []
    for p in site_pieces(s, 5):
        b = piece_bounds(p['ed'])
        if not b:
            probs.append(f"{p['tag']}: {p['ed']} has no bounds")
            continue
        fp = footprint(p, b)
        probs += [f"{p['tag']}: {p['ed']} {m}" for m in site_ok(s, ol, p, fp, solid_base, placed)]
        if (p['z'] if p['z'] is not None else 0) < 100:
            placed.append((p, fp))
    return base, ol, probs


def render(s, out_dir):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.patches import Polygon
    base, ol, probs = check(s)
    d = Path(out_dir) / s['key']
    d.mkdir(parents=True, exist_ok=True)
    lim = 720
    colors = ['#d4a017', '#5a9', '#58c', '#a6c', '#c66', '#e83']
    fig_s, axs = plt.subplots(2, 3, figsize=(18, 12))
    for tier in range(6):
        for ax, single in ((None, True), (axs[tier // 3][tier % 3], False)):
            if single:
                fig, ax = plt.subplots(figsize=(9, 9))
            if ol:
                pts = [(r * math.sin(math.radians(5 * i)), r * math.cos(math.radians(5 * i))) for i, r in enumerate(ol)]
                ax.add_patch(Polygon(pts, fill=False, ec='orange', lw=1.2))
                from matplotlib.patches import Circle
                ax.add_patch(Circle((0, 0), max(ol) + YARD, fill=False, ec='#e0c080', ls='--', lw=0.6))
            for p in base:
                if not p['b']:
                    ax.plot(p['x'], p['y'], 'x', color='#999')
                    continue
                fp = footprint(p, p['b'])
                if p['role'] == 'kFloor':
                    ax.add_patch(Polygon(fp, fill=False, ec='#bbb', lw=0.5))
                    continue
                if p['role'] == 'kLight':
                    continue
                ax.add_patch(Polygon(fp, alpha=0.25, fc='#999', ec='#666', lw=0.4))
            for p in site_pieces(s, tier):
                b = piece_bounds(p['ed'])
                if not b:
                    continue
                fp = footprint(p, b)
                rank = 0 if p['bit'] < 0 else s['upgrades'][p['bit']]['rank']
                ax.add_patch(Polygon(fp, alpha=0.65, fc=colors[rank], ec='k', lw=0.6))
                if single:
                    ax.text(p['x'], p['y'], p['tag'][:22], fontsize=6, ha='center', va='center')
            c = s['companion']
            if tier == 5 and c.get('home'):
                ax.plot(*c['home'], 'o', color='#c33')
                if single:
                    ax.text(c['home'][0], c['home'][1] + 18, c['name'], fontsize=6, ha='center', color='#c33')
            ax.set_aspect('equal')
            ax.set_xlim(-lim, lim)
            ax.set_ylim(-lim, lim)
            ax.grid(alpha=0.25)
            ax.set_title(f"{s['title']} - tier {'0 I II III IV V'.split()[tier]}: {s['tiers'][tier]}", fontsize=10 if single else 9)
            if single:
                ax.text(-lim + 10, -lim + 10, 'grey = existing pieces; colour = rank needed (board gold, I green, II blue, III purple, IV red, V orange)'
                        + ('; orange = floor rim, dashed = yard limit' if ol else ''), fontsize=6)
                fig.savefig(d / f'tier-{tier}-plan.png', dpi=100)
                plt.close(fig)
    fig_s.suptitle(f"{s['title']} - tiers 0-V", fontsize=14)
    fig_s.tight_layout()
    fig_s.savefig(d / 'tiers-sheet.png', dpi=80)
    plt.close(fig_s)
    return probs


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--solve':
        allp, bad = {}, 0
        for st in SD.SITES:
            pos, probs = solve(st)
            allp.update(pos)
            moved = sum(1 for k, v in pos.items() if True)
            print(f"{st['key']}: {len(probs)} unsolved")
            for p in probs:
                print('   ', p)
            bad += len(probs)
        json.dump(allp, open(PLACED_PATH, 'w'), indent=0, sort_keys=True)
        sys.exit(1 if bad else 0)
    out = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1] in ('--variants', '--gen-safe') else '/tmp/hw-sites-layout'  # 0.24.1: the out dir is optional
    args = [a for a in sys.argv[1:] if a not in ('--variants', '--gen-safe')]
    keys = [a for a in args[1:]] if args and args[0] == out else args
    keys = keys or [s['key'] for s in SD.SITES]
    if '--gen-safe' in sys.argv:
        write_safe(str(R / 'src' / 'VariantSafe.inl'))
        sys.exit(0)
    if '--variants' in sys.argv:
        bad = 0
        for k in keys:
            probs, n = check_variants(SD.site(k))
            print(f'{k}: {n} swapped pieces checked, {len(probs)} variant problem(s)')
            for p in probs:
                print('   ', p)
            bad += len(probs)
        sys.exit(1 if bad else 0)
    bad = 0
    for k in keys:
        probs = render(SD.site(k), out)
        print(f'{k}: {len(probs)} problem(s)')
        for p in probs:
            print('   ', p)
        bad += len(probs)
    sys.exit(1 if bad else 0)

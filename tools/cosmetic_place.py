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
"""0.17.0 customization slots: place each site's banner slot and rug slot (esp/sites_data.COSMETIC) clear of every
existing piece, for EVERY style in sites_data.BANNERS / RUGS (each style's own bounds and scale), with the
sites_layout.py rules (floor outline, yard band, camp clear radius, overlaps with the base layout and all twelve
upgrades, the companion's and visitor's spots). Rugs also lie on one floor level. Writes the two keys per site into
esp/sites_placed.json (no other key is touched) and exits 1 when a slot has no clear spot.
usage: cosmetic_place.py [--check]"""
import json, math, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import sites_layout as SL  # noqa: E402
import sites_gen as SG  # noqa: E402
SD = SL.SD


def spot(x, y, half=40):
    return [(x - half, y - half), (x + half, y - half), (x + half, y + half), (x - half, y + half)]


def occupied(s):
    base = SL.parse_block(SL.LAYOUTS if s['host'] == 'lair' else SL.BL, SL.LAIR_BLOCK[s['key']])
    ol = SL.outline(s['key']) if s['host'] == 'lair' else None
    solid = [(p, SL.footprint(p, p['b'])) for p in base if p['b'] and (p['role'] not in ('kFloor', 'kLight') or 'Stair' in p['ed']) and p['z'] < 100]
    placed = []
    for p in SL.site_pieces(s, 5):
        b = SL.piece_bounds(p['ed'])
        if b and (p['z'] if p['z'] is not None else 0) < 100:
            placed.append((p, SL.footprint(p, b)))
    c = s['companion']
    placed.append((dict(tag='companion', ed=c['key']), spot(*c['home'])))
    bx, by = SL.placed_xy(s, 'board', 0, s['board']['at'])
    placed.append((dict(tag='visitor', ed='npc'), spot(bx - 90, by + 60)))
    return ol, solid, placed


def fits(s, ol, solid, placed, p, styles, rug, mul=1.0):
    for ed, label, sc in styles:
        if rug == 'level' and s['host'] == 'lair':
            q = dict(p, ed=ed, s=sc * mul)
            fp = SL.footprint(q, SL.piece_bounds(ed))
            if len({SG.floor_z(s['key'], x, y) for x, y in fp + [(q['x'], q['y'])]}) != 1:
                return False  # 0.18.0 trophies: one floor level under each display
        q = dict(p, ed=ed, s=sc * mul)
        b = SL.piece_bounds(ed)
        fp = SL.footprint(q, b)
        if SL.site_ok(s, ol, q, fp, solid, placed):
            return False
        if rug is True and s['key'] == 'Restoration' and len({SG.floor_z('Restoration', x, y) for x, y in fp + [(q['x'], q['y'])]}) != 1:
            return False  # one floor level under the whole rug
    return True


def biggest(styles, q, mul=1.0):
    fps = [SL.footprint(dict(q, ed=ed, s=sc * mul), SL.piece_bounds(ed)) for ed, label, sc in styles]
    return max(fps, key=lambda f: (max(x for x, y in f) - min(x for x, y in f)) * (max(y for x, y in f) - min(y for x, y in f)))


def main():
    check = '--check' in sys.argv
    placed_all = json.load(open(SL.PLACED_PATH))
    bad = 0
    for key, slots in SD.COSMETIC.items():
        s = SD.site(key)
        ol, solid, placed = occupied(s)
        tx, ty, tyaw = SD.TROPHY_AT[key]
        trophies = [(k3, st, sc, lbl) for k3, m, e, st, sc, lbl in SD.TROPHY_KINDS]
        jobs = [('rug', SD.RUGS, True, slots['rug'], f'{key}/cosmetic-rug/0'), ('banner', SD.BANNERS, False, slots['banner'], f'{key}/cosmetic-banner/0')]
        jobs += [('trophy', [(st, lbl, sc) for k3, st, sc, lbl in trophies], 'level', SD.P(trophies[0][1], tx, ty, tyaw), f'{key}/trophy/{n}')
                 for n in range(SD.TROPHY_SLOTS)]  # 0.18.0 #7: five trophy displays, every kind must fit each
        if key in SD.BENCH_AT:  # 0.19.0: the builder workbench at the ledger camps (the lairs have their own builder)
            jobs.append(('bench', [('HW_BuilderCamp', 'Builder workbench', 1.0)], False, SD.BENCH_AT[key], f'{key}/bench/0'))
        for n, (ed, label, sc, p, cost) in enumerate(SD.DECOR.get(key, [])):  # 0.26.0 the building bench's decor
            jobs.append(('decor', [(ed, label, sc)], False, dict(p, ed=ed), f'{key}/decor/{n}'))
        if key in SD.CROSS_AT:  # 0.26.0 cross-path slots: every other style's element must fit each
            cross = [(ed, label, sc) for k2, (ed, label, sc) in SD.CROSS.items() if k2 != key]
            for n, p in enumerate(SD.CROSS_AT[key][:SD.CROSS_SLOTS]):
                jobs.append(('cross', cross, False, dict(p, ed=cross[0][0]), f'{key}/cross/{n}'))
        for slot, styles, rug, p, k in jobs:
            if check:
                x, y, mul = placed_all.get(k, (None, None, 1.0))
                ok = x is not None and fits(s, ol, solid, placed, dict(p, x=x, y=y), styles, rug, mul)
                print(f'{k}: {"OK" if ok else "PROBLEM"} {x},{y} x{mul}')
                bad += not ok
                if ok:
                    placed.append((dict(p, tag=k), biggest(styles, dict(p, x=x, y=y), mul)))
                continue
            if k in placed_all:  # 0.18.0: a slot that still fits keeps its spot (new slots never move old ones)
                x, y, mul = placed_all[k]
                if fits(s, ol, solid, placed, dict(p, x=x, y=y), styles, rug, mul):
                    placed.append((dict(p, tag=k), biggest(styles, dict(p, x=x, y=y), mul)))
                    print(f'{k}: kept ({x},{y}) x{mul}')
                    continue
            best = None
            for mul in (1.0, 0.85, 0.7, 0.6, 0.5, 0.42):  # every style scaled down together until one spot fits them all
                for rad in range(0, 700, 10):
                    n = max(1, int(2 * math.pi * rad / 15)) if rad else 1
                    for i in range(n):
                        a = 2 * math.pi * i / n
                        q = dict(p, x=round(p['x'] + rad * math.cos(a)), y=round(p['y'] + rad * math.sin(a)))
                        if fits(s, ol, solid, placed, q, styles, rug, mul):
                            best = q
                            break
                    if best:
                        break
                if best:
                    break
            if not best:
                print(f'{k}: no clear spot near ({p["x"]},{p["y"]})')
                bad += 1
                continue
            placed_all[k] = (best['x'], best['y'], mul)
            placed.append((dict(best, tag=k), biggest(styles, best, mul)))
            print(f'{k}: ({best["x"]},{best["y"]}) x{mul} moved {math.hypot(best["x"] - p["x"], best["y"] - p["y"]):.0f}')
    if not check:
        json.dump(placed_all, open(SL.PLACED_PATH, 'w'), indent=0, sort_keys=True)
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()

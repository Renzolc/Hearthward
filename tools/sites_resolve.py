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
"""Resolve every editor ID used by esp/sites_data.py into esp/sites_ids.json.

usage: sites_resolve.py <esmindex.json>
esmindex.json maps EDID -> [{t: type, id: 'XXXXXXXX' (load-order id, 00 Skyrim, 01 Update, 02 DLC...), p: plugin,
m: model, b: bounds}] for Skyrim.esm, Update.esm, Dawnguard.esm, HearthFires.esm and Dragonborn.esm.
Own records (HW_*) resolve to their planned FormID in Renzo-Hearthward.esp.
"""
import json, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'esp'))
import sites_data as SD

PREF = ['Skyrim.esm', 'Update.esm', 'Dawnguard.esm', 'HearthFires.esm', 'Dragonborn.esm']
OWN_EXISTING = {'HW_Deco_SilverBowl01': 0x900, 'HW_Deco_GlazedPot02Nordic': 0x902}


def own_ids():
    out = dict(OWN_EXISTING)
    for s in SD.SITES:
        b = SD.BLOCK[s['key']]
        out[s['board']['edid']] = b + SD.OFF['board']
        if s.get('chest'):
            out[s['chest']['edid']] = b + SD.OFF['chest']
        for i, t in enumerate(s['trophies']):
            out[t['edid']] = b + SD.OFF['misc'] + i
        for i, st in enumerate(s['stations']):
            out[st['edid']] = b + SD.OFF['station'] + i
    return out


def wanted():
    w = {}
    def add(ed, types=None, why=''):
        w.setdefault(ed, set()).add(why)
    for s in SD.SITES:
        add(s['board']['model_of'], why='model')
        if s.get('chest'):
            add(s['chest']['model_of'], why='model')
        for st in s['stations']:
            add(st['model_of'], why='model')
        for t in s['trophies']:
            add(t['model_of'], why='model')
        for ed, n, p in s['offer']:
            add(ed, why='item')
        for k, ed, p in s['kill_points']:
            add(ed, why=k)
        for u in s['upgrades']:
            for ed, n in u['cost']:
                add(ed, why='item')
            for p in u['pieces']:
                add(p['ed'], why='piece')
            e = u['effect']
            if e and e[0] == 'prov':
                for ed, n in e[1]:
                    add(ed, why='item')
        for q in s['quests']:
            if q.get('npc'):
                add(q['npc'][0], why='npc')
            for st in q['steps']:
                t = st[0]
                if t == 'offer':
                    for ed, n in st[1]:
                        add(ed, why='item')
                elif t == 'kill':
                    add(st[2], why=st[1])
                elif t == 'visit':
                    for ed in st[1]:
                        add(ed, why='lctn')
                elif t == 'visitkw':
                    add(st[1], why='kw')
                elif t == 'activate':
                    for ed in st[1]:
                        add(ed, why='acti')
            for r in q['reward']:
                if r[0] == 'prov':
                    for ed, n in r[1]:
                        add(ed, why='item')
                elif r[0] == 'item':
                    add(r[1], why='item')
        for u in s['uniques'].values():
            add(u['base'], why='npc')
        add(s['companion']['base'], why='npc')
    for rows in SD.TRANSMUTE.values():
        for a, n, b, m in rows:
            add(a, why='item')
            add(b, why='item')
    for ed, name in SD.MARKER.values():
        add(ed, why='model')
    for ed in getattr(SD, 'EXTRA_EDIDS', []):  # 0.17.0 planned features
        add(ed, why='extra')
    return w


def main(index_path):
    X = json.load(open(index_path))
    XL = {k.lower(): v for k, v in X.items()}
    own = own_ids()
    out, missing = {}, []
    for ed, why in sorted(wanted().items()):
        if ed in own:
            out[ed] = dict(p='Renzo-Hearthward.esp', id=own[ed], t='OWN', m='', b=[0] * 6)
            continue
        if '\\' in ed:
            continue  # a literal model path
        es = X.get(ed) or XL.get(ed.lower())
        if not es:
            missing.append(f'{ed} ({",".join(sorted(why))})')
            continue
        es = sorted(es, key=lambda e: PREF.index(e['p']) if e['p'] in PREF else 9)
        e = es[0]
        out[ed] = dict(p=e['p'], id=int(e['id'], 16) & 0xFFFFFF, t=e['t'], m=e.get('m', ''), b=e.get('b', [0] * 6))
    path = os.path.join(os.path.dirname(__file__), '..', 'esp', 'sites_ids.json')
    json.dump(out, open(path, 'w'), indent=0, sort_keys=True)
    print(f'{len(out)} resolved -> {os.path.normpath(path)}; {len(missing)} missing')
    for m in missing:
        print('  MISSING', m)
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))

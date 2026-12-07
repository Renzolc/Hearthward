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
"""0.21.0 permanent bases: plugin records (anchors, player-house locations, resident packages, the residents quest,
the compound recipes and their GLOBs; 0.22.0: the Walls and Keep recipes, the portal stone). Called by esp/build_esp.py with B = the build_esp module. Data in
esp/base_data.py; the package bodies are copied from the vanilla packages in esp/base_packs.json (only the location
changes: near the slot's anchor reference instead of the editor location)."""
import json
import struct
from pathlib import Path

import base_data as BD
import sites_records as SR

PACKS = json.loads((Path(__file__).resolve().parent / 'base_packs.json').read_text())


def anchor_refs(B):
    """Persistent XMarkerHeading refs in the holding cell; the DLL moves one to each base's centre."""
    return [B.refr(BD.BLOCK['anchor'] + n, f'HW_BaseAnchor{n + 1}', BD.XMARKER_HEADING, (-300.0 * (n + 1), -300.0, 0.0)) for n in range(BD.SLOTS)]


def lctn(B, n):
    kws = [BD.KW_PLAYER_HOUSE, BD.KW_DWELLING]
    return B.record('LCTN', B.OWN | (BD.BLOCK['loc'] + n), [
        B.sub('EDID', B.z(f'HW_BaseLocation{n + 1}')), B.sub('FULL', B.z('Hearthward Base')),
        B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws))])


def pack(B, kind, n):
    edid, _, radius = BD.PACK_TEMPLATES[kind]
    subs = []
    for tag, hx in PACKS[edid]['subs']:
        data = bytes.fromhex(hx)
        if tag == 'EDID':
            data = B.z(f'HW_Base{kind.capitalize()}{n + 1}')
        elif tag == 'PLDT':
            data = struct.pack('<iIi', 0, B.OWN | (BD.BLOCK['anchor'] + n), radius)  # near reference: the slot's anchor
        subs.append(B.sub(tag, data))
    assert sum(1 for t, _ in PACKS[edid]['subs'] if t == 'PLDT') == 1, edid
    return B.record('PACK', B.OWN | (BD.BLOCK['pack_' + kind] + n), subs)


ALIAS_FLAGS = 0x2 | 0x200 | 0x400 | 0x10000  # optional, allow reserved, protected, allow cleared


def residents_quest(B):
    subs = [B.sub('EDID', B.z('HW_Residents')), B.sub('FULL', B.z('Hearthward Residents')),
            B.sub('DNAM', struct.pack('<HBBII', 0x1, BD.QUEST_PRIORITY, 0, 0, 0)),  # start game enabled, priority 95, no journal type
            B.sub('NEXT', b'')]
    n = BD.SLOTS * BD.ALIASES_PER_SLOT
    subs += [B.sub('ANAM', struct.pack('<I', n))]
    for a in range(n):
        slot, k = divmod(a, BD.ALIASES_PER_SLOT)
        name = 'Spouse' if k == 0 else f'Child{k}' if k <= BD.KIDS else f'Follower{k - BD.KIDS}'
        subs += [B.sub('ALST', struct.pack('<I', a)), B.sub('ALID', B.z(f'Base{slot + 1}{name}')), B.sub('FNAM', struct.pack('<I', ALIAS_FLAGS))]
        for kind in ('sleep', 'eat', 'sandbox'):  # alias packages run in this order: sleep at night, supper, then sandbox
            subs.append(B.sub('ALPC', struct.pack('<I', B.OWN | (BD.BLOCK['pack_' + kind] + slot))))
        subs += [B.sub('VTCK', struct.pack('<I', 0)), B.sub('ALED', b'')]
    return B.record('QUST', B.OWN | BD.BLOCK['quest'], subs)


def main_quest(B):
    stages = [((i + 1) * 10, f'{t}: {x}', False) for i, (t, x) in enumerate(BD.CHAIN)]
    stages.append(((len(BD.CHAIN) + 1) * 10, 'The road is walked: every site of mine stands and my staff keep it.', True))
    objs = [((i + 1) * 10, x, None) for i, (t, x) in enumerate(BD.CHAIN)]
    return B.qust(BD.MAIN_QUEST, 'HW_MainQuest', 'The Hearthward Road', stages, objs, [], hidden=True)


def camp_road(B):  # 0.29.0
    stages = [((i + 1) * 10, f'{t}: {x}', False) for i, (t, x) in enumerate(BD.CAMP_ROAD)]
    stages.append(((len(BD.CAMP_ROAD) + 1) * 10, 'My base stands as I built it, piece by piece.', True))
    objs = [((i + 1) * 10, x, None) for i, (t, x) in enumerate(BD.CAMP_ROAD)]
    return B.qust(BD.CAMP_QUEST, 'HW_CampRoad', 'The Hearthward Road', stages, objs, [], hidden=True)


def home_quest(B):  # 0.31.0
    objs = [(i, t, 0) for i, t in BD.HOME_OBJECTIVES]
    return B.qust(BD.HOME['quest'], 'HW_HomeDefense', 'Defend Your Home', BD.HOME_STAGES, objs, ['Home'])


def records(B):
    out = dict(LCTN=[lctn(B, n) for n in range(BD.SLOTS)], PACK=[], QUST=[residents_quest(B), main_quest(B), camp_road(B), home_quest(B)], GLOB=[], MISC=[], COBJ=[], ACTI=[], MGEF=[], SPEL=[])
    for kind in ('sleep', 'eat', 'sandbox'):
        out['PACK'] += [pack(B, kind, n) for n in range(BD.SLOTS)]
    G = {e: BD.glob_id(i) for i, e in enumerate(BD.ALL_GLOBS)}
    out['GLOB'] = [B.glob(f, e) for e, f in G.items()]
    import sites_data as SD
    for i, (edid, name, model, comps, g, conds) in enumerate(BD.ALL_RECIPES):
        tok = BD.token_id(i)
        out['MISC'].append(B.token(tok, edid, name, model))
        cc = [(SR.vid(e), c) for e, c in comps]  # 0.25.0: no gold (the slay objective is HW_ObjBase<i>)
        out['GLOB'].append(B.glob(SD.OBJ_BLOCK['base_ok'] + i, f'HW_ObjBase{i}'))
        subs = [B.sub('EDID', B.z('HW_Recipe_' + edid[7:])), B.sub('COCT', struct.pack('<I', len(cc)))]
        subs += [B.sub('CNTO', struct.pack('<Ii', f, c)) for f, c in cc]
        subs += [B.ctda(B.OWN | G[gl], op, v) for gl, op, v in conds]
        subs.append(B.ctda(B.OWN | (SD.OBJ_BLOCK['base_ok'] + i), 0, 1))
        subs += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | BD.cobj_id(i), subs))
    pt = BD.PORTAL  # 0.22.0 #6: the portal stone (no script: the DLL handles its activation)
    ids = json.loads((Path(__file__).resolve().parent / 'base_ids.json').read_text())
    out['ACTI'].append(B.acti(BD.BLOCK2['portal'], pt['edid'], pt['name'], pt['model'], tuple(ids[pt['model_of']]['b']), pt['verb']))
    # 0.23.0 #13 Horse's Rest: two buff effects and the ability the DLL puts on your horse
    hr = BD.BLOCK3['horse_mgef']
    out['MGEF'] = [B.buff_mgef(hr + k, e, n, av, d) for k, (e, n, av, _, d) in enumerate(BD.HORSE_REST)]
    out['SPEL'] = [B.ability(BD.BLOCK3['horse_spell'], 'HW_HorseRest', "Horse's Rest", 'Rested at camp: more stamina, faster stamina regeneration.',
                             [(hr + k, m) for k, (_, _, _, m, _) in enumerate(BD.HORSE_REST)])]
    # 0.31.0 home defense: Hearth Defended (a won raid at tier V) and Recovering (a spouse hurt in a raid)
    h = BD.HOME
    out['MGEF'] += [B.buff_mgef(h['buff_mgef'], 'HW_HearthDefended_Damage', 'Hearth Defended', 154, 'Attacks do 10% more damage.'),
                    B.buff_mgef(h['recover_mgef'], 'HW_Recovering_Heal', 'Recovering', 155, 'Health regenerates 50% slower.', detrimental=True)]
    out['SPEL'] += [B.ability(h['buff_spell'], 'HW_HearthDefended', 'Hearth Defended', 'You held your home against a raid: at home your attacks do 10% more damage for a day.',
                              [(h['buff_mgef'], 0.1)]),
                    B.ability(h['recover_spell'], 'HW_Recovering', 'Recovering', 'Hurt defending the home: health regenerates 50% slower for a week.',
                              [(h['recover_mgef'], 50)])]
    return out

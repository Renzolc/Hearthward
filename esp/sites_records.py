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
"""ESP records of the Site Ledgers (0.10.0+), built from esp/sites_data.py + esp/sites_ids.json.

Called by esp/build_esp.py: records(B) with B = the build_esp module (record helpers). Only the sites in
sites_data.ENABLED get records, so each version adds one site's block (see the FormID map in sites_data.OFF).
"""
import json
from pathlib import Path

import sites_data as SD

IDS = json.loads((Path(__file__).resolve().parent / 'sites_ids.json').read_text())

# MGEF descriptions; <mag> is filled in by the game.
PHRASE = {
    'AlchemyMod': 'Potions you make are <mag>% stronger.', 'AlterationMod': 'Alteration spells cost <mag>% less.',
    'AlterationPM': 'Alteration spells are <mag>% stronger.', 'AttackDamageMult': 'Melee and bow damage +<mag>%.',
    'BlockMod': 'Blocking is <mag>% more effective.', 'CarryWeight': 'Carry weight +<mag>.',
    'ConjurationMod': 'Conjuration spells cost <mag>% less.', 'ConjurationPM': 'Conjuration spells are <mag>% stronger.',
    'DamageResist': 'Armor rating +<mag>.', 'HealRateMult': 'Health regenerates <mag>% faster.', 'Health': 'Health +<mag>.',
    'HeavyArmorMod': 'Heavy armor rating +<mag>%.', 'IllusionMod': 'Illusion spells cost <mag>% less.',
    'LightArmorMod': 'Light armor rating +<mag>%.', 'LockpickingMod': 'Locks are <mag>% easier to pick.', 'Magicka': 'Magicka +<mag>.',
    'MagickaRateMult': 'Magicka regenerates <mag>% faster.', 'MarksmanMod': 'Bows do <mag>% more damage.',
    'OneHandedMod': 'One-handed weapons do <mag>% more damage.', 'PickpocketMod': 'Pickpocketing is <mag>% easier.',
    'PoisonResist': 'Resist Poison +<mag>%.', 'ResistDisease': 'Resist Disease +<mag>%.', 'ResistFire': 'Resist Fire +<mag>%.',
    'ResistFrost': 'Resist Frost +<mag>%.', 'ResistMagic': 'Resist Magic +<mag>%.', 'ResistShock': 'Resist Shock +<mag>%.',
    'RestorationMod': 'Restoration spells cost <mag>% less.', 'RestorationPM': 'Restoration spells are <mag>% stronger.',
    'SmithingMod': 'Smithing improvements are <mag>% better.', 'SneakMod': 'Sneaking is <mag>% better.',
    'SpeechcraftMod': 'Prices are <mag>% better.', 'SpeedMult': 'You move <mag>% faster.', 'Stamina': 'Stamina +<mag>.',
    'StaminaRateMult': 'Stamina regenerates <mag>% faster.', 'TwoHandedMod': 'Two-handed weapons do <mag>% more damage.',
}
assert set(PHRASE) <= set(SD.AV)

MARKER = SD.MARKER  # trail marker model (editor ID of a vanilla form whose model it borrows), name


def ident(s):
    return ''.join(c for c in s if c.isalnum())


LITERAL_BOUNDS = (-40, -8, 0, 40, 8, 90)  # a model given as a path (War's Muster Roll counter hanger): generic bounds


def model(ed):
    if ed.lower().endswith('.nif'):
        return ed  # a vanilla mesh path used directly (no form of its own to borrow from)
    m = IDS[ed]['m']
    assert m, ed
    return m


def bounds(ed):
    if ed.lower().endswith('.nif'):
        return LITERAL_BOUNDS
    return tuple(int(v) for v in IDS[ed]['b'])


def mgef_ids(s):
    """{(label, av): local id} for one site (check() sorted them into s['_mgefs'])."""
    base = SD.BLOCK[s['key']] + SD.OFF['mgef']
    return {k: base + i for i, k in enumerate(s['_mgefs'])}


def slot_entries(s):
    """Per upgrade-buff slot: the (label, av) effects of the slot's SPEL (union over the upgrades that fill it)."""
    out = {}
    for u in s['upgrades']:
        e = u['effect']
        if e and e[0] == 'upbuff':
            lst = out.setdefault(e[1], [])
            for l, a, m in e[2]:
                if (l, a) not in lst:
                    lst.append((l, a))
    return out


def stage_list(q):
    st = [(10 * (i + 1), step[-2], False) for i, step in enumerate(q['steps'])]
    return st + [(100, q['done'], True)]


def site_records(B, s):
    b = SD.BLOCK[s['key']]
    o = SD.OFF
    k = ident(s['short'])
    out = dict(MGEF=[], SPEL=[], ACTI=[], MISC=[], CONT=[], QUST=[])
    bd = s['board']
    out['ACTI'].append(B.acti(b + o['board'], bd['edid'], bd['name'], model(bd['model_of']), bounds(bd['model_of']), bd['verb']))
    med, mname = MARKER[s['key']]
    out['ACTI'].append(B.acti(b + o['marker'], f'HW_{k}TrailMarker', mname, model(med), bounds(med), 'Examine'))
    for i, st in enumerate(s['stations']):
        out['ACTI'].append(B.acti(b + o['station'] + i, st['edid'], st['name'], model(st['model_of']), bounds(st['model_of']), st['verb']))
    for i, t in enumerate(s['trophies']):
        out['MISC'].append(B.misc(b + o['misc'] + i, t['edid'], t['name'], model(t['model_of']), bounds(t['model_of']), t['value'], 1.0))
    if s.get('chest'):
        c = s['chest']
        out['CONT'].append(B.record('CONT', B.OWN | (b + o['chest']), [
            B.sub('EDID', B.z(c['edid'])), B.sub('OBND', B.struct.pack('<6h', *bounds(c['model_of']))), B.sub('FULL', B.z(c['name'])),
            B.sub('MODL', B.z(model(c['model_of']))), B.sub('DATA', B.struct.pack('<Bf', 0, 0.0))]))
    ids = mgef_ids(s)
    for (label, av), fid in ids.items():
        out['MGEF'].append(B.buff_mgef(fid, f'HW_{k}_{ident(label)}_{av}', label, SD.AV[av], PHRASE[av]))
    pts = s['points']
    for r, effs in enumerate(s['rank_buffs']):
        desc = f"{s['title']} rank {r + 1} ({s['ranks'][r + 1]}), while rested there: " + ' '.join(PHRASE[a].replace('<mag>', str(m)) for _, a, m in effs)
        out['SPEL'].append(B.ability(b + o['rank'] + r, f'HW_{k}Rank{r + 1}', f"{s['title']}: {s['ranks'][r + 1]}", desc,
                                     [(ids[(l, a)], m) for l, a, m in effs]))
    for qi, q in enumerate(s['quests']):
        buffs = [r for r in q['reward'] if r[0] == 'buff']
        if buffs:
            label = buffs[0][3]
            desc = f"{q['name']} ({s['title']}), while rested there: " + ' '.join(PHRASE[r[1]].replace('<mag>', str(r[2])) for r in buffs)
            out['SPEL'].append(B.ability(b + o['reward'] + qi, f'HW_{k}Reward{qi + 1}', label, desc, [(ids[(r[3], r[1])], r[2]) for r in buffs]))
    for slot, ents in sorted(slot_entries(s).items()):
        # Magnitudes here are the strongest upgrade's; the DLL sets them to what is built before adding the spell.
        best = {}
        for u in s['upgrades']:
            e = u['effect']
            if e and e[0] == 'upbuff' and e[1] == slot:
                best.update({(l, a): m for l, a, m in e[2]})
        names = [u['name'] for u in s['upgrades'] if u['effect'] and u['effect'][0] == 'upbuff' and u['effect'][1] == slot]
        out['SPEL'].append(B.ability(b + o['upbuff'] + slot, f'HW_{k}Upgrade{slot + 1}', names[-1],
                                     f"{s['title']} upgrade ({' / '.join(names)}), while rested there.", [(ids[e], best[e]) for e in ents]))
    for qi, q in enumerate(s['quests']):
        objs = [(10 * (i + 1), step[-1], 0 if step[0] == 'unique' else None) for i, step in enumerate(q['steps'])]
        aliases = ['Trail'] if any(st[0] == 'unique' for st in q['steps']) else []
        out['QUST'].append(B.qust(b + o['quest'] + qi, f'HW_{k}Q{qi + 1}_{ident(q["name"])}', q['name'], stage_list(q), objs, aliases))
    return out


def records(B):
    """{group tag: [records]} for every enabled site (plus the shared Wayfarer's Rest once the Caravan is in)."""
    errs = SD.check()
    assert not errs, errs
    out = dict(MGEF=[], SPEL=[], ACTI=[], MISC=[], CONT=[], QUST=[])
    for key in SD.ENABLED:
        for tag, recs in site_records(B, SD.site(key)).items():
            out[tag] += recs
    if 'Caravan' in SD.ENABLED:
        w = SD.WAYFARER
        out['MGEF'] += [B.buff_mgef(f, f'HW_Wayfarer_{ident(n.split(":")[-1])}', n, SD.AV[av], PHRASE[av]) for f, n, av, m in w['effects']]
        out['SPEL'].append(B.ability(w['spell'], 'HW_CampBuff_WayfarersRest', w['name'], w['desc'], [(f, m) for f, n, av, m in w['effects']]))
    # 0.18.0 planned features (PF_BLOCK): the shared trophy-wall rested spell and one follow-up QUST per site
    pf = SD.PF_BLOCK
    av, per = SD.TROPHY_BONUS
    out['MGEF'].append(B.buff_mgef(pf['trophy_mgef'], f'HW_TrophyWall_{av}', 'Trophy Wall', SD.AV[av], PHRASE[av]))
    out['SPEL'].append(B.ability(pf['trophy_spell'], 'HW_TrophyWall', 'Trophy Wall',
                                 f"Trophies mounted at the site you rested at: {PHRASE[av].replace('<mag>', str(per))} per trophy (the DLL sets the total).",
                                 [(pf['trophy_mgef'], per)]))
    for n, key in enumerate(SD.ENABLED):
        q = SD.FOLLOWUP[key]
        k = ident(SD.site(key)['short'])
        objs = [(10 * (i + 1), step[-1], None) for i, step in enumerate(q['steps'])]
        out['QUST'].append(B.qust(pf['followup_quest'] + n, f'HW_{k}Q6_{ident(q["name"])}', q['name'], stage_list(q), objs, []))
    for tag, recs in out.items():
        for r in recs:
            fid = int.from_bytes(r[12:16], 'little') & 0xFFFFFF
            assert 0x800 <= fid <= 0xFFF, hex(fid)
    return out


def chest_refs():
    """[(local id, edid, base local id)] persistent site chests for HW_HoldingCell (camps with storage='chest')."""
    out = []
    for key in SD.ENABLED:
        site = SD.site(key)
        if site['storage'] == 'chest':
            b = SD.BLOCK[key]
            assert len(site['_mgefs']) <= SD.OFF['chestref'] - SD.OFF['mgef'], key  # effects stop below the chest ref
            out.append((b + SD.OFF['chestref'], f"{site['chest']['edid']}Ref", b + SD.OFF['chest']))
    return out

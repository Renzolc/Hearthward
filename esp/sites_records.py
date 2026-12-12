# Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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
    'DamageResist': 'Armor rating +<mag>.', 'DestructionMod': 'Destruction spells cost <mag>% less.',
    'DestructionPM': 'Destruction spells are <mag>% stronger.', 'EnchantingMod': 'Enchantments you make are <mag>% stronger.',
    'IllusionPM': 'Illusion spells are <mag>% stronger.', 'HealRateMult': 'Health regenerates <mag>% faster.', 'Health': 'Health +<mag>.',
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
    out = dict(MGEF=[], SPEL=[], ACTI=[], MISC=[], CONT=[], QUST=[], GLOB=[], ALCH=[], COBJ=[], FURN=[], LIGH=[])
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
    season_recipe_records(B, out)  # 0.18.1 #5 and #11
    instance_records(B, out)       # 0.19.0 lair specialization core
    decor_records(B, out)          # 0.26.0 the building bench: decor and cross-path elements
    for tag, recs in out.items():
        for r in recs:
            fid = int.from_bytes(r[12:16], 'little') & 0xFFFFFF
            assert 0x800 <= fid <= 0xFFF, hex(fid)
    return out


TIMED = {'DamageResist': 'Armor rating +<mag> for <dur> seconds.', 'Stamina': 'Stamina +<mag> for <dur> seconds.',
         'CarryWeight': 'Carry weight +<mag> for <dur> seconds.'}


def timed_mgef(B, fid, edid, name, av):
    """A fire-and-forget value modifier on self, for the recipe consumables (recover, no area, timed)."""
    desc = TIMED.get(av, PHRASE[av].rstrip('.') + ' for <dur> seconds.')
    return B.record('MGEF', B.OWN | fid, [B.sub('EDID', B.z(edid)), B.sub('FULL', B.z(name)),
                                          B.sub('DATA', B.mgef_data(0x2 | 0x800, 0, SD.AV[av], 1, 0)), B.sub('DNAM', B.z(desc))])


def vid(ed):
    d = IDS[ed]
    assert d['p'] == 'Skyrim.esm', ed  # recipes use Skyrim.esm forms only (no new masters)
    return d['id']


def season_recipe_records(B, out):
    sb = SD.SEASON_BLOCK
    for n, (name, label, (av, mag), extra) in enumerate(SD.SEASONS):
        out['MGEF'].append(B.buff_mgef(sb['mgef'] + n, f'HW_Season{name}_{av}', label, SD.AV[av], PHRASE[av]))
        desc = f"{name}, rested at a Hearthward site: {PHRASE[av].replace('<mag>', str(mag))}" + (f' {extra}' if extra else '')
        out['SPEL'].append(B.ability(sb['spell'] + n, f'HW_Season{name}', label, desc, [(sb['mgef'] + n, mag)]))
    out['GLOB'].append(B.glob(sb['site_here'], 'HW_SiteHere'))
    own = {av: sb['recipe_mgef'] + i for i, (av, lbl) in enumerate(SD.recipe_mgefs())}
    for av, fid in own.items():
        out['MGEF'].append(timed_mgef(B, fid, f'HW_RecipeFx_{av}', {'DamageResist': 'Rune-Etched Plate', 'Stamina': 'Rations of the Line'}.get(av, 'Site Recipe'), av))
    for i, (key, edid, name, model_of, food, count, value, comps, effs) in enumerate(SD.RECIPES):
        flags = 0x1 | (0x2 if food else 0)  # manual value (+ food)
        enit = B.struct.pack('<IIIfI', value, flags, 0, 0.0, 0x000CAF94 if food else 0)
        subs = [B.sub('EDID', B.z(edid)), B.sub('OBND', B.struct.pack('<6h', *bounds(model_of))), B.sub('FULL', B.z(name)),
                B.sub('KSIZ', B.struct.pack('<I', 1)), B.sub('KWDA', B.struct.pack('<I', vid('VendorItemFood' if food else 'VendorItemPotion'))),
                B.sub('MODL', B.z(model(model_of))), B.sub('DATA', B.struct.pack('<f', 0.2 if food else 0.1)), B.sub('ENIT', enit)]
        for e, mag, dur in effs:
            fid = vid(e) if e in SD.VANILLA_MGEFS else B.OWN | own[e]
            subs += [B.sub('EFID', B.struct.pack('<I', fid)), B.sub('EFIT', B.struct.pack('<fII', float(mag), 0, dur))]
        alch, cobj = SD.recipe_ids(i)
        out['ALCH'].append(B.record('ALCH', B.OWN | alch, subs))
        here = SD.RECIPE_HUNTER if key == 'Hunter' else SD.ENABLED.index(key) + 1
        csubs = [B.sub('EDID', B.z(f'HW_Recipe_{edid[3:]}')), B.sub('COCT', B.struct.pack('<I', len(comps)))]
        csubs += [B.sub('CNTO', B.struct.pack('<Ii', vid(c), k)) for c, k in comps]
        csubs += [B.ctda(B.OWN | sb['site_here'], 0, here),
                  B.sub('CNAM', B.struct.pack('<I', B.OWN | alch)), B.sub('BNAM', B.struct.pack('<I', vid('CraftingCookpot'))),
                  B.sub('NAM1', B.struct.pack('<H', count))]
        out['COBJ'].append(B.record('COBJ', B.OWN | cobj, csubs))


ROMAN = ['0', 'I', 'II', 'III', 'IV', 'V']
OLD_KIT = {  # the old camp bundle materials (esp/build_esp.bundle_records), paid again to dedicate a neutral camp
    'Hunter': [(0x000DB5D2, 6), (0x000800E4, 6), (0x0006F993, 4), (0x0005ACE4, 1)],  # 0.53.0: 2 more leather, no wolf pelts
    'War': [(0x000DB5D2, 6), (0x00034CD6, 6), (0x0005ACE4, 6), (0x0005ACE5, 4), (0x0006F993, 6)],
    'Roost': [(0x000DB5D2, 4), (0x00034CD6, 6), (0x0005ACE4, 2), (0x00034CDD, 4), (0x0003AD76, 2), (0x0006F993, 4)],
    'Caravan': [(0x000DB5D2, 6), (0x00034CD6, 8), (0x0005ACE4, 4), (0x0006F993, 10), (0x0004B0BA, 5)]}
STYLE_NAME = {'Hunter': "Hunter's Camp", 'War': 'War Camp', 'Roost': 'Night Roost', 'Caravan': "Nomad's Caravan", 'Arcane': 'Arcane Camp'}


def instance_records(B, out):
    """0.19.0: the camp builder workbench, upgrade and dedication recipes, bench GLOBs, unlock quests, the neutral camp."""
    ib = SD.INST_BLOCK
    src = json.loads((Path(__file__).resolve().parent / 'furniture_src.json').read_text())
    out['FURN'].append(B.builder_furn(dict(id=ib['bench_furn'], edid='HW_BuilderCamp', name='Builder Workbench',
                                           model='_BYOH\\Furniture\\CraftingWorkbench01.nif'), src))
    G = lambda off: B.OWN | off
    out['GLOB'] += [B.glob(ib['bench_site'], 'HW_BenchSite'), B.glob(ib['bench_rank'], 'HW_BenchRank'),
                    B.glob(ib['free_slots'], 'HW_FreeSlots', 1.0), B.glob(ib['has_neutral'], 'HW_HasNeutral')]
    out['GLOB'] += [B.glob(ib['bench_built'] + b, f'HW_BenchBuilt{b}') for b in range(12)]
    out['GLOB'] += [B.glob(SD.unlocked_id(n), f'HW_Unlocked_{t}') for n, t in enumerate(SD.CAMP_TYPES)]
    out['GLOB'] += [B.glob(SD.owns_id(n), f'HW_Owns_{t}') for n, t in enumerate(SD.CAMP_TYPES)]
    out['GLOB'].append(B.glob(ib['neutral_glob'], 'HW_CampUp_Neutral'))
    out['GLOB'] += [B.glob(SD.OBJ_BLOCK['up_ok'] + b, f'HW_ObjUp{b}') for b in range(12)]  # 0.25.0
    out['GLOB'] += [B.glob(SD.OBJ_BLOCK['ded_ok'] + n, f'HW_ObjDedicate_{t}') for n, t in enumerate(SD.CAMP_TYPES)]
    for i, key in enumerate(SD.ENABLED):
        st = SD.site(key)
        for b, u in enumerate(st['upgrades']):
            n = i * 12 + b
            mo = next((model(p['ed']) for p in u['pieces'] if p['ed'] in IDS and IDS[p['ed']]['m']), 'Clutter\\Containers\\MiscSackLarge.nif')
            out['MISC'].append(B.token(ib['up_token'] + n, f'HW_Tok_Up_{ident(st["short"])}{b}', f"{u['name']} (rank {ROMAN[u['rank']]})", mo))
            comps = [(vid(e), c) for e, c in u['cost']]  # 0.25.0: no gold (the slay objective is HW_ObjUp<b>)
            subs = [B.sub('EDID', B.z(f'HW_Recipe_Up_{ident(st["short"])}{b}')), B.sub('COCT', B.struct.pack('<I', len(comps)))]
            subs += [B.sub('CNTO', B.struct.pack('<Ii', f, c)) for f, c in comps]
            subs += [B.ctda(G(ib['bench_site']), 0, i + 1), B.ctda(G(ib['bench_rank']), 3, u['rank']), B.ctda(G(ib['bench_built'] + b), 0, 0)]
            subs.append(B.ctda(G(SD.OBJ_BLOCK['up_ok'] + b), 0, 1))
            subs += [B.sub('CNAM', B.struct.pack('<I', B.OWN | (ib['up_token'] + n))), B.sub('BNAM', B.struct.pack('<I', B.OWN | B.KYWD_BUILDER)),
                     B.sub('NAM1', B.struct.pack('<H', 1))]
            out['COBJ'].append(B.record('COBJ', B.OWN | (ib['up_cobj'] + n), subs))
    for n, t in enumerate(SD.CAMP_TYPES):
        out['MISC'].append(B.token(ib['ded_token'] + n, f'HW_Tok_Dedicate_{t}', f'Dedicate this camp: {STYLE_NAME[t]}', 'Clutter\\Containers\\MiscSackLarge.nif'))
        comps = OLD_KIT[t] if t in OLD_KIT else [(vid(e), c) for e, c in SD.ARCANE_DEDICATE]  # 0.25.0: no gold (HW_ObjDedicate_<t>)
        subs = [B.sub('EDID', B.z(f'HW_Recipe_Dedicate_{t}')), B.sub('COCT', B.struct.pack('<I', len(comps)))]
        subs += [B.sub('CNTO', B.struct.pack('<Ii', f, c)) for f, c in comps]
        subs += [B.ctda(G(ib['bench_site']), 0, SD.BENCH_NEUTRAL), B.ctda(G(SD.unlocked_id(n)), 0, 1)]
        subs.append(B.ctda(G(SD.OBJ_BLOCK['ded_ok'] + n), 0, 1))
        if t == 'Hunter':
            subs.append(B.ctda(G(SD.owns_id(n)), 0, 0))  # the Hunter's Camp is a single site (its ledger lives with the camp)
        subs += [B.sub('CNAM', B.struct.pack('<I', B.OWN | (ib['ded_token'] + n))), B.sub('BNAM', B.struct.pack('<I', B.OWN | B.KYWD_BUILDER)),
                 B.sub('NAM1', B.struct.pack('<H', 1))]
        # 0.47.0 (GGMA-196 #17): no "Dedicate this camp: <style>" recipe any more; a style is dedicated from the camp ledger's
        # progression page (src/Building.inl OpenCampLedger) once everything it needs is met. The token stays (the DLL's
        # handler and saved games know it).
        del subs
    for n, (t, edid, name, obj, done) in enumerate(SD.UNLOCK_QUESTS):
        out['QUST'].append(B.qust(SD.unlock_quest_id(n), edid, name, [(10, obj, False), (100, done, True)], [(10, obj, None)], []))
    arcane_records(B, out)
    sack = 'Clutter\\Containers\\MiscSackLarge.nif'
    out['MISC'].append(B.misc(ib['neutral_bundle'], 'HW_Bundle_Neutral', 'Camp Kit', sack, (-19, -26, -28, 18, 29, 41), 60, 6.0))
    nb = B.OWN | ib['neutral_bundle']
    conds = [B.ctda(G(ib['free_slots']), 3, 1, or_next=True), B.ctda(G(ib['has_neutral']), 0, 1),
             B.ctda_fn(47, nb, 4, 1), B.ctda(G(ib['neutral_glob']), 0, 0)]  # (a free slot OR a neutral camp to re-pitch), none carried, none standing
    out['COBJ'].append(B.bundle_recipe(ib['neutral_recipe'], 'HW_Recipe_Bundle_Neutral', ib['neutral_bundle'],
                                       [(vid(e), c) for e, c in SD.NEUTRAL_KIT], conds))
    out['ACTI'].append(B.acti(ib['neutral_kit'], 'HW_CampKit_Neutral', 'Camp Kit', sack, (-19, -26, -28, 18, 29, 41), 'Pack Up'))
    out['CONT'].append(B.record('CONT', B.OWN | ib['neutral_chest'], [
        B.sub('EDID', B.z('HW_NeutralChest')), B.sub('OBND', B.struct.pack('<6h', -34, -22, 0, 34, 22, 36)), B.sub('FULL', B.z('Camp Chest')),
        B.sub('MODL', B.z('Clutter\\Containers\\Chest01\\Chest01.nif')), B.sub('DATA', B.struct.pack('<Bf', 0, 0.0))]))


def decor_records(B, out):
    """0.26.0: per site three decor recipes and one cross-path element recipe per style at the builder workbench."""
    ib, db = SD.INST_BLOCK, SD.DECOR_BLOCK
    G = lambda off: B.OWN | off
    out['GLOB'] += [B.glob(db['cross_ok'] + i, f'HW_CrossOk_{k}') for i, k in enumerate(SD.ENABLED)]
    out['GLOB'] += [B.glob(db['decor_built'] + n, f'HW_DecorBuilt{n}') for n in range(3)]
    out['GLOB'].append(B.glob(db['cross_free'], 'HW_CrossFree'))
    for i, key in enumerate(SD.ENABLED):
        st = SD.site(key)
        for n, (ed, label, sc, p, cost) in enumerate(SD.DECOR[key]):
            k = 3 * i + n
            out['MISC'].append(B.token(db['token'] + k, f'HW_Tok_Decor_{ident(st["short"])}{n}', f'{label} (decor, rank {ROMAN[SD.DECOR_RANKS[n]]})', model(ed)))
            comps = [(vid(e), c) for e, c in cost]
            subs = [B.sub('EDID', B.z(f'HW_Recipe_Decor_{ident(st["short"])}{n}')), B.sub('COCT', B.struct.pack('<I', len(comps)))]
            subs += [B.sub('CNTO', B.struct.pack('<Ii', f, c)) for f, c in comps]
            subs += [B.ctda(G(ib['bench_site']), 0, i + 1), B.ctda(G(ib['bench_rank']), 3, SD.DECOR_RANKS[n]), B.ctda(G(db['decor_built'] + n), 0, 0)]
            subs += [B.sub('CNAM', B.struct.pack('<I', B.OWN | (db['token'] + k))), B.sub('BNAM', B.struct.pack('<I', B.OWN | B.KYWD_BUILDER)),
                     B.sub('NAM1', B.struct.pack('<H', 1))]
            out['COBJ'].append(B.record('COBJ', B.OWN | (db['cobj'] + k), subs))
        ed, label, sc = SD.CROSS[key]
        out['MISC'].append(B.token(db['cross_token'] + i, f'HW_Tok_Cross_{ident(st["short"])}', f'{label} (cross-path: {st["short"]})', model(ed)))
        comps = [(vid(e), c) for e, c in SD.CROSS_COST]
        subs = [B.sub('EDID', B.z(f'HW_Recipe_Cross_{ident(st["short"])}')), B.sub('COCT', B.struct.pack('<I', len(comps)))]
        subs += [B.sub('CNTO', B.struct.pack('<Ii', f, c)) for f, c in comps]
        subs += [B.ctda(G(ib['bench_site']), 3, 1), B.ctda(G(ib['bench_site']), 5, len(SD.ENABLED)),  # a ledger site's bench (not the neutral camp)
                 B.ctda(G(db['cross_ok'] + i), 0, 1), B.ctda(G(db['cross_free']), 3, 1)]
        subs += [B.sub('CNAM', B.struct.pack('<I', B.OWN | (db['cross_token'] + i))), B.sub('BNAM', B.struct.pack('<I', B.OWN | B.KYWD_BUILDER)),
                 B.sub('NAM1', B.struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | (db['cross_cobj'] + i), subs))


def arcane_records(B, out):
    """0.20.0: the Arcane Camp kit, its rested buff and light, school attunement, lair hearts, HW_FreeLairs, HW_BenchLair."""
    ib = SD.INST_BLOCK
    G = lambda off: B.OWN | off
    sack = 'Clutter\\Containers\\MiscSackLarge.nif'
    out['MISC'].append(B.misc(ib['arcane_bundle'], 'HW_Bundle_Arcane', 'Arcane Camp Bundle', sack, (-19, -26, -28, 18, 29, 41), 350, 10.0))
    n = SD.CAMP_TYPES.index('Arcane')
    conds = [B.ctda(G(SD.owns_id(n)), 0, 1), B.ctda_fn(47, B.OWN | ib['arcane_bundle'], 4, 1), B.ctda(G(ib['arcane_glob']), 0, 0)]
    out['COBJ'].append(B.bundle_recipe(ib['arcane_recipe'], 'HW_Recipe_Bundle_Arcane', ib['arcane_bundle'], [(vid(e), c) for e, c in SD.ARCANE_KIT], conds))
    out['ACTI'].append(B.acti(ib['arcane_kit'], 'HW_CampKit_Arcane', 'Arcane Camp Kit', sack, (-19, -26, -28, 18, 29, 41), 'Pack Up'))
    out['GLOB'].append(B.glob(ib['arcane_glob'], 'HW_CampUp_Arcane'))
    ab = SD.ARCANE_BUFF
    for i, (name, av, mag) in enumerate(ab['effects']):
        out['MGEF'].append(B.buff_mgef(ib['arcane_mgef'] + i, f'HW_CampBuffArcane_{av}', name, SD.AV[av], PHRASE[av]))
    out['SPEL'].append(B.ability(ib['arcane_buff'], 'HW_CampBuff_ArcaneRest', ab['name'], ab['desc'],
                                 [(ib['arcane_mgef'] + i, mag) for i, (name, av, mag) in enumerate(ab['effects'])]))
    out['LIGH'].append(B.ligh(ib['arcane_mgef'] + 2, 'HW_ArcaneLight', (170, 140, 255), radius=360))
    out['GLOB'] += [B.glob(ib['free_lairs'], 'HW_FreeLairs'), B.glob(ib['bench_lair'], 'HW_BenchLair')]
    arcane_site = SD.ENABLED.index('Arcane') + 1
    for i, (lair, edid, name, obj, done) in enumerate(SD.ATTUNE):
        out['GLOB'].append(B.glob(ib['attuned'] + i, f'HW_Attuned_{lair}'))
        out['QUST'].append(B.qust(ib['attune_quest'] + i, edid, name, [(10, obj, False), (100, done, True)], [(10, obj, None)], []))
        hl, hname, reagents = SD.HEARTS[i]
        out['MISC'].append(B.token(ib['heart_token'] + i, f'HW_Tok_Heart_{lair}', f'{hname}: raise this camp as a lair', 'Clutter\\SoulGem\\SoulGemGrand01.nif'))
        comps = [(vid(e), c) for e, c in reagents + SD.HEART_COMMON]  # 0.25.0: no gold (HW_ObjHeart_<lair>)
        out['GLOB'].append(B.glob(SD.OBJ_BLOCK['heart_ok'] + i, f'HW_ObjHeart_{lair}'))
        subs = [B.sub('EDID', B.z(f'HW_Recipe_Heart_{lair}')), B.sub('COCT', B.struct.pack('<I', len(comps)))]
        subs += [B.sub('CNTO', B.struct.pack('<Ii', f, c)) for f, c in comps]
        subs += [B.ctda(G(ib['bench_site']), 0, arcane_site), B.ctda(G(ib['bench_rank']), 3, SD.HEART_RANK), B.ctda(G(ib['attuned'] + i), 0, 1),
                 B.ctda(G(ib['free_lairs']), 3, 1), B.ctda(G(SD.OBJ_BLOCK['heart_ok'] + i), 0, 1)]
        subs += [B.sub('CNAM', B.struct.pack('<I', B.OWN | (ib['heart_token'] + i))), B.sub('BNAM', B.struct.pack('<I', B.OWN | B.KYWD_BUILDER)),
                 B.sub('NAM1', B.struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | (ib['heart_cobj'] + i), subs))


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

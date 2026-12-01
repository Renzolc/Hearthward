#!/usr/bin/env python3
"""Write Renzo-Hearthward.esp from scratch: ESL-flagged, master Skyrim.esm only.

File-local IDs (index 01 = this plugin):
  0x800 MGEF / 0x801 SPEL / 0x802 STAT   M0 test lair (kept so older saves resolve; the power is removed on load)
  0x803                                   (retired in 0.2.0: the Hearth Automaton is gone)
  0x804 CELL HW_HoldingCell              interior holding cell for the persistent Lair Storage chest
  0x805 REFR HW_LairStorageRef           persistent chest (shared by all lairs; moved in and out by the DLL)
  0x806 REFR HW_HoldingMarker            XMarker the chest returns to on dismiss
  0x807 CONT HW_LairStorage              chest base (non-respawning, empty)
  0x810-0x813 MGEF  summon effects (Script archetype, no script; the DLL reacts)
  0x820-0x823 SPEL  lesser powers, one per lair
  0x830-0x833 SPEL  sleep buffs (abilities; the DLL adds and removes them in game hours)
  0x840-      MGEF  sleep-buff value modifiers
  0x850-0x853 STAT  HW_Dome<Lair>: the force-field barrier, one per lair (0.3.0: Tentapalooza's sphere
                    Ruse\necrosphere.nif, the 0.1.x look, referenced by path; the DLL scales and tints it)
  0x860-0x863 LIGH  HW_Light<Lair>: lair light in the lair's colour
  0x870-0x873 FURN  HW_Builder<Lair>: the lair builder, a Hearthfire-style crafting workbench disguised as
                    a theme object (Mara's Ledger, Runecarver's Table, Summoning Table, Engineer's Schematic Table)
  0x880       KYWD  HW_LairBuilderKeyword: workbench keyword of the builder recipes (COBJ BNAM)
  0x881-0x886 GLOB  builder state of the lair you are in (the DLL keeps them current; recipe conditions read them)
  0x900-      STAT  HW_Deco_<src>: plain static copies of vanilla clutter meshes (decor only)
  0xA00-      MISC  HW_Tok_*: builder tokens (crafting one = a choice; the DLL applies it and removes the token)
  0xB00-      COBJ  HW_Recipe_*: builder recipes, free (no components), under HW_LairBuilderKeyword
  0xC00       BOOK  HW_SpellTomePocketLair: Spell Tome: Daedric Pocket Lair (teaches the Conjuration lair power)
  0xC01       LVLI  HW_LItemTomePocketLair: the tome; the DLL adds it to court-wizard and Phinis merchant chests
  0xC02       GLOB  HW_TomePocketLairChanceNone: the list's chance none (100 until Conjuration 50; the DLL sets it)
  0xE00-0xE7F       0.7.0 camp bundles (crafted at any tanning rack; the DLL sets the camps up and packs them away):
    0xE00 MISC HW_Bundle_Hunter (Field Manual), 0xE04 COBJ HW_Recipe_Bundle_Hunter, 0xE10 ACTI HW_CampKit_Hunter,
    0xE14 ACTI HW_DryingRack, 0xE16 ALCH HW_Jerky, 0xE20 SPEL HW_CampBuff_HuntersRest (+ MGEF 0xE28-0xE29; kept for old saves),
    0xE40 GLOB HW_CampUp_Hunter (1 while the camp stands).
    0.8.0 Hunter upgrades / Set up Camp:
    0xE60 SPEL HW_Power_SetUpCamp, 0xE61 MGEF HW_SetUpCampEffect, 0xE62 GLOB HW_Learned_Camp,
    0xE64 ACTI HW_TrophyBoard, 0xE66 CONT HW_HunterChest, 0xE67 ACTI HW_FletchingBench, 0xE69 CONT HW_HunterBowRack,
    0xE6A GLOB HW_HunterRank, 0xE70-0xE75 SPEL rank buffs, 0xE76 MGEF draw speed, 0xE77 MGEF Skinner's Rest mark.
    War Camp (pass 2): 0xE01 MISC HW_Bundle_War, 0xE05 COBJ, 0xE11 ACTI HW_CampKit_War, 0xE1B CONT HW_WarRack,
    0xE21 SPEL HW_CampBuff_Drilled (+ MGEF 0xE2A-0xE2C), 0xE41 GLOB HW_CampUp_War.
    Night Roost (pass 3): 0xE02 MISC, 0xE06 COBJ (vampires, Alchemy 30), 0xE12 ACTI kit, 0xE15 ACTI HW_BloodChalice,
    0xE22 SPEL HW_CampBuff_NightsRepose (+ MGEF 0xE2D-0xE2E), 0xE42 GLOB HW_CampUp_Roost, 0xE51 LIGH HW_RoostLight.
    Nomad's Caravan (pass 4): 0xE03 MISC, 0xE07 COBJ (Speech 25 + a horse), 0xE13 ACTI kit, 0xE1C ACTI HW_HitchPost,
    0xE18 CONT HW_CaravanTrunk + 0xE19 persistent REFR in HW_HoldingCell, 0xE23 SPEL HW_RoadWeary (+ MGEF 0xE2F-0xE30),
    0xE43 GLOB HW_CampUp_Caravan, 0xE44 GLOB HW_CaravanHorse (DLL-kept recipe condition), 0xE52 LIGH HW_CaravanLight. Ids for the other three bundles
    are reserved by kind (+1/+2/+3) in each range. (0xE31 was the short-lived "Set Up Camp"
    MGEF of the ALCH bundles; bundles are MISC again and 0xE31 is unused.)
Generated parts (domes, lights, decor, builders, deities) come from esp/generated.json, written by tools/layouts.py.
"""
import json
import struct, sys
from pathlib import Path

OWN = 0x01000000

def sub(tag, data):
    assert len(data) < 0x10000
    return tag.encode() + struct.pack('<H', len(data)) + data

def z(s):
    return s.encode('cp1252') + b'\0'

def record(tag, fid, subs, flags=0):
    body = b''.join(subs)
    return tag.encode() + struct.pack('<IIIIHH', len(body), flags, fid, 0, 44, 0) + body

def grup(label, recs, gtype=0):
    body = b''.join(recs)
    lab = label.encode() if isinstance(label, str) else struct.pack('<I', label)
    return b'GRUP' + struct.pack('<I4siIHH', 24 + len(body), lab, gtype, 0, 0, 0) + body

def mgef_data(flags, archetype, av, cast, delivery, skill=-1):
    d = struct.pack('<IfIii', flags, 0.0, 0, skill, -1)
    d += struct.pack('<HH', 0, 0)
    d += struct.pack('<IfIIIIfff', 0, 0.0, 0, 0, 0, 0, 0.0, 0.0, 0.0)
    d += struct.pack('<f', 0.0)
    d += struct.pack('<Ii', archetype, av)
    d += struct.pack('<II', 0, 0)
    d += struct.pack('<IIi', cast, delivery, -1)
    d += struct.pack('<III', 0, 0, 0)
    d += struct.pack('<fIfI', 0.0, 0, 1.0, 0)
    d += struct.pack('<IIIII', 0, 0, 0, 0, 0)
    d += struct.pack('<Iff', 1, 0.0, 0.0)
    assert len(d) == 152
    return d

def summon_mgef(fid, edid, name, desc):
    flags = 0x200 | 0x400 | 0x800 | 0x04000000
    return record('MGEF', OWN | fid, [sub('EDID', z(edid)), sub('FULL', z(name)),
                                      sub('DATA', mgef_data(flags, 1, -1, 1, 0)), sub('DNAM', z(desc))])

def buff_mgef(fid, edid, name, av, desc, detrimental=False):
    flags = 0x2 | 0x200 | 0x800 | (0x4 if detrimental else 0)  # recover, no duration, no area (+ detrimental)
    return record('MGEF', OWN | fid, [sub('EDID', z(edid)), sub('FULL', z(name)),
                                      sub('DATA', mgef_data(flags, 0, av, 0, 0)), sub('DNAM', z(desc))])

def power(fid, edid, name, desc, eff):
    spit = struct.pack('<IIIfIIffI', 0, 0x1, 3, 0.0, 1, 0, 0.0, 0.0, 0)
    return record('SPEL', OWN | fid, [
        sub('EDID', z(edid)), sub('OBND', b'\0' * 12), sub('FULL', z(name)),
        sub('ETYP', struct.pack('<I', 0x00025BEE)), sub('DESC', z(desc)), sub('SPIT', spit),
        sub('EFID', struct.pack('<I', OWN | eff)), sub('EFIT', struct.pack('<fII', 0.0, 0, 0))])

def ability(fid, edid, name, desc, effects, conds=None):
    spit = struct.pack('<IIIfIIffI', 0, 0x1, 4, 0.0, 0, 0, 0.0, 0.0, 0)  # ability, constant, self
    subs = [sub('EDID', z(edid)), sub('OBND', b'\0' * 12), sub('FULL', z(name)),
            sub('ETYP', struct.pack('<I', 0x00013F44)), sub('DESC', z(desc)), sub('SPIT', spit)]
    for eff, mag in effects:
        subs += [sub('EFID', struct.pack('<I', OWN | eff)), sub('EFIT', struct.pack('<fII', float(mag), 0, 0))]
        subs += (conds or {}).get(eff, [])  # per-effect conditions (CTDA after its EFIT)
    return record('SPEL', OWN | fid, subs)

# ActorValue indices (CommonLibSSE-NG RE::ActorValue)
AV = dict(HealRateMult=155, RestorationPowerModifier=151, ResistDisease=45, DamageResist=39,
          AlterationModifier=108, ConjurationPowerModifier=148, ConjurationModifier=109,
          SmithingPowerModifier=139, StaminaRateMult=157)

BUFF_EFFECTS = [  # (fid, edid, name, av, magnitude, description)
    (0x840, 'HW_BuffMara_HealRate', "Mara's Mercy: Mending", 'HealRateMult', 25, 'Health regenerates 25% faster.'),
    (0x841, 'HW_BuffMara_Restoration', "Mara's Mercy: Devotion", 'RestorationPowerModifier', 10, 'Restoration spells are 10% stronger.'),
    (0x842, 'HW_BuffMara_Disease', "Mara's Mercy: Purity", 'ResistDisease', 25, 'Resist Disease +25%.'),
    (0x843, 'HW_BuffStone_Armor', 'Stoneward Repose: Stoneskin', 'DamageResist', 40, '+40 armor rating.'),
    (0x844, 'HW_BuffStone_Alteration', 'Stoneward Repose: Focus', 'AlterationModifier', 10, 'Alteration spells cost 10% less.'),
    (0x845, 'HW_BuffPact_Summons', "Oblivion's Pact: Binding", 'ConjurationPowerModifier', 25, 'Conjuration spells are 25% more potent (summons last longer).'),
    (0x846, 'HW_BuffPact_Conjuration', "Oblivion's Pact: Focus", 'ConjurationModifier', 10, 'Conjuration spells cost 10% less.'),
    (0x847, 'HW_BuffTonal_Smithing', 'Tonal Attunement: Calibration', 'SmithingPowerModifier', 10, 'Smithing improvements are 10% better.'),
    (0x848, 'HW_BuffTonal_Stamina', 'Tonal Attunement: Cadence', 'StaminaRateMult', 20, 'Stamina regenerates 20% faster.'),
]
BUFFS = [  # (fid, edid, name, desc, effect fids)
    (0x830, 'HW_BuffMarasMercy', "Mara's Mercy", 'Slept in the Sanctuary: Health regen +25%, Restoration 10% stronger, Resist Disease +25%. 24 game hours.', [0x840, 0x841, 0x842]),
    (0x831, 'HW_BuffStonewardRepose', 'Stoneward Repose', 'Slept in the Bastion: +40 armor, Alteration spells cost 10% less. 24 game hours.', [0x843, 0x844]),
    (0x832, 'HW_BuffOblivionsPact', "Oblivion's Pact", 'Slept in the Pocket Lair: summons last longer, Conjuration spells cost 10% less. 24 game hours.', [0x845, 0x846]),
    (0x833, 'HW_BuffTonalAttunement', 'Tonal Attunement', 'Slept in the Field Station: Smithing improvements 10% better, Stamina regen +20%. 24 game hours.', [0x847, 0x848]),
]
LAIRS = [  # (mgef, spel, edid, name)
    (0x810, 0x820, 'Restoration', "Sanctuary of Mara's Mercy"),
    (0x811, 0x821, 'Alteration', 'Bastion of Stone'),
    (0x812, 0x822, 'Conjuration', 'Daedric Pocket Lair'),
    (0x813, 0x823, 'Dwemer', 'Dwemer Field Station'),
]

def m0():
    flags = 0x200 | 0x400 | 0x800 | 0x04000000
    mg = record('MGEF', OWN | 0x800, [sub('EDID', z('HW_M0_SummonTestDomeEffect')), sub('FULL', z('Raise Test Lair')),
                                      sub('DATA', mgef_data(flags, 1, -1, 1, 0)), sub('DNAM', z('Retired M0 test effect.'))])
    sp = power(0x801, 'HW_M0_SummonTestDome', 'Hearthward: Test Lair (M0)', 'Retired M0 test power.', 0x800)
    st = record('STAT', OWN | 0x802, [sub('EDID', z('HW_M0_TestDome')), sub('OBND', struct.pack('<6h', -296, -296, -296, 296, 296, 296)),
                                      sub('MODL', z('Ruse\\necrosphere.nif')), sub('DNAM', bytes.fromhex('0000b4420000000000000000'))])
    return mg, sp, st

def stat(fid, edid, model, bounds):
    b = [max(-32768, min(32767, int(round(v)))) for v in bounds]
    return record('STAT', OWN | fid, [sub('EDID', z(edid)), sub('OBND', struct.pack('<6h', *b)),
                                      sub('MODL', z(model)), sub('DNAM', bytes.fromhex('0000b4420000000000000000'))])

def ligh(fid, edid, rgb, radius=420, fade=1.35):
    # DATA: time, radius, colour RGBA, flags, falloff exponent, FOV, near clip, flicker period, intensity amp, movement amp, value, weight
    data = struct.pack('<iI4BIffffffIf', -1, radius, rgb[0], rgb[1], rgb[2], 0, 0, 1.0, 90.0, 0.001, 0.0, 0.0, 0.0, 0, 0.0)
    assert len(data) == 48, len(data)
    return record('LIGH', OWN | fid, [sub('EDID', z(edid)), sub('OBND', struct.pack('<6h', -8, -8, -8, 8, 8, 8)),
                                      sub('DATA', data), sub('FNAM', struct.pack('<f', fade))])

def cont():
    return record('CONT', OWN | 0x807, [
        sub('EDID', z('HW_LairStorage')), sub('OBND', struct.pack('<6h', -48, -23, 0, 48, 26, 49)),
        sub('FULL', z('Lair Storage')), sub('MODL', z('Clutter\\Upperclass\\UpperChest01.nif')),
        sub('DATA', struct.pack('<Bf', 0, 0.0))])

def refr(fid, edid, base, pos):
    return record('REFR', OWN | fid, [sub('EDID', z(edid)), sub('NAME', struct.pack('<I', base)),
                                      sub('DATA', struct.pack('<6f', *pos, 0.0, 0.0, 0.0))], flags=0x400)  # persistent

def cell_group():
    cid = OWN | 0x804
    cell = record('CELL', cid, [sub('EDID', z('HW_HoldingCell')), sub('DATA', struct.pack('<H', 0x1)),
                                sub('XCLL', bytes(92)), sub('FULL', z('Hearthward Holding'))])
    persistent = grup(cid, [refr(0x805, 'HW_LairStorageRef', OWN | 0x807, (0.0, 0.0, 0.0)),
                            refr(0x806, 'HW_HoldingMarker', 0x0000003B, (0.0, 0.0, 0.0)),
                            refr(0xE19, 'HW_CaravanTrunkRef', OWN | 0xE18, (0.0, 300.0, 0.0))], gtype=8)  # 0.7.0 caravan trunk
    children = grup(cid, [persistent], gtype=6)
    obj = 0x804
    sb = grup((obj // 10) % 10, [cell, children], gtype=3)
    blk = grup(obj % 10, [sb], gtype=2)
    return grup('CELL', [blk])


# --------------------------------------------------------------------------------------------------
# Lair builder (Hearthfire pattern: a CreateObject workbench, free recipes that "craft" a token; the DLL
# sees the token arrive, applies the choice to the lair you are in and takes the token back).
KYWD_BUILDER = 0x880
GLOBS = [(0x881, 'HW_OptStations'), (0x882, 'HW_OptExtras'), (0x883, 'HW_OptLights'), (0x884, 'HW_OptBeds'),
         (0x885, 'HW_ShrineChoice'), (0x886, 'HW_HasWintersun')]
G = {e: OWN | f for f, e in GLOBS}
FURN_SRC = {  # builder model -> furniture whose markers/flags we copy
    # 0.3.1: every lair builder is Hearthfire's carpenter's workbench (BYOHHouseCarpentersWorkbench, HearthFires.esm
    # 0x003065). Only its Skyrim.esm keywords are kept (no HearthFires master); its VMAD (BYOHWorkbenchScript) is not.
    '_BYOH\\Furniture\\CraftingWorkbench01.nif': '0x2003065'}
# Keep only Skyrim.esm keywords (FurnitureForce3rdPerson, FurnitureSpecial, isBlacksmithWorkbench for the
# workbench animation, RaceToScale). Never copy a station keyword such as isAlchemy/WICraftingAlchemy (0.3.0 bug:
# those made the builder open the alchemy menu) or a vanilla recipe keyword (BYOHCarpenterTable).
NEVER_KW = {0x4F6E6, 0x4F6E7, 0x5A04D, 0xF7B23}

def parse_subs(b):
    o = 0; out = []
    while o < len(b):
        tag = b[o:o + 4].decode(); n = struct.unpack_from('<H', b, o + 4)[0]; out.append((tag, b[o + 6:o + 6 + n])); o += 6 + n
    return out

def kywd(fid, edid):
    return record('KYWD', OWN | fid, [sub('EDID', z(edid))])

def glob(fid, edid, value=0.0):
    return record('GLOB', OWN | fid, [sub('EDID', z(edid)), sub('FNAM', b's'), sub('FLTV', struct.pack('<f', value))])

def builder_furn(d, src):
    subs = dict(parse_subs(bytes.fromhex(src[FURN_SRC[d['model']]][2])))
    kw = [k for k in struct.unpack(f'<{len(subs["KWDA"]) // 4}I', subs['KWDA']) if k < 0x01000000 and k not in NEVER_KW] + [OWN | KYWD_BUILDER]
    out = [sub('EDID', z(d['edid'])), sub('OBND', subs['OBND']), sub('FULL', z(d['name'])), sub('MODL', subs['MODL'])] + ([sub('MODT', subs['MODT'])] if 'MODT' in subs else [])
    out += [sub('KSIZ', struct.pack('<I', len(kw))), sub('KWDA', struct.pack(f'<{len(kw)}I', *kw)),
            sub('PNAM', subs['PNAM']), sub('FNAM', subs['FNAM']), sub('KNAM', subs['KNAM']), sub('MNAM', subs['MNAM']),
            sub('WBDT', bytes([1, 0xFF])),          # CreateObject bench, no skill
            sub('FNPR', subs['FNPR'])]
    if 'XMRK' in subs:
        out.append(sub('XMRK', subs['XMRK']))
    return record('FURN', OWN | d['id'], out)

def ctda(glob_fid, op, value, or_next=False):
    """GetGlobalValue(glob) <op> value, run on the subject. op: 0 ==, 1 !=, 2 >, 3 >=, 4 <, 5 <=."""
    return sub('CTDA', struct.pack('<B3sfHHIIIIi', (op << 5) | (1 if or_next else 0), b'\0\0\0', float(value), 74, 0,
                                   glob_fid, 0, 0, 0, -1))

def token(fid, edid, name, model):
    return record('MISC', OWN | fid, [sub('EDID', z(edid)), sub('OBND', struct.pack('<6h', -8, -8, 0, 8, 8, 8)), sub('FULL', z(name)),
                                      sub('MODL', z(model)), sub('DATA', struct.pack('<If', 0, 0.0))])

def recipe(fid, edid, tok, conds):
    return record('COBJ', OWN | fid, [sub('EDID', z(edid))] + conds +
                  [sub('CNAM', struct.pack('<I', OWN | tok)), sub('BNAM', struct.pack('<I', OWN | KYWD_BUILDER)),
                   sub('NAM1', struct.pack('<H', 1))])

OPTION_RECIPES = [  # (token edid, menu name, model, conditions)
    ('HW_Tok_StationsOn', 'Crafting stations: set up', 'Furniture\\AlchemyWorkstation.nif', [('HW_OptStations', 0, 0)]),
    ('HW_Tok_StationsOff', 'Crafting stations: pack away', 'Furniture\\AlchemyWorkstation.nif', [('HW_OptStations', 0, 1)]),
    ('HW_Tok_ExtrasOn', 'Furnishings and decor: set out', 'Clutter\\Basket05.NIF', [('HW_OptExtras', 0, 0)]),
    ('HW_Tok_ExtrasOff', 'Furnishings and decor: put away', 'Clutter\\Basket05.NIF', [('HW_OptExtras', 0, 1)]),
    ('HW_Tok_LightsOn', 'Extra lights: light', 'Clutter\\Candles\\CandleHornTable01.nif', [('HW_OptLights', 0, 0)]),
    ('HW_Tok_LightsOff', 'Extra lights: snuff', 'Clutter\\Candles\\CandleHornTable01.nif', [('HW_OptLights', 0, 1)]),
    ('HW_Tok_BedAdd', 'Follower bed: add one', 'Furniture\\Bedroll\\BedrollGround.nif', [('HW_OptBeds', 4, 3)]),
    ('HW_Tok_BedRemove', 'Follower bed: remove one', 'Furniture\\Bedroll\\BedrollGround.nif', [('HW_OptBeds', 2, 0)]),
]

def builder_records(gen):
    src = json.loads((Path(__file__).resolve().parent / 'furniture_src.json').read_text())
    furns = [builder_furn(d, src) for d in gen['builders']]
    toks, cobjs = [], []
    n = 0
    for e, name, model, conds in OPTION_RECIPES:
        toks.append(token(0xA00 + n, e, name, model))
        cobjs.append(recipe(0xB00 + n, 'HW_Recipe_' + e[7:], 0xA00 + n, [ctda(G[g], op, v) for g, op, v in conds]))
        n += 1
    for i, d in enumerate(gen['deities']):
        e = 'HW_Tok_Shrine_' + ''.join(c for c in d['key'] if c.isalnum())
        conds = [ctda(G['HW_ShrineChoice'], 1, i)]
        if d['wsn']:
            conds.append(ctda(G['HW_HasWintersun'], 0, 1))
        conds.append(ctda(BLESSED + i, 0, 1))  # 0.6.0: only once this deity's blessing has been received (set by the DLL)
        toks.append(token(0xA00 + n, e, f"Centre shrine: {d['key'][0].upper() + d['key'][1:]}", d['model']))
        cobjs.append(recipe(0xB00 + n, 'HW_Recipe_' + e[7:], 0xA00 + n, conds))
        n += 1
    return furns, toks, cobjs

# 0.4.0: the Daedric Pocket Lair is learned from a spell tome (a vanilla Conjuration tome in all but its spell).
TOME, TOME_LIST, TOME_GLOB = 0xC00, 0xC01, 0xC02
BLESSED = OWN | 0xD00  # 0.6.0: HW_Blessed_<deity>, one per kDeities entry (src/Blessings.h)
TOME_TEXT = ("Spell Tome: Daedric Pocket Lair\n\nA conjurer's working for folding a sliver of Oblivion around a sleeping "
             "place: a slab of Apocrypha's stone, Azura's dusk overhead, and a ward that keeps the hungry dark outside.")

def tome():
    data = struct.pack('<BBHIIf', 0x04, 0, 0, OWN | 0x822, 900, 1.0)  # teaches spell: HW_SummonConjuration
    return record('BOOK', OWN | TOME, [
        sub('EDID', z('HW_SpellTomePocketLair')), sub('OBND', struct.pack('<6h', -9, -11, -1, 9, 11, 2)),
        sub('FULL', z('Spell Tome: Daedric Pocket Lair')), sub('MODL', z('Clutter\\Books\\SpellTomeConjurationLowPoly.nif')),
        sub('DESC', z(TOME_TEXT)), sub('KSIZ', struct.pack('<I', 2)), sub('KWDA', struct.pack('<II', 0x000937A2, 0x000937A5)),
        sub('DATA', data), sub('INAM', struct.pack('<I', 0x0002FBB6)), sub('CNAM', struct.pack('<I', 0))])

def tome_list():
    return record('LVLI', OWN | TOME_LIST, [
        sub('EDID', z('HW_LItemTomePocketLair')), sub('OBND', b'\0' * 12), sub('LVLD', b'\0'), sub('LVLF', b'\x03'),
        sub('LVLG', struct.pack('<I', OWN | TOME_GLOB)), sub('LLCT', b'\x01'),
        sub('LVLO', struct.pack('<HHIHH', 1, 0, OWN | TOME, 1, 0))])


# --------------------------------------------------------------------------------------------------
# 0.7.0 camp bundles. Crafted at ANY tanning rack (Skyrim.esm keyword CraftingTanningRack), so the
# vanilla racks, Campfire's rack and the Hunter's Camp's own rack all show the recipes. No new masters:
# Campfire, SHO and Survival forms are looked up by the DLL at run time.
KW_TANNING = 0x07866A
AV_ARCHERY = 8
def ctda_fn(fn, param1, op, value, or_next=False):
    """<function>(param1) <op> value, run on the subject (the player at the workbench)."""
    return sub('CTDA', struct.pack('<B3sfHHIIIIi', (op << 5) | (1 if or_next else 0), b'\0\0\0', float(value), fn, 0,
                                   param1, 0, 0, 0, -1))

def misc(fid, edid, name, model, bounds, value, weight):
    return record('MISC', OWN | fid, [sub('EDID', z(edid)), sub('OBND', struct.pack('<6h', *bounds)), sub('FULL', z(name)),
                                      sub('MODL', z(model)), sub('DATA', struct.pack('<If', value, weight))])

def acti(fid, edid, name, model, bounds, verb):
    return record('ACTI', OWN | fid, [sub('EDID', z(edid)), sub('OBND', struct.pack('<6h', *bounds)), sub('FULL', z(name)),
                                      sub('MODL', z(model)), sub('RNAM', z(verb))])

def bundle_recipe(fid, edid, created, components, conds):
    subs = [sub('EDID', z(edid)), sub('COCT', struct.pack('<I', len(components)))]
    subs += [sub('CNTO', struct.pack('<Ii', c, n)) for c, n in components]
    subs += conds + [sub('CNAM', struct.pack('<I', OWN | created)), sub('BNAM', struct.pack('<I', KW_TANNING)), sub('NAM1', struct.pack('<H', 1))]
    return record('COBJ', OWN | fid, subs)

def jerky():
    enit = struct.pack('<IIIfI', 6, 0x3, 0, 0.0, 0x000CAF94)  # value, no auto-calc + food, eat sound
    return record('ALCH', OWN | 0xE16, [
        sub('EDID', z('HW_Jerky')), sub('OBND', struct.pack('<6h', -7, -14, -8, 7, 14, 8)), sub('FULL', z("Hunter's Jerky")),
        sub('KSIZ', struct.pack('<I', 1)), sub('KWDA', struct.pack('<I', 0x0008CDEA)),  # VendorItemFood
        sub('MODL', z('Clutter\\Ingredients\\GoatMeatCooked.nif')), sub('DATA', struct.pack('<f', 0.1)), sub('ENIT', enit),
        sub('EFID', struct.pack('<I', 0x000F33CB)), sub('EFIT', struct.pack('<fII', 10.0, 0, 0)),   # FoodRestoreHealth
        sub('EFID', struct.pack('<I', 0x000F33CC)), sub('EFIT', struct.pack('<fII', 15.0, 0, 0))])  # FoodRestoreStamina

CAMP_BUFF_EFFECTS = [  # (fid, edid, name, av index, magnitude, description)
    (0xE28, 'HW_CampBuffHunter_Bow', "Hunter's Rest: Steady Aim", 98, 10, 'Bows do 10% more damage.'),   # MarksmanModifier
    (0xE29, 'HW_CampBuffHunter_Stamina', "Hunter's Rest: Second Wind", 157, 15, 'Stamina regenerates 15% faster.'),  # StaminaRateMult
    (0xE2A, 'HW_CampBuffWar_OneHanded', 'Drilled: One-Handed', 96, 5, 'One-handed weapons do 5% more damage.'),   # OneHandedModifier
    (0xE2B, 'HW_CampBuffWar_TwoHanded', 'Drilled: Two-Handed', 97, 5, 'Two-handed weapons do 5% more damage.'),   # TwoHandedModifier
    (0xE2C, 'HW_CampBuffWar_Block', 'Drilled: Block', 99, 10, 'Blocking is 10% more effective.'),                 # BlockModifier
    (0xE2D, 'HW_CampBuffRoost_Magicka', "Night's Repose: Night Tide", 156, 25, 'Magicka regenerates 25% faster at night.'),  # MagickaRateMult
    (0xE2E, 'HW_CampBuffRoost_Illusion', "Night's Repose: Veil", 111, 10, 'Illusion spells are 10% stronger.'),            # IllusionModifier
]
ROAD_WEARY_EFFECTS = [  # detrimental: the DLL adds HW_RoadWeary after a caravan trip when Survival Mode is off
    (0xE2F, 'HW_RoadWeary_Stamina', 'Road-Weary: Stamina', 157, 10, 'Stamina regenerates 10% slower.'),  # StaminaRateMult
    (0xE30, 'HW_RoadWeary_Carry', 'Road-Weary: Load', 32, 10, 'Carry weight is reduced by 10.'),          # CarryWeight
]
CAMP_BUFFS = [
    (0xE20, 'HW_CampBuff_HuntersRest', "Hunter's Rest", "Slept in a Hunter's Camp: bows do 10% more damage, Stamina regenerates 15% faster.", [0xE28, 0xE29]),
    (0xE21, 'HW_CampBuff_Drilled', 'Drilled', 'Slept in a War Camp: melee weapons do 5% more damage, blocking is 10% more effective.', [0xE2A, 0xE2B, 0xE2C]),
    (0xE22, 'HW_CampBuff_NightsRepose', "Night's Repose", "Slept in a Night Roost: Magicka regenerates 25% faster at night (8 pm to 6 am), Illusion +10%.", [0xE2D, 0xE2E]),
]
GAMEHOUR = 0x00000038
CAMP_BUFF_CONDS = {0xE2D: [ctda(GAMEHOUR, 3, 20, or_next=True), ctda(GAMEHOUR, 4, 6)]}  # night: GameHour >= 20 OR < 6
AV_ALCHEMY = 16
KW_VAMPIRE = 0x000A82BB
AV_SMITHING = 10
PERK_STEEL_SMITHING = 0x000CB40D

def war_rack():
    # The War Camp weapon rack: a plain container with the vanilla single rack's model (no script). The DLL lays
    # the first three weapons out on the arms crate and gives everything back on pack-up.
    return record('CONT', OWN | 0xE1B, [
        sub('EDID', z('HW_WarRack')), sub('OBND', struct.pack('<6h', -16, 0, 1, 15, 9, 127)),
        sub('FULL', z('Weapon Rack')), sub('MODL', z('Clutter\\WeaponRack\\WRSingle01.nif')),
        sub('DATA', struct.pack('<Bf', 0, 0.0))])

def caravan_trunk():
    return record('CONT', OWN | 0xE18, [
        sub('EDID', z('HW_CaravanTrunk')), sub('OBND', struct.pack('<6h', -68, -24, 0, 68, 24, 32)),
        sub('FULL', z('Caravan Trunk')), sub('MODL', z('Furniture\\Noble\\NobleChest01.nif')),
        sub('DATA', struct.pack('<Bf', 0, 0.0))])

AV_SPEECH = 17
def bundle_records():
    sack = 'Clutter\\Containers\\MiscSackLarge.nif'
    miscs = [misc(0xE00, 'HW_Bundle_Hunter', "Hunter's Camp Field Manual", 'Clutter\\Containers\\MiscPouch.nif', (-12, -24, 0, 12, 22, 46), 250, 10.0),
             misc(0xE01, 'HW_Bundle_War', 'War Camp Bundle', sack, (-19, -26, -28, 18, 29, 41), 350, 12.0)]
    war_conds = [ctda_fn(14, AV_SMITHING, 3, 30),                    # GetActorValue Smithing >= 30
                 ctda_fn(448, PERK_STEEL_SMITHING, 0, 1),             # HasPerk Steel Smithing == 1
                 ctda_fn(47, OWN | 0xE01, 4, 1),                      # GetItemCount(bundle) < 1
                 ctda(OWN | 0xE41, 0, 0)]                             # HW_CampUp_War == 0
    miscs.append(misc(0xE02, 'HW_Bundle_Roost', 'Night Roost Bundle', sack, (-19, -26, -28, 18, 29, 41), 300, 10.0))
    roost_conds = [ctda_fn(560, KW_VAMPIRE, 0, 1),                  # HasKeyword Vampire == 1 (vampires only)
                   ctda_fn(14, AV_ALCHEMY, 3, 30),                  # GetActorValue Alchemy >= 30
                   ctda_fn(47, OWN | 0xE02, 4, 1),                  # GetItemCount(bundle) < 1
                   ctda(OWN | 0xE42, 0, 0)]                         # HW_CampUp_Roost == 0
    miscs.append(misc(0xE03, 'HW_Bundle_Caravan', "Nomad's Caravan Bundle", sack, (-19, -26, -28, 18, 29, 41), 400, 15.0))
    caravan_conds = [ctda_fn(14, AV_SPEECH, 3, 25),                # GetActorValue Speech >= 25
                     ctda(OWN | 0xE44, 0, 1),                       # HW_CaravanHorse == 1 (the DLL keeps it: you own a living horse)
                     ctda_fn(47, OWN | 0xE03, 4, 1),                # GetItemCount(bundle) < 1
                     ctda(OWN | 0xE43, 0, 0)]                       # HW_CampUp_Caravan == 0
    hunter_conds = [ctda_fn(14, AV_ARCHERY, 3, 25),                 # GetActorValue Archery >= 25
                    ctda(OWN | 0xE62, 0, 0)]                         # HW_Learned_Camp == 0 (Field Manual teaches Set up Camp once)
    cobjs = [bundle_recipe(0xE04, 'HW_Recipe_Bundle_Hunter', 0xE00,
                           [(0x000DB5D2, 4), (0x000800E4, 6), (0x0003AD74, 2), (0x0006F993, 4), (0x0005ACE4, 1)], hunter_conds),
             bundle_recipe(0xE05, 'HW_Recipe_Bundle_War', 0xE01,
                           [(0x000DB5D2, 6), (0x00034CD6, 6), (0x0005ACE4, 6), (0x0005ACE5, 4), (0x0006F993, 6)], war_conds),
             bundle_recipe(0xE06, 'HW_Recipe_Bundle_Roost', 0xE02,
                           [(0x000DB5D2, 4), (0x00034CD6, 6), (0x0005ACE4, 2), (0x00034CDD, 4), (0x0003AD76, 2), (0x0006F993, 4)], roost_conds),
             bundle_recipe(0xE07, 'HW_Recipe_Bundle_Caravan', 0xE03,
                           [(0x000DB5D2, 6), (0x00034CD6, 8), (0x0005ACE4, 4), (0x0006F993, 10), (0x0004B0BA, 5)], caravan_conds)]
    actis = [acti(0xE10, 'HW_CampKit_Hunter', "Hunter's Camp Kit", sack, (-19, -26, -28, 18, 29, 41), 'Use'),
             acti(0xE11, 'HW_CampKit_War', 'War Camp Kit', sack, (-19, -26, -28, 18, 29, 41), 'Pack Up'),
             acti(0xE12, 'HW_CampKit_Roost', 'Night Roost Kit', sack, (-19, -26, -28, 18, 29, 41), 'Pack Up'),
             acti(0xE13, 'HW_CampKit_Caravan', "Nomad's Caravan Kit", sack, (-19, -26, -28, 18, 29, 41), 'Pack Up'),
             acti(0xE1C, 'HW_HitchPost', 'Hitching Post', 'Dungeons\\Nordic\\Clutter\\NorHitchPost01.nif', (-18, -16, -16, 16, 16, 98), 'Travel'),
             acti(0xE15, 'HW_BloodChalice', 'Blood Chalice', 'DLC01\\Clutter\\DLC01ChaliceBlood.nif', (-13, -13, 0, 13, 21, 22), 'Drink'),
             acti(0xE14, 'HW_DryingRack', 'Meat Drying Rack', 'Clutter\\DeadAnimals\\FishRack01.nif', (-87, -144, 16, 87, 144, 194), 'Hang Meat'),
             acti(0xE64, 'HW_TrophyBoard', 'Trophy Board', 'Clutter\\Common\\CommonCounterHanger01.nif', (-40, -16, 0, 40, 16, 80), 'Offer Pelts'),
             acti(0xE67, 'HW_FletchingBench', 'Fletching Bench', 'Clutter\\Common\\CommonTableSquare01.nif', (-42, -42, 0, 42, 42, 44), 'Use')]
    mgefs = [buff_mgef(f, e, n, av, d) for f, e, n, av, _, d in CAMP_BUFF_EFFECTS]
    mgefs += [buff_mgef(f, e, n, av, d, detrimental=True) for f, e, n, av, _, d in ROAD_WEARY_EFFECTS]
    mags = {f: m for f, _, _, _, m, _ in CAMP_BUFF_EFFECTS + ROAD_WEARY_EFFECTS}
    spels = [ability(f, e, n, d, [(x, mags[x]) for x in effs], CAMP_BUFF_CONDS) for f, e, n, d, effs in CAMP_BUFFS]
    spels.append(ability(0xE23, 'HW_RoadWeary', 'Road-Weary', 'Fresh off the road: Stamina regenerates 10% slower, carry weight -10. Passes after a few hours.',
                         [(0xE2F, 10), (0xE30, 10)]))
    globs = [glob(0xE40, 'HW_CampUp_Hunter'), glob(0xE41, 'HW_CampUp_War'), glob(0xE42, 'HW_CampUp_Roost'),
             glob(0xE43, 'HW_CampUp_Caravan'), glob(0xE44, 'HW_CaravanHorse'),
             glob(0xE62, 'HW_Learned_Camp'), glob(0xE6A, 'HW_HunterRank')]
    lights = [ligh(0xE51, 'HW_RoostLight', (150, 24, 20), radius=320), ligh(0xE52, 'HW_CaravanLight', (255, 190, 120), radius=380)]
    # 0.8.0 Set up Camp power and Hunter rank buffs
    flags_cast = 0x200 | 0x400 | 0x800 | 0x04000000
    mgefs.append(record('MGEF', OWN | 0xE61, [sub('EDID', z('HW_SetUpCampEffect')), sub('FULL', z('Set up Camp')),
                                              sub('DATA', mgef_data(flags_cast, 1, -1, 1, 0)),
                                              sub('DNAM', z('Set up your camp in front of you, or pack it up if it is standing nearby.'))]))
    spels.append(power(0xE60, 'HW_Power_SetUpCamp', 'Set up Camp',
                       'Set up a camp you have learned in front of you, or pack up a camp standing nearby. Lesser power.', 0xE61))
    mgefs.append(buff_mgef(0xE76, 'HW_CampBuffHunter_Draw', "Hunter's Rest: Quick Hands", 78, 'Bows draw faster.'))  # BowSpeedBonus
    flags_mark = 0x2 | 0x200 | 0x800
    mgefs.append(record('MGEF', OWN | 0xE77, [sub('EDID', z('HW_SkinnersRest_Mark')), sub('FULL', z("Skinner's Rest")),
                                              sub('DATA', mgef_data(flags_mark, 1, -1, 0, 0)),
                                              sub('DNAM', z("A hunter's eye for hides. Skinning is faster (with Simple Hunting Overhaul) and you may take an extra pelt."))]))
    def rank_ability(fid, edid, name, desc, effects):
        return ability(fid, edid, name, desc, effects)
    spels.append(rank_ability(0xE70, 'HW_CampBuff_SkinnersRest', "Skinner's Rest",
        "Slept in a Hunter's Camp: you skin faster and may take an extra hide. Lasts 24 game hours.",
        [(0xE77, 0)]))
    spels.append(rank_ability(0xE71, 'HW_CampBuff_Tracker', 'Tracker',
        "Slept in a Hunter's Camp: bows do 5% more damage, Stamina regenerates 10% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 5), (0xE29, 10)]))
    spels.append(rank_ability(0xE72, 'HW_CampBuff_HunterRank', 'Hunter',
        "Slept in a Hunter's Camp: bows do 8% more damage and draw 8% faster, Stamina regenerates 10% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 8), (0xE29, 10), (0xE76, 8)]))
    spels.append(rank_ability(0xE73, 'HW_CampBuff_Stalker', 'Stalker',
        "Slept in a Hunter's Camp: bows do 12% more damage and draw 12% faster, Stamina regenerates 15% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 12), (0xE29, 15), (0xE76, 12)]))
    spels.append(rank_ability(0xE74, 'HW_CampBuff_Warden', 'Warden of the Wild',
        "Slept in a Hunter's Camp: bows do 15% more damage and draw 15% faster, Stamina regenerates 15% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 15), (0xE29, 15), (0xE76, 15)]))
    spels.append(rank_ability(0xE75, 'HW_CampBuff_MasterHunt', 'Master of the Hunt',
        "Slept in a Hunter's Camp: bows do 20% more damage and draw 20% faster, Stamina regenerates 20% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 20), (0xE29, 20), (0xE76, 20)]))
    chests = [war_rack(), caravan_trunk(),
              record('CONT', OWN | 0xE66, [sub('EDID', z('HW_HunterChest')), sub('OBND', struct.pack('<6h', -34, -22, 0, 34, 22, 36)),
                                           sub('FULL', z("Hunter's Chest")), sub('MODL', z('Clutter\\Containers\\Chest01\\Chest01.nif')),
                                           sub('DATA', struct.pack('<Bf', 0, 0.0))]),
              record('CONT', OWN | 0xE69, [sub('EDID', z('HW_HunterBowRack')), sub('OBND', struct.pack('<6h', -16, 0, 1, 15, 9, 127)),
                                           sub('FULL', z('Bow Rack')), sub('MODL', z('Clutter\\WeaponRack\\WRSingle01.nif')),
                                           sub('DATA', struct.pack('<Bf', 0, 0.0))])]
    return miscs, cobjs, actis, [jerky()], mgefs, spels, globs, chests, lights

def tes4(nrec):
    return record('TES4', 0, [
        sub('HEDR', struct.pack('<fiI', 1.71, nrec, 0x980)), sub('CNAM', z('Renzo')),
        sub('SNAM', z('Hearthward: summoned lairs. Inspired by Tentapalooza.')),
        sub('MAST', z('Skyrim.esm')), sub('DATA', b'\0' * 8)], flags=0x200)

def main(out):
    mg0, sp0, st0 = m0()
    mgefs = [mg0] + [summon_mgef(m, f'HW_Summon{e}Effect', n, f'Raise the {n} here, or dismiss your standing lair.') for m, _, e, n in LAIRS]
    mgefs += [buff_mgef(f, e, n, AV[av], d) for f, e, n, av, _, d in BUFF_EFFECTS]
    mags = {f: m for f, _, _, _, m, _ in BUFF_EFFECTS}
    spels = [sp0] + [power(s, f'HW_Summon{e}', n, f'Raise the {n}, or dismiss your standing lair.', m) for m, s, e, n in LAIRS]
    spels += [ability(f, e, n, d, [(x, mags[x]) for x in effs]) for f, e, n, d, effs in BUFFS]
    gen = json.loads((Path(__file__).resolve().parent / 'generated.json').read_text())
    stats = [st0] + [stat(d['id'], d['edid'], d['model'], d['bounds']) for d in gen['domes']]
    stats += [stat(d['id'], d['edid'], d['model'], d['bounds']) for d in gen['deco']]
    lights = [ligh(d['id'], d['edid'], d['rgb']) for d in gen['lights']]
    furns, toks, cobjs = builder_records(gen)
    kws = [kywd(KYWD_BUILDER, 'HW_LairBuilderKeyword')]
    globs = [glob(f, e) for f, e in GLOBS] + [glob(TOME_GLOB, 'HW_TomePocketLairChanceNone', 100.0)]
    globs += [glob(BLESSED + i, 'HW_Blessed_' + ''.join(c for c in d['key'] if c.isalnum())) for i, d in enumerate(gen['deities'])]
    b_misc, b_cobj, b_acti, b_alch, b_mgef, b_spel, b_glob, b_cont, b_ligh = bundle_records()
    lights += b_ligh  # 0.7.0 camp bundles
    globs += b_glob; mgefs += b_mgef; spels += b_spel; toks += b_misc; cobjs += b_cobj
    groups = [grup('KYWD', kws), grup('GLOB', globs), grup('MGEF', mgefs), grup('SPEL', spels), grup('MISC', toks), grup('BOOK', [tome()]), grup('LVLI', [tome_list()]), grup('CONT', [cont()] + b_cont),
              grup('LIGH', lights), grup('STAT', stats), grup('ACTI', b_acti), grup('ALCH', b_alch), grup('FURN', furns), grup('COBJ', cobjs), cell_group()]
    nrec = len(kws) + len(globs) + len(mgefs) + len(spels) + len(toks) + 1 + len(b_cont) + len(lights) + len(stats) + len(b_acti) + len(b_alch) + len(furns) + len(cobjs) + 4 + 2
    data = tes4(nrec) + b''.join(groups)
    Path(out).write_bytes(data)
    print(f'wrote {out} ({len(data)} bytes, {nrec} records)')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'Renzo-Hearthward.esp')

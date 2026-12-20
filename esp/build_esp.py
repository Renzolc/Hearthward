#!/usr/bin/env python3
"""Write Hearthward.esp from scratch: ESL-flagged, master Skyrim.esm only.

File-local IDs (index 01 = this plugin):
  0x800 MGEF / 0x801 SPEL / 0x802 STAT   M0 test lair (kept so older saves resolve; the power is removed on load)
  0x803                                   (retired in 0.2.0: the Hearth Automaton is gone)
  0x804 CELL HW_HoldingCell              interior holding cell for the persistent Lair Storage chest
  0x805 REFR HW_LairStorageRef           persistent chest (shared by all lairs; moved in and out by the DLL)
  0x806 REFR HW_HoldingMarker            XMarker the chest returns to on dismiss
  0x807 CONT HW_LairStorage              chest base (non-respawning, empty)
  0x808 CONT HW_WorkshopStorage          0.35.0 the workshop's storage (Builder Workbench inventory), non-respawning, empty
  0x809 REFR HW_WorkshopStorageRef       0.35.0 its one persistent REFR in HW_HoldingCell (moved under the workbench by the DLL)
  0x80A CONT HW_SuppliesChest           0.46.0 the Supplies Chest (a camp storage piece; the DLL adds Open / Store all supplies)
  0x810-0x813 MGEF  summon effects (Script archetype, no script; the DLL reacts)
  0x820-0x823 SPEL  lesser powers, one per lair
  0x830-0x833 SPEL  sleep buffs (abilities; the DLL adds and removes them in game hours)
  0x840-      MGEF  sleep-buff value modifiers
  0x850-0x853 STAT  HW_Dome<Lair>: the force-field barrier, one per lair (0.16.1: Hearthward's own
                    Renzo\\Hearthward\\HearthwardDome.nif from tools/art/dome.py; the DLL scales, tints and animates it)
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
  0xC03-0xC23       0.21.0 permanent bases (esp/base_data.BLOCK): REFR HW_BaseAnchor1-3 0xC03-0xC05 (holding cell,
                    persistent), LCTN HW_BaseLocation1-3 0xC06-0xC08 (LocTypePlayerHouse), PACK sleep/eat/sandbox near
                    each anchor 0xC09-0xC11, QUST HW_Residents 0xC12 (30 aliases), GLOB HW_Base* 0xC13-0xC19, MISC
                    tokens 0xC1A-0xC1E and COBJ 0xC1F-0xC23 (Hall, Wings, double/child/follower bed). 0xC24-0xC3F free.
  0xC4F       NPC_  HW_CampWolf (0.53.11): the camp wolf, an EncWolf copy without its aggro radius (hunter_090_records)
  0xC40-0xC4E       0.18.0 planned features (esp/sites_data.PF_BLOCK): 0xC40 SPEL HW_TrophyWall (+ MGEF 0xC41; one shared
                    rested spell, the DLL sets its magnitude), 0xC42-0xC48 QUST HW_<Site>Q6_*: the follow-up ledger entries
  (0.33.0) the building menu's keywords, GLOBs, kit MISCs and recipes take ids from the free pool: esp/build_menu_records.py,
              allocation kept in esp/build_ids.json.
  0x874       FURN  HW_BuilderCamp (0.19.0): the camp builder workbench (the neutral camp and the ledger camps)
  0xA40-0xAA3 MISC  0.19.0 builder tokens: site upgrades (ENABLED index * 12 + bit) and the four dedications (0xAA0-)
  0xB40-0xBA3 COBJ  0.19.0 builder recipes for those tokens (materials; HW_BenchSite/Rank/Built conditions; 0.25.0: no gold, + HW_ObjUp<b>)
  0x890-0x8AD GLOB  0.25.0 objectives (esp/sites_data.OBJ_BLOCK): HW_ObjUp0-11, HW_ObjDedicate_*, HW_ObjHeart_*, HW_ObjBase0-6
  0xC80-0xCAF       0.19.0 instances (esp/sites_data.INST_BLOCK): bench GLOBs 0xC80-0xC8D, HW_FreeSlots 0xC8E, HW_HasNeutral
                    0xC8F, HW_Unlocked_* 0xC90-0xC93, HW_Owns_* 0xC94-0xC97, unlock QUSTs 0xC98-0xC9B, the neutral camp:
                    0xCA0 MISC HW_Bundle_Neutral, 0xCA1 COBJ, 0xCA2 ACTI HW_CampKit_Neutral, 0xCA3 GLOB, 0xCA4 CONT HW_NeutralChest
  0x814-0x815, 0x824-0x825, 0x834-0x835, 0x849-0x84C, 0x854-0x855, 0x875-0x876  0.20.0 lairs Destruction and Illusion:
                    their lair records, powers, rested buffs and buff effects, dome/ward records and lair builders
  0x940/0x970/0x9A0 0.20.0 site blocks (esp/sites_data.BLOCK): Destruction, Illusion, the Arcane Camp
  0xA94-0xAC4, 0xB94-0xBC4  0.20.0 builder tokens and recipes for the three new sites and the Arcane dedication (0xAC4)
  0xCA5-0xCD3       0.20.0 Arcane path (esp/sites_data.INST_BLOCK): HW_Unlocked/Owns_Arcane 0xCA5-0xCA6, HW_Attuned_* 0xCB0-0xCB5,
                    attunement QUSTs 0xCB6-0xCBB, HW_FreeLairs 0xCBC, HW_BenchLair 0xCBD, heart tokens 0xCC0-0xCC5 and COBJ
                    0xCC6-0xCCB, the Arcane Camp: 0xCCC MISC bundle, 0xCCD COBJ, 0xCCE ACTI kit, 0xCCF GLOB, 0xCD0 SPEL Arcane Rest
                    (+ MGEF 0xCD1-0xCD2), 0xCD3 LIGH; unlock QUST First Ward 0xC9C
  0xF58-0xF6A       0.20.0 site recipes (esp/sites_data.RECIPE_BLOCK2): ALCH 0xF58-0xF5A, COBJ 0xF68-0xF6A
  0xC50-0xC7F       0.18.1 seasons and site recipes (esp/sites_data.SEASON_BLOCK): 0xC50-0xC53 SPEL HW_Season<Name> (one rested
                    ability per season; the DLL adds only the current one), 0xC54-0xC57 their MGEFs, 0xC58 GLOB HW_SiteHere
                    (ENABLED index + 1 / 8 Hunter while you stand in a rank II+ site; the recipe condition), 0xC60- MGEF
                    HW_RecipeFx_* (timed), 0xC70-0xC77 ALCH site consumables, 0xC78-0xC7F COBJ at CraftingCookpot
  0xE00-0xE7F       0.7.0 camp bundles (crafted at any tanning rack; the DLL sets the camps up and packs them away):
    0xE00 MISC HW_Bundle_Hunter (Field Manual), 0xE04 COBJ HW_Recipe_Bundle_Hunter, 0xE10 ACTI HW_CampKit_Hunter,
    0xE14 ACTI HW_DryingRack, 0xE16 ALCH HW_Jerky, 0xE20 SPEL HW_CampBuff_HuntersRest (+ MGEF 0xE28-0xE29; kept for old saves),
    0xE40 GLOB HW_CampUp_Hunter (1 while the camp stands).
    0.8.0 Hunter upgrades / Set up Camp:
    0xE60 SPEL HW_Power_SetUpCamp, 0xE61 MGEF HW_SetUpCampEffect, 0xE62 GLOB HW_Learned_Camp,
    0xE64 ACTI HW_TrophyBoard, 0xE66 CONT HW_HunterChest, 0xE67 ACTI HW_FletchingBench, 0xE69 CONT HW_HunterBowRack,
    0xE6A GLOB HW_HunterRank, 0xE70-0xE75 SPEL rank buffs, 0xE76 MGEF draw speed, 0xE77 MGEF Skinner's Rest mark.
    0.41.0: 0xE78 ACTI HW_CampWell (the camp well).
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
          SmithingPowerModifier=139, StaminaRateMult=157,
          DestructionModifier=110, IllusionModifier=111, ResistFire=41, SneakModifier=105)  # 0.20.0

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
    (0x849, 'HW_BuffKindled_Destruction', 'Kindled Will: Focus', 'DestructionModifier', 10, 'Destruction spells cost 10% less.'),   # 0.20.0
    (0x84A, 'HW_BuffKindled_Fire', 'Kindled Will: Ember Skin', 'ResistFire', 25, 'Resist Fire +25%.'),
    (0x84B, 'HW_BuffVeil_Illusion', 'Veil of Quiet: Focus', 'IllusionModifier', 10, 'Illusion spells cost 10% less.'),
    (0x84C, 'HW_BuffVeil_Sneak', 'Veil of Quiet: Soft Step', 'SneakModifier', 15, 'Sneaking is 15% better.'),
]
BUFFS = [  # (fid, edid, name, desc, effect fids)
    (0x830, 'HW_BuffMarasMercy', "Mara's Mercy", 'Slept in the Sanctuary: Health regen +25%, Restoration 10% stronger, Resist Disease +25%. 24 game hours.', [0x840, 0x841, 0x842]),
    (0x831, 'HW_BuffStonewardRepose', 'Stoneward Repose', 'Slept in the Bastion: +40 armor, Alteration spells cost 10% less. 24 game hours.', [0x843, 0x844]),
    (0x832, 'HW_BuffOblivionsPact', "Oblivion's Pact", 'Slept in the Pocket Lair: summons last longer, Conjuration spells cost 10% less. 24 game hours.', [0x845, 0x846]),
    (0x833, 'HW_BuffTonalAttunement', 'Tonal Attunement', 'Slept in the Field Station: Smithing improvements 10% better, Stamina regen +20%. 24 game hours.', [0x847, 0x848]),
    (0x834, 'HW_BuffKindledWill', 'Kindled Will', 'Slept in the Forgecamp: Destruction spells cost 10% less, Resist Fire +25%. 24 game hours.', [0x849, 0x84A]),
    (0x835, 'HW_BuffVeilOfQuiet', 'Veil of Quiet', 'Slept in the Hollow: Illusion spells cost 10% less, sneaking 15% better. 24 game hours.', [0x84B, 0x84C]),
]
LAIRS = [  # (mgef, spel, edid, name)
    (0x810, 0x820, 'Restoration', "Sanctuary of Mara's Mercy"),
    (0x811, 0x821, 'Alteration', 'Bastion of Stone'),
    (0x812, 0x822, 'Conjuration', 'Daedric Pocket Lair'),
    (0x813, 0x823, 'Dwemer', 'Dwemer Field Station'),
    (0x814, 0x824, 'Destruction', 'Elemental Forgecamp'),  # 0.20.0: learned by converting an Arcane Camp (a lair heart)
    (0x815, 0x825, 'Illusion', 'Veiled Hollow'),
]

def m0():
    flags = 0x200 | 0x400 | 0x800 | 0x04000000
    mg = record('MGEF', OWN | 0x800, [sub('EDID', z('HW_M0_SummonTestDomeEffect')), sub('FULL', z('Raise Test Lair')),
                                      sub('DATA', mgef_data(flags, 1, -1, 1, 0)), sub('DNAM', z('Retired M0 test effect.'))])
    sp = power(0x801, 'HW_M0_SummonTestDome', 'Hearthward: Test Lair (M0)', 'Retired M0 test power.', 0x800)
    st = record('STAT', OWN | 0x802, [sub('EDID', z('HW_M0_TestDome')), sub('OBND', struct.pack('<6h', -296, -296, -296, 296, 296, 296)),
                                      sub('MODL', z('Renzo\\Hearthward\\HearthwardDome.nif')), sub('DNAM', bytes.fromhex('0000b4420000000000000000'))])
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

def workshop_cont():  # 0.35.0
    return record('CONT', OWN | 0x808, [
        sub('EDID', z('HW_WorkshopStorage')), sub('OBND', struct.pack('<6h', -34, -22, 0, 34, 22, 36)),
        sub('FULL', z('Workshop')), sub('MODL', z('Clutter\\Containers\\Chest01\\Chest01.nif')),
        sub('DATA', struct.pack('<Bf', 0, 0.0))])

def refr(fid, edid, base, pos):
    return record('REFR', OWN | fid, [sub('EDID', z(edid)), sub('NAME', struct.pack('<I', base)),
                                      sub('DATA', struct.pack('<6f', *pos, 0.0, 0.0, 0.0))], flags=0x400)  # persistent

def _site_chests():
    import sites_records
    return sites_records.chest_refs()


def base_data_slots():
    import base_data
    return base_data.SLOTS


def _base_anchors():
    import base_records
    return base_records.anchor_refs(sys.modules[__name__])


def cell_group():
    cid = OWN | 0x804
    cell = record('CELL', cid, [sub('EDID', z('HW_HoldingCell')), sub('DATA', struct.pack('<H', 0x1)),
                                sub('XCLL', bytes(92)), sub('FULL', z('Hearthward Holding'))])
    persistent = grup(cid, [refr(0x805, 'HW_LairStorageRef', OWN | 0x807, (0.0, 0.0, 0.0)),
                            refr(0x806, 'HW_HoldingMarker', 0x0000003B, (0.0, 0.0, 0.0)),
                            refr(0xE19, 'HW_CaravanTrunkRef', OWN | 0xE18, (0.0, 300.0, 0.0)),  # 0.7.0 caravan trunk
                            refr(0x809, 'HW_WorkshopStorageRef', OWN | 0x808, (0.0, -300.0, 0.0))]  # 0.35.0 workshop storage
                           + _base_anchors()  # 0.21.0 permanent base anchors
                           + [refr(fid, edid, OWN | base, (300.0 * (i + 1), 0.0, 0.0)) for i, (fid, edid, base) in enumerate(_site_chests())], gtype=8)  # 0.14.0+ camp site chests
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

# 0.19.0: every builder shares HW_LairBuilderKeyword; the lair options and shrines show only at a lair's builder
# (HW_BenchSite 0xC80 is 1-4 there; esp/sites_data.INST_BLOCK).
LAIR_BENCH = [ctda(OWN | 0xCBD, 0, 1)]  # 0.20.0: HW_BenchLair == 1 (set by the DLL at any lair; was HW_BenchSite 1-4)

def builder_records(gen):
    src = json.loads((Path(__file__).resolve().parent / 'furniture_src.json').read_text())
    furns = [builder_furn(d, src) for d in gen['builders']]
    toks, cobjs = [], []
    n = 0
    for e, name, model, conds in OPTION_RECIPES:
        toks.append(token(0xA00 + n, e, name, model))
        cobjs.append(recipe(0xB00 + n, 'HW_Recipe_' + e[7:], 0xA00 + n, [ctda(G[g], op, v) for g, op, v in conds] + LAIR_BENCH))
        n += 1
    for i, d in enumerate(gen['deities']):
        e = 'HW_Tok_Shrine_' + ''.join(c for c in d['key'] if c.isalnum())
        conds = [ctda(G['HW_ShrineChoice'], 1, i)]
        if d['wsn']:
            conds.append(ctda(G['HW_HasWintersun'], 0, 1))
        conds.append(ctda(BLESSED + i, 0, 1))  # 0.6.0: only once this deity's blessing has been received (set by the DLL)
        conds += LAIR_BENCH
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
    subs = [sub('EDID', z(edid)), sub('OBND', struct.pack('<6h', *bounds)), sub('FULL', z(name)), sub('MODL', z(model))]
    if verb:  # 0.47.0: None leaves the game's own "Activate" (the planters' soil, as CACO's)
        subs.append(sub('RNAM', z(verb)))
    return record('ACTI', OWN | fid, subs)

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

def supplies_chest():
    # 0.46.0 the Supplies Chest (0x80A, an id no generator or DLL source used): a camp storage chest with the vanilla large
    # Nordic chest mesh (Ruins_LargeChest.nif, its own vanilla collision; bounds as Skyrim.esm LargeChestNoRespawn)
    return record('CONT', OWN | 0x80A, [
        sub('EDID', z('HW_SuppliesChest')), sub('OBND', struct.pack('<6h', -65, -34, 0, 65, 34, 85)),
        sub('FULL', z('Supplies Chest')), sub('MODL', z('Clutter\\Ruins\\Ruins_LargeChest.nif')),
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
    # 0.19.0: a style's kit is crafted only once you own a camp of that style (HW_Owns_<style>, set by the DLL: a neutral
    # camp dedicated at its builder workbench, or a camp migrated from an older save). The old requirements became the
    # type-unlock quests (esp/sites_data.UNLOCK_QUESTS).
    war_conds = [ctda(OWN | 0xC95, 0, 1),                             # HW_Owns_War == 1
                 ctda_fn(47, OWN | 0xE01, 4, 1),                      # GetItemCount(bundle) < 1
                 ctda(OWN | 0xE41, 0, 0)]                             # HW_CampUp_War == 0
    miscs.append(misc(0xE02, 'HW_Bundle_Roost', 'Night Roost Bundle', sack, (-19, -26, -28, 18, 29, 41), 300, 10.0))
    roost_conds = [ctda(OWN | 0xC96, 0, 1),                         # HW_Owns_Roost == 1
                   ctda_fn(47, OWN | 0xE02, 4, 1),                  # GetItemCount(bundle) < 1
                   ctda(OWN | 0xE42, 0, 0)]                         # HW_CampUp_Roost == 0
    miscs.append(misc(0xE03, 'HW_Bundle_Caravan', "Nomad's Caravan Bundle", sack, (-19, -26, -28, 18, 29, 41), 400, 15.0))
    caravan_conds = [ctda(OWN | 0xC97, 0, 1),                      # HW_Owns_Caravan == 1
                     ctda_fn(47, OWN | 0xE03, 4, 1),                # GetItemCount(bundle) < 1
                     ctda(OWN | 0xE43, 0, 0)]                       # HW_CampUp_Caravan == 0
    hunter_conds = [ctda(OWN | 0xC94, 0, 1),                        # HW_Owns_Hunter == 1
                    ctda(OWN | 0xE62, 0, 0)]                         # HW_Learned_Camp == 0 (Field Manual teaches Set up Camp once)
    cobjs = [bundle_recipe(0xE04, 'HW_Recipe_Bundle_Hunter', 0xE00,
                           [(0x000DB5D2, 6), (0x000800E4, 6), (0x0006F993, 4), (0x0005ACE4, 1)], hunter_conds),  # 0.53.0: 2 more leather, no wolf pelts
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
             acti(0xE1C, 'HW_HitchPost', 'Hitching Post', 'Renzo\\Hearthward\\HitchingPost.nif', (-29, -16, 0, 29, 16, 113), 'Hitch horse'),
             acti(0xE15, 'HW_BloodChalice', 'Blood Chalice', 'DLC01\\Clutter\\DLC01ChaliceBlood.nif', (-13, -13, 0, 13, 21, 22), 'Drink'),
             acti(0xE14, 'HW_DryingRack', 'Meat Drying Rack', 'Clutter\\DeadAnimals\\FishRack01.nif', (-87, -144, 16, 87, 144, 194), 'Hang Meat'),
             acti(0xE64, 'HW_TrophyBoard', 'Trophy Board', 'Renzo\\Hearthward\\TrophyBoard.nif', (-116, -34, 0, 116, 34, 214), 'Examine'),  # 0.53.0: retired
             acti(0xE67, 'HW_FletchingBench', 'Fletching Bench', 'Clutter\\Common\\CommonTableSquare01.nif', (-42, -42, 0, 42, 42, 44), 'Use'),
             # 0.38.0 garden planters (vanilla meshes by path: the Solitude dirt planter, the Hearthfire greenhouse planter; the DLL
             # shows the planted flora on the dirt and keeps what is planted per planter spot in the co-save, HWN1)
             acti(0xE6B, 'HW_GardenPlanter', 'Soil', 'Architecture\\Solitude\\Clutter\\SBigPlanter02.nif', (-44, -44, 0, 44, 44, 97), None),  # 0.47.0 (GGMA-196 #2): the prompt reads Soil, as CACO's planters
             acti(0xE6C, 'HW_GardenPlanterLarge', 'Soil', '_BYOH\\Architecture\\BYOHHouse\\BYOHBYOHGreenhsPlanter01.nif', (-126, -55, -2, 126, 55, 47), None),
             # 0.40.0 the Route Planning Table (vanilla meshes by path: Skyrim.esm CivilWarTable01's table, CWMapActivator01's campaign map)
             acti(0xE6E, 'HW_RouteTable', 'Route Planning Table', 'Clutter\\CivilWar\\CivilWarTable01.nif', (-80, -64, 0, 84, 60, 63), 'Plan route'),
             acti(0xE6F, 'HW_RouteTableMap', 'Route Planning Table', 'Clutter\\CivilWar\\CWMapMarkers01.nif', (-68, -50, 0, 68, 50, 5), 'Plan route'),
             # 0.41.0 the camp well (vanilla FarmWell01.nif by path; Skyrim.esm STAT FarmWell01's bounds). No script and no keyword in the
             # plugin: with Tears of Kyne the DLL puts that mod's IvyRefillActivator keyword on it in memory (src/CampWell.cpp)
             acti(0xE78, 'HW_CampWell', 'Camp Well', 'Architecture\\Farmhouse\\FarmWell01.nif', (-192, -192, -32, 192, 192, 222), 'Draw water')]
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
    mgefs.append(record('MGEF', OWN | 0xE61, [sub('EDID', z('HW_SetUpCampEffect')), sub('FULL', z('Set up / Break Down Camp')),
                                              sub('DATA', mgef_data(flags_cast, 1, -1, 1, 0)),
                                              sub('DNAM', z('Sets up camp in front of you. With a camp standing, breaks it down instead, from any distance.'))]))
    # 0.55.3: one camp power. Same FormID, so saves, hotkeys and favorites keep it.
    spels.append(power(0xE60, 'HW_Power_SetUpCamp', 'Set up / Break Down Camp',
                       'Sets up camp in front of you (a fire, hides and a workbench). With a camp standing, breaks it down and packs it up instead, from any distance. Lesser power.', 0xE61))
    # Break Down Camp lesser power (0xE84 SPEL, 0xE85 MGEF; taken out of build_menu_records.FREE_POOL)
    mgefs.append(record('MGEF', OWN | 0xE85, [sub('EDID', z('HW_BreakDownCampEffect')), sub('FULL', z('Break Down Camp')),
                                              sub('DATA', mgef_data(flags_cast, 1, -1, 1, 0)),
                                              sub('DNAM', z('Break down and pack up your standing camp, from any distance.'))]))
    # 0.55.3: legacy. No longer granted (Set up / Break Down Camp does both) and removed from the player on load; kept so old
    # saves never point at a missing form, and its effect still breaks camp.
    spels.append(power(0xE84, 'HW_Power_BreakDownCamp', 'Break Down Camp',
                       'Break down and pack up your standing camp from any distance. Lesser power.', 0xE85))
    mgefs.append(buff_mgef(0xE76, 'HW_CampBuffHunter_Draw', "Hunter's Rest: Quick Hands", 78, 'Bows draw faster.'))  # BowSpeedBonus
    flags_mark = 0x2 | 0x200 | 0x800
    mgefs.append(record('MGEF', OWN | 0xE77, [sub('EDID', z('HW_SkinnersRest_Mark')), sub('FULL', z("Skinner's Rest")),
                                              sub('DATA', mgef_data(flags_mark, 1, -1, 0, 0)),
                                              sub('DNAM', z("A hunter's eye for hides. Skinning is faster (with Simple Hunting Overhaul)."))]))
    # 0.38.0 the Alchemy totem's mark: a hidden, costless effect added to a potion or poison brewed at a camp alchemy lab while the
    # totem stands there. It makes the camp brew a separate created potion (the engine shares one created form per effect list), so
    # its value can be doubled without touching potions brewed anywhere else (src/Garden.inl). Script archetype, no script: it does nothing.
    flags_brew = 0x8000 | 0x200 | 0x400 | 0x800 | 0x04000000  # hide in UI, no duration, no magnitude, no area, painless
    mgefs.append(record('MGEF', OWN | 0xE6D, [sub('EDID', z('HW_CampBrewMark')), sub('FULL', z('Camp-brewed')),
                                              sub('DATA', mgef_data(flags_brew, 1, -1, 1, 0)),
                                              sub('DNAM', z('Brewed at a camp under an Alchemy totem: worth more gold.'))]))
    # 0.9.0: the rank buffs. Draw speed moved off BowSpeedBonus (AV 78 is Steady Hand's zoom time scale, not draw
    # speed) onto WeaponSpeedMult (AV 85), the actor value vanilla Quick Shot uses; see draw_entries(). Rank 3+ adds
    # the sneak-bow perk entries (HW_Perk_HunterSneakBow, gated on HW_HunterRank and the Skinner's Rest mark),
    # rank 4/5 add Detect Animals.
    def rank_ability(fid, edid, name, desc, effects, draw=0, detect=0):
        entries = [(e, m, 0, []) for e, m in effects]
        if draw:
            entries += draw_entries(draw / 100.0)
        if detect:
            entries.append((0xF11, 0, detect, []))
        return ability2(fid, edid, name, desc, entries)
    spels.append(rank_ability(0xE70, 'HW_CampBuff_SkinnersRest', "Skinner's Rest",
        "Slept in a Hunter's Camp: you skin faster and may take an extra hide. Lasts 24 game hours.",
        [(0xE77, 0)]))
    spels.append(rank_ability(0xE71, 'HW_CampBuff_Tracker', 'Tracker',
        "Slept in a Hunter's Camp: bows do 5% more damage, Stamina regenerates 10% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 5), (0xE29, 10)]))
    spels.append(rank_ability(0xE72, 'HW_CampBuff_HunterRank', 'Hunter',
        "Slept in a Hunter's Camp: bows do 8% more damage and draw 8% faster, Stamina regenerates 10% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 8), (0xE29, 10)], draw=8))
    spels.append(rank_ability(0xE73, 'HW_CampBuff_Stalker', 'Stalker',
        "Slept in a Hunter's Camp: bows do 12% more damage and draw 12% faster, sneak attacks with a bow are 15% stronger, Stamina regenerates 15% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 12), (0xE29, 15)], draw=12))
    spels.append(rank_ability(0xE74, 'HW_CampBuff_Warden', 'Warden of the Wild',
        "Slept in a Hunter's Camp: bows do 15% more damage and draw 15% faster, sneak attacks with a bow are 25% stronger, you sense animals within 30 m, Stamina regenerates 15% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 15), (0xE29, 15)], draw=15, detect=98))
    spels.append(rank_ability(0xE75, 'HW_CampBuff_MasterHunt', 'Master of the Hunt',
        "Slept in a Hunter's Camp: bows do 20% more damage and draw 20% faster, sneak attacks with a bow are 40% stronger, you sense animals within 60 m, Stamina regenerates 20% faster, and you skin better. 24 game hours.",
        [(0xE77, 0), (0xE28, 20), (0xE29, 20)], draw=20, detect=197))
    chests = [war_rack(), caravan_trunk(), supplies_chest(),
              record('CONT', OWN | 0xE66, [sub('EDID', z('HW_HunterChest')), sub('OBND', struct.pack('<6h', -34, -22, 0, 34, 22, 36)),
                                           sub('FULL', z("Hunter's Chest")), sub('MODL', z('Clutter\\Containers\\Chest01\\Chest01.nif')),
                                           sub('DATA', struct.pack('<Bf', 0, 0.0))]),
              record('CONT', OWN | 0xE69, [sub('EDID', z('HW_HunterBowRack')), sub('OBND', struct.pack('<6h', -16, 0, 1, 15, 9, 127)),
                                           sub('FULL', z('Bow Rack')), sub('MODL', z('Clutter\\WeaponRack\\WRSingle01.nif')),
                                           sub('DATA', struct.pack('<Bf', 0, 0.0))])]
    return miscs, cobjs, actis, [jerky()], mgefs, spels, globs, chests, lights

# --------------------------------------------------------------------------------------------------
# 0.9.0 Hunter's Ledger: quests Q1-Q5, sneak-bow perk, Detect Animals, quest reward effects.
# IDs 0xF00-0xF7F (ESL range, no compaction):
#   0xF00-0xF04 QUST HW_Q1..HW_Q5 (stages, log entries, objectives, aliases; no script, the DLL drives them)
#   0xF08 PERK HW_Perk_HunterSneakBow (hidden; Mod Sneak Attack Mult entries gated on rank / rewards / rested)
#   0xF10 MGEF HW_HunterDraw (WeaponSpeedMult), 0xF11 MGEF HW_DetectAnimals (Detect Life, animals only)
#   0xF12-0xF15 MGEF Pack Bond carry, Ghost Step sneak, Stag's Blessing heal rate, Cat's Eye (Night Eye fallback)
#   0xF20 SPEL HW_HunterQuestBuffs (the quest reward effects, each gated on its HW_Reward global)
#   0xF30-0xF35 GLOB HW_RewardPackBond, HW_RewardGhostStep, HW_RewardStag (1 spared, 2 hunted), HW_RewardCatsEye,
#               HW_RewardLore, HW_WolfMode
#   (0xF40, 0xF41: the Greymantle and White Stag pelt MISCs, removed in 0.53.0), 0xF48 ACTI HW_ClawMarkedTree
#   0xF50 NPC_ HW_Greymantle (EncWolf copy), 0xF51 NPC_ HW_WhiteStag (EncElk copy)
AV_WEAPONSPEED, AV_SNEAK, AV_CARRY, AV_HEALRATE, AV_HEALTH = 85, 15, 32, 155, 24
PERK_QUICKSHOT = 0x105F19
KW_ANIMAL, KW_BOW = 0x013798, 0x01E715
FN_GETAV, FN_GETBASEAV, FN_ISSNEAKING, FN_INTERIOR, FN_HASMGEF, FN_HASPERK, FN_HASKW, FN_EQUIPTYPE = 14, 277, 286, 300, 214, 448, 560, 597
REWARD = dict(PackBond=OWN | 0xF30, GhostStep=OWN | 0xF31, Stag=OWN | 0xF32, CatsEye=OWN | 0xF33, Lore=OWN | 0xF34, WolfMode=OWN | 0xF35)

def ability2(fid, edid, name, desc, entries):
    """entries: (mgef local id, magnitude, area, [CTDA subs]); the same effect may appear twice with different conditions."""
    spit = struct.pack('<IIIfIIffI', 0, 0x1, 4, 0.0, 0, 0, 0.0, 0.0, 0)  # ability, constant, self
    subs = [sub('EDID', z(edid)), sub('OBND', b'\0' * 12), sub('FULL', z(name)),
            sub('ETYP', struct.pack('<I', 0x00013F44)), sub('DESC', z(desc)), sub('SPIT', spit)]
    for eff, mag, area, conds in entries:
        subs += [sub('EFID', struct.pack('<I', OWN | eff)), sub('EFIT', struct.pack('<fII', float(mag), int(area), 0))] + conds
    return record('SPEL', OWN | fid, subs)

def draw_entries(x):
    """Bow draw speed +x on WeaponSpeedMult (AV 85), the value vanilla Quick Shot adds 1.3 to. 0 there means 1.0, so a
    lone +x would *slow* the bow; we add 1+x without Quick Shot and x with it. Each half only runs while the value is
    exactly what it expects (nothing else, e.g. Survival hunger or another mod, is modifying it): otherwise the bonus
    stays off rather than stacking wrongly. The window includes our own contribution so the condition is stable."""
    bow = ctda_fn(FN_EQUIPTYPE, 1, 0, 7)                       # GetEquippedItemType(right) == 7 (bow)
    def window(base, add):
        return [ctda_fn(FN_GETAV, AV_WEAPONSPEED, 3, base - 0.01),
                ctda_fn(FN_GETAV, AV_WEAPONSPEED, 5, base + 0.01, or_next=True),
                ctda_fn(FN_GETAV, AV_WEAPONSPEED, 3, base + add - 0.01),
                ctda_fn(FN_GETAV, AV_WEAPONSPEED, 5, base + add + 0.01)]
    return [(0xF10, 1.0 + x, 0, [bow, ctda_fn(FN_HASPERK, PERK_QUICKSHOT, 0, 0)] + window(0.0, 1.0 + x)),
            (0xF10, x, 0, [bow, ctda_fn(FN_HASPERK, PERK_QUICKSHOT, 0, 1)] + window(1.3, x))]

def perk_entry_sneak_bow(prio, owner_conds, value):
    """Mod Sneak Attack Mult (entry point 0x12), Add Value (2), 3 condition tabs; tab 0 perk owner, tab 1 weapon."""
    subs = [sub('PRKE', bytes([2, 0, prio])), sub('DATA', bytes([0x12, 2, 3])),
            sub('PRKC', b'\x00')] + owner_conds + [
            sub('PRKC', b'\x01'), ctda_fn(FN_HASKW, KW_BOW, 0, 1),
            sub('EPFT', b'\x01'), sub('EPFD', struct.pack('<f', value)), sub('PRKF', b'')]
    return subs

def sneak_bow_perk():
    """Bow sneak attacks: the design's '+15% / +25% / +40%' is added to the multiplier (not multiplied), measured
    against vanilla's x2 bow sneak attack: +0.30 / +0.50 / +0.80 (0.52.0: no quest reward adds to it any more). Every entry needs the Skinner's Rest mark (any Hunter rested buff active)."""
    rested = ctda_fn(FN_HASMGEF, OWN | 0xE77, 0, 1)
    rank = OWN | 0xE6A
    subs = [sub('EDID', z('HW_Perk_HunterSneakBow')), sub('FULL', z("Hunter's Patience")),
            sub('DESC', z('Rested at a Hunter\'s Camp of rank 3 or more, sneak attacks with a bow do more damage.')),
            sub('DATA', bytes([0, 0, 1, 0, 1]))]  # not a trait, level 0, 1 rank, not playable, hidden
    subs += perk_entry_sneak_bow(1, [rested, ctda(rank, 0, 3)], 0.30)
    subs += perk_entry_sneak_bow(1, [rested, ctda(rank, 0, 4)], 0.50)
    subs += perk_entry_sneak_bow(1, [rested, ctda(rank, 3, 5)], 0.80)
    # 0.52.0: the quest rewards Stag Strike (+0.20) and Cat's Eye (+0.20) no longer add to it (see ledger_rewards())
    return record('PERK', OWN | 0xF08, subs)

# Vanilla data copied as-is (Skyrim.esm, index 00 in both files, so no FormID remap is needed):
# DetectLifeFriendExteriorSelfFF (0x1019DA) DATA, and NightEyeEffect (0x06B10C) DATA + VMAD (magicNightEyeScript,
# all seven properties point at Skyrim.esm forms: imagespace modifiers 0x6B10A/0x6B10B/0x6B108, global 0x0EFC75,
# sounds 0x07C723/0x07C722, fDelay 0.96).
DETECT_DATA = bytes.fromhex('121022040000c8410000000012000000ffffffff0000000090ba030000000000460100000000000032000000c80000000000000000000000000000000000000013000000ffffffff00000000000000000100000000000000ffffffff1cfb020000000000000000000000803e000000000000803f000000000000000000000000000000001efb020000000000020000000000000000000000')
NIGHTEYE_DATA = bytes.fromhex('00090208000000000000000015000000ffffffff0000000010b1060000000000000000000000000000000000000000000000003f00000000000000000000000001000000ffffffff00000000000000000100000000000000ffffffff0fb10600000000000000000000000000000000000000803f000000000000000000000000000000000000000000000000000000000000000000000000')
NIGHTEYE_VMAD = bytes.fromhex('05000200010013006d616769634e696768744579655363726970740007000700496e74726f465801010000ffff0ab1060018004e696768744579655472616e736974696f6e476c6f62616c01010000ffff75fc0e000c00496e74726f536f756e64465801010000ffff23c7070007004f7574726f465801010000ffff0bb106000c004f7574726f536f756e64465801010000ffff22c7070006004d61696e465801010000ffff08b1060006006644656c617904018fc2753f')
CAST_OFF = 0x50  # casting type, delivery: offsets in MGEF DATA (see mgef_data)

def as_constant_self(data):
    d = bytearray(data)
    struct.pack_into('<II', d, CAST_OFF, 0, 0)  # constant effect, self
    return bytes(d)

def parse_vmad(b):
    """Parse-verify a VMAD (version 5, object format 2): returns [(script, [(prop, type, value)])]; asserts it is consumed."""
    o = 0
    ver, fmt, n = struct.unpack_from('<hhH', b, o); o += 6
    assert ver == 5 and fmt == 2, (ver, fmt)
    out = []
    for _ in range(n):
        ln = struct.unpack_from('<H', b, o)[0]; o += 2; name = b[o:o + ln].decode(); o += ln
        flags, np_ = struct.unpack_from('<BH', b, o); o += 3
        props = []
        for _ in range(np_):
            ln = struct.unpack_from('<H', b, o)[0]; o += 2; pn = b[o:o + ln].decode(); o += ln
            t, st = struct.unpack_from('<BB', b, o); o += 2
            if t == 1:
                _, alias, fid = struct.unpack_from('<HhI', b, o); o += 8; props.append((pn, 'object', fid))
            elif t == 4:
                props.append((pn, 'float', struct.unpack_from('<f', b, o)[0])); o += 4
            else:
                raise AssertionError(f'unhandled property type {t}')
        out.append((name, props))
    assert o == len(b), (o, len(b))
    return out

def hunter_mgefs():
    mg = [buff_mgef(0xF10, 'HW_HunterDraw', "Hunter's Rest: Quick Hands", AV_WEAPONSPEED, 'Bows draw faster.'),
          # 0.52.0: 0xF12 (was Pack Bond's carry weight, retired) is White Stag's Vigor; every Ledger reward has its own effect type
          buff_mgef(0xF12, 'HW_WhiteStagVigor_Health', "White Stag's Vigor", AV_HEALTH, 'Health +50.'),
          buff_mgef(0xF13, 'HW_GhostStep_Sneak', 'Ghost Step', AV_SNEAK, 'Sneak +10.'),
          buff_mgef(0xF14, 'HW_StagBlessing_Heal', "Stag's Blessing", AV_HEALRATE, 'Health regenerates 15% faster outdoors.')]
    animal = ctda_fn(FN_HASKW, KW_ANIMAL, 0, 1)
    mg.append(record('MGEF', OWN | 0xF11, [sub('EDID', z('HW_DetectAnimals')), sub('FULL', z('Detect Animals')),
                                           sub('MDOB', struct.pack('<I', 0x00104F70)),
                                           sub('DATA', as_constant_self(DETECT_DATA)), sub('DNAM', z('You sense nearby animals through walls and brush.')),
                                           animal]))
    parse_vmad(NIGHTEYE_VMAD)
    # 0.53.8: the Orphans of the Pack reward, shown in Active Effects (a script-archetype effect with no script: it only shows its name)
    mg.append(record('MGEF', OWN | 0x9F8, [sub('EDID', z('HW_PackBond_Calm')), sub('FULL', z('Friend of the Wild')),
                                           sub('DATA', mgef_data(0x2 | 0x200 | 0x800 | 0x1000, 1, -1, 0, 0)),
                                           sub('DNAM', z('Gentle animals (deer, elk, foxes, hares, goats, horkers and farm animals) do not run from you unless you attack one.'))]))
    # 0.53.14: the Sabre Cat Pair reward (a perk, which Active Effects never lists), shown in Active Effects the same way: a
    # script-archetype effect with no script and no actor value, Hide in UI off; it only shows its name
    mg.append(record('MGEF', OWN | 0xF84, [sub('EDID', z('HW_SabresBite_Show')), sub('FULL', z("Sabre's Bite")),
                                           sub('DATA', mgef_data(0x2 | 0x200 | 0x800 | 0x1000, 1, -1, 0, 0)),
                                           sub('DNAM', z('Critical hits do 15% more damage.'))]))
    # 0.53.18: the Hunter's Path final reward (Predator Vision), shown in Active Effects the same way: a script-archetype effect
    # with no script and no actor value, Hide in UI off; it only shows its name and description
    mg.append(record('MGEF', OWN | 0xEB4, [sub('EDID', z('HW_PredatorVision_Show')), sub('FULL', z('Predator Vision')),
                                           sub('DATA', mgef_data(0x2 | 0x200 | 0x800 | 0x1000, 1, -1, 0, 0)),
                                           sub('DNAM', z("The Hunter's Path grants Predator Vision: toggle Night Vision and Predator Vision at will."))]))
    mg.append(record('MGEF', OWN | 0xF15, [sub('EDID', z('HW_CatsEye_NightEye')), sub('VMAD', NIGHTEYE_VMAD), sub('FULL', z("Cat's Eye")),
                                           sub('KSIZ', struct.pack('<I', 1)), sub('KWDA', struct.pack('<I', 0x000AD7C6)),
                                           sub('DATA', as_constant_self(NIGHTEYE_DATA)), sub('DNAM', z("Fallback if Predator Vision is not loaded: you can see in the dark while rested."))]))
    return mg

def catseye_fallback_glob():
    """0.48.0: HW_CatsEyeFallback's id (allocated by build_menu_records.py in build_ids.json)"""
    import json
    ids = json.loads((Path(__file__).resolve().parent / 'build_ids.json').read_text())
    if 'GLOB:HW_CatsEyeFallback' not in ids:
        import build_menu_records
        used = set(ids.values())
        build_menu_records.alloc(ids, 'GLOB:HW_CatsEyeFallback', None, used)
        (Path(__file__).resolve().parent / 'build_ids.json').write_text(json.dumps(ids, indent=1, sort_keys=True) + '\n')
    return ids['GLOB:HW_CatsEyeFallback']

def quest_buffs():
    """0.52.0: retired. The Ledger rewards are permanent abilities and a perk the DLL adds once their trophy is mounted on the
    Trophy Rack (ledger_rewards()). The record stays, empty, so a save that still carries it loads cleanly; the DLL removes it."""
    return ability2(0xF20, 'HW_HunterQuestBuffs', "Hunter's Ledger", "Retired in 0.52.0.", [])

LQ_GLOBS = ['HW_LQ_PupFeeds', 'HW_LQ_GrowFeeds', 'HW_LQ_Wolves', 'HW_LQ_Skins', 'HW_LQ_Hits']  # 0.52.0 live x/y counts in objective text


def lq_glob_ids():
    """0.52.0: the Ledger count globals' ids (allocated once by build_menu_records.alloc into build_ids.json)"""
    import json
    idf = Path(__file__).resolve().parent / 'build_ids.json'
    ids = json.loads(idf.read_text())
    if any('GLOB:' + e not in ids for e in LQ_GLOBS):
        import build_menu_records
        used = set(ids.values())
        for e in LQ_GLOBS:
            build_menu_records.alloc(ids, 'GLOB:' + e, None, used)
        idf.write_text(json.dumps(ids, indent=1, sort_keys=True) + '\n')
    return {e: ids['GLOB:' + e] for e in LQ_GLOBS}


def perk_mult_crit(fid, edid, name, desc, mult):
    """Calculate My Critical Hit Damage (entry point 2), Multiply Value (3), 3 condition tabs, no conditions."""
    subs = [sub('EDID', z(edid)), sub('FULL', z(name)), sub('DESC', z(desc)),
            sub('DATA', bytes([0, 0, 1, 0, 1])),  # not a trait, level 0, 1 rank, not playable, hidden
            sub('PRKE', bytes([2, 0, 0])), sub('DATA', bytes([2, 3, 3])),
            sub('EPFT', b'\x01'), sub('EPFD', struct.pack('<f', mult)), sub('PRKF', b'')]
    return record('PERK', OWN | fid, subs)


# 0.52.0 the Trophy Rack and the Ledger rewards (ids beside the hunter block, outside build_menu_records' pool):
#   0xF09 PERK HW_Perk_SabresBite, 0xF0B SPEL HW_GhostStep, 0xF0C SPEL HW_StagBlessing, 0xF0E SPEL HW_WhiteStagVigor,
#   0xF0F ACTI HW_TrophyRack. Each reward has its own magic effect (none shares an actor value with another Hearthward effect).
# 0.53.14: 0xF84 MGEF HW_SabresBite_Show, 0xF85 SPEL HW_SabresBite: the Sabre's Bite perk's Active Effects entry (display only).
# 0.53.18: 0xEB4 MGEF HW_PredatorVision_Show, 0xEB5 SPEL HW_PredatorVision: the Hunter's Path Predator Vision Active Effects entry (display only).
# 0.53.0: 0xF0F is the Hunter's Totem (same form and EDID, so standing camps and saves keep it): a carved pole that grows a tier
# per finished Ledger quest, in a ring of standing stones.
RACK_BOUNDS = (-73, -54, 0, 74, 77, 380)  # the footing, the stones, every tier and the tallest crown (tools/art/totempole.py)


def ledger_rewards():
    perks = [perk_mult_crit(0xF09, 'HW_Perk_SabresBite', "Sabre's Bite", 'Critical hits do 15% more damage.', 1.15)]
    spels = [ability2(0xF0B, 'HW_GhostStep', 'Ghost Step', 'Sneak +10.', [(0xF13, 10, 0, [])]),
             ability2(0xF0C, 'HW_StagBlessing', "Stag's Blessing", 'Health regenerates 15% faster outdoors.',
                      [(0xF14, 15, 0, [ctda_fn(FN_INTERIOR, 0, 0, 0)])]),
             ability2(0xF0E, 'HW_WhiteStagVigor', "White Stag's Vigor", 'Health +50.', [(0xF12, 50, 0, [])]),
             ability2(0x9F9, 'HW_FriendOfTheWild', 'Friend of the Wild',
                      'Gentle animals (deer, elk, foxes, hares, goats, horkers and farm animals) do not run from you unless you attack one.', [(0x9F8, 0, 0, [])]),
             ability2(0xF85, 'HW_SabresBite', "Sabre's Bite", 'Critical hits do 15% more damage.', [(0xF84, 0, 0, [])]),  # 0.53.14 display only
             ability2(0xEB5, 'HW_PredatorVision', 'Predator Vision',
                      "The Hunter's Path grants Predator Vision: toggle Night Vision and Predator Vision at will.", [(0xEB4, 0, 0, [])])]  # 0.53.18 display only
    actis = [acti(0xF0F, 'HW_TrophyRack', "Hunter's Totem", 'Renzo\\Hearthward\\HuntersTotem.nif', RACK_BOUNDS, 'Examine')]
    return perks, spels, actis

def qust(fid, edid, name, stages, objectives, aliases, hidden=False, globs=()):
    """stages: (index, log text or None, complete?); objectives: (index, text, target alias or None); aliases: names (ids 0..).
    hidden (0.37.2, the Hearthward Road): the record stays (saves and the DLL's stage wiring keep working) but the player never sees it:
    no name, so no journal entry or start message; no stage log text; objective text empty (the DLL no longer displays them either)."""
    subs = [sub('EDID', z(edid))] + ([] if hidden else [sub('FULL', z(name))]) + [
            sub('DNAM', struct.pack('<HBBII', 0, 50, 0, 0, 8))]  # flags 0 (not start-game enabled), priority 50, side quest
    subs += [sub('QTGL', struct.pack('<I', OWN | g)) for g in globs]  # 0.52.0: globals shown in objective text (<Global=EDID>)
    subs += [sub('NEXT', b'')]
    for idx, log, done in stages:
        subs += [sub('INDX', struct.pack('<HBB', idx, 0, 0))]
        if log is not None and not hidden:
            subs += [sub('QSDT', bytes([1 if done else 0])), sub('CNAM', z(log))]
        elif hidden:
            subs += [sub('QSDT', bytes([1 if done else 0]))]
        else:
            subs += [sub('QSDT', b'\x00')]
    for idx, text, target in objectives:
        subs += [sub('QOBJ', struct.pack('<H', idx)), sub('FNAM', struct.pack('<I', 0)), sub('NNAM', z('' if hidden else text))]
        if target is not None:
            subs += [sub('QSTA', struct.pack('<iI', target, 0))]
    subs += [sub('ANAM', struct.pack('<I', len(aliases)))]
    for i, nm in enumerate(aliases):
        # optional, allow dead, allow disabled: the DLL forces refs in (TESQuest::ForceRefIntoAlias)
        subs += [sub('ALST', struct.pack('<I', i)), sub('ALID', z(nm)), sub('FNAM', struct.pack('<I', 0x2 | 0x10 | 0x80)),
                 sub('VTCK', struct.pack('<I', 0)), sub('ALED', b'')]
    return record('QUST', OWN | fid, subs)

# 0.52.0: the Ledger quests are offered at the Trophy Rack every camp comes with (Accept / Not now) and never start by
# themselves. No den, cot or plaque is needed any more. A finished quest's trophy is mounted there, and only then does its
# reward start. 0.53.0: the rack is the Hunter's Totem (same form, 0xF0F). It offers the quests one at a time in this order
# and grows a tier for each; nothing is handed in (the pelt steps are hunts now, and stage 60 of Beast of the Hunt, the
# pelt hand-in, is skipped: the DLL moves a save waiting there to 100). Quest ids and stage numbers are unchanged.
QUESTS = [
    (0xF00, 'HW_Q1_OrphansOfThePack', 'Orphans of the Pack', [
        (10, 'A wolf pup has been watching my camp from the tree line. If I leave food for it, it may learn to trust me.', False),
        (20, 'The pup trusts me now and comes into camp.', False),
        (30, 'The pup comes into camp now. If I sleep at camp with it close by, it should stay.', False),
        (40, 'The pup stayed the night and follows me around camp. It needs feeding while it grows.', False),
        (50, "The wolf is fully grown. I should decide at the Hunter's Totem where it belongs.", False),
        (100, "The wolf has a home with me. Its tier belongs on the Hunter's Totem at camp: once it is carved, the gentle animals of Skyrim will not run from me, and the wolf will walk with me as my companion.", True)],
     [(10, "Feed the pup on three different days (<Global=HW_LQ_PupFeeds>/3, at the Hunter's Totem)", 0), (20, 'Let the pup come into camp', 0),
      (30, 'Sleep at camp with the pup nearby', 0), (40, 'Feed the young wolf on five different days (<Global=HW_LQ_GrowFeeds>/5)', 0),
      (50, "Decide the wolf's place (Hunter's Totem)", 0)], ['Wolf', 'HuntersTotem'], False, ['HW_LQ_PupFeeds', 'HW_LQ_GrowFeeds']),
    (0xF01, 'HW_Q2_BeastOfTheHunt', 'Beast of the Hunt', [
        (10, 'A great grey wolf has been killing at the edge of the marches. If I hunt its kin, their scars should tell me more.', False),
        (20, 'The wolves I hunted were scarred by a beast the hunters call Greymantle. Its trail starts at a claw-marked stump not far from camp.', False),
        (30, 'Fresh claw marks. The trail leads on to another tree.', False),
        (40, 'Another tree, deeper scratches. One more and I should find its lair.', False),
        (50, 'Greymantle is close. I must kill it.', False),
        (60, "Greymantle is dead. Its head belongs on the Hunter's Totem.", False),
        (100, "Greymantle is dead. Its head on the Hunter's Totem teaches me Ghost Step: I move more quietly (Sneak +10).", True)],
     [(10, 'Hunt wolves (<Global=HW_LQ_Wolves>/8)', None), (20, 'Find the first claw-marked tree', 0),
      (30, 'Find the second claw-marked tree', 1), (40, 'Find the third claw-marked tree', 2), (50, 'Kill Greymantle', 3)],
     ['Tree1', 'Tree2', 'Tree3', 'Greymantle', 'HuntersTotem'], False, ['HW_LQ_Wolves']),
    (0xF02, 'HW_Q3_WhiteStag', 'The White Stag', [
        (10, 'Hunters speak of a white stag seen at dawn near camp. I should look for it early, between five and eight, in clear weather.', False),
        (20, 'There it is. If I stay hidden, it may lead me somewhere.', False),
        (30, 'The stag has stopped in a quiet glade. Its fate is mine to decide.', False),
        (40, 'I have chosen to hunt the white stag.', False),
        (100, "I let the white stag go. Once I record it on the Hunter's Totem, Stag's Blessing is mine: my wounds close 15% faster outdoors.", True),
        (110, "The white stag is mine. Its skull belongs on the Hunter's Totem: mounted there, White Stag's Vigor gives me 50 more health.", True)],
     [(10, 'Find the white stag near camp at dawn (5-8 am, clear weather)', 0),  # 0.53.7: marker on the stag, or on the camp while it is not out (20, 'Stalk the white stag without being seen', 0),
      (30, "Decide the white stag's fate", 0), (40, 'Hunt the white stag', 0)], ['Stag'], False, []),
    (0xF03, 'HW_Q4_SabreCatPair', 'The Sabre Cat Pair', [
        (10, 'Hunters say sabre cats run in pairs, and that some mates are white. A sabre cat and a snowy one would make a fine pair on the totem.', False),
        (20, "The pair is complete. Their teeth belong on the Hunter's Totem.", False),
        (100, "The sabre-cat pair is on the Hunter's Totem. Sabre's Bite: my critical hits do 15% more damage.", True)],
     [(10, 'Hunt a sabre cat and a snowy sabre cat', None), (20, "Mount the sabre-cat pair on the Hunter's Totem", None)], [], False, []),
    (0xF04, 'HW_Q5_Apprentice', "The Hunter's Apprentice", [
        (10, 'A young hunter named Elsa has come to my camp and asks to learn the trade. She wants to see me hunt first.', False),
        (20, 'I took her on. First lesson: skinning. She will watch while I work.', False),
        (30, 'Second lesson: the bow. Archery targets or live game will do, as long as she can watch.', False),
        (40, 'Last lesson: her first quiver. She will make it from a wolf she sees me take down.', False),
        (100, "Elsa is a journeyman hunter now, and she would follow me if I asked. Mounted on the Hunter's Totem, her shield brings Lore of the Hunt: more jerky and arrows in the Hunter's Chest.", True)],
     [(10, 'Show the apprentice you can hunt: 4 animals', 0), (20, 'Skin animals with the apprentice close by (<Global=HW_LQ_Skins>/3)', 0),
      (30, 'Land arrows on archery targets or game while she watches (<Global=HW_LQ_Hits>/20)', 0), (40, 'Take down a wolf with the apprentice close by', 0)], ['Apprentice'], False, ['HW_LQ_Skins', 'HW_LQ_Hits']),
]

def npc_copy(fid, edid, name, hexsubs, height, acbs_flags, acbs_level, calc_min):
    """A creature NPC_ copied from a vanilla one (all its FormIDs are Skyrim.esm), with our EDID/FULL/height/ACBS."""
    out = []
    for tag, data in hexsubs:
        d = bytes.fromhex(data)
        if tag == 'EDID': d = z(edid)
        elif tag == 'FULL': d = z(name)
        elif tag == 'NAM6': d = struct.pack('<f', height)
        elif tag == 'ACBS':
            b = bytearray(d); struct.pack_into('<I', b, 0, acbs_flags); struct.pack_into('<hHH', b, 8, acbs_level, calc_min, 0); d = bytes(b)
        out.append(sub(tag, d))
    return record('NPC_', OWN | fid, out)

ENCWOLF = [('EDID', ''), ('OBND', 'ecffb6ff000014004a004e00'), ('ACBS', '180000000000000002000000000064002300000000000000'),
    ('SNAM', '1300000000000000'), ('SNAM', '93e8020000000000'), ('SNAM', '93e0030000000000'), ('SNAM', '91e6030000000000'),
    ('INAM', '9ead0300'), ('VTCK', 'a7f60100'), ('RNAM', '0a320100'), ('WNAM', 'fb020c00'), ('ATKR', '0a320100'),
    ('AIDT', '000432030002010000000000d0070000dc050000'), ('CNAM', 'e6310100'), ('FULL', ''), ('DATA', ''),
    ('DNAM', '110f11110f0f0f0f0f200f0f0f0f0f0f0f0f00000000000000000000000000000000000016000000cd0000000000000001000100'),
    ('ZNAM', 'e87b0500'), ('NAM5', 'ff00'), ('NAM6', '0000803f'), ('NAM7', '00004842'), ('NAM8', '01000000'),
    ('CSCR', 'c7850a00'), ('DPLT', '475f0900'), ('QNAM', '8180003f8180003f8180003f')]
ENCELK = [('EDID', ''), ('OBND', 'daff75ff000026008b00b300'), ('ACBS', '480000000000000001000000000064002300000000000000'),
    ('SNAM', '95e0030000000000'), ('SNAM', '94e8020000000000'), ('SNAM', '1300000000000000'), ('SNAM', 'bc1a0f0000000000'),
    ('INAM', '7cad0300'), ('VTCK', 'ba1f0400'), ('RNAM', 'ed310100'), ('ATKR', 'ed310100'),
    ('AIDT', '00003203000101000000000000000000dc050000'), ('PKID', '33a70100'), ('CNAM', '1dce0100'), ('FULL', ''), ('DATA', ''),
    ('DNAM', '0f0f0f0f0f0f0f0f0f0f0f0f0f0f0f0f0f0f00000000000000000046000000000000000032000000190000000000000001000100'),
    ('ZNAM', '603a0900'), ('NAM5', 'ff00'), ('NAM6', '0000803f'), ('NAM7', '00004842'), ('NAM8', '01000000'),
    ('CSCR', '08fa0f00'), ('DPLT', '83d41000'), ('QNAM', 'f0f0f03ff0f0f03ff0f0f03f')]  # QNAM: a pale tint (vanilla elk 0x3efeff00)

GREYMANTLE = [x for x in ENCWOLF if x != ('SNAM', '91e6030000000000')]  # 0.52.0: not in WolfFaction (0x03E691): it stays hostile

# 0.53.11: HW_CampWolf (0xC4F), the Orphans of the Pack camp wolf (pup and grown) and the Night Wolf site pet. An EncWolf copy (same race,
# look, sounds, stats) with: Aggro Radius Behavior OFF (EncWolf's is on, warn/attack 2000, attack 1500: an actor with it attacks any Neutral
# or Enemy inside the attack radius whatever its Aggression, which is how the 0.53.8+ pup came to attack the player), Aggression 0,
# Confidence 4 Foolhardy (never flees), Assistance 1 Helps Allies; essential (ACBS 0x02), unique, not respawning; factions PlayerFaction,
# DunPlayerAllyFaction (Ally of PlayerFaction), CreatureFriendFaction and PredatorFriendFaction instead of Creature/Predator/
# SprigganPredator/Wolf.
CAMPWOLF_ID = 0xC4F
CAMPWOLF_FACTIONS = (0x000DB1, 0x05A1A4, 0x0D25A6, 0x0D263E)
def camp_wolf_subs():
    out, done = [], False
    for tag, data in ENCWOLF:
        if tag == 'SNAM':
            if not done:
                out += [('SNAM', struct.pack('<IB3x', fa, 0).hex()) for fa in CAMPWOLF_FACTIONS]
                done = True
            continue
        if tag == 'AIDT':
            b = bytearray(bytes.fromhex(data))
            b[0], b[1], b[5], b[6] = 0, 4, 1, 0  # aggression, confidence, assistance, aggro radius behavior
            struct.pack_into('<III', b, 8, 0, 0, 0)  # warn, warn/attack, attack radii
            data = b.hex()
        out.append((tag, data))
    return out



# 0.55.0: Runic Ward Totem (Runes of the Ward, 5 quests) & Wayfarer Totem (Road of the Wayfarer, 5 quests)
# Each totem grows layer-by-layer (HW_RW_Tier_1..5 / HW_WF_Tier_1..5 + HW_Crown_0..5) as each quest is mounted.
TOTEM_QUESTS = [
    (0x803, 'HW_RunicQ1', 'Runes of the Ward: Awakened Stone', [
        (10, 'The Runic Ward Totem stands dormant at my camp. Brewing 3 potions or poisons (or harvesting 3 ingredients) will awaken its first runic layer.', False),
        (20, 'The first runes are charged. I should activate the Runic Ward Totem at camp to mount the Awakened Stone layer.', False),
        (100, 'The Awakened Stone layer is mounted on the Runic Ward Totem, unlocking the Alchemy Lab, Ward Anchor, and Brew Mastery I.', True)],
     [(10, 'Brew 3 potions or harvest 3 ingredients', None),
      (20, 'Mount the Awakened Stone layer at the Runic Ward Totem', None)], [], False, []),
    (0x816, 'HW_RunicQ2', "Runes of the Ward: Herbalist's Circle", [
        (10, "To raise the Herbalist's Circle collar, I must harvest 6 plants or ingredients, or brew 3 more potions.", False),
        (20, "The herbal reagents are attuned. I should activate the Runic Ward Totem to mount the Herbalist's Circle layer.", False),
        (100, "The Herbalist's Circle layer is mounted on the Runic Ward Totem, unlocking Garden Planters and Brew Mastery II.", True)],
     [(10, 'Harvest 6 ingredients or brew 3 potions', None),
      (20, "Mount the Herbalist's Circle layer at the Runic Ward Totem", None)], [], False, []),
    (0x826, 'HW_RunicQ3', 'Runes of the Ward: Arcane Conduit', [
        (10, 'To bind the Arcane Conduit rings, I must enchant 2 items or brew 4 more potions.', False),
        (20, 'The arcane conduit resonates. I should activate the Runic Ward Totem to mount the Arcane Conduit layer.', False),
        (100, 'The Arcane Conduit layer is mounted on the Runic Ward Totem, unlocking Arcane & Staff Enchanters and the Ward Bubble.', True)],
     [(10, 'Enchant 2 items or brew 4 potions', None),
      (20, 'Mount the Arcane Conduit layer at the Runic Ward Totem', None)], [], False, []),
    (0x8AE, 'HW_RunicQ4', 'Runes of the Ward: Sanctum of Sigils', [
        (10, 'To carve the Sanctum of Sigils, I must defeat 3 magical or undead foes (draugr, mages, spriggans, atronachs) or brew 4 more potions.', False),
        (20, 'The sigil tablets are empowered. I should activate the Runic Ward Totem to mount the Sanctum of Sigils layer.', False),
        (100, 'The Sanctum of Sigils layer is mounted on the Runic Ward Totem, unlocking Lair Hearts and Brew Mastery III.', True)],
     [(10, 'Defeat 3 magical/undead foes or brew 4 potions', None),
      (20, 'Mount the Sanctum of Sigils layer at the Runic Ward Totem', None)], [], False, []),
    (0xDA5, 'HW_RunicQ5', "Runes of the Ward: Archmage's Wardstone", [
        (10, "To crown the totem with the Archmage's Wardstone, I must brew 5 potions, enchant 2 items, or slay a dragon or dragon priest.", False),
        (20, "The wardstone crystal is ready. I should activate the Runic Ward Totem to mount the Archmage's Wardstone crown.", False),
        (100, "The Archmage's Wardstone crowns the Runic Ward Totem, granting Full Ward Mastery and +500g Twin Brews.", True)],
     [(10, 'Brew 5 potions, enchant 2 items, or slay a dragon/dragon priest', None),
      (20, "Mount the Archmage's Wardstone crown at the Runic Ward Totem", None)], [], False, []),
    (0x9D4, 'HW_WayfarerQ1', 'Road of the Wayfarer: Milestone Lit', [
        (10, "The Wayfarer Totem's base stone is set. Building 3 camp pieces or crafting 3 items will raise its first milestone shaft.", False),
        (20, 'The milestone shaft is ready. I should activate the Wayfarer Totem at camp to mount the Milestone Lit layer.', False),
        (100, 'The Milestone Lit layer stands on the Wayfarer Totem, unlocking the Hitching Post and Wayfarer Storage.', True)],
     [(10, 'Build 3 camp pieces or craft 3 items', None),
      (20, 'Mount the Milestone Lit layer at the Wayfarer Totem', None)], [], False, []),
    (0x9D5, 'HW_WayfarerQ2', "Road of the Wayfarer: Tinker's Bench", [
        (10, "To forge the Tinker's Bench tier, I must craft or temper 5 items (smithing, tanning, cooking, or camp crafting).", False),
        (20, "The iron bands and signpost are forged. I should activate the Wayfarer Totem to mount the Tinker's Bench layer.", False),
        (100, "The Tinker's Bench layer is mounted on the Wayfarer Totem, unlocking Smithing & Tanning Stations and the Route Table.", True)],
     [(10, 'Craft or temper 5 items', None),
      (20, "Mount the Tinker's Bench layer at the Wayfarer Totem", None)], [], False, []),
    (0x9DA, 'HW_WayfarerQ3', 'Road of the Wayfarer: Bounty & Road', [
        (10, 'To hang the road lantern and bounty ring, I must discover 3 map locations or craft 6 road supplies or camp pieces.', False),
        (20, 'The road lantern is lit. I should activate the Wayfarer Totem to mount the Bounty & Road layer.', False),
        (100, 'The Bounty & Road layer is mounted on the Wayfarer Totem, unlocking the Camp Missives Board, Shrines, and Lanterns.', True)],
     [(10, 'Discover 3 locations or craft 6 supplies/camp pieces', None),
      (20, 'Mount the Bounty & Road layer at the Wayfarer Totem', None)], [], False, []),
    (0x9DB, 'HW_WayfarerQ4', 'Road of the Wayfarer: Waystone Network', [
        (10, 'To raise the Waystone Network collar, I must camp in 2 holds, discover 4 locations, or build 5 camp structures.', False),
        (20, 'The hold waystone is carved. I should activate the Wayfarer Totem to mount the Waystone Network layer.', False),
        (100, 'The Waystone Network layer is mounted on the Wayfarer Totem, unlocking the Camp Wayshrine, Halls, and Walls.', True)],
     [(10, 'Camp in 2 holds, discover 4 locations, or build 5 camp structures', None),
      (20, 'Mount the Waystone Network layer at the Wayfarer Totem', None)], [], False, []),
    (0x9FB, 'HW_WayfarerQ5', 'Road of the Wayfarer: Master Wayfarer', [
        (10, 'To crown the Wayfarer Totem with the beacon lantern finial, I must discover 6 locations or craft 8 items.', False),
        (20, 'The master beacon is complete. I should activate the Wayfarer Totem to mount the Master Wayfarer crown.', False),
        (100, "The Master Wayfarer beacon crowns the Wayfarer Totem, granting the Wayfarer's Stride capstone.", True)],
     [(10, 'Discover 6 locations or craft 8 items', None),
      (20, 'Mount the Master Wayfarer crown at the Wayfarer Totem', None)], [], False, []),
]

RUNIC_ACTI_BOUNDS = (-35, -35, 0, 35, 35, 242)
WAYFARER_ACTI_BOUNDS = (-46, -30, 0, 50, 46, 249)

def hunter_090_records():
    g = lq_glob_ids()
    qs = [qust(*q[:7], globs=[g[e] for e in q[7]]) for q in QUESTS] + [qust(*q[:7], globs=[]) for q in TOTEM_QUESTS]
    perks = [sneak_bow_perk()]
    mgefs = hunter_mgefs()
    spels = [quest_buffs()]
    globs = [glob(REWARD[k] & 0xFFFFFF, 'HW_Reward' + k if k != 'WolfMode' else 'HW_WolfMode') for k in REWARD]
    globs += [glob(g[e], e) for e in LQ_GLOBS]  # 0.52.0
    r_perks, r_spels, r_actis = ledger_rewards()  # 0.52.0 the Trophy Rack (0.53.0 the Hunter's Totem) and the Ledger rewards
    miscs = []  # 0.53.0: Greymantle's Pelt (0xF40) and the White Stag Pelt (0xF41) are gone with the pelt hand-ins
    actis = [acti(0xF48, 'HW_ClawMarkedTree', 'Claw-marked Stump', 'Landscape\\Trees\\TreePineForestStump02A.nif', (-80, -80, -10, 80, 80, 140), 'Examine'),
             acti(0x9FC, 'HW_RunicWardTotemActi', 'Runic Ward Totem', 'Renzo\\Hearthward\\RunicWardTotem.nif', RUNIC_ACTI_BOUNDS, 'Examine'),
             acti(0x9FE, 'HW_WayfarerTotemActi', 'Wayfarer Totem', 'Renzo\\Hearthward\\WayfarerTotem.nif', WAYFARER_ACTI_BOUNDS, 'Examine')]
    # Greymantle: unique, levelled to the player (PC level mult 1.0, min 6), 1.35 scale. White Stag: unique, protected (DLL lifts it on "Hunt").
    npcs = [npc_copy(0xF50, 'HW_Greymantle', 'Greymantle', GREYMANTLE, 1.35, 0x20 | 0x10 | 0x80, 1000, 6),
            npc_copy(0xF51, 'HW_WhiteStag', 'White Stag', ENCELK, 1.1, 0x20 | 0x10 | 0x800, 4, 0),
            npc_copy(CAMPWOLF_ID, 'HW_CampWolf', 'Camp Wolf', camp_wolf_subs(), 1.0, 0x02 | 0x10 | 0x20, 2, 0)]  # 0.53.11
    return qs, perks + r_perks, mgefs, spels + r_spels, globs, miscs, actis + r_actis, npcs

def esl_range_check(data):
    """every record this plugin defines (master index 01) has an object id in 0x800-0xFFF, and every record is form version 44"""
    o = struct.unpack_from('<I', data, 4)[0] + 24
    bad = []
    def walk(o, end):
        while o < end:
            t, sz = data[o:o + 4], struct.unpack_from('<I', data, o + 4)[0]
            if t == b'GRUP':
                walk(o + 24, o + sz); o += sz
            else:
                fid, fv = struct.unpack_from('<I', data, o + 12)[0], struct.unpack_from('<H', data, o + 20)[0]
                if (fid >> 24 == 1 and not 0x800 <= fid & 0xFFFFFF <= 0xFFF) or fv != 44:
                    bad.append((t, hex(fid), fv))
                o += 24 + sz
    walk(o, len(data))
    assert not bad, f'outside the 1.70 ESL range or not form version 44: {bad[:10]}'

def tes4(nrec):
    # 0.39.0: header version 1.70, not 1.71. 1.71 (the extended ESL range) is only read by AE 1.6.1130 and later; SE 1.5.97 and older AE
    # runtimes need 1.70. Every Hearthward form id is 0x800-0xFFF, the ESL range 1.70 allows (main() asserts it), so nothing else changes.
    return record('TES4', 0, [
        sub('HEDR', struct.pack('<fiI', 1.70, nrec, 0x980)), sub('CNAM', z('Renzo')),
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
    h_qust, h_perk, h_mgef, h_spel, h_glob, h_misc, h_acti, h_npc = hunter_090_records()  # 0.9.0 Hunter's Ledger
    globs += h_glob; b_mgef += h_mgef; b_spel += h_spel; b_misc += h_misc; b_acti += h_acti
    globs += b_glob; mgefs += b_mgef; spels += b_spel; toks += b_misc; cobjs += b_cobj
    import sites_records  # 0.10.0+ Site Ledgers (esp/sites_records.py; only the sites in sites_data.ENABLED)
    sr = sites_records.records(sys.modules[__name__])
    mgefs += sr['MGEF']; spels += sr['SPEL']; b_acti += sr['ACTI']; toks += sr['MISC']; b_cont += sr['CONT']; h_qust += sr['QUST']
    globs += sr['GLOB']; b_alch += sr['ALCH']; cobjs += sr['COBJ']  # 0.18.1 seasons + site recipes
    furns += sr['FURN']  # 0.19.0 camp builder workbench
    lights += sr['LIGH']  # 0.20.0 Arcane Camp light
    import base_records  # 0.21.0 permanent bases (esp/base_data.py)
    br = base_records.records(sys.modules[__name__])
    globs += br['GLOB']; toks += br['MISC']; cobjs += br['COBJ']; h_qust += br['QUST']; b_acti += br['ACTI']
    mgefs += br['MGEF']; spels += br['SPEL']  # 0.23.0 Horse's Rest
    import build_menu_records  # 0.33.0 the building menu: a kit recipe per catalog piece at the Builder Workbench
    bm = build_menu_records.records(sys.modules[__name__])
    kws += bm['KYWD']; globs += bm['GLOB']; toks += bm['MISC']; cobjs += bm['COBJ']; n_books = 1 + len(bm['BOOK'])
    b_cont += bm['CONT']  # 0.48.0 HW_Soil
    stats += bm['STAT']  # 0.44.0 the foundation meshes
    b_acti += bm['ACTI']  # 0.53.4 the camp wayshrine
    groups = [grup('KYWD', kws), grup('GLOB', globs), grup('MGEF', mgefs), grup('SPEL', spels), grup('MISC', toks), grup('BOOK', [tome()] + bm['BOOK']), grup('LVLI', [tome_list()]), grup('CONT', [cont(), workshop_cont()] + b_cont),
              grup('LIGH', lights), grup('STAT', stats), grup('ACTI', b_acti), grup('ALCH', b_alch), grup('PERK', h_perk), grup('NPC_', h_npc), grup('FURN', furns), grup('COBJ', cobjs), grup('QUST', h_qust), grup('PACK', br['PACK']), grup('LCTN', br['LCTN']), grup('FLST', bm['FLST']), cell_group()]
    nrec = len(kws) + len(globs) + len(mgefs) + len(spels) + len(toks) + n_books + len(b_cont) + len(lights) + len(stats) + len(b_acti) + len(b_alch) + len(furns) + len(cobjs) + 4 + 2 + len(h_perk) + len(h_npc) + len(h_qust)
    nrec += len(br['PACK']) + len(br['LCTN']) + len(bm['FLST']) + base_data_slots()  # 0.21.0: packages, locations, anchor refs
    data = tes4(nrec) + b''.join(groups)
    esl_range_check(data)  # 0.39.0: HEDR 1.70 (SE 1.5.97 and every AE runtime) allows only 0x800-0xFFF in an ESL
    Path(out).write_bytes(data)
    print(f'wrote {out} ({len(data)} bytes, {nrec} records)')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'Hearthward.esp')

#!/usr/bin/env python3
"""Check every vanilla layout piece against the real masters: the record exists in that master,
its EDID matches and it's a placeable bound object. Usage: verify_ids.py <Data dir>"""
import json
import re, struct, sys, zlib
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
D = Path(sys.argv[1])
rows = re.findall(r'\{ "([^"]+)", 0x([0-9A-F]{6}), [^}]*Role::(\w+), Opt::\w+, (?:true|false), "([^"]+)" \}', (ROOT / 'src/Layouts.h').read_text() + (ROOT / 'src/BundleLayouts.h').read_text())  # 0.7.0: camp bundle pieces too
need = {}
for p, i, _, e in rows:
    if p != 'Hearthward.esp':
        need.setdefault(p, {})[int(i, 16)] = e
# centre shrine choices (kDeities): any activator with that ID (names checked by hand; EDIDs not in the table)
for name, p, i in re.findall(r'\{ "[^"]+", "([^"]+)", "([^"]+)", 0x([0-9A-F]{6}), (?:true|false), ', (ROOT / 'src/Layouts.h').read_text()):
    need.setdefault(p, {}).setdefault(int(i, 16), None)
BOUND = {b'STAT', b'MSTT', b'FURN', b'ACTI', b'LIGH', b'CONT', b'MISC'}
# 0.4.0 unlocks (src/Unlocks.cpp, esp tome): quests, vendor chests, necromancer faction/class, tome keywords and art
EXTRA = {
    'Skyrim.esm': {0x0211D5: (b'QUST', 't02'), 0x0D0755: (b'QUST', 'MGRitual05'),
                   0x098BA2: (b'CONT', 'MerchantWCollegePhinisChest'), 0x0A298A: (b'CONT', 'MerchantWhiterunFarengarsChest'),
                   0x0A2989: (b'CONT', 'MerchantSolitudeSybilleStentorChest'), 0x0A2988: (b'CONT', 'MerchantRiftenWylandriahsChest'),
                   0x0A2987: (b'CONT', 'MerchantDawnstarMadenasChest'), 0x0A3F1B: (b'CONT', 'MerchantWindhelmWuunferthsChest'),
                   0x09438A: (b'CONT', 'MerchantMarkarthWizardsChest'), 0x034B74: (b'FACT', 'NecromancerFaction'),
                   0x0C969F: (b'CLAS', 'CombatMageNecro'), 0x0937A2: (b'KYWD', None), 0x0937A5: (b'KYWD', None), 0x02FBB6: (b'STAT', None)},
    'Dawnguard.esm': {0x005817: (b'QUST', 'DLC1LD')},
    # 0.7.0 camp bundles: recipe components and keyword, jerky effects, raw meats (Bundles.cpp), Campfire fire,
    # Survival Mode hunger effect and raw-meat list, Simple Hunting Overhaul skinning globals
    'Campfire.esm': {0x0009F2: (b'FURN', '_Camp_Campfire')},
    'Update.esm': {0x002EE3: (b'MGEF', 'Survival_FoodRestoreHungerMedium')},
    'ccqdrsse001-survivalmode.esl': {0x0008B0: (b'FLST', 'Survival_FoodRawMeat')},
    'Simple Hunting Overhaul.esp': {0x000BF6: (b'GLOB', '_MaxSkinningTime'), 0x000BF7: (b'GLOB', '_MinSkinningTime'), 0x000C02: (b'GLOB', '_SkinningTimeRabbit'),
                                    0x000BF8: (b'GLOB', '_SkinningTimeMammothDragon')},
}
EXTRA['Skyrim.esm'].update({0x07866A: (b'KYWD', 'CraftingTanningRack'), 0x0DB5D2: (b'MISC', 'Leather01'), 0x0800E4: (b'MISC', 'LeatherStrips'),
    0x03AD74: (b'MISC', 'WolfPelt'), 0x06F993: (b'MISC', 'Firewood01'), 0x05ACE4: (b'MISC', 'IngotIron'), 0x0F33CB: (b'MGEF', 'FoodRestoreHealth'),
    0x0F33CC: (b'MGEF', 'FoodRestoreStamina'), 0x08CDEA: (b'KYWD', 'VendorItemFood'), 0x0CAF94: (b'SNDR', None),
    0x034CD6: (b'MISC', 'RuinsLinenPile01'), 0x05ACE5: (b'MISC', 'IngotSteel'), 0x0CB40D: (b'PERK', 'SteelSmithing'),
    0x0DB894: (b'ACTI', 'CombatDummy01')})
# 0.7.0 pass 3 (Night Roost)
# 0.41.0 the camp well's recipe: a bucket
EXTRA['Skyrim.esm'].update({0x012FDF: (b'MISC', 'Bucket01')})
EXTRA['Skyrim.esm'].update({0x034CDD: (b'INGR', 'BoneMeal'), 0x03AD76: (b'INGR', 'vampireDust'), 0x0A82BB: (b'KYWD', 'Vampire')})
EXTRA.setdefault('Dawnguard.esm', {}).update({0x018EF3: (b'ALCH', 'DLC1BloodPotion'), 0x00A26E: (b'GLOB', 'DLC1EclipseActive')})
EXTRA.setdefault('Better Vampires.esp', {}).update({i: (b'SPEL', f'VampireBurnInSun{n:02d}') for n, i in enumerate(
    [0x012059, 0x01205A, 0x01205C, 0x01205E, 0x012060, 0x01712C, 0x01712D, 0x01712F, 0x017131, 0x017133], 1)})
# 0.7.0 pass 4: Nomad's Caravan
# 0.8.0 Hunter camp upgrades: pelts for Hunt Points, hide keyword, EncWolf, gold, new layout statics
EXTRA['Skyrim.esm'].update({
    0x03AD74: (b'MISC', 'WolfPelt'), 0x03AD75: (b'MISC', 'WolfIcePelt'),
    0x0D4B35: (b'MISC', 'FoxPelt'), 0x0D4BE7: (b'MISC', 'FoxPeltSnow'),
    0x03AD52: (b'MISC', 'BearPelt'), 0x03AD53: (b'MISC', 'BearCavePelt'), 0x03AD54: (b'MISC', 'BearSnowPelt'),
    0x03AD6D: (b'MISC', 'SabreCatPelt'), 0x03AD6E: (b'MISC', 'SabreCatSnowPelt'),
    0x0914EA: (b'KYWD', 'VendorItemAnimalHide'), 0x00000F: (b'MISC', 'Gold001'),
    0x023ABE: (b'NPC_', 'EncWolf'), 0x066AF6: (b'STAT', 'ArcheryTarget'),
    0x05ACE4: (b'MISC', 'IngotIron'), 0x05ACE5: (b'MISC', 'IngotSteel'),
})
# 0.43.0 the plinth (src/PlinthMath.h): HearthFires' tower base and the treasury stairs; Horsefeed recipes (esp/build_menu_records.py)
EXTRA.setdefault('HearthFires.esm', {}).update({0x003766: (b'STAT', 'BYOHBYOHWRtowerBASEK01')})
EXTRA['Skyrim.esm'].update({0x0B39D5: (b'STAT', 'MrkTreasuryStairs01'), 0x0A5CB3: (b'KYWD', 'CraftingCookpot'), 0x064B3F: (b'ALCH', 'FoodCabbage'),
    0x064B41: (b'ALCH', 'FoodPotato'), 0x0669A5: (b'ALCH', 'FoodLeek'), 0x10D666: (b'ALCH', 'FoodGourd'), 0x064B42: (b'ALCH', 'FoodTomato')})
EXTRA['Skyrim.esm'].update({0x04B0BA: (b'INGR', 'Wheat'), 0x064B40: (b'ALCH', 'FoodCarrot'), 0x064B2E: (b'ALCH', 'FoodApple'), 0x064B2F: (b'ALCH', 'FoodApple02'),
    0x068D78: (b'FACT', 'PlayerHorseFaction'), 0x0CDD84: (b'RACE', 'WerewolfBeastRace'), 0x0A0E56: (b'KYWD', 'VendorItemFoodRaw'),
    0x0B0A00: (b'REFR', 'RiftenCarriageMarker')})
# 0.37.0 camp foundations (src/FoundationMath.h): the dirt pad, the Nordic platform kit, the great foundation's corundum
EXTRA['Skyrim.esm'].update({0x07F631: (b'STAT', 'RoadStraight01FallForestDirt01'), 0x03EACA: (b'STAT', 'NorPlatBgCorOut01'), 0x03EAC8: (b'STAT', 'NorPlatBgWall01'),
    0x03EAC7: (b'STAT', 'NorPlatBgMid01'), 0x03EACC: (b'STAT', 'NorPlatBgStairMid01'), 0x03EACE: (b'STAT', 'NorPlatBgStairCapL01'),
    0x03EACB: (b'STAT', 'NorPlatBgStairCapR01'), 0x05AD93: (b'MISC', 'IngotCorundum')})
# 0.37.2: the hanging pelts on the trophy board (Clutter\\Pelts), the totem, the Night Eye fallback power
EXTRA['Skyrim.esm'].update({0x05C035: (b'STAT', 'PeltHanging01'), 0x05C036: (b'STAT', 'PeltHanging02'), 0x05C037: (b'STAT', 'PeltHanging03'),
    0x05C01C: (b'STAT', 'PeltFarmWall01'), 0x05C01F: (b'STAT', 'PeltFarmWall02'), 0x05C020: (b'STAT', 'PeltFarmWall03'),
    0x08E5E1: (b'STAT', 'FalmerTotem01'), 0x0AA01D: (b'SPEL', 'PowerKhajiitNightEye')})
# 0.37.3: the round foundations' floor tiles and hides (src/FoundationMath.h), the chopping block, the stone fire pit, the firewood
EXTRA['Skyrim.esm'].update({0x08780F: (b'STAT', 'WRIntCastleFloorWoodMid01'), 0x07BA2C: (b'STAT', 'WRIntCHFloorStoneMid01'),
    0x061737: (b'STAT', 'WRIntFloorSTMid01'), 0x026F78: (b'STAT', 'NorTmpExtPlatMid02'), 0x05C015: (b'STAT', 'PeltFloor01'),
    0x05C016: (b'STAT', 'PeltFloor02'), 0x05C017: (b'STAT', 'PeltFloor03'), 0x07022E: (b'FURN', 'WoodChoppingBlock'),
    0x0C3D36: (b'STAT', 'Whfirepit01'), 0x06F993: (b'MISC', 'Firewood01'), 0x05ADA0: (b'MISC', 'IngotQuicksilver'), 0x03AD74: (b'MISC', 'WolfPelt')})
# 0.38.0: the Alchemy totem (a vanilla static)
EXTRA['Skyrim.esm'].update({0x0ACAFF: (b'STAT', 'HagravenDeadSkeeverPole01')})
for i in (0x108D8D, 0x0B09FF, 0x0B0EF6, 0x0B09FE, 0x017760, 0x0177B0, 0x01773A, 0x0177EF):  # carriage stops (DialogueCarriageSystem)
    EXTRA['Skyrim.esm'][i] = (b'REFR', None)
EXTRA['Dawnguard.esm'][0x00283A] = (b'RACE', 'DLC1VampireBeastRace')
EXTRA.setdefault('ccQDRSSE001-SurvivalMode.esl', {}).update({0x816: (b'GLOB', 'Survival_ExhaustionNeedValue'), 0x84A: (b'GLOB', 'Survival_ExhaustionNeedMaxValue'),
    0x826: (b'GLOB', 'Survival_ModeEnabled')})
for i, e in {0x0EDB2E: 'FoodDogMeat', 0x0669A4: 'FoodMammothMeat', 0x0669A2: 'FoodVenison', 0x065C9F: 'FoodSalmon', 0x065C9E: 'FoodRabbit',
             0x065C9D: 'FoodPheasant', 0x065C9C: 'FoodHorseMeat', 0x065C9B: 'FoodHorkerMeat', 0x065C9A: 'FoodGoatMeat', 0x065C99: 'FoodBeef'}.items():
    EXTRA['Skyrim.esm'][i] = (b'ALCH', e)
# 0.9.0 Hunter's Ledger: quests, sneak-bow perk, Detect Animals / Night Eye sources, apprentice, trophy statics
EXTRA['Skyrim.esm'].update({0x105F19: (b'PERK', 'QuickShot'), 0x013798: (b'KYWD', 'ActorTypeAnimal'), 0x01E715: (b'KYWD', 'WeapTypeBow'),
    0x01397D: (b'AMMO', 'IronArrow'), 0x0BFB48: (b'NPC_', 'EncHunterNordF'), 0x000DB1: (b'FACT', 'PlayerFaction'),
    0x0D9289: (b'STAT', 'WallMountedWolf02'), 0x0DD9E1: (b'STAT', 'WallMountedElkFemale02'), 0x023ABE: (b'NPC_', 'EncWolf'),
    0x00000F: (b'MISC', 'Gold001'), 0x104F70: (b'STAT', 'MAGInvDetectLife'), 0x0AD7C6: (b'KYWD', None),
    0x1019DA: (b'MGEF', 'DetectLifeFriendExteriorSelfFF'), 0x06B10C: (b'MGEF', 'NightEyeEffect'),
    0x06B10A: (b'IMAD', 'NightEyeImodIntro'), 0x06B10B: (b'IMAD', 'NightEyeImodOutro'), 0x06B108: (b'IMAD', None), 0x0EFC75: (b'GLOB', None),
    0x07C722: (b'SOUN', None), 0x07C723: (b'SOUN', None)})
# FormIDs inside the copied EncWolf / EncElk NPC_ data (Greymantle, the White Stag)
import importlib.util as _u
_s = _u.spec_from_file_location('build_esp', ROOT / 'esp/build_esp.py'); _b = _u.module_from_spec(_s); _s.loader.exec_module(_b)
_T = {'SNAM': b'FACT', 'INAM': b'LVLI', 'VTCK': b'VTYP', 'RNAM': b'RACE', 'ATKR': b'RACE', 'WNAM': b'ARMO', 'CNAM': b'CLAS',
      'ZNAM': b'CSTY', 'CSCR': b'NPC_', 'DPLT': b'FLST', 'PKID': b'PACK'}
for _rec in (_b.ENCWOLF, _b.ENCELK):
    for _tag, _hex in _rec:
        if _tag in _T and _hex:
            EXTRA['Skyrim.esm'].setdefault(int.from_bytes(bytes.fromhex(_hex)[:4], 'little'), (_T[_tag], None))
# 0.9.1 Cat's Eye soft dependency: Predator Vision (Gopher). Optional — skip if the plugin is not in Data.
EXTRA.setdefault('Predator Vision.esp', {}).update({0x019928: (b'SPEL', 'HuntersThermalVision'),
    0x019926: (b'MGEF', 'HuntersVisionThermalEffect')})
# 0.10.0+ Site Ledgers: every vanilla form the enabled sites use (esp/sites_ids.json), plus the DLL's own constants.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'esp'))
import sites_data as _SD  # noqa: E402
_SIDS = json.loads((Path(__file__).resolve().parents[1] / 'esp' / 'sites_ids.json').read_text())
def _site_refs(x):
    if isinstance(x, str):
        if x in _SIDS and _SIDS[x]['p'] != 'Hearthward.esp':
            yield x
    elif isinstance(x, dict):
        for v in x.values():
            yield from _site_refs(v)
    elif isinstance(x, (list, tuple)):
        for v in x:
            yield from _site_refs(v)
for _k in _SD.ENABLED:
    for _ed in list(_site_refs(_SD.site(_k))) + [r[0] for r in _SD.TRANSMUTE.values() for r in r] + [r[2] for r in _SD.TRANSMUTE.values() for r in r] + [_SD.MARKER[_k][0]]:
        _d = _SIDS[_ed]
        EXTRA.setdefault(_d['p'], {})[_d['id']] = (_d['t'].encode(), _ed)
for _ed in getattr(_SD, 'EXTRA_EDIDS', []):  # 0.17.0: bounty keywords, upkeep firewood, banner and rug styles
    _d = _SIDS[_ed]
    EXTRA.setdefault(_d['p'], {})[_d['id']] = (_d['t'].encode(), _ed)
EXTRA['Skyrim.esm'].update({0x000DB1: (b'FACT', 'PlayerFaction'), 0x0C6472: (b'FACT', 'PlayerMarriedFaction'),
                            0x0CDA1D: (b'SPEL', 'MarriageRested'), 0x00000F: (b'MISC', 'Gold001')})
# 0.21.0 permanent bases: compound pieces (esp/base_ids.json), the vanilla quests and factions read for residents,
# the settlement keywords of the placement rules, the package templates and the recipe components
for _ed, _d in json.loads((Path(__file__).resolve().parent.parent / 'esp' / 'base_ids.json').read_text()).items():
    EXTRA.setdefault(_d['p'], {})[_d['id']] = (_d['t'].encode(), _ed)
EXTRA['Skyrim.esm'].update({0x021382: (b'QUST', 'RelationshipMarriageFIN'), 0x0750BA: (b'QUST', 'DialogueFollower'),
                            0x05C84D: (b'FACT', 'PotentialFollowerFaction'), 0x05C84E: (b'FACT', 'CurrentFollowerFaction'),
                            0x013168: (b'KYWD', 'LocTypeCity'), 0x013166: (b'KYWD', 'LocTypeTown'), 0x013167: (b'KYWD', 'LocTypeSettlement'),
                            0x0130DC: (b'KYWD', 'LocTypeDwelling'), 0x0FC1A3: (b'KYWD', 'LocTypePlayerHouse'),
                            0x01C254: (b'PACK', None), 0x019714: (b'PACK', None), 0x019717: (b'PACK', None),
                            0x05ACE4: (b'MISC', 'IngotIron'), 0x05ACE5: (b'MISC', 'IngotSteel'), 0x06F993: (b'MISC', 'Firewood01')})
EXTRA.setdefault('HearthFires.esm', {})[0x0042B4] = (b'QUST', 'BYOHRelationshipAdoption')
# 0.23.0 staff, pets, wanderers and their goods: every '{ "Plugin", 0xID }  // EDID (TYPE)' line of src/Folk.inl
import re as _re  # noqa: E402
for _f in ('Folk.inl', 'VariantDefs.inl'):  # 0.24.1: the per-piece variant groups too
    for _m in _re.finditer(r'\{ "([^"]+)", 0x([0-9A-Fa-f]{6}) \}.*?// (\w+) \((\w{4})\)', (Path(__file__).resolve().parents[1] / 'src' / _f).read_text()):
        EXTRA.setdefault(_m.group(1), {})[int(_m.group(2), 16)] = (_m.group(4).encode(), _m.group(3))
# 0.25.0 objectives: the races, keywords and factions the kill counting reads (src/Objectives.inl), and the test's bow and spell
EXTRA['Skyrim.esm'].update({
    0x01320A: (b'RACE', 'WolfRace'), 0x013201: (b'RACE', 'SkeeverRace'), 0x0C3EDF: (b'RACE', 'SkeeverWhiteRace'),
    0x0131E7: (b'RACE', 'BearBrownRace'), 0x0131E8: (b'RACE', 'BearBlackRace'), 0x0131E9: (b'RACE', 'BearSnowRace'),
    0x013200: (b'RACE', 'SabreCatRace'), 0x013202: (b'RACE', 'SabreCatSnowyRace'), 0x013205: (b'RACE', 'TrollRace'), 0x013206: (b'RACE', 'TrollFrostRace'),
    0x013204: (b'RACE', 'SprigganRace'), 0x0F3903: (b'RACE', 'SprigganMatronRace'), 0x09AA44: (b'RACE', 'SprigganSwarmRace'),
    0x0131F8: (b'RACE', 'FrostbiteSpiderRace'), 0x053477: (b'RACE', 'FrostbiteSpiderRaceLarge'), 0x04E507: (b'RACE', 'FrostbiteSpiderRaceGiant'),
    0x000D53: (b'RACE', 'DraugrRace'), 0x0F71DC: (b'RACE', 'DraugrMagicRace'), 0x0131F9: (b'RACE', 'GiantRace'), 0x0131FF: (b'RACE', 'MammothRace'),
    0x0131EF: (b'RACE', 'DragonPriestRace'), 0x0131F1: (b'RACE', 'DwarvenCenturionRace'),
    0x0131F5: (b'RACE', 'AtronachFlameRace'), 0x0131F6: (b'RACE', 'AtronachFrostRace'), 0x0131F7: (b'RACE', 'AtronachStormRace'),
    0x0131FB: (b'RACE', 'HagravenRace'), 0x0131F4: (b'RACE', 'FalmerRace'),
    0x013794: (b'KYWD', 'ActorTypeNPC'), 0x013798: (b'KYWD', 'ActorTypeAnimal'), 0x013796: (b'KYWD', 'ActorTypeUndead'),
    0x013797: (b'KYWD', 'ActorTypeDaedra'), 0x01397A: (b'KYWD', 'ActorTypeDwarven'), 0x035D59: (b'KYWD', 'ActorTypeDragon'),
    0x01BCC0: (b'FACT', 'BanditFaction'), 0x027242: (b'FACT', 'VampireFaction'), 0x026724: (b'FACT', 'WarlockFaction'), 0x043599: (b'FACT', 'ForswornFaction'),
    0x013985: (b'WEAP', 'HuntingBow'), 0x012FCD: (b'SPEL', 'Flames')})
EXTRA.setdefault('Dawnguard.esm', {})[0x00283A] = (b'RACE', 'DLC1VampireBeastRace')
for plug, ids in EXTRA.items():
    for i in ids:
        need.setdefault(plug, {}).setdefault(i, None)
bad = 0
OPTIONAL = {'Predator Vision.esp'}  # 0.9.1 soft dependency; checked when present
for plug, ids in need.items():
    if not (D / plug).exists():
        if plug in OPTIONAL:
            print(f'SKIP optional plugin {plug} (not in Data)')
            continue
        print(f'MISSING plugin {plug}'); bad += 1; continue
    b = (D / plug).read_bytes(); found = {}
    # a plugin's own records carry its master count as the load-order byte
    nmast = 0; o = 24; hsz = struct.unpack_from('<I', b, 4)[0]
    while o < 24 + hsz:
        t = b[o:o+4]; n = struct.unpack_from('<H', b, o+4)[0]
        nmast += t == b'MAST'; o += 6 + n
    def walk(off, end):
        while off < end:
            if b[off:off+4] == b'GRUP':
                sz = struct.unpack_from('<I', b, off+4)[0]; walk(off+24, off+sz); off += sz; continue
            t = b[off:off+4]; sz, fl, fid = struct.unpack_from('<III', b, off+4)
            if fid >> 24 == nmast and fid & 0xFFFFFF in ids:
                d = b[off+24:off+24+sz]
                if fl & 0x40000: d = zlib.decompress(d[4:])
                found[fid & 0xFFFFFF] = (t, d[6:6+struct.unpack_from('<H', d, 4)[0]-1].decode('latin1') if d[:4] == b'EDID' else '')
            off += 24 + sz
    walk(24 + struct.unpack_from('<I', b, 4)[0], len(b))
    for i, e in sorted(ids.items()):
        t, ed = found.get(i, (None, None))
        if i in EXTRA.get(plug, {}):
            et, e = EXTRA[plug][i]; ok = t == et and (e is None or (ed or '').lower() == e.lower())  # editor IDs are case-insensitive
        else:
            ok = t in BOUND and (e is None or ed == e) and (e is not None or t == b'ACTI')
        bad += not ok
        print(f'{"OK " if ok else "BAD"} {plug} {i:06X} {t} {ed} (expected {e})')
print('BAD', bad); sys.exit(1 if bad else 0)

"""0.33.0 the building menu (Hearth Craft style): the Builder Workbench's own crafting menu lists every camp catalog
piece (src/CatalogDefs.inl) as a recipe. Each recipe (COBJ, under HW_LairBuilderKeyword) creates a kit token (MISC with
the piece's model, so the menu shows the piece on the bench); the DLL takes the token back at once and puts the piece
in your hands (src/BuildKits.inl). Folders come from Crafting Categories (Exit-9B) keywords:
SKSE/Plugins/CraftingCategories/Hearthward.json (assets/). Without that mod the recipes are all under MISC.

Records (ids from the free pool, kept stable in esp/build_ids.json):
  KYWD HW_BuildKit (section) and HW_BuildCat_<Folder>; GLOB HW_BuildRank (camp rank, kept by the DLL; categories above
  it are hidden), GLOB HW_BuildFree (1 = debug free crafting: the free twin of each recipe shows instead);
  MISC HW_Kit_<n>; COBJ HW_Build_<n> (materials, HW_BuildFree == 0) and HW_BuildFree_<n> (no materials, == 1).
Called by esp/build_esp.py with B = the build_esp module; also writes src/BuildKitDefs.inl and the JSON."""
import json
import re
import struct
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import guide_data as G

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
FREE_POOL = [(0x905, 0x93F), (0x9D0, 0x9FF), (0xAC5, 0xAFF), (0xBC5, 0xBFF), (0xCF0, 0xCFF), (0xD29, 0xD3F), (0xEE0, 0xEFF),
             (0xF6B, 0xF7F), (0xFB3, 0xFFF),
             # 0.37.0: two more never-used gaps (0xC24-0xC3F is documented free in build_esp.py; 0xE53-0xE5F lies in the retired
             # camp-bundle block). tools/verify_ids.py checks that no id is written twice.
             (0xC35, 0xC3F), (0xE53, 0xE5F),
             # 0.48.0: the lair light block's spare ids (0x860-0x863 are the four lair lights; 0x866-0x86F never used)
             (0x866, 0x86F),
             # 0.37.1: the pool ran dry. These ids are written by no generator today (esp/Hearthward.esp was checked: 0xA31-0xA3F and
             # 0xB31-0xB3F are the unused tail of the old lair token blocks, 0xE31-0xE3F and 0xE45-0xE50 gaps in the camp-bundle block,
             # 0xF36-0xF3F, 0xF42-0xF4F and 0xF5B-0xF67 gaps beside the hunter's block). verify_ids.py still fails on any id written twice.
             (0xA31, 0xA3F), (0xB31, 0xB3F), (0xE31, 0xE3F), (0xE45, 0xE50), (0xF36, 0xF3F), (0xF42, 0xF47), (0xF49, 0xF4F), (0xF5B, 0xF67),  # 0.37.3: 0xF48 is HW_ClawMarkedTree (build_esp.py), out of the pool
             # 0.37.3: the material x size foundations ran it dry again. Unused in the built esp and named by no generator or DLL source
             # (checked: no literal of any of them in esp/, tools/ or src/); verify_ids.py still fails on any id written twice.
             (0xF09, 0xF0F), (0xF16, 0xF1F), (0xF21, 0xF2F), (0xE08, 0xE0F), (0xDFA, 0xDFF), (0xD9A, 0xD9F), (0xFA9, 0xFAF),
             # 0.44.0: the foundation meshes' STATs. Unused in the built esp, in no esp/build_ids.json entry and named by no
             # generator or DLL source (0x8F8-0x8FF follows the cross tokens 0x8EE-0x8F7; 0xF52-0xF57 precedes the 0xF58 block)
             (0x8F8, 0x8FF), (0xF52, 0xF57), (0xEDB, 0xEDB), (0xBC0, 0xBC4), (0xCAF, 0xCAF), (0xDA5, 0xDA5), (0xF40, 0xF40),
             # 0.47.0: the lights, the new categories and the per-category take-downs. Unused in the built esp, in no esp/build_ids.json
             # entry and named by no generator or DLL source (tools: /workspace/hw0470/freeids.py); verify_ids.py still fails on any id
             # written twice.
             (0x80B, 0x80F), (0x8CE, 0x8CF), (0xD69, 0xD6F), (0xDCA, 0xDCF), (0xE79, 0xE7E), (0xEDC, 0xEDE), (0xF05, 0xF07),
             # the unused tails before three site blocks (the 0x10-aligned *Board records): free in the esp and in no source
             (0x96B, 0x96F), (0x99B, 0x99F), (0xE7F, 0xE7F),
             # 0.50.0: the Wintersun camp shrines (42 kits, recipes and unlock GLOBs), the prayer mat and the Shrines category. Free in the
             # built esp, in every esp/Hearthward.esp of the git history (72 revisions checked), in no esp/build_ids.json entry and named by
             # no literal in src/, esp/, tools/ or tests/ (/workspace/hearthward-gpl/hw-0370 checked); verify_ids.py still fails on any id written twice.
             (0x817, 0x81F), (0x827, 0x82F), (0x836, 0x83F), (0x84D, 0x84F), (0x856, 0x85F), (0x877, 0x87F), (0x887, 0x88F), (0x8AF, 0x8AF),
             (0x941, 0x941), (0x944, 0x945), (0x948, 0x948), (0x971, 0x971), (0x974, 0x975), (0x977, 0x978), (0x9A4, 0x9A5), (0x9A8, 0x9A8),
             (0x9CA, 0x9CE), (0xAB8, 0xABF), (0xBB8, 0xBBF), (0xC4C, 0xC4E), (0xC59, 0xC5F), (0xC6E, 0xC6F), (0xC9D, 0xC9F), (0xCA7, 0xCAE),
             (0xCBE, 0xCBF), (0xCD4, 0xCD7), (0xD41, 0xD41), (0xD44, 0xD45), (0xD48, 0xD48), (0xD71, 0xD71), (0xD75, 0xD75), (0xD78, 0xD78),
             (0xDA1, 0xDA1), (0xDA8, 0xDA8), (0xDBA, 0xDBA), (0xDD1, 0xDD1), (0xDD4, 0xDD5), (0xDD8, 0xDD8), (0xE17, 0xE17), (0xE1A, 0xE1A),
             (0xE1D, 0xE1F), (0xE24, 0xE27), (0xE63, 0xE63), (0xE65, 0xE65), (0xE68, 0xE68), (0xE87, 0xE88),  # 0xE84/0xE85 are HW_Power_BreakDownCamp / HW_BreakDownCampEffect (build_esp.py)
              (0xEAD, 0xEAE),
             (0xEB8, 0xEB8), (0xF81, 0xF81), (0xF88, 0xF88)]  # 0.53.14: 0xF84/0xF85 HW_SabresBite; 0.53.18: 0xEB4/0xEB5 HW_PredatorVision (build_esp.py ledger_rewards())
# 0.53.0: ids the pelt system's removal released but that an older save can still name (placed hanging hides, pelts carried in
# the inventory): kept out of the pool so they never come back as a different record. The two Trophy Board recipes (0xBDF,
# 0xBE0) went back to the pool: nothing in a save points at a recipe.
#   0x8FC-0x8FF STAT HW_PeltHangGrey/Light/Dark/Tawny, 0xF40 MISC HW_GreymantlePelt, 0xF41 MISC HW_WhiteStagPelt
QUARANTINED_IDS = {0x8FC, 0x8FD, 0x8FE, 0x8FF, 0xF40, 0xF41, 0x803, 0x816, 0x826, 0x8AE, 0xDA5, 0x9D4, 0x9D5, 0x9DA, 0x9DB, 0x9FB, 0x9FC, 0x9FE}
# 0.37.1 quest gates: a camp piece that belongs to a faction or a story is built only once its quest stage is done (Renzo: the
# Imperial pieces need the Legion, the Stormcloak banner the Stormcloaks, the Blood chalice the Bloodstone Chalice). One GLOB a
# gate, kept by the DLL (src/BuildKits.inl GateTick, from the quest's executed stages: nothing is hard-wired to a DLC master);
# only the material recipe carries the condition, so debug free crafting (the free twin) opens every gate. Hidden until unlocked,
# a notification when it opens. key: (plugin, quest form id, stage that finishes it, quest editor ID, what the player did)
GATES = {'legion': ('Skyrim.esm', 0x0D517A, 200, 'CW01A', 'joined the Imperial Legion'),
         'stormcloak': ('Skyrim.esm', 0x0E2D29, 200, 'CW01B', 'joined the Stormcloaks'),
         'chalice': ('Dawnguard.esm', 0x00594C, 200, 'DLC1VampireBaseIntro', 'finished The Bloodstone Chalice'),
         # 0.37.2: the Noble furniture tier. Not a quest: quest 0 means "owns a house", read from the house keys in the pack (src/BuildKits.inl
         # HouseKeys), latched. Thane could not be verified in the masters, so it is not a gate.
         'noble': ('Skyrim.esm', 0, 0, 'HouseKey', 'own a house')}
GATE_OF = {'Imperial tent': 'legion', 'Large Imperial tent (hall)': 'legion', 'Imperial wall': 'legion', 'Imperial wall gate': 'legion',
           'Imperial gate tower': 'legion', 'Imperial keep tower': 'legion', 'Imperial banner': 'legion',
           'Stormcloak banner': 'stormcloak', 'Blood chalice': 'chalice',
           'Noble bed': 'noble', 'Noble chair': 'noble', 'Noble bench': 'noble', 'Noble table': 'noble', 'Noble shelf': 'noble'}
# 0.36.0: the camp crafting list's categories, Hearthfire style: (keyword suffix, the category name the list shows)
# 0.47.0 (GGMA-196 #7-9, #11): Hall Furniture and Add-ons are gone; Farming, Camp Utilities, Wards and Quest Items are new; Decor and
# Trophies is Decor. Each category also lists the "Take down" entries of its own pieces (#14); the Take down category keeps the rest.
# 0.48.0 (GGMA-197 #14): the old 'Structures and Floors' category keeps only the rugs and is called Rugs (its keyword is kept);
# tents, halls, palisades, walls, towers and the keep list under a new Structures category
FOLDER_NAMES = [('Structures', 'Rugs'), ('Shelters', 'Structures'), ('Foundation', 'Foundations'), ('WardColor', 'Ward Colors'), ('FurnRough', 'Furniture: Rough'), ('FurnCommon', 'Furniture: Common'),
                ('FurnFine', 'Furniture: Fine'), ('FurnNoble', 'Furniture: Noble'), ('Storage', 'Storage'),
                ('Crafting', 'Crafting Stations'), ('Farming', 'Farming'), ('Camp', 'Camp Utilities'), ('Decor', 'Decor'), ('Lighting', 'Lighting'),
                ('Wards', 'Wards'), ('Quest', 'Quest Items'), ('Shrines', 'Shrines'),  # 0.50.0 Wintersun camp shrines and the prayer mat
                ('Guide', 'Camper\'s Guide'), ('TakeDown', 'Take down')]  # 0.36.3: one "Take down" recipe per spot group removes what stands there
FOLDERS = [k for k, _ in FOLDER_NAMES]
# material: (value, weight) of one, for the kit's VAL and WGT columns
MATS = {0x06F993: (5, 5.0), 0x05ACE4: (7, 1.0), 0x05ACE5: (20, 1.0), 0x0DB5D2: (10, 2.0), 0x0800E4: (3, 0.1), 0x034CD6: (1, 0.5),
        0x03AD74: (15, 2.0),
        # 0.36.3 the ward bubbles: filled soul gems, Ectoplasm, Void Salts, Quicksilver, Moonstone and Gold ingots
        0x02E4E5: (100, 0.5), 0x02E4F3: (250, 0.5), 0x02E4FB: (500, 0.5), 0x03AD63: (20, 0.2), 0x03AD60: (35, 0.2),
        0x05ADA0: (60, 1.0), 0x05AD9F: (55, 1.0), 0x05AD9E: (100, 1.0),
        0x05AD93: (40, 1.0),  # 0.37.0 Corundum Ingot (the great foundation)
        0x0F7337: (2, 5.0),   # 0.48.0 Quarried Stone (the stone foundations)
        # 0.50.0 the shrine offerings: silver, orichalcum, ebony ingots, a black soul gem, Alto wine, wine, a cheese wheel, nightshade,
        # bone meal, a human skull, a mammoth tusk, bear claws, hagraven feathers, a ruined book, moon sugar (vanilla values and weights)
        0x05ACE3: (50, 1.0), 0x05AD99: (45, 1.0), 0x05AD9D: (150, 1.0), 0x02E500: (100, 1.0), 0x03133B: (25, 0.5), 0x03133C: (7, 0.5),
        0x064B33: (40, 2.0), 0x02F44C: (8, 0.1), 0x034CDD: (5, 0.5), 0x0AF5FD: (1, 2.0), 0x03AD6C: (40, 1.0), 0x06BC02: (2, 0.1),
        0x03AD66: (20, 0.1), 0x0CE70B: (0, 1.0), 0x0D8E3F: (50, 0.25)}
# 0.37.3 camp foundations (src/FoundationMath.h): a disc, material x size (Small 435 / Medium 696 / Large 1044 units of
# radius). The Small dirt pad is part of the basic camp (no recipe); every other one is crafted at the bench (Foundations).
# One at a time: crafting one swaps it in (the old one's materials come back). Rank (HW_BuildRank) and cost rise with the
# material (dirt < wood < stone < dressed / Nordic) and with the size. The tier number is FM::TierOf: 16 + material*3 + size.
FW, IRON, STEEL, CORUNDUM, QUICKSILVER, LEATHER, WOLFPELT = 0x06F993, 0x05ACE4, 0x05ACE5, 0x05AD93, 0x05ADA0, 0x0DB5D2, 0x03AD74
QUARRIED = 0x0F7337  # 0.48.0 (GGMA-197 #8): vanilla Quarried Stone (Skyrim.esm) for the stone foundations, not Firewood
FOUND_MATERIALS = [  # (name, preview model, OBND, [(rank, cost) Small, Medium, Large])
    ('Dirt', 'Landscape\\Roads\\RoadStraight01.nif', [-486, -512, -37, 485, 512, 15],
     [None, (0, [(FW, 4), (IRON, 1)]), (1, [(FW, 8), (IRON, 2)])]),
    ('Wood plank', 'Architecture\\Whiterun\\WRInteriors\\WRCastle\\WRIntCastleFloorWoodMid01.nif', [-128, -128, 0, 128, 128, 0],
     [(0, [(FW, 10), (IRON, 2)]), (1, [(FW, 18), (IRON, 4)]), (2, [(FW, 30), (IRON, 6), (STEEL, 2)])]),
    ('Flagstone', 'Architecture\\Whiterun\\WRInteriors\\WRJorvaskr\\WRIntCHFloorStoneMid01.nif', [-128, -128, 0, 128, 128, 0],
     [(1, [(QUARRIED, 6), (IRON, 6)]), (2, [(QUARRIED, 10), (IRON, 10), (STEEL, 2)]), (3, [(QUARRIED, 16), (IRON, 14), (STEEL, 6)])]),
    ('Dressed stone', 'Architecture\\Whiterun\\WRInteriors\\WRIntFloorSTMid01.nif', [-128, -128, -1, 128, 128, 0],
     [(2, [(IRON, 8), (STEEL, 4), (QUICKSILVER, 1)]), (3, [(IRON, 12), (STEEL, 8), (QUICKSILVER, 2)]), (4, [(STEEL, 14), (QUICKSILVER, 3), (CORUNDUM, 4)])]),
    ('Nordic carved stone', 'Dungeons\\Nordic\\Exterior\\NorTmpExtPlatMid02.nif', [-256, -256, 0, 256, 256, 0],
     [(2, [(QUARRIED, 12), (IRON, 6), (STEEL, 4)]), (3, [(QUARRIED, 20), (IRON, 10), (STEEL, 8)]), (4, [(QUARRIED, 30), (STEEL, 16), (CORUNDUM, 4)])]),
    ('Pelt-covered wood', 'Clutter\\Pelts\\PeltFloor01.nif', [-96, -96, 0, 96, 96, 0],
     [(1, [(FW, 10), (LEATHER, 5)]), (2, [(FW, 18), (LEATHER, 8)]), (3, [(FW, 30), (LEATHER, 12)])]),  # 0.53.0: leather instead of wolf pelts (no recipe since 0.47.0)
]
FOUND_SIZES = ['small', 'medium', 'large']
FOUND_MESH_FLOORS = ['Dirt', 'Wood', 'Flagstone', 'Dressed', 'Nordic']  # tools/art/foundation.py SHIP_FLOORS
FOUND_MESH_OF = [0, 1, 2, 3, 4, 1]  # material -> mesh floor (pelt-covered wood: the wood floor, hides laid on it)
FOUND_DEPTH = [420, 560, 760]       # tools/art/foundation.py DEPTH
FOUND_RADII = [435, 696, 1044]
FOUNDATIONS = []  # (tier, label, cost, rank, material index, size)
for _m, (_name, _model, _b, _rows) in enumerate(FOUND_MATERIALS):
    for _z, _row in enumerate(_rows):
        if _row is not None:
            FOUNDATIONS.append((16 + _m * 3 + _z, f'{_name} foundation, {FOUND_SIZES[_z]}', _row[1], _row[0], _m, _z))
FOUND_MODEL = ('Landscape\\Roads\\RoadStraight01.nif', [-486, -512, -37, 485, 512, 15])
# 0.37.3: the Lesser and Greater ward bubbles have no recipe any more (one Ward bubble, as wide as the foundation)
RETIRED_RECIPES = {'HW_WardBubbleLesser', 'HW_WardBubbleGreater',
                   # 0.47.0 (GGMA-196 #8, the dedupe): the Fletching bench is not a real station, and the decor Planter duplicated the
                   # garden planters (Farming). Tokens stay (catalog indices are saved); built ones still stand and can be taken down.
                   'HW_FletchingBench', 'HHBigPlanter01',
                   # 0.48.0 (GGMA-197 #14): Rugs only. The plank floors, the three platforms and the crafted hide lean-to have no recipe;
                   # one already built is taken down with its materials refunded (src/Slots.inl RetiredSweep). The basic camp's own lean-to stays.
                   'WRIntFloorMid01', 'WRIntFloorMid02', 'StockadeScaffoldTop4Sided01', 'StockadeScaffoldTop2Sided02',
                   'NorTmpExtPlatFloorRaised01CutStone', 'StockadeLeanTo01',
                   # 0.53.0: the pelt system is gone; the Trophy Board has no recipe (its token stays: catalog indices are saved) and a
                   # built one is taken down with its materials refunded (src/Slots.inl RetiredSweep)
                   'HW_TrophyBoard',
                   # 0.53.17: the Cat's Eye totem has no recipe: completing the Hunter's Totem (the Hunter's Path) grants its night
                   # sight. Its token, MISC and COBJ ids stay (catalog indices are saved); a built one is taken down with its materials
                   # refunded (src/Slots.inl RetiredSweep) and the power it gave is kept
                   'FalmerTotem01',
                   # 0.54.0: the Alchemy totem is retired; the custom Runic Ward Totem handles both alchemy and ward unlocks
                   'HagravenDeadSkeeverPole01'}
# 0.47.0 (GGMA-196 #10): the pelt-covered foundations have no recipe (a saved one becomes the wood plank foundation of its size,
# src/FoundationMath.h Migrate); their tokens stay in kFoundDefs
RETIRED_FOUND_MATERIALS = {'Pelt-covered wood'}
# 0.46.0 (bug 6): recipes listed even while locked. Their material recipe has no rank condition, so the bench always lists them;
# the DLL names the kit "<piece> (locked: camp rank II)" while the camp's rank is below the category's, and crafting one while
# locked builds nothing and gives the materials back (src/BuildKits.inl). The free twin keeps its rank condition.
LOCK_LISTED = {'HW_WardBubble'}  # 0.55.2: Runic Ward Totem (SOVStoneTotem01) auto-places with camp (no manual recipe)
# 0.37.0 the ward bubble's colour is picked at the bench (src/Slots.inl kWardColours, same order)
WARD_COLOURS = ['Azure', 'Sun gold', 'Emerald', 'Crimson', 'Violet', 'Frost', 'Ember', 'Dusk']
# 0.37.2 furniture tiers (esp/guide_data.py TIERS): a piece of a tier lists under that tier's category
TIER_FOLDER = ['FurnRough', 'FurnCommon', 'FurnFine', 'FurnNoble']
TIER_OF = {lab: t for labs in G.TIERS.values() for t, lab in enumerate(labs)}
TIER_OF.update({lab: 1 for lab in G.EXTRA_COMMON})
FOLDER_OF = {'Bedroll': 'FurnRough', 'Cooking pot': 'Crafting', 'Firewood pile': 'Decor', 'Builder workbench': 'Crafting',
             'Hide lean-to': 'Shelters', 'Crate': 'Decor', 'Planter': 'Farming',
             'Imperial banner': 'Decor', 'Stormcloak banner': 'Decor', 'Banner post': 'Decor', 'Plank floor': 'Structures',  # (0.48.0: retired)
            
             'Wood chopping block': 'Crafting',  # 0.37.3
             # 0.47.0 (GGMA-196): the new layout
             'Tanning rack': 'Crafting', 'Spinning wheel': 'Crafting', "Jarl's chair": 'FurnNoble', 'Long hall table': 'FurnNoble',          # #8, #11
             'Garden planter': 'Farming', 'Large garden planter': 'Farming',                                    # #8
             'Route planning table': 'Camp', 'Training dummy': 'Camp', 'Stone fire pit': 'Camp', 'Hitching post': 'Camp', 'Camp well': 'Camp', 'Wayfarer totem': 'Camp', 'Dog bed': 'Camp',
             'Bow rack': 'Decor', 'Weapon rack': 'Decor',                                                       # #13 (containers, but decor)
             'Ward bubble': 'Wards', 'Lesser ward bubble': 'Wards', 'Greater ward bubble': 'Wards', 'Ward totem': 'Wards',  # #7
             "Cat's Eye totem": 'Quest', 'Alchemy totem': 'Quest', 'Trophy board': 'Quest', 'Missive board': 'Quest', 'Camp wayshrine': 'Quest', 'Blood chalice': 'Quest',  # #9
             'Heart of Mercy': 'Quest', 'Heart of Stone': 'Quest', 'Heart of Sigils': 'Quest', 'Tonal Heart': 'Quest',
             'Heart of Flame': 'Quest', 'Heart of Veils': 'Quest',
             'Fletching bench': 'Crafting'}  # retired (no recipe)
CAT_FOLDER = {'Lights I': 'Lighting', 'Lights II': 'Lighting', 'Furniture I': 'Furniture', 'Furniture II': 'Furniture',
              'Floors I': 'Structures', 'Floors II': 'Structures', 'Decor I': 'Decor', 'Crafting stations I': 'Crafting',
              'Crafting stations II': 'Crafting', 'Tents': 'Shelters', 'Foundations': 'Shelters', 'Palisade': 'Shelters',
              'Halls': 'Shelters', 'Walls and gates': 'Shelters', 'Towers': 'Shelters', 'Keep': 'Shelters',
              'Camp basics': 'Camp', 'Lair ward': 'Wards', 'Lair heart': 'Quest', 'Shrines': 'Shrines'}  # 0.47.0: Hall Furniture and Add-ons are gone

# the two Hearthward.esp pieces: their model and bounds as build_esp.py writes them
OWN_MODELS = {'HW_BuilderCamp': ('_BYOH\\Furniture\\CraftingWorkbench01.nif', [-72, -10, -34, 81, 75, 64]),
              'HW_TrophyBoard': ('Renzo\\Hearthward\\TrophyBoard.nif', [-116, -34, 0, 116, 34, 214]),
              'HW_DryingRack': ('Clutter\\DeadAnimals\\FishRack01.nif', [-87, -144, 16, 87, 144, 194]),
              'HW_FletchingBench': ('Clutter\\Common\\CommonTableSquare01.nif', [-42, -42, 0, 42, 42, 44]),
              'HW_WarRack': ('Clutter\\WeaponRack\\WRSingle01.nif', [-16, 0, 1, 15, 9, 127]),
              'HW_BloodChalice': ('DLC01\\Clutter\\DLC01ChaliceBlood.nif', [-13, -13, 0, 13, 21, 22]),
              'HW_HitchPost': ('Renzo\\Hearthward\\HitchingPost.nif', [-29, -16, 0, 29, 16, 113]),
              'Whfirepit01': ('Renzo\\Hearthward\\CampfireHearth.nif', [-74, -74, 0, 74, 74, 22]),
              '_M_MissiveBoard': ('Renzo\\Hearthward\\MissiveBoard.nif', [-34, -19, 0, 34, 19, 136]),
              'HW_HunterChest': ('Clutter\\Containers\\Chest01\\Chest01.nif', [-34, -22, 0, 34, 22, 36]),
              'HW_HunterBowRack': ('Clutter\\WeaponRack\\WRSingle01.nif', [-16, 0, 1, 15, 9, 127]),
              'HW_CaravanTrunk': ('Furniture\\Noble\\NobleChest01.nif', [-68, -24, 0, 68, 24, 32]),
              'CombatDummy01': ('Clutter\\PracticeDummy\\PracticeDummy01.nif', [-37, -23, -32, 34, 5, 130]),
              'WallMountedSabreCat01': ('Clutter\\DeadAnimals\\WallMountedSabreCat01.nif', [-28, -54, -37, 28, 0, 37]),
              'RuinsAltar': ('Clutter\\Ruins\\Ruins_Altar01.nif', [-141, -97, -50, 141, 97, 41]),
              # 0.34.0 the Ward totem and the Lair Hearts (vanilla statics)
              'SOVStoneTotem01': ('Renzo\\Hearthward\\RunicWardTotem.nif', [-35, -35, 0, 35, 35, 242]),
              'HW_WayfarerTotem': ('Renzo\\Hearthward\\WayfarerTotem.nif', [-46, -30, 0, 50, 46, 249]),
              'WRRug01': ('Clutter\\Common\\Rug01.nif', [-48, -32, 0, 48, 32, 8]),
              'RiftenTempleofMaraBowl01': ('Architecture\\Riften\\Clutter\\RiftenTempleofMaraBowl01.nif', [-39, -35, -1, 39, 35, 87]),
              'GiantObeliskBlue04': ('Clutter\\Giant\\GiantObeliskBlue04.nif', [-35, -45, -14, 56, 43, 122]),
              'SoulGemHolderWithStand': ('Clutter\\SoulGem\\SoulGemHolderStand01.nif', [-7, -7, 0, 7, 7, 64]),
              'DweFloorLanternOn': ('Dungeons\\Dwemer\\DweFloorLanternOn.nif', [-71, -70, 0, 70, 71, 188]),
              'SOVBrazier01': ('Architecture\\Sovengarde\\SOVBrazier01.nif', [-71, -71, 0, 71, 71, 109]),
              'NocturnalAltar01': ('Clutter\\Nocturnal\\NocturnalAltar01.nif', [-48, -53, 0, 48, 53, 204]),
              # 0.36.3 the ward bubbles (the dome mesh; the DLL scales it)
              'HW_WardBubbleLesser': ('Renzo\\Hearthward\\HearthwardDome.nif', [-296, -296, -104, 296, 296, 296]),
              'HW_WardBubble': ('Renzo\\Hearthward\\HearthwardDome.nif', [-296, -296, -104, 296, 296, 296]),
              'HW_WardBubbleGreater': ('Renzo\\Hearthward\\HearthwardDome.nif', [-296, -296, -104, 296, 296, 296]),
              # 0.38.0 the Alchemy totem (vanilla static) and the garden planters (build_esp.py ACTI)
              'HagravenDeadSkeeverPole01': ('Clutter\\Hagraven\\HagravenDeadSkeeverPole01.nif', [-14, -16, -5, 6, 16, 116]),
              'HW_GardenPlanter': ('Architecture\\Solitude\\Clutter\\SBigPlanter02.nif', [-44, -44, 0, 44, 44, 97]),
              'HW_GardenPlanterLarge': ('_BYOH\\Architecture\\BYOHHouse\\BYOHBYOHGreenhsPlanter01.nif', [-126, -55, -2, 126, 55, 47]),
              'HW_RouteTable': ('Clutter\\CivilWar\\CivilWarTable01.nif', [-80, -64, 0, 84, 60, 63]),  # 0.40.0
              'HW_CampWell': ('Architecture\\Farmhouse\\FarmWell01.nif', [-192, -192, -32, 192, 192, 222]),  # 0.41.0
              'HW_SuppliesChest': ('Clutter\\Ruins\\Ruins_LargeChest.nif', [-65, -34, 0, 65, 34, 85]),  # 0.46.0
              'CraftingCloaksWheel': ('clothes\\cloaksofskyrim\\SpinningWheel\\Spinningwheel.nif', [-29, -12, -35, 31, 12, 35])}  # 0.55.6
# 0.50.0 the camp shrines' kit previews: each shrine activator's own OBND (read from Skyrim.esm and Wintersun - Faiths of Skyrim.esp 3.3.0);
# the model path comes from src/CatalogDefs.inl. HW_HasWintersun (0x886, build_esp.py, kept by the DLL) and the deity's HW_Shrine_<n>
# GLOB (1 once you have prayed at that deity's shrine, src/Shrines.cpp) list the recipe; the prayer mat needs HW_PrayerMatUnlocked.
# No free twin (the ids are short): debug free crafting does not cover the shrines.
SHRINE_BOUNDS = {
    'ShrineofAkatosh': [-16, -16, 0, 17, 17, 109], 'ShrineofArkay': [-17, -17, 0, 17, 17, 95], 'ShrineofDibella': [-16, -15, 0, 15, 15, 110],
    'ShrineofJulianos': [-17, -17, 0, 17, 17, 76], 'ShrineOfKynareth': [-12, -16, 0, 12, 13, 89], 'ShrineofMara': [-15, -12, 0, 15, 12, 94],
    'ShrineofStendarr': [-16, -16, 0, 15, 15, 86], 'ShrineofTalos': [-15, -15, 0, 15, 15, 97], 'ShrineOfZenithar': [-16, -16, 0, 18, 18, 68],
    'WSN_Altar_Daedra_Azura_Activator_Idol': [-261, -293, 0, 260, 331, 752], 'WSN_Altar_Daedra_MolagBal_Activator': [-83, -80, -198, 83, 197, 111],
    'WSN_Altar_Daedra_Malacath_Activator': [-90, -97, -2, 90, 97, 181], 'WSN_Altar_Daedra_Sanguine_Activator': [-24, -24, -6, 24, 24, 68],
    'WSN_Altar_Daedra_Peryite_Activator': [-90, -117, -96, 90, 117, 96], 'WSN_Altar_Daedra_Hircine_Activator': [-150, -37, 0, 150, 37, 69],
    'WSN_Altar_Daedra_Jyggalag_Activator': [-71, -49, 0, 61, 39, 224], 'WSN_Altar_Daedra_Namira_Activator': [-6, -8, -8, 6, 8, 9],
    'WSN_Altar_Daedra_Sheogorath_Activator': [-15, -15, 0, 15, 15, 15], 'WSN_Altar_Daedra_Vaermina_Activator': [-6, -8, -8, 6, 8, 9],
    'WSN_Altar_Daedra_Herma_Activator': [-9, -11, -1, 9, 11, 1], 'WSN_Altar_Divine_Shor_Activator': [-56, -59, -1, 59, 29, 194],
    'WSN_Altar_Misc_Sithis_Activator': [-25, -16, 73, 19, 21, 215], 'WSN_Altar_Misc_Trinimac_Activator': [-141, -97, -50, 141, 97, 41],
    'WSN_Altar_Misc_Magnus_Activator': [-141, -97, -50, 141, 97, 41], 'WSN_Altar_Misc_Mannimarco_Activator': [-6, -8, -8, 6, 8, 9],
    'WSN_Altar_Misc_Phynaster_Activator': [-95, -42, 0, 124, 120, 374], 'WSN_Altar_Misc_Xarxes_Activator': [-95, -42, 0, 124, 120, 374],
    'WSN_Altar_Misc_Syrabane_Activator': [-141, -97, -50, 141, 97, 41], 'WSN_Altar_Redguard_Satakal_Activator': [-11, -11, -4, 11, 11, 4],
    'WSN_Altar_Redguard_HoonDing_Activator': [-11, -11, -4, 11, 11, 4], 'WSN_Altar_Redguard_TallPapa_Activator': [-11, -11, -4, 11, 11, 4],
    'WSN_Altar_Redguard_Morwha_Activator': [-11, -11, -4, 11, 11, 4], 'WSN_Altar_Redguard_Leki_Activator': [-11, -11, -4, 11, 11, 4],
    'WSN_Altar_Misc_Sai_Activator': [-24, -24, -6, 24, 24, 68], 'WSN_Altar_Misc_Totems_Activator': [-24, -24, -6, 24, 24, 68],
    'WSN_Altar_Misc_BaanDar_Activator': [-42, -28, -45, 28, 28, 161], 'WSN_Altar_Khajiit_Rajhin_Activator': [-42, -28, -45, 28, 28, 161],
    'WSN_Altar_Khajiit_RiddleThar_Activator': [-37, -30, -45, 18, 39, 123], 'WSN_Altar_Misc_Ebonarm_Activator': [-75, -42, 0, 77, 51, 131],
    'WSN_Altar_Misc_Jephre_Activator': [-130, -102, -17, 130, 93, 254], 'WSN_Altar_Misc_TheMagnaGe_Activator_Altar': [-136, -96, -50, 141, 97, 39],
    'Rug12': [-33, -77, 0, 33, 76, 1],
    '_M_MissiveBoard': [-34, -14, 0, 34, 13, 136]}  # Custom compact Nordic MissiveBoard.nif OBND
G_HAS_WINTERSUN = 0x886  # build_esp.py HW_HasWintersun (the lair's Wintersun deities use it too)


# 0.34.0: a Lair Heart's recipe also needs its school's attunement (GLOB HW_Attuned_<lair>, 0xCB0 + school; kept by the DLL)
HEART_ATTUNE = {'RiftenTempleofMaraBowl01': 0xCB0, 'GiantObeliskBlue04': 0xCB1, 'SoulGemHolderWithStand': 0xCB2,
                'DweFloorLanternOn': 0xCB3, 'SOVBrazier01': 0xCB4, 'NocturnalAltar01': 0xCB5}
PIECE_RE = re.compile(r'Piece\{ (0x[0-9A-Fa-f]+), "((?:[^"\\]|\\.)*)", (\d+), \{([^}]*(?:\}[^}]*)*?)\}, \{[^}]*(?:\}[^}]*)*?\}, \d+ \},\s*// (\S+) \((\w+)[^)]*\)\s*(.*)$')
COST_RE = re.compile(r'Cost\{ (0x[0-9A-Fa-f]+), (\d+) \}')
CAT_RE = re.compile(r'Cat\{ "([^"]+)", (\d+) \}')


def catalog():
    cats, pieces = [], []
    for line in (ROOT / 'src' / 'CatalogDefs.inl').read_text().splitlines():
        m = CAT_RE.search(line)
        if m and 'Piece{' not in line:
            cats.append((m.group(1), int(m.group(2))))
            continue
        if 'Piece{' not in line:
            continue
        pid = int(re.search(r'Piece\{ (0x[0-9A-Fa-f]+)', line).group(1), 16)
        label = re.search(r'Piece\{ 0x[0-9A-Fa-f]+, "([^"]+)"', line).group(1)
        cat = int(re.search(r'Piece\{ 0x[0-9A-Fa-f]+, "[^"]+", (\d+),', line).group(1))
        cost = [(int(a, 16), int(b)) for a, b in COST_RE.findall(line.split('Extra{')[0])]
        tail = line.split('//', 1)[1].strip()
        edid, ftype = re.match(r'(\S+) \((\w+)', tail).groups()
        mm = re.search(r'([A-Za-z0-9_ \\]+\.(?:nif|NIF))', tail)
        pieces.append(dict(id=pid, label=label, cat=cat, cost=cost, edid=edid, type=ftype, model=mm.group(1).strip() if mm else ''))
    return cats, pieces


# 0.43.0 Horsefeed recipes at the cooking pot: (key, [(Skyrim.esm form, count)], Horsefeed made). Vanilla vegetables and fruit only.
KW_COOKPOT = 0x0A5CB3  # Skyrim.esm KYWD CraftingCookpot
HORSEFEED_RECIPES = [
    ('Carrot', [(0x064B40, 3)], 1),        # FoodCarrot
    ('Apple', [(0x064B2E, 2)], 1),         # FoodApple (red)
    ('GreenApple', [(0x064B2F, 2)], 1),    # FoodApple02
    ('Cabbage', [(0x064B3F, 2)], 1),       # FoodCabbage
    ('Potato', [(0x064B41, 3)], 1),        # FoodPotato
    ('Leek', [(0x0669A5, 3)], 1),          # FoodLeek
    ('Gourd', [(0x10D666, 2)], 1),         # FoodGourd
    ('Tomato', [(0x064B42, 3)], 1),        # FoodTomato
    ('Mash', [(0x04B0BA, 2), (0x064B40, 1), (0x064B2E, 1)], 2),  # Wheat, a carrot and an apple: two
]


def slot_groups():
    """(name, [labels]) of src/Slots.inl SlotGroups, in order"""
    t = (ROOT / 'src' / 'Slots.inl').read_text()
    t = t[t.index('const std::vector<SlotGroup>& SlotGroups()'):]
    t = t[:t.index('    return g;')]
    return [(m.group(1), re.findall(r'"([^"]*)"', m.group(3))) for m in re.finditer(r'^\s*\{ "([a-z ]+)", "([^"]*)", \{([^}]*)\}', t, re.M)]


def alloc(ids, key, pool_iter, used):
    if key in ids:
        return ids[key]
    for a, b in FREE_POOL:
        for f in range(a, b + 1):
            if f not in used:
                used.add(f)
                ids[key] = f
                return f
    raise SystemExit('build_menu_records: the free id pool is used up')


def records(B):
    cats, pieces = catalog()
    idf = HERE / 'build_ids.json'
    ids = json.loads(idf.read_text()) if idf.exists() else {}
    used = set(ids.values())
    used |= QUARANTINED_IDS  # 0.53.0
    get = lambda k: alloc(ids, k, None, used)
    kw_kit = get('KYWD:HW_BuildKit')
    # 0.47.0: the retired Hall Furniture and Add-ons keywords' ids carry Camp Utilities and Wards (keywords are never saved)
    kw_folder = {f: get(f"KYWD:HW_BuildCat_{ {'Camp': 'Furniture', 'Wards': 'Lair'}.get(f, f)}") for f in FOLDERS}
    g_rank = get('GLOB:HW_BuildRank')
    g_free = get('GLOB:HW_BuildFree')
    out = {'KYWD': [B.kywd(kw_kit, 'HW_BuildKit')] + [B.kywd(kw_folder[f], f'HW_BuildCat_{f}') for f in FOLDERS],
           'GLOB': [B.glob(g_rank, 'HW_BuildRank'), B.glob(g_free, 'HW_BuildFree')], 'MISC': [], 'COBJ': []}
    catalog_ids = json.loads((HERE / 'catalog_ids.json').read_text())
    bounds_by_edid = {k: v.get('b') for k, v in catalog_ids.items()}
    g_gate = {k: get(f'GLOB:HW_Gate_{k}') for k in GATES}
    out['GLOB'] += [B.glob(g_gate[k], f'HW_Gate_{k}') for k in GATES]
    defs = []
    unlock_glob = {}  # 0.50.0 piece index -> its unlock GLOB (the shrines and the prayer mat)
    for i, p in enumerate(pieces):
        key = f"{p['edid']}"
        tok = get(f'MISC:{key}')
        no_recipe = p['edid'] in RETIRED_RECIPES or p['edid'] in ('HW_BuilderCamp', 'SOVStoneTotem01', 'HW_WayfarerTotem')
        rec = None if no_recipe else get(f'COBJ:{key}')
        catname, rank = cats[p['cat']]
        frec = None if (no_recipe or catname == 'Shrines') else get(f'COBJ:free:{key}')  # 0.50.0: the shrines have no free twin (0.53.2: the Missive Board has one again)
        folder = FOLDER_OF.get(p['label'], 'Storage' if p['type'] == 'CONT' else CAT_FOLDER.get(catname, 'Decor'))  # 0.47.0: the racks are decor
        if p['label'] in TIER_OF:
            folder = TIER_FOLDER[TIER_OF[p['label']]]
        value = sum(MATS.get(m, (5, 1.0))[0] * n for m, n in p['cost'])
        weight = round(sum(MATS.get(m, (5, 1.0))[1] * n for m, n in p['cost']), 1)
        b = bounds_by_edid.get(p['edid']) or [-24, -24, 0, 24, 24, 48]
        model = p['model']
        model, b = OWN_MODELS.get(p['edid'], (model, b))
        b = SHRINE_BOUNDS.get(p['edid'], b)
        kws = [B.OWN | kw_kit, B.OWN | kw_folder[folder]]
        name = p['label'][0].upper() + p['label'][1:]
        subs = [B.sub('EDID', B.z(f'HW_Kit_{key}')), B.sub('OBND', struct.pack('<6h', *b)), B.sub('FULL', B.z(name)),
                B.sub('MODL', B.z(model)), B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws)),
                B.sub('DATA', struct.pack('<If', value, weight))]
        out['MISC'].append(B.record('MISC', B.OWN | tok, subs))
        if p['edid'] in RETIRED_RECIPES:  # 0.37.3: wards have no levels (the tokens stay: catalog indices are saved)
            defs.append((tok, i, name, folder, rank, value, weight))
            continue
        if p['edid'] in ('HW_BuilderCamp', 'SOVStoneTotem01', 'HW_WayfarerTotem'):  # auto-placed with camp (tokens stay: catalog indices are saved)
            defs.append((tok, i, name, folder, rank, value, weight))
            continue
        conds_rank = [B.ctda(B.OWN | g_rank, 3, rank)] if rank > 0 else []
        if catname == 'Shrines' or p['label'] in ('Missive board', 'Camp wayshrine', 'Spinning wheel'):  # 0.50.0: one recipe (no free twin), listed with Wintersun on and the deity unlocked
            # 0.51.0: the camp Missive Board the same way: one recipe, listed while HW_HasMissives is 1 (Missives loaded and switched on)
            gkey = ('GLOB:HW_PrayerMatUnlocked' if p['label'] == 'Prayer mat' else 'GLOB:HW_HasMissives' if p['label'] == 'Missive board'
                    else 'GLOB:HW_HasWayshrines' if p['label'] == 'Camp wayshrine'  # 0.53.4: listed while Wayshrines of the Holds is loaded and switched on
                    else 'GLOB:HW_HasCloaks' if p['label'] == 'Spinning wheel'  # 0.55.6: listed while Cloaks of Skyrim is loaded and switched on
                    else f"GLOB:HW_Shrine_{p['edid']}")
            gu = get(gkey)
            gname = gkey.split(':', 1)[1]
            out['GLOB'].append(B.glob(gu, gname))
            # 0.55.2: Missive board recipe restored (no longer auto-crafted on camp pitch)
            comps = [(m, n) for m, n in p['cost']]
            r = [B.sub('EDID', B.z(f'HW_Build_{key}')), B.sub('COCT', struct.pack('<I', len(comps)))]
            r += [B.sub('CNTO', struct.pack('<Ii', m, n)) for m, n in comps]
            if p['label'] in ('Missive board', 'Camp wayshrine', 'Spinning wheel'):  # 0.53.2 (0.53.4/0.55.6): free crafting covers it like every other camp piece (HW_BuildFree 0 = materials)
                r += [B.ctda(B.OWN | g_free, 0, 0)] + conds_rank + [B.ctda(B.OWN | gu, 0, 1)]
            else:
                r += conds_rank + [B.ctda(B.OWN | G_HAS_WINTERSUN, 0, 1), B.ctda(B.OWN | gu, 0, 1)]
            r += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
            out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
            if frec is not None:  # 0.53.2: the Missive Board's free twin (HW_BuildFree 1, no materials), still listed only while HW_HasMissives is 1
                f = [B.sub('EDID', B.z(f'HW_BuildFree_{key}')), B.ctda(B.OWN | g_free, 0, 1)] + conds_rank + [B.ctda(B.OWN | gu, 0, 1)]
                f += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
                out['COBJ'].append(B.record('COBJ', B.OWN | frec, f))
            unlock_glob[i] = gu
            defs.append((tok, i, name, folder, rank, value, weight))
            continue
        mat_rank = [] if p['edid'] in LOCK_LISTED else conds_rank  # 0.46.0: listed while locked
        comps = [(m, n) for m, n in p['cost']]
        r = [B.sub('EDID', B.z(f'HW_Build_{key}')), B.sub('COCT', struct.pack('<I', len(comps)))]
        r += [B.sub('CNTO', struct.pack('<Ii', m, n)) for m, n in comps]
        r += [B.ctda(B.OWN | g_free, 0, 0)] + mat_rank
        if p['label'] in GATE_OF:
            r += [B.ctda(B.OWN | g_gate[GATE_OF[p['label']]], 0, 1)]  # 0.37.1: hidden until the quest is done (free mode skips it)
        if p['edid'] in HEART_ATTUNE:
            r += [B.ctda(B.OWN | HEART_ATTUNE[p['edid']], 0, 1)]
        r += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
        f = [B.sub('EDID', B.z(f'HW_BuildFree_{key}'))] + [B.ctda(B.OWN | g_free, 0, 1)] + conds_rank
        f += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | frec, f))
        defs.append((tok, i, name, folder, rank, value, weight))
    # 0.37.0 the raised foundations: a recipe (and its free twin) per tier, hidden while that tier stands (HW_FoundTier, kept by the DLL)
    g_found = get('GLOB:HW_FoundTier')
    g_takeany = get('GLOB:HW_TakeAny')
    g_ward = get('GLOB:HW_WardBuilt')
    g_wardcol = get('GLOB:HW_WardColour')
    out['GLOB'] += [B.glob(g_found, 'HW_FoundTier'), B.glob(g_takeany, 'HW_TakeAny'), B.glob(g_ward, 'HW_WardBuilt'), B.glob(g_wardcol, 'HW_WardColour')]
    founds = []
    for tier, label, cost, frank, fmat, fsize in FOUNDATIONS:
        tok = get(f'MISC:found:{tier}')
        rec = get(f'COBJ:found:{tier}')
        frec = get(f'COBJ:foundfree:{tier}')
        value = sum(MATS.get(m, (5, 1.0))[0] * n for m, n in cost)
        weight = round(sum(MATS.get(m, (5, 1.0))[1] * n for m, n in cost), 1)
        kws = [B.OWN | kw_kit, B.OWN | kw_folder['Foundation']]  # 0.37.1: its own category
        model, b = FOUND_MATERIALS[fmat][1], FOUND_MATERIALS[fmat][2]
        out['MISC'].append(B.record('MISC', B.OWN | tok, [B.sub('EDID', B.z(f'HW_Kit_Foundation{tier}')), B.sub('OBND', struct.pack('<6h', *b)), B.sub('FULL', B.z(label)),
                                     B.sub('MODL', B.z(model)), B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws)),
                                     B.sub('DATA', struct.pack('<If', value, weight))]))
        if FOUND_MATERIALS[fmat][0] in RETIRED_FOUND_MATERIALS:  # 0.47.0: no recipe (the token and its kFoundDefs entry stay)
            founds.append((tok, tier, label, cost))
            continue
        r = [B.sub('EDID', B.z(f'HW_Build_Foundation{tier}')), B.sub('COCT', struct.pack('<I', len(cost)))]
        r += [B.sub('CNTO', struct.pack('<Ii', m, n)) for m, n in cost]
        r += [B.ctda(B.OWN | g_free, 0, 0), B.ctda(B.OWN | g_found, 1, tier)] + ([B.ctda(B.OWN | g_rank, 3, frank)] if frank > 0 else [])
        r += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
        f = [B.sub('EDID', B.z(f'HW_BuildFree_Foundation{tier}')), B.ctda(B.OWN | g_free, 0, 1), B.ctda(B.OWN | g_found, 1, tier)] + ([B.ctda(B.OWN | g_rank, 3, frank)] if frank > 0 else [])
        f += [B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | frec, f))
        founds.append((tok, tier, label, cost))
    # 0.37.0 the ward bubble's colour, chosen at the bench: one free entry a colour, shown while a bubble stands, the current one hidden
    colours = []
    for i, cname in enumerate(WARD_COLOURS):
        tok = get(f'MISC:wardcol:{i}')
        rec = get(f'COBJ:wardcol:{i}')
        kws = [B.OWN | kw_kit, B.OWN | kw_folder['WardColor']]  # 0.37.1: its own Ward Colors category
        model, b = OWN_MODELS['HW_WardBubbleLesser']
        out['MISC'].append(B.record('MISC', B.OWN | tok, [B.sub('EDID', B.z(f'HW_WardColour{i}')), B.sub('OBND', struct.pack('<6h', *b)), B.sub('FULL', B.z(f'Ward color: {cname}')),
                                     B.sub('MODL', B.z(model)), B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws)),
                                     B.sub('DATA', struct.pack('<If', 0, 0.0))]))
        r = [B.sub('EDID', B.z(f'HW_SetWardColour{i}')), B.ctda(B.OWN | g_ward, 0, 1), B.ctda(B.OWN | g_wardcol, 1, i),
             B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
        colours.append(tok)
    # 0.37.0: "Take down: (everything)" and "Take down: (foundation, back to dirt)" sort first in the Take down list
    specials = []
    for key, name, cond in (('everything', 'Take down: (everything)', (g_takeany, 0, 1)), ('foundation', 'Take down: (foundation, back to dirt)', (g_found, 3, 1))):
        tok = get(f'MISC:takespecial:{key}')
        rec = get(f'COBJ:takespecial:{key}')
        kws = [B.OWN | kw_kit, B.OWN | kw_folder['Foundation' if key == 'foundation' else 'TakeDown']]  # 0.37.1: the foundation's take-down sits with the foundations
        model, b = FOUND_MODEL if key == 'foundation' else OWN_MODELS['HW_BuilderCamp']
        out['MISC'].append(B.record('MISC', B.OWN | tok, [B.sub('EDID', B.z(f'HW_TakeSpecial_{key}')), B.sub('OBND', struct.pack('<6h', *b)), B.sub('FULL', B.z(name)),
                                     B.sub('MODL', B.z(model)), B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws)),
                                     B.sub('DATA', struct.pack('<If', 0, 0.0))]))
        r = [B.sub('EDID', B.z(f'HW_TakeDownSpecial_{key}')), B.ctda(B.OWN | cond[0], cond[1], cond[2]),
             B.sub('CNAM', struct.pack('<I', B.OWN | tok)), B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
        out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
        specials.append(tok)
    # 0.36.3: "Take down: <spot group>", one recipe a group (no materials, always listed): the DLL takes the token back and removes the
    # piece standing in that group's last filled spot, giving its materials back (Slots.inl SlotRemove)
    by_label = {p['label']: p for p in pieces}
    folder_of = {pieces[i]['label']: folder for _, i, _, folder, *_ in defs}
    takes = []
    for gname, labels in slot_groups():
        if gname == 'workbench':
            continue  # the camp's own bench stays
        first = next((by_label[l] for l in labels if l in by_label), None)
        if not first:
            continue
        # 0.47.0 (GGMA-196 #14): the take-down is listed in the category of the group's pieces (one entry per category a group spans:
        # the furniture tiers); a group whose pieces are all retired keeps its entry under Take down
        folders = []
        for l in labels:
            if l in by_label and by_label[l]['edid'] not in RETIRED_RECIPES and folder_of.get(l) and folder_of[l] not in folders:
                folders.append(folder_of[l])
        folders = folders or ['TakeDown']
        key = gname.replace(' ', '_')
        gvis = get(f'GLOB:take:{gname}')
        out['GLOB'].append(B.glob(gvis, f'HW_Take_{key}'))
        for n, fold in enumerate(folders):
            tok = get(f'MISC:take:{gname}' if n == 0 else f'MISC:take:{gname}:{fold}')
            rec = get(f'COBJ:take:{gname}' if n == 0 else f'COBJ:take:{gname}:{fold}')
            src = next((by_label[l] for l in labels if l in by_label and folder_of.get(l) == fold), first)
            model, b = OWN_MODELS.get(src['edid'], (src['model'], bounds_by_edid.get(src['edid']) or [-24, -24, 0, 24, 24, 48]))
            kws = [B.OWN | kw_kit, B.OWN | kw_folder[fold]]
            name = 'Take down: ' + gname
            sfx = '' if n == 0 else '_' + fold
            subs = [B.sub('EDID', B.z(f'HW_Take_{key}{sfx}')), B.sub('OBND', struct.pack('<6h', *b)), B.sub('FULL', B.z(name)),
                    B.sub('MODL', B.z(model)), B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws)),
                    B.sub('DATA', struct.pack('<If', 0, 0.0))]
            out['MISC'].append(B.record('MISC', B.OWN | tok, subs))
            # 0.37.0: listed only while something of the group stands at your camp or base (HW_Take_<group> = 1, kept by the DLL)
            r = [B.sub('EDID', B.z(f'HW_TakeDown_{key}{sfx}')), B.ctda(B.OWN | gvis, 0, 1), B.sub('CNAM', struct.pack('<I', B.OWN | tok)),
                 B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]
            out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
            takes.append((tok, gname, gvis))
    # 0.37.2 the Camper's Guide: a readable book, made at the bench for free (Guide category) and given once by the DLL (HW_GuideGiven,
    # src/BuildKits.inl GiveGuideOnce). Its text is written from esp/guide_data.py and the tables in this file.
    ctx = {'folder_names': FOLDER_NAMES, 'foundations': [f for f in FOUNDATIONS if FOUND_MATERIALS[f[4]][0] not in RETIRED_FOUND_MATERIALS], 'gates': GATES, 'gate_of': GATE_OF, 'ward_colours': WARD_COLOURS,
           'noble_did': GATES['noble'][4], 'found_sizes': [12, 20, 30]}
    gtext = G.book_text(ctx)
    g_book, g_grec, g_gglob = get('BOOK:HW_Guide'), get('COBJ:HW_Guide'), get('GLOB:HW_GuideGiven')
    kws = [B.OWN | kw_kit, B.OWN | kw_folder['Guide']]
    out['BOOK'] = [B.record('BOOK', B.OWN | g_book, [
        B.sub('EDID', B.z('HW_CampersGuide')), B.sub('OBND', struct.pack('<6h', -9, -11, -1, 9, 11, 2)), B.sub('FULL', B.z("Hearthward: A Camper's Guide")),
        B.sub('MODL', B.z('Clutter\\Books\\SpellTomeConjurationLowPoly.nif')), B.sub('DESC', B.z(gtext)),
        B.sub('KSIZ', struct.pack('<I', len(kws))), B.sub('KWDA', struct.pack(f'<{len(kws)}I', *kws)),
        B.sub('DATA', struct.pack('<BBHIIf', 0, 0, 0, 0, 0, 1.0)), B.sub('INAM', struct.pack('<I', 0x0002FBB6)), B.sub('CNAM', struct.pack('<I', 0))])]
    out['GLOB'].append(B.glob(g_gglob, 'HW_GuideGiven'))
    out['COBJ'].append(B.record('COBJ', B.OWN | g_grec, [B.sub('EDID', B.z('HW_BuildGuide')), B.sub('CNAM', struct.pack('<I', B.OWN | g_book)),
                                                         B.sub('BNAM', struct.pack('<I', B.OWN | B.KYWD_BUILDER)), B.sub('NAM1', struct.pack('<H', 1))]))
    # 0.43.0 Horsefeed (Renzo): a MISC item, one eaten per Route Planning Table trip (src/Bundles.cpp), cooked at any cooking pot
    # (Skyrim.esm CraftingCookpot) from vanilla vegetables and fruit (and wheat)
    hf = get('MISC:HW_Horsefeed')
    out['MISC'].append(B.record('MISC', B.OWN | hf, [B.sub('EDID', B.z('HW_Horsefeed')), B.sub('OBND', struct.pack('<6h', -13, -15, -26, 14, 8, 27)),
        B.sub('FULL', B.z('Horsefeed')), B.sub('MODL', B.z('Plants\\Wheat01.nif')), B.sub('DATA', struct.pack('<If', 3, 0.5))]))
    for key, comps, made in HORSEFEED_RECIPES:
        rec = get(f'COBJ:HW_Horsefeed_{key}')
        r = [B.sub('EDID', B.z(f'HW_RecipeHorsefeed_{key}')), B.sub('COCT', struct.pack('<I', len(comps)))]
        r += [B.sub('CNTO', struct.pack('<Ii', c, n)) for c, n in comps]
        r += [B.sub('CNAM', struct.pack('<I', B.OWN | hf)), B.sub('BNAM', struct.pack('<I', KW_COOKPOT)), B.sub('NAM1', struct.pack('<H', made))]
        out['COBJ'].append(B.record('COBJ', B.OWN | rec, r))
    # 0.44.0 Hearthward's own round foundation meshes (tools/art/foundation.py): one STAT per size and floor; the pelt
    # floor is the wood one with hides laid on it
    out['STAT'] = []
    found_mesh = []
    for m, fl in enumerate(FOUND_MESH_FLOORS):
        row = []
        for z, sz in enumerate(['Small', 'Medium', 'Large']):
            edid = f'HW_Foundation{sz}{fl}'
            fid = get(f'STAT:{edid}')
            r, d = FOUND_RADII[z] + 4, FOUND_DEPTH[z]
            yend = FOUND_RADII[z] + 4 + 20 + 320
            out['STAT'].append(B.stat(fid, edid, f'Renzo\\Hearthward\\Foundation\\HWFoundation{sz}{fl}.nif', [-r, -r, -d, r, max(r, yend), 12]))
            row.append(fid)
        found_mesh.append(row)
    # 0.53.0: the Trophy Board's hanging hides (HW_PeltHang*, 0.44.0) are gone with the pelt offerings
    # 0.48.1 (GGMA-198 #1): the camp well's stone skirt (tools/art/wellskirt.py), the well's extra (src/CatalogDefs.inl)
    fid = get('STAT:HW_WellSkirt')
    out['STAT'].append(B.stat(fid, 'HW_WellSkirt', 'Renzo\\Hearthward\\WellSkirt.nif', [-180, -180, -140, 180, 180, -20]))
    # Custom Nordic Campfire Hearth (tools/art/camp_models.py): 1:1 scale carved stone ring, iron band, ember bed
    cf_hearth = get('STAT:HW_CampfireHearth')
    out['STAT'].append(B.stat(cf_hearth, 'HW_CampfireHearth', 'Renzo\\Hearthward\\CampfireHearth.nif', [-74, -74, 0, 74, 74, 22]))
    rw_totem = get('STAT:HW_RunicWardTotem')
    out['STAT'].append(B.stat(rw_totem, 'HW_RunicWardTotem', 'Renzo\\Hearthward\\RunicWardTotem.nif', [-35, -35, 0, 35, 35, 242]))
    wf_totem = get('STAT:HW_WayfarerTotem')
    out['STAT'].append(B.stat(wf_totem, 'HW_WayfarerTotem', 'Renzo\\Hearthward\\WayfarerTotem.nif', [-46, -30, 0, 50, 46, 249]))
    dog_bed = get('STAT:HW_CampDogBed')
    out['STAT'].append(B.stat(dog_bed, 'HW_CampDogBed', 'Clutter\\Common\\Rug01.nif', [-48, -32, 0, 48, 32, 8]))
    # 0.48.0 (GGMA-197 #7): HW_CatsEyeFallback (GLOB): the Cat's Eye Night Eye (0xF15, a MagicNightEye effect) applies only while it is 1.
    # The DLL sets it to 1 only when Predator Vision is not loaded: a second MagicNightEye effect dispels Predator Vision's own
    # dispel-check effect, which switches its vision off.
    g_cefb = get('GLOB:HW_CatsEyeFallback')
    out['GLOB'].append(B.glob(g_cefb, 'HW_CatsEyeFallback'))
    # 0.48.0 (GGMA-197 #1): HW_Soil (CONT): a planter's soil, opened as a container (as CACO's soil plots): it shows the seeds and
    # ingredients you carry that can be planted; each one you take is planted (src/Garden.inl SoilPicker)
    soil = get('CONT:HW_Soil')
    mb_cont = get('CONT:HW_CampMissiveBoard')
    out['CONT'] = [B.record('CONT', B.OWN | soil, [B.sub('EDID', B.z('HW_Soil')), B.sub('OBND', struct.pack('<6h', -20, -20, 0, 20, 20, 30)),
                                                     B.sub('FULL', B.z('Soil')), B.sub('MODL', B.z('Clutter\\Containers\\MiscSackLarge.nif')),
                                                     B.sub('DATA', struct.pack('<Bf', 0, 0.0))]),
                   B.record('CONT', B.OWN | mb_cont, [B.sub('EDID', B.z('HW_CampMissiveBoard')), B.sub('OBND', struct.pack('<6h', -34, -19, 0, 34, 19, 136)),
                                                     B.sub('FULL', B.z('Missive Board')), B.sub('MODL', B.z('Renzo\\Hearthward\\MissiveBoard.nif')),
                                                     B.sub('DATA', struct.pack('<Bf', 0, 0.0))])]
    # 0.53.4 the camp wayshrine (Wayshrines of the Holds support, src/Wayshrine.inl): its activator on the vanilla RuinsAltar mesh (vanilla
    # box collision). Its blessing is the Wayshrines mod's own Blessing of the Traveler, looked up at run time (no spell of Hearthward's).
    # 0.53.9: on the vanilla NocturnalBasin mesh (Clutter\Statues\NocturnalBasin.nif, Skyrim.esm STAT 0xFFF4F), the square pedestal with a
    # round bowl that Wayshrines of the Holds puts under each of its hold wayshrines' blue flame. The mesh sits off its origin (x -24.8..34.3,
    # y 64.3..117.7, z 0..58.3); the DLL moves its 3D and collision so that the pedestal's centre is on the reference (Arrange.cpp
    # CentreWayshrine), so the bounds are the centred ones.
    out['ACTI'] = [B.acti(get('ACTI:HW_CampWayshrine'), 'HW_CampWayshrine', 'Camp Wayshrine', 'Clutter\\Statues\\NocturnalBasin.nif', (-30, -27, 0, 30, 27, 58), 'Use')]
    # 0.53.4 HW_CampMissiveBoards (FLST): the standing camp Missive Boards, refilled by the DLL at every load and change (src/Missives.cpp; empty
    # in the plugin). Any mod can test a board against it (Game.GetFormFromFile(0xE1D, "Hearthward.esp")); see src/Missives.h
    out['FLST'] = [B.record('FLST', B.OWN | get('FLST:HW_CampMissiveBoards'), [B.sub('EDID', B.z('HW_CampMissiveBoards'))])]
    idf.write_text(json.dumps(ids, indent=1, sort_keys=True) + '\n')
    lines = ['// Generated by esp/build_menu_records.py (0.33.0): the building menu\'s kit tokens (Hearthward.esp MISC), by catalog piece.',
             '// Do not edit; change src/CatalogDefs.inl and rebuild the esp.', '#pragma once',
             f'constexpr std::uint32_t kKitRankGlob = 0x{g_rank:03X}, kKitFreeGlob = 0x{g_free:03X}, kKitKeyword = 0x{kw_kit:03X};',
             f'constexpr std::array<std::uint32_t, {len(defs)}> kKitTokens{{ {{']
    lines += [f'    0x{tok:03X},  // {i}: {name} ({folder}, rank {rank}, value {value}, weight {weight})' for tok, i, name, folder, rank, value, weight in defs]
    lines += ['} };', '']
    lines += ['struct GateDef { std::uint32_t glob; const char* plugin; std::uint32_t quest; std::uint16_t stage; const char* edid; const char* did; };',
              f'constexpr std::array<GateDef, {len(GATES)}> kGates{{ {{']
    lines += [f'    GateDef{{ 0x{g_gate[k]:03X}, "{pl}", 0x{q:06X}, {st}, "{ed}", "{did}" }},' for k, (pl, q, st, ed, did) in GATES.items()]
    lines += ['} };', f'constexpr std::array<std::int8_t, {len(defs)}> kKitGateOf{{ {{ ' + ', '.join(str(list(GATES).index(GATE_OF[pieces[i]["label"]]) if pieces[i]["label"] in GATE_OF else -1) for _, i, *_ in defs) + ' } };', '']
    lines += [f'constexpr std::array<std::uint8_t, {len(defs)}> kKitListedLocked{{ {{ ' + ', '.join('1' if pieces[i]['edid'] in LOCK_LISTED else '0' for _, i, *_ in defs) + ' } };  // 0.46.0 listed while locked', '']
    lines += [f'constexpr std::array<std::uint32_t, {len(takes)}> kTakeTokens{{ {{'] + [f'    0x{tok:03X},  // Take down: {g}' for tok, g, _ in takes] + ['} };',
              f'constexpr std::array<const char*, {len(takes)}> kTakeGroups{{ {{ ' + ', '.join(f'"{g}"' for _, g, _ in takes) + ' } };',
              f'constexpr std::array<std::uint32_t, {len(takes)}> kTakeVisGlobs{{ {{ ' + ', '.join(f'0x{v:03X}' for _, _, v in takes) + ' } };', '']
    # 0.37.0 foundations, ward colours, the special take-downs and their globals
    lines += [f'constexpr std::uint32_t kFoundTierGlob = 0x{g_found:03X}, kTakeAnyGlob = 0x{g_takeany:03X}, kWardBuiltGlob = 0x{g_ward:03X}, kWardColourGlob = 0x{g_wardcol:03X};',
              f'constexpr std::uint32_t kTakeEverythingToken = 0x{specials[0]:03X}, kTakeFoundationToken = 0x{specials[1]:03X};',
              f'constexpr std::array<std::uint32_t, {len(colours)}> kWardColourTokens{{ {{ ' + ', '.join(f'0x{c:03X}' for c in colours) + ' } };',
              'struct FoundDef { std::uint32_t token; std::uint8_t tier; const char* label; std::array<Catalog::Cost, 3> cost; };',
              f'constexpr std::array<FoundDef, {len(founds)}> kFoundDefs{{ {{']
    lines += [f'    FoundDef{{ 0x{tok:03X}, {tier}, "{label}", {{ ' + ', '.join(f'Catalog::Cost{{ 0x{m:06X}, {n} }}' for m, n in cost) + ' } },' for tok, tier, label, cost in founds]
    lines += ['} };', '']
    lines += ['// 0.44.0 the foundation meshes (Hearthward.esp STAT) by material (FoundationMath::Material) and size',
              'constexpr std::array<std::array<std::uint32_t, 3>, 6> kFoundMeshes{ {']
    lines += ['    { { ' + ', '.join(f'0x{f:03X}' for f in found_mesh[FOUND_MESH_OF[m]]) + ' } },  // ' + FOUND_MATERIALS[m][0] for m in range(len(FOUND_MATERIALS))]
    lines += ['} };', '']
    lines += [f'constexpr std::uint32_t kHorsefeed = 0x{hf:03X};  // 0.43.0 HW_Horsefeed (MISC): one per Route Planning Table trip', '']
    lines += [f'constexpr std::uint32_t kCatsEyeFallbackGlob = 0x{g_cefb:03X};  // 0.48.0 HW_CatsEyeFallback (GLOB): 1 only without Predator Vision',
              f'constexpr std::uint32_t kSoilCont = 0x{soil:03X};  // 0.48.0 HW_Soil (CONT): the planter\'s soil picker',
              f'constexpr std::uint32_t kCampfireHearthStat = 0x{cf_hearth:03X};  // HW_CampfireHearth (STAT): custom Nordic campfire hearth',
              f'constexpr std::uint32_t kCampMissiveBoardCont = 0x{mb_cont:03X};  // HW_CampMissiveBoard (CONT): custom compact camp missive board',
              f'constexpr std::uint32_t kRunicWardTotemStat = 0x{rw_totem:03X};  // HW_RunicWardTotem (STAT): custom magical runic stone ward totem',
              f'constexpr std::uint32_t kWayfarerTotemStat = 0x{wf_totem:03X};  // HW_WayfarerTotem (STAT): custom carved lantern waystone totem',
              f'constexpr std::uint32_t kCampDogBedStat = 0x{dog_bed:03X};  // HW_CampDogBed (STAT): non-activatable camp dog bed (soft-copies ADLDogBedRed.nif at runtime)', '']
    lines += [f'constexpr std::uint32_t kGuideBook = 0x{g_book:03X}, kGuideGlob = 0x{g_gglob:03X};  // 0.37.2 the Camper\'s Guide', '']
    # the crafting list's categories, and each piece's category and attunement GLOB
    lines += [f'constexpr std::array<const char*, {len(FOLDERS)}> kKitFolders{{ {{ ' + ', '.join(f'"{n}"' for _, n in FOLDER_NAMES) + ' } };',
              f'constexpr std::array<std::uint8_t, {len(defs)}> kKitFolderOf{{ {{ ' + ', '.join(str(FOLDERS.index(folder)) for _, _, _, folder, *_ in defs) + ' } };',
              f'constexpr std::array<std::uint16_t, {len(defs)}> kKitAttune{{ {{ ' + ', '.join(f'0x{HEART_ATTUNE.get(pieces[i]["edid"], 0):03X}' for _, i, *_ in defs) + ' } };', '']
    # 0.50.0 the shrines' and the prayer mat's unlock GLOBs (0: none), kept by src/Shrines.cpp through BuildKits.inl SyncShrineGlobs
    lines += [f'constexpr std::array<std::uint16_t, {len(defs)}> kKitUnlockGlob{{ {{ ' + ', '.join(f'0x{unlock_glob.get(i, 0):03X}' for _, i, *_ in defs) + ' } };',
              f'constexpr std::uint32_t kHasWintersunGlob = 0x{G_HAS_WINTERSUN:03X};  // HW_HasWintersun', '']
    gpl = ''.join((ROOT / 'src' / 'Building.inl').read_text().splitlines(keepends=True)[:18]) + '\n'
    (ROOT / 'src' / 'BuildKitDefs.inl').write_text(gpl + '\n'.join(lines))
    js = {'$schema': 'https://raw.githubusercontent.com/Exit-9B/CraftingCategories/main/docs/CraftingCategories.schema.json',
          'sections': {'HEARTHWARD': {'priority': 5, 'keywords': ['HW_BuildKit'], 'icon': {'source': 'skyui/icons_item_psychosteve.swf', 'label': 'default_misc'}}},
          'categories': {name: {'section': 'HEARTHWARD', 'keywords': [f'HW_BuildCat_{f}']} for f, name in FOLDER_NAMES}}
    (ROOT / 'assets' / 'SKSE' / 'Plugins' / 'CraftingCategories' / 'Hearthward.json').write_text(json.dumps(js, indent=2) + '\n')
    return out

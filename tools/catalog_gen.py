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
"""0.28.0 camp-to-base milestone 2: the piece catalog (docs/plans/camp-to-base.md section 1). Writes src/CatalogDefs.inl
from the table below and esp/catalog_ids.json (the vanilla forms it uses, which tools/assetcheck.py reads too).
With HW_FORMS=<esmindex.json> the ids file is (re)written from that index first; otherwise it is read as it is.
Vanilla Skyrim.esm forms only (HearthFires and the other DLC are never masters). Costs are materials, never gold."""
import json, os, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
IDS_PATH = R / 'esp' / 'catalog_ids.json'
OUT = R / 'src' / 'CatalogDefs.inl'

# categories: (name, camp rank that unlocks it). Rank 0 is the camp itself.
CATS = [
    ('Camp basics', 0),
    ('Lights I', 0),
    ('Furniture I', 1),
    ('Floors I', 0),  # 0.33.2: floors and platforms are the first part of a camp
    ('Decor I', 1),
    ('Crafting stations I', 2),
    ('Lights II', 2),
    ('Tents', 2),
    ('Foundations', 0),  # 0.33.2: wooden and stone ground platforms at the Camp Kit
    ('Floors II', 0),
    ('Furniture II', 4),
    ('Crafting stations II', 5),
    # 0.30.0 milestone 4: a base built piece by piece (appended: saved stash entries keep their piece indices)
    ('Palisade', 3),
    ('Halls', 4),
    ('Walls and gates', 5),
    ('Towers', 5),
    ('Keep', 5),
    # 0.34.0 the lair as add-ons (camp-to-base.md section 2.1; appended)
    ('Lair ward', 2),
    ('Lair heart', 3),
    # 0.50.0 (appended): Wintersun camp shrines and the prayer mat. Each shrine shows once you have prayed at that deity's shrine
    # in the world (src/Shrines.cpp keeps HW_Shrine_<deity>), and only with Wintersun loaded and its integration on
    ('Shrines', 1),
]
C = {n: i for i, (n, _) in enumerate(CATS)}

MATS = ['Firewood01', 'Leather01', 'LeatherStrips', 'IngotIron', 'IngotSteel', 'WolfPelt', 'RuinsLinenPile01',
        # 0.36.3 the ward bubbles: a filled soul gem a tier, with the salts and metals that hold a ward (appended)
        'SoulGemLesserFilled', 'SoulGemCommonFilled', 'SoulGemGreaterFilled', 'Ectoplasm', 'VoidSalts', 'IngotQuicksilver', 'IngotIMoonstone', 'IngotGold',
        # 0.41.0 the camp well's bucket (appended)
        'Bucket01',
        # 0.50.0 the camp shrines' offerings (Wintersun): every one a Skyrim.esm record (checked against the master)
        'ingotSilver', 'IngotOrichalcum', 'IngotEbony', 'SoulGemBlack', 'FoodWineAlto', 'FoodWineBottle02', 'FoodCheeseWheel01A', 'Nightshade',
        'BoneMeal', 'BoneHumanSkullFull', 'MammothTusk', 'BearClaws', 'HagravenFeathers', 'RuinedBook', 'MoonSugar']
FW, LE, LS, IR, ST, WP, LN, GL, GC, GG, EC, VS, QS, MS, GO, BK = MATS[:16]
SV, OR, EB, BSG, WINE, WINE2, CHEESE, NSH, BM, SKULL, TUSK, CLAW, HAG, BOOK, MSUG = MATS[16:]

# (EDID, label, category, [(material, n)...])
PIECES = [
    ('Bedroll01', 'Bedroll', 'Camp basics', [(LE, 1), (LS, 2)]),  # 0.36.1: leather strips, not linen (rare early on)
    ('CraftingCookingFireSpit', 'Cooking pot', 'Camp basics', [(FW, 1), (IR, 1)]),  # 0.37.1: the vanilla cooking spit with its two pots on a rack (the small pot was a floating texture)
    ('PlayerHouseChest', 'Storage chest', 'Camp basics', [(FW, 4), (LS, 1)]),
    ('FirewoodPileSmall01', 'Firewood pile', 'Camp basics', [(FW, 4)]),
    ('Lantern', 'Lantern', 'Lights I', [(IR, 1)]),
    ('CandleHornFloor01', 'Candle stand', 'Lights I', [(FW, 1), (LS, 1)]),
    ('CommonChair01', 'Chair', 'Furniture I', [(FW, 2)]),
    ('CommonBench01', 'Bench', 'Furniture I', [(FW, 3)]),
    ('CommonTableSquare01', 'Square table', 'Furniture I', [(FW, 3), (IR, 1)]),
    ('CommonTableRound01', 'Round table', 'Furniture I', [(FW, 3), (IR, 1)]),
    ('Rug01', 'Small rug', 'Floors I', [(LN, 2)]),
    ('Rug04', 'Rug', 'Floors I', [(LN, 2), (LS, 1)]),
    ('Rug09', 'Long runner', 'Floors I', [(LN, 3), (LS, 1)]),
    ('RugRound01', 'Round rug', 'Floors I', [(LN, 3)]),
    ('PeltFloor01', 'Fur rug', 'Floors I', [(LE, 2), (LS, 1)]),  # 0.53.0: leather, not a wolf pelt
    ('PeltFloor02', 'Fur rug, dark', 'Floors I', [(LE, 2), (LS, 1)]),
    ('PeltFloor03', 'Fur rug, large', 'Floors I', [(LE, 4), (LS, 2)]),
    ('WRIntFloorMid01', 'Plank floor', 'Floors I', [(FW, 4)]),
    ('CommonCrate01', 'Crate', 'Decor I', [(FW, 2)]),
    ('HHBigPlanter01', 'Planter', 'Decor I', [(FW, 2)]),
    ('CraftingTanningRackMarker', 'Tanning rack', 'Camp basics', [(FW, 3), (LS, 2)]),  # 0.37.2: a camp basic (was Crafting stations I, rank 2)
    ('CraftingBlacksmithSharpeningWheel', 'Grindstone', 'Crafting stations I', [(FW, 2), (IR, 2)]),
    ('CraftingBlacksmithArmorWorkbench', 'Workbench', 'Crafting stations I', [(FW, 3), (IR, 2)]),
    ('CraftingAlchemyWorkbench', 'Alchemy lab', 'Crafting stations I', [(FW, 2), (IR, 2), (ST, 1)]),
    ('CraftingEnchantingWorkbench', 'Arcane enchanter', 'Crafting stations I', [(FW, 2), (ST, 2)]),
    ('ImpBrazier01', 'Brazier', 'Lights II', [(IR, 2)]),
    ('WRBrazier01', 'Standing brazier', 'Lights II', [(IR, 3)]),
    ('NorTentSmall', 'Nordic tent', 'Tents', [(FW, 4), (LE, 4)]),
    ('ImperialTentSmall', 'Imperial tent', 'Tents', [(FW, 4), (LE, 4)]),
    ('StockadeScaffoldTop4Sided01', 'Wooden platform', 'Foundations', [(FW, 8), (IR, 2)]),
    ('StockadeScaffoldTop2Sided02', 'Wooden platform, open', 'Foundations', [(FW, 6), (IR, 2)]),
    ('NorTmpExtPlatFloorRaised01CutStone', 'Stone platform', 'Foundations', [(FW, 4), (ST, 4)]),
    ('WRIntFloorMid02', 'Plank floor, worn', 'Floors II', [(FW, 4)]),
    ('CommonBed01', 'Bed', 'Furniture II', [(FW, 4), (LE, 2), (LN, 1)]),
    ('NobleShelf01', 'Noble shelf', 'Furniture II', [(FW, 6), (ST, 2), (LE, 1)]),  # 0.37.2: was "Tall shelf" (FW 4, IR 1); now the Noble tier
    ('UpperTableSquare01', 'Fine table', 'Furniture II', [(FW, 4), (ST, 1)]),
    ('NobleChestDrawers01', 'Chest of drawers', 'Furniture II', [(FW, 4), (IR, 1)]),
    ('CraftingBlacksmithAnvil', 'Anvil', 'Crafting stations II', [(IR, 4), (ST, 2)]),
    ('CraftingSmelterMarker1', 'Smelter', 'Crafting stations II', [(FW, 4), (IR, 6)]),
    ('NorThroneSTATIC', "Jarl's chair", 'Crafting stations II', [(FW, 6), (ST, 2)]),
    # 0.30.0: structures (appended)
    ('WRFenceStr01', 'Plank fence', 'Palisade', [(FW, 3)]),
    ('WRFenceStrGate01', 'Plank fence gate', 'Palisade', [(FW, 4), (IR, 1)]),
    ('FenceWoven01', 'Woven fence', 'Palisade', [(FW, 2)]),
    ('HagravenFence02', 'Stake fence', 'Palisade', [(FW, 2), (LS, 1)]),
    ('StockadePike01', 'Stake', 'Palisade', [(FW, 1)]),
    ('ImperialTentLarge', 'Large Imperial tent (hall)', 'Halls', [(FW, 8), (LE, 8), (LS, 2)]),
    ('NorTentLarge', 'Large Nordic tent (hall)', 'Halls', [(FW, 8), (LE, 8), (LS, 2)]),
    ('NobleTableLongBench01', 'Long hall table', 'Halls', [(FW, 6), (IR, 1)]),
    ('ImpExtWall01', 'Imperial wall', 'Walls and gates', [(IR, 4), (ST, 2), (FW, 6)]),
    ('ImpExtWallGate01', 'Imperial wall gate', 'Walls and gates', [(IR, 4), (ST, 3), (FW, 6)]),
    ('StockadeWallStraight01', 'Stockade wall', 'Walls and gates', [(FW, 10), (IR, 2)]),
    ('StockadeWallCornerOut01', 'Stockade corner', 'Walls and gates', [(FW, 8), (IR, 1)]),
    ('WRWallStr01Stockades03', 'Timber wall', 'Walls and gates', [(FW, 12), (IR, 2)]),
    ('StockadeTower01', 'Stockade tower', 'Towers', [(FW, 20), (IR, 4), (LS, 4)]),
    ('ImpExtTowerShort01', 'Imperial gate tower', 'Towers', [(ST, 6), (IR, 6), (FW, 10)]),
    ('ImpExtTower01', 'Imperial keep tower', 'Keep', [(ST, 12), (IR, 10), (FW, 20)]),
    ('CivilWarBanner01', 'Imperial banner', 'Keep', [(LN, 2), (LS, 1), (FW, 1)]),
    ('CivilWarBanner02', 'Stormcloak banner', 'Keep', [(LN, 2), (LS, 1), (FW, 1)]),
    ('FarmBannerPost01', 'Banner post', 'Keep', [(LN, 2), (FW, 2)]),
]
# 0.30.0 structure roles: what a piece counts as when a base grows (Sites' BaseBuild.inl). 0 none.
ROLES = dict(wall=1, gate=2, tower=3, keep=4, building=5, hall=6)
ROLE = {
    'NorTentSmall': 'building', 'ImperialTentSmall': 'building', 'ImperialTentLarge': 'hall', 'NorTentLarge': 'hall',
    'WRFenceStr01': 'wall', 'FenceWoven01': 'wall', 'HagravenFence02': 'wall', 'ImpExtWall01': 'wall', 'StockadeWallStraight01': 'wall',
    'StockadeWallCornerOut01': 'wall', 'WRWallStr01Stockades03': 'wall', 'WRFenceStrGate01': 'gate', 'ImpExtWallGate01': 'gate',
    'StockadeTower01': 'tower', 'ImpExtTowerShort01': 'tower', 'ImpExtTower01': 'keep',
}
# 0.29.0: lights for the light pieces. Each extra is a vanilla form placed with the piece (it moves, is stored and
# packed with it); dz is above the top of the piece's bounds. LIGH casts the light, MSTT is the visible flame.
CANDLE, FIRELIGHT, FLAME = 'DefaultCandleLight01_NoMove', 'WRFireLightNS', 'FXfireWithEmbers01_Cheap'
EXTRAS = {
    'Lantern': [(CANDLE, -8)],
    'CandleHornFloor01': [(CANDLE, -12)],
    'ImpBrazier01': [(FLAME, -6), (FIRELIGHT, 40)],
    'WRBrazier01': [(FLAME, -6), (FIRELIGHT, 40)],
}
PLACEABLE = {'STAT', 'FURN', 'CONT', 'MSTT', 'ACTI', 'LIGH', 'MISC'}

# 0.32.2: the basic camp is only the fire and the Camp Kit; everything else is crafted. These pieces come after every
# piece above (saved stash entries keep their indices). Hearthward.esp forms carry kHW (0x80000000) on their id;
# a Skyrim.esm form not in catalog_ids.json gives its id here. (id, plugin, EDID, label, category, cost, type, model)
HW_FLAG = 0x80000000
EXTRA_PIECES = [
    (0x000874, 'Hearthward.esp', 'HW_BuilderCamp', 'Builder workbench', 'Camp basics', [(FW, 4), (IR, 1)], 'FURN', 'the camp builder workbench'),
    (0x000E64, 'Hearthward.esp', 'HW_TrophyBoard', 'Trophy board', 'Camp basics', [(FW, 2), (LS, 1)], 'ACTI', "retired (0.53.0): the Hunter's Totem holds the Ledger"),
    (0x054623, 'Skyrim.esm', 'StockadeLeanTo01', 'Hide lean-to', 'Camp basics', [(FW, 3), (LE, 2)], 'STAT', 'Clutter\\Stockade\\StockadeLeanTo01.nif'),
    # 0.33.1: old camp-style stations as add-on pieces at the one camp (effects apply where they stand)
    (0x000E14, 'Hearthward.esp', 'HW_DryingRack', 'Drying rack', 'Crafting stations I', [(FW, 4), (IR, 1)], 'ACTI', 'Clutter\\DeadAnimals\\FishRack01.nif'),
    (0x000E67, 'Hearthward.esp', 'HW_FletchingBench', 'Fletching bench', 'Crafting stations I', [(FW, 4), (LE, 2)], 'ACTI', 'Clutter\\Common\\CommonTableSquare01.nif'),
    (0x000E1B, 'Hearthward.esp', 'HW_WarRack', 'Weapon rack', 'Crafting stations I', [(FW, 4), (IR, 2)], 'CONT', 'Clutter\\WeaponRack\\WRSingle01.nif'),
    (0x0DB894, 'Skyrim.esm', 'CombatDummy01', 'Training dummy', 'Crafting stations I', [(FW, 6), (LE, 2)], 'ACTI', 'Clutter\\PracticeDummy\\PracticeDummy01.nif'),
    (0x000E15, 'Hearthward.esp', 'HW_BloodChalice', 'Blood chalice', 'Crafting stations I', [(FW, 2), (IR, 1)], 'ACTI', 'DLC01\\Clutter\\DLC01ChaliceBlood.nif',
     [(0x0289DA, 0)]),  # 0.53.3 (Renzo: "blood chalice should go on a stand"): Skyrim.esm RuinsAltar at 0.6 under it (src/Arrange.cpp ChaliceStand)
    (0x000E1C, 'Hearthward.esp', 'HW_HitchPost', 'Hitching post', 'Camp basics', [(FW, 3), (LS, 1)], 'ACTI', 'Dungeons\\Nordic\\Clutter\\NorHitchPost01.nif'),
    (0x08E5E1, 'Skyrim.esm', 'FalmerTotem01', "Cat's Eye totem", 'Decor I', [(LE, 3)], 'STAT', 'Clutter\\FalmerTotems\\falmertotem.nif'),  # 0.37.1: a carved totem standing on the ground, not a floating sabre-cat head
    (0x000E66, 'Hearthward.esp', 'HW_HunterChest', "Hunter's chest", 'Furniture I', [(FW, 4), (IR, 2)], 'CONT', 'Clutter\\Containers\\Chest01\\Chest01.nif'),
    (0x000E69, 'Hearthward.esp', 'HW_HunterBowRack', 'Bow rack', 'Crafting stations I', [(FW, 4), (IR, 1)], 'CONT', 'Clutter\\WeaponRack\\WRSingle01.nif'),
    (0x000E18, 'Hearthward.esp', 'HW_CaravanTrunk', 'Caravan trunk', 'Furniture I', [(FW, 4), (LE, 2)], 'CONT', 'Furniture\\Noble\\NobleChest01.nif'),
    (0x0289DA, 'Skyrim.esm', 'RuinsAltar', 'Arcane altar', 'Crafting stations I', [(ST, 4)], 'STAT', 'Clutter\\Ruins\\Ruins_Altar01.nif'),
    # 0.34.0 the lair as add-ons: the Ward totem (rank II) and one Lair Heart per school (rank III, attunement)
    (0x0BD06E, 'Skyrim.esm', 'SOVStoneTotem01', 'Ward totem', 'Lair ward', [(IR, 4), (ST, 4), (LS, 2)], 'STAT', 'Architecture\\Sovengarde\\SOVStoneTotem01.nif'),
    (0x0E3FF4, 'Skyrim.esm', 'RiftenTempleofMaraBowl01', 'Heart of Mercy', 'Lair heart', [(ST, 3), (IR, 2), (LN, 2)], 'STAT', 'Architecture\\Riften\\Clutter\\RiftenTempleofMaraBowl01.nif'),
    (0x0BB9A2, 'Skyrim.esm', 'GiantObeliskBlue04', 'Heart of Stone', 'Lair heart', [(IR, 6), (ST, 3)], 'STAT', 'Clutter\\Giant\\GiantObeliskBlue04.nif'),
    (0x0481B0, 'Skyrim.esm', 'SoulGemHolderWithStand', 'Heart of Sigils', 'Lair heart', [(ST, 4), (IR, 3)], 'STAT', 'Clutter\\SoulGem\\SoulGemHolderStand01.nif'),
    (0x0E72C8, 'Skyrim.esm', 'DweFloorLanternOn', 'Tonal Heart', 'Lair heart', [(IR, 4), (ST, 4)], 'STAT', 'Dungeons\\Dwemer\\DweFloorLanternOn.nif'),
    (0x0BD064, 'Skyrim.esm', 'SOVBrazier01', 'Heart of Flame', 'Lair heart', [(IR, 6), (FW, 4)], 'STAT', 'Architecture\\Sovengarde\\SOVBrazier01.nif'),
    (0x0E72F6, 'Skyrim.esm', 'NocturnalAltar01', 'Heart of Veils', 'Lair heart', [(ST, 4), (LN, 3)], 'STAT', 'Clutter\\Nocturnal\\NocturnalAltar01.nif'),
    # 0.36.3 ward bubbles: the force-field dome (Hearthward.esp HW_DomeRestoration, scaled by the DLL) around the camp; hostiles
    # are held at its edge. A soul gem a tier: the stronger the gem, the wider the bubble (Slots.inl kWardTiers)
    (0x000850, 'Hearthward.esp', 'HW_WardBubbleLesser', 'Lesser ward bubble', 'Lair ward', [(GL, 1), (EC, 2), (QS, 1)], 'STAT', 'Renzo\\Hearthward\\HearthwardDome.nif'),
    (0x000850, 'Hearthward.esp', 'HW_WardBubble', 'Ward bubble', 'Lair ward', [(GC, 1), (VS, 2), (MS, 2)], 'STAT', 'Renzo\\Hearthward\\HearthwardDome.nif'),
    (0x000850, 'Hearthward.esp', 'HW_WardBubbleGreater', 'Greater ward bubble', 'Lair ward', [(GG, 1), (VS, 4), (GO, 2)], 'STAT', 'Renzo\\Hearthward\\HearthwardDome.nif'),
    # 0.37.2 furniture tiers (Rough / Common / Fine / Noble). Existing pieces fill their tier: Bedroll (Rough bed), Bed (Common),
    # Chair, Bench, Square and Round table (Common), Fine table, Noble shelf (was Tall shelf). These are appended; every form is a
    # vanilla Skyrim.esm record (checked against the master: FURN with the real sleep or sit markers, STAT tables and shelves).
    (0x074EC6, 'Skyrim.esm', 'WoodenBarStool', 'Stool', 'Furniture I', [(FW, 1)], 'FURN', 'Furniture\\WoodenBarStool.nif'),
    (0x0A4AD6, 'Skyrim.esm', 'FarmBench01F', 'Rough bench', 'Furniture I', [(FW, 2)], 'FURN', 'Furniture\\Farm\\FarmBench01.nif'),
    (0x0E25DB, 'Skyrim.esm', 'CommonTableLow01', 'Rough table', 'Furniture I', [(FW, 2)], 'STAT', 'Clutter\\Common\\CommonTableLow01.nif'),
    (0x0DF47B, 'Skyrim.esm', 'CommonShelf04Open', 'Rough shelf', 'Furniture I', [(FW, 2)], 'STAT', 'Clutter\\Common\\CommonShelf04Open.nif'),
    (0x02E6CD, 'Skyrim.esm', 'CommonShelf01', 'Common shelf', 'Furniture I', [(FW, 3), (IR, 1)], 'STAT', 'Clutter\\Common\\CommonShelf01.nif'),
    (0x021377, 'Skyrim.esm', 'UpperBedSingle01', 'Fine bed', 'Furniture II', [(FW, 6), (LE, 4), (LN, 3)], 'FURN', 'Clutter\\Upperclass\\UpperBedSingle01.nif'),
    (0x021375, 'Skyrim.esm', 'UpperChair01', 'Fine chair', 'Furniture II', [(FW, 3), (LE, 1)], 'FURN', 'Clutter\\Upperclass\\UpperChair01.nif'),
    (0x021374, 'Skyrim.esm', 'UpperBench01', 'Fine bench', 'Furniture II', [(FW, 5), (LE, 1)], 'FURN', 'Clutter\\Upperclass\\UpperBench01.nif'),
    (0x02136E, 'Skyrim.esm', 'UpperShelf01', 'Fine shelf', 'Furniture II', [(FW, 5), (IR, 1), (ST, 1)], 'STAT', 'Clutter\\Upperclass\\UpperShelf01.nif'),
    (0x06B36B, 'Skyrim.esm', 'NobleBedSingle01', 'Noble bed', 'Furniture II', [(FW, 8), (ST, 3), (LN, 6)], 'FURN', 'Furniture\\Noble\\NobleBedSingle01.nif'),
    (0x06B691, 'Skyrim.esm', 'NobleChair01', 'Noble chair', 'Furniture II', [(FW, 4), (ST, 1), (LE, 2)], 'FURN', 'Furniture\\Noble\\NobleChair01.nif'),
    (0x06B57B, 'Skyrim.esm', 'NobleBench01', 'Noble bench', 'Furniture II', [(FW, 6), (ST, 2), (LE, 2)], 'FURN', 'Furniture\\Noble\\NobleBench01.nif'),
    (0x0D4A2C, 'Skyrim.esm', 'NobleTableSquare01', 'Noble table', 'Furniture II', [(FW, 6), (ST, 3), (LN, 2)], 'STAT', 'Furniture\\Noble\\NobleTableSquare01.nif'),
    # 0.37.3: the vanilla wood chopping block (its own woodcutting and axe check; the DLL sends what you chop to camp storage),
    # and a stone fire pit laid round the basic camp's campfire (rank I; the campfire itself is untouched)
    (0x07022E, 'Skyrim.esm', 'WoodChoppingBlock', 'Wood chopping block', 'Camp basics', [(FW, 1), (IR, 1)], 'FURN', 'Furniture\\Clutter\\WoodChoppingBlock.nif'),
    (0x0C3D36, 'Skyrim.esm', 'Whfirepit01', 'Stone fire pit', 'Decor I', [(FW, 4), (IR, 2)], 'STAT', 'Architecture\\Windhelm\\Whfirepit01.nif'),
    # 0.38.0: the Alchemy totem (a hagraven's pole: potions and poisons brewed at this camp's alchemy lab while it stands are worth
    # twice as much), and two garden planters (plant an ingredient or crop; a yield every 12 game hours, kept per spot in the co-save)
    (0x0ACAFF, 'Skyrim.esm', 'HagravenDeadSkeeverPole01', 'Alchemy totem', 'Crafting stations I', [(FW, 2), (LS, 2), (EC, 1)], 'STAT', 'Clutter\\Hagraven\\HagravenDeadSkeeverPole01.nif'),
    (0x000E6B, 'Hearthward.esp', 'HW_GardenPlanter', 'Garden planter', 'Decor I', [(FW, 4), (LS, 1)], 'ACTI', 'Architecture\\Solitude\\Clutter\\SBigPlanter02.nif'),
    (0x000E6C, 'Hearthward.esp', 'HW_GardenPlanterLarge', 'Large garden planter', 'Crafting stations I', [(FW, 8), (IR, 2), (LS, 2)], 'ACTI', '_BYOH\\Architecture\\BYOHHouse\\BYOHBYOHGreenhsPlanter01.nif'),
    # 0.40.0: the Route Planning Table (the war-room table with its campaign map, vanilla meshes by path: CivilWarTable01.nif and
    # CWMapMarkers01.nif). Activate it ("Plan route") with your horse nearby: the world map opens and fast travel works from it,
    # Survival Mode too; it costs one Horsefeed (0.43.0) and passes the travel time (src/RouteTable.inl). The map is an extra laid on the
    # table top (a Hearthward.esp ACTI with the same prompt; it moves, packs and is taken down with the table).
    (0x000E6E, 'Hearthward.esp', 'HW_RouteTable', 'Route planning table', 'Crafting stations I', [(FW, 6), (LS, 2), (IR, 1)], 'ACTI', 'Clutter\\CivilWar\\CivilWarTable01.nif',
     [(0x000E6F | 0x80000000, -1)]),
    # 0.41.0: the camp well (the vanilla farm well, FarmWell01.nif, by path). With Tears of Kyne it is one of that mod's refill points
    # (src/CampWell.cpp: its IvyRefillActivator keyword is put on the well's base in memory, so Tears of Kyne's own activate sink
    # refills your waterskins and bottles); without it a CACO Jug of Water, or with neither mod only a drink.
    (0x000E78, 'Hearthward.esp', 'HW_CampWell', 'Camp well', 'Camp basics', [(FW, 6), (IR, 2), (BK, 1)], 'ACTI', 'Architecture\\Farmhouse\\FarmWell01.nif',
     [(0x000869 | 0x80000000, -222)]),  # 0.48.1: its stone skirt (HW_WellSkirt, tools/art/wellskirt.py), origin on the well's: -(its bound's top 222)
    # 0.46.0: the Supplies Chest (Hearthward.esp CONT, the vanilla large Nordic chest mesh by path). A storage chest like the others
    # (packing up keeps its contents in the camp's holding container; stations borrow from it), and activating it offers Open,
    # "Store all supplies" (every crafting input you carry, favourites kept) and, without Campfire, lighting a cold camp fire.
    (0x00080A, 'Hearthward.esp', 'HW_SuppliesChest', 'Supplies chest', 'Camp basics', [(FW, 6), (IR, 2), (LS, 2)], 'CONT', 'Clutter\\Ruins\\Ruins_LargeChest.nif'),    # 0.47.0 (GGMA-196 #12): more vanilla lights (Skyrim.esm statics, by id; each carries vanilla light extras like the lantern and
    # the braziers). They share the four corner spots of the "lights" group, so a camp still has at most four lights.
    (0x1097E7, 'Skyrim.esm', 'RTLampPost01', 'Lamp post', 'Lights I', [(IR, 2), (FW, 2)], 'STAT', 'Architecture\\Riften\\RTLampPost01.nif',
     [(0x05C677, -20)]),
    (0x0194B9, 'Skyrim.esm', 'RuinsSconceAndBase', 'Standing sconce', 'Lights II', [(IR, 2), (ST, 2)], 'STAT', 'Clutter\\Ruins\\RuinSconce01WithBase.nif',
     [(0x0CD824, -6), (0x0BBAE5, 40)]),
    (0x05F222, 'Skyrim.esm', 'ImpCandelabraCandle01', 'Candelabra', 'Lights I', [(IR, 2)], 'STAT', 'Clutter\\Imperial\\ImpCandelabraCandle01.nif',
     [(0x05C677, -8)]),
    (0x0CE026, 'Skyrim.esm', 'ImpCandelabraCandle02', 'Tall candelabra', 'Lights II', [(IR, 3)], 'STAT', 'Clutter\\Imperial\\ImpCandelabraCandle02.nif',
     [(0x05C677, -8)]),
    (0x08278C, 'Skyrim.esm', 'WRBrazierBowl01', 'Fire bowl', 'Lights I', [(IR, 2), (FW, 1)], 'STAT', 'Architecture\\WhiteRun\\WRClutter\\WRBrazierBowl01.nif',
     [(0x0CD824, -6), (0x0BBAE5, 40)]),
    (0x093A89, 'Skyrim.esm', 'WHfirebrazier01', 'Windhelm brazier', 'Lights II', [(IR, 4), (FW, 1)], 'STAT', 'Architecture\\Windhelm\\WHfirebrazier01.nif',
     [(0x0CD824, -10), (0x0BBAE5, 40)]),
]
# 0.50.0 (Renzo: "upon praying to a shrine unlocks it for crafting at camp, also unlock a prayer mat for wintersun that boosts favor gain
# when praying on it by 10x"). A camp shrine is the deity's real shrine activator (the Nine Divines' from Skyrim.esm, the rest Wintersun's
# own, looked up by name at run time: no master), so worship, blessings and favor go through Wintersun exactly as at a shrine in the world.
# Same deities, ids, scale and height as the lair's centre shrine (src/Layouts.h kDeities). A pedestal shrine stands on the vanilla
# ShrineBaseStatic (an extra at the shrine's own ground point, src/Arrange.cpp ShrineGround). Appended: catalog indices are saved.
WS_PLUGIN = 'Wintersun - Faiths of Skyrim.esp'
WS_FLAG = 0x40000000
SHRINE_PEDESTAL = 0x0D8277  # Skyrim.esm ShrineBaseStatic (Clutter\Shrines\ShrineBase.nif, 0..55)
DIVINE = [(SV, 1), (LN, 2), (IR, 2)]  # the Nine: a silver offering, an altar cloth, an iron frame
# (deity, plugin, local id, EDID, cost, model) in kDeities order
SHRINES = [
    ('Akatosh', 'Skyrim.esm', 0x0D9883, 'ShrineofAkatosh', DIVINE, 'Clutter\\Shrines\\ShrineAkatosh.nif'),
    ('Arkay', 'Skyrim.esm', 0x071854, 'ShrineofArkay', DIVINE, 'Clutter\\Shrines\\ShrineArkay.nif'),
    ('Dibella', 'Skyrim.esm', 0x0D9881, 'ShrineofDibella', DIVINE, 'Clutter\\Shrines\\ShrineDibella.nif'),
    ('Julianos', 'Skyrim.esm', 0x0D9885, 'ShrineofJulianos', DIVINE, 'Clutter\\Shrines\\ShrineJulianos.nif'),
    ('Kynareth', 'Skyrim.esm', 0x0D987F, 'ShrineOfKynareth', DIVINE, 'Clutter\\Shrines\\ShrineKynareth.nif'),
    ('Mara', 'Skyrim.esm', 0x0D9887, 'ShrineofMara', DIVINE, 'Clutter\\Shrines\\ShrineMara.nif'),
    ('Stendarr', 'Skyrim.esm', 0x0D987D, 'ShrineofStendarr', DIVINE, 'Clutter\\Shrines\\ShrineStendarr.nif'),
    ('Talos', 'Skyrim.esm', 0x100780, 'ShrineofTalos', DIVINE, 'Clutter\\Shrines\\ShrineTalos.nif'),
    ('Zenithar', 'Skyrim.esm', 0x0D987B, 'ShrineOfZenithar', DIVINE, 'Clutter\\Shrines\\ShrineZenithar.nif'),
    ('Azura', WS_PLUGIN, 0x2D00B0, 'WSN_Altar_Daedra_Azura_Activator_Idol', [(MS, 1), (GC, 1), (IR, 2)], 'Wintersun\\Nickorasu\\AzuraStatue01.nif'),
    ('Molag Bal', WS_PLUGIN, 0x0C6099, 'WSN_Altar_Daedra_MolagBal_Activator', [(IR, 4), (BSG, 1)], 'Clutter\\Statues\\AltarOfMolagBal\\AltarOfMolagBal01.nif'),
    ('Malacath', WS_PLUGIN, 0x0C60C4, 'WSN_Altar_Daedra_Malacath_Activator', [(OR, 2), (IR, 2)], 'Landscape\\Rocks\\Cairns\\RockCairnEvil04.nif'),
    ('Sanguine', WS_PLUGIN, 0x0C60C5, 'WSN_Altar_Daedra_Sanguine_Activator', [(WINE, 2), (IR, 1)], 'Clutter\\Hagraven\\HagravenBloodbowl01.nif'),
    ('Peryite', WS_PLUGIN, 0x0FDD3E, 'WSN_Altar_Daedra_Peryite_Activator', [(TUSK, 1), (BM, 2)], 'Clutter\\Bones\\MammothSkull3.nif'),
    ('Hircine', WS_PLUGIN, 0x107FC5, 'WSN_Altar_Daedra_Hircine_Activator', [(LE, 3), (CLAW, 1)], 'Clutter\\Statues\\ShrineofHircine.nif'),
    ('Jyggalag', WS_PLUGIN, 0x107FC6, 'WSN_Altar_Daedra_Jyggalag_Activator', [(ST, 3), (SV, 1)], 'Wintersun\\Runspect\\statue_fem_warrior.nif'),
    ('Namira', WS_PLUGIN, 0x107FC7, 'WSN_Altar_Daedra_Namira_Activator', [(SKULL, 1), (BM, 2)], 'Clutter\\Bones\\HumanSkullFullStatic.nif'),
    ('Sheogorath', WS_PLUGIN, 0x107FC8, 'WSN_Altar_Daedra_Sheogorath_Activator', [(CHEESE, 1), (WINE2, 1)], 'Clutter\\Food\\CheeseWheel01B.nif'),
    ('Vaermina', WS_PLUGIN, 0x09D7FA, 'WSN_Altar_Daedra_Vaermina_Activator', [(SKULL, 1), (NSH, 2)], 'Clutter\\Bones\\HumanSkullFullStatic.nif'),
    ('Hermaeus Mora', WS_PLUGIN, 0x107FC4, 'WSN_Altar_Daedra_Herma_Activator', [(BOOK, 1), (EC, 1)], 'Wintersun\\Nickorasu\\DiscourseAmaranthineBook.nif'),
    ('Shor', WS_PLUGIN, 0x107FCB, 'WSN_Altar_Divine_Shor_Activator', [(ST, 2), (SV, 1)], 'Wintersun\\Oaristys\\StatueWarrior_silver.nif'),
    ('Sithis', WS_PLUGIN, 0x107FCC, 'WSN_Altar_Misc_Sithis_Activator', [(NSH, 3), (IR, 1)], 'Wintersun\\Runspect\\darkpriest_statue.nif'),
    ('Trinimac', WS_PLUGIN, 0x107FCD, 'WSN_Altar_Misc_Trinimac_Activator', [(ST, 2), (IR, 2)], 'Clutter\\Ruins\\Ruins_Altar01.nif'),
    ('Magnus', WS_PLUGIN, 0x065C05, 'WSN_Altar_Misc_Magnus_Activator', [(GO, 1), (GL, 1), (IR, 2)], 'Clutter\\Ruins\\Ruins_Altar01.nif'),
    ('Mannimarco', WS_PLUGIN, 0x3D283F, 'WSN_Altar_Misc_Mannimarco_Activator', [(SKULL, 1), (BSG, 1)], 'Clutter\\Bones\\HumanSkullFullStatic.nif'),
    ('Phynaster', WS_PLUGIN, 0x0935B3, 'WSN_Altar_Misc_Phynaster_Activator', [(SV, 1), (IR, 3)], 'Wintersun\\Oaristys\\StatueWithBird.nif'),
    ('Xarxes', WS_PLUGIN, 0x0F8C25, 'WSN_Altar_Misc_Xarxes_Activator', [(BOOK, 1), (SV, 1), (IR, 2)], 'Wintersun\\Oaristys\\StatueWithBird.nif'),
    ('Syrabane', WS_PLUGIN, 0x019B85, 'WSN_Altar_Misc_Syrabane_Activator', [(GL, 1), (MS, 1), (IR, 2)], 'Clutter\\Ruins\\Ruins_Altar01.nif'),
    ('Satakal', WS_PLUGIN, 0x1B964C, 'WSN_Altar_Redguard_Satakal_Activator', [(GO, 1), (LS, 1)], 'Wintersun\\Runspect\\goldenbowl.nif'),
    ('the HoonDing', WS_PLUGIN, 0x1B964D, 'WSN_Altar_Redguard_HoonDing_Activator', [(GO, 1), (LS, 1)], 'Wintersun\\Runspect\\goldenbowl.nif'),
    ('Tall Papa', WS_PLUGIN, 0x1B964E, 'WSN_Altar_Redguard_TallPapa_Activator', [(GO, 1), (LS, 1)], 'Wintersun\\Runspect\\goldenbowl.nif'),
    ('Morwha', WS_PLUGIN, 0x1C89C7, 'WSN_Altar_Redguard_Morwha_Activator', [(GO, 1), (LS, 1)], 'Wintersun\\Runspect\\goldenbowl.nif'),
    ('Leki', WS_PLUGIN, 0x26FD37, 'WSN_Altar_Redguard_Leki_Activator', [(GO, 1), (LS, 1)], 'Wintersun\\Runspect\\goldenbowl.nif'),
    ('Sai', WS_PLUGIN, 0x1B964F, 'WSN_Altar_Misc_Sai_Activator', [(IR, 1), (SV, 1)], 'Clutter\\Hagraven\\HagravenBloodbowl01.nif'),
    ('the Old Ways', WS_PLUGIN, 0x1B964B, 'WSN_Altar_Misc_Totems_Activator', [(HAG, 1), (CLAW, 1), (IR, 1)], 'Clutter\\Hagraven\\HagravenBloodbowl01.nif'),
    ('Baan Dar', WS_PLUGIN, 0x1B9650, 'WSN_Altar_Misc_BaanDar_Activator', [(LS, 2), (IR, 2)], 'Clutter\\Tombstones\\Tombstone01.nif'),
    ('Rajhin', WS_PLUGIN, 0x1B9652, 'WSN_Altar_Khajiit_Rajhin_Activator', [(MSUG, 1), (IR, 2)], 'Clutter\\Tombstones\\Tombstone01.nif'),
    ("Riddle'Thar", WS_PLUGIN, 0x1B9653, 'WSN_Altar_Khajiit_RiddleThar_Activator', [(MSUG, 2), (IR, 2)], 'Clutter\\Tombstones\\Tombstone02.nif'),
    ('Ebonarm', WS_PLUGIN, 0x1B9651, 'WSN_Altar_Misc_Ebonarm_Activator', [(EB, 1), (IR, 2)], 'Wintersun\\Oaristys\\Bird_stone.nif'),
    ('Jephre', WS_PLUGIN, 0x2D0116, 'WSN_Altar_Misc_Jephre_Activator', [(FW, 6), (LS, 1)], 'Clutter\\WoodFires\\Campfire01Burning.nif'),
    ('the Magna-Ge', WS_PLUGIN, 0x3F5FA1, 'WSN_Altar_Misc_TheMagnaGe_Activator_Altar', [(MS, 1), (GL, 1), (IR, 2)], 'Clutter\\Ruins\\RuinsFurnitureRubble15.nif'),
]
# the deities whose shrine stands on the pedestal (src/Layouts.h kDeities pedestal=true)
SHRINE_ON_PEDESTAL = {'Akatosh', 'Arkay', 'Dibella', 'Julianos', 'Kynareth', 'Mara', 'Stendarr', 'Talos', 'Zenithar', 'Sanguine', 'Namira', 'Sheogorath',
                      'Vaermina', 'Hermaeus Mora', 'Mannimarco', 'Satakal', 'the HoonDing', 'Tall Papa', 'Morwha', 'Leki', 'Sai', 'the Old Ways'}
for _d, _plug, _id, _ed, _cost, _m in SHRINES:
    EXTRA_PIECES.append((_id, _plug, _ed, f'Shrine of {_d}', 'Shrines', _cost, 'ACTI', _m, [(SHRINE_PEDESTAL, 0)] if _d in SHRINE_ON_PEDESTAL else []))
# the prayer mat (vanilla Rug12, a narrow woven mat, flat on the ground): praying on it at your camp multiplies that prayer's favor
# (src/Shrines.cpp; [Integrations] fWintersunMatFavorMult, default 10). Unlocked by your first prayer or first shrine unlock.
EXTRA_PIECES.append((0x0BF9D1, 'Skyrim.esm', 'Rug12', 'Prayer mat', 'Shrines', [(LN, 2), (LS, 1)], 'STAT', 'Clutter\\Common\\Rug12.nif'))
# 0.51.0 (appended): the camp Missive Board. kMS (0x20000000): Missives.esp's board container _M_MissiveBoard, but the DLL places the base
# Missives' own bounty quests name for their board (src/Missives.cpp), so the hold's bounty jobs post their notes into it. Never a master.
MS_FLAG = 0x20000000
MS_PLUGIN = 'Missives.esp'
EXTRA_PIECES.append((0x0012CB, MS_PLUGIN, '_M_MissiveBoard', 'Missive board', 'Camp basics', [(FW, 4), (IR, 1), (LS, 1)], 'CONT', 'Clutter\\Missives\\MissiveBoard.nif'))
# 0.53.4 (appended): the camp wayshrine (Wayshrines of the Holds support, src/Wayshrine.inl): Hearthward.esp HW_CampWayshrine (ACTI 0xE17, id
# kept in esp/build_ids.json) on the vanilla RuinsAltar mesh (its own box collision), with Skyrim.esm's blue fire (C06FXfireBlueWithEmbersHeavy) on top
EXTRA_PIECES.append((0x000E17, 'Hearthward.esp', 'HW_CampWayshrine', 'Camp wayshrine', 'Camp basics', [(FW, 2), (IR, 2), (GL, 1)], 'ACTI', 'Clutter\\Statues\\NocturnalBasin.nif (0.53.9); flame in the bowl, at 0.52 as at the hold wayshrines',
                     [(0x0153C8, -2)]))
EXTRA_PIECES.append((0x000F88, 'Hearthward.esp', 'HW_WayfarerTotem', 'Wayfarer totem', 'Camp basics', [(IR, 4), (FW, 4), (LS, 2)], 'STAT', 'Renzo\\Hearthward\\WayfarerTotem.nif'))
EXTRA_PIECES.append((0x08074C, 'Skyrim.esm', 'WRRug01', 'Dog bed', 'Camp basics', [(FW, 2), (LP, 2), (LS, 1)], 'STAT', 'Clutter\\Common\\Rug01.nif (soft-swapped to ADogsLife.esp ADLDogBedRedAct at runtime)'))
# 0.55.6 (appended): the Spinning Wheel (Cloaks of Skyrim support, no master): CraftingCloaksWheel (FURN 0x017854 in
# Cloaks - No Imperial.esp or Cloaks.esp). Recipes are relaxed at run time so Fryssa's Guide is not needed in inventory.
COS_FLAG = 0x10000000
COS_PLUGIN = 'Cloaks - No Imperial.esp'
EXTRA_PIECES.append((0x017854, COS_PLUGIN, 'CraftingCloaksWheel', 'Spinning wheel', 'Camp basics', [(FW, 3), (IR, 1), (LS, 1)], 'FURN', 'clothes\\cloaksofskyrim\\SpinningWheel\\Spinningwheel.nif'))


def refresh_ids():
    idx = json.loads(Path(os.environ['HW_FORMS']).read_text())
    by = {}
    for ed in sorted({p[0] for p in PIECES} | set(MATS) | {e for x in EXTRAS.values() for e, _ in x}):
        hits = [e for e in idx.get(ed, []) if e['p'] == 'Skyrim.esm']
        assert hits, ed
        e = hits[0]
        by[ed] = dict(p=e['p'], id=int(e['id'], 16), t=e['t'], m=e.get('m'), b=e.get('b'))
    IDS_PATH.write_text(json.dumps(by, indent=1) + '\n')


def c_str(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def main():
    if os.environ.get('HW_FORMS'):
        refresh_ids()
    ids = json.loads(IDS_PATH.read_text())
    for ed in MATS:
        assert ids[ed]['t'] in ('MISC', 'INGR', 'SLGM', 'ALCH'), (ed, ids[ed]['t'])  # 0.50.0: wine and cheese (shrine offerings)
    lines = []
    for ed, label, cat, cost in PIECES:
        v = ids[ed]
        assert v['t'] in PLACEABLE and v['m'], (ed, v)
        assert 1 <= len(cost) <= 3
        cs = ', '.join(f'Cost{{ 0x{ids[m]["id"]:06X}, {n} }}' for m, n in cost)
        ex = EXTRAS.get(ed, [])
        assert len(ex) <= 2 and all(ids[e]['t'] in ('LIGH', 'MSTT') for e, _ in ex), ed
        es = ', '.join(f'Extra{{ 0x{ids[e]["id"]:06X}, {dz} }}' for e, dz in ex)
        ro = ROLES[ROLE[ed]] if ed in ROLE else 0
        lines.append(f'    Piece{{ 0x{v["id"]:06X}, {c_str(label)}, {C[cat]}, {{ {cs} }}, {{ {es} }}, {ro} }},  // {ed} ({v["t"]}) {v["m"]}')
    for lid, plug, ed, label, cat, cost, t, note, *rest in EXTRA_PIECES:
        cs = ', '.join(f'Cost{{ 0x{ids[m]["id"]:06X}, {n} }}' for m, n in cost)
        fid = lid | (HW_FLAG if plug == 'Hearthward.esp' else WS_FLAG if plug == WS_PLUGIN else MS_FLAG if plug == MS_PLUGIN else COS_FLAG if plug == COS_PLUGIN else 0)
        ex = rest[0] if rest else []  # 0.40.0: extras by id (kHW: a Hearthward.esp form)
        assert len(ex) <= 2
        es = ', '.join(f'Extra{{ 0x{e:08X}, {dz} }}' for e, dz in ex)
        lines.append(f'    Piece{{ 0x{fid:08X}, {c_str(label)}, {C[cat]}, {{ {cs} }}, {{ {es} }}, 0 }},  // {ed} ({t}, {plug}) {note}')
    cats = '\n'.join(f'    Cat{{ {c_str(n)}, {r} }},' for n, r in CATS)
    head = open(__file__).read().split('"""')[0].replace('#', '//')
    OUT.write_text(head + f'''// Generated by tools/catalog_gen.py; do not edit. Included by src/Arrange.cpp (namespace HW::Arrange::Catalog).
// Vanilla Skyrim.esm forms (local ids; kHW 0x80000000: a Hearthward.esp form); costs are Skyrim.esm materials.

inline constexpr std::array kCats{{
{cats}
}};
inline constexpr std::array kPieces{{
''' + '\n'.join(lines) + '\n};\n')
    print(f'catalog: {len(PIECES) + len(EXTRA_PIECES)} pieces in {len(CATS)} categories -> {OUT.relative_to(R)}, {IDS_PATH.relative_to(R)}')


if __name__ == '__main__':
    main()

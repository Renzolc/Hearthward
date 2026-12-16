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
"""0.10.0+ Site Ledgers: the Hunter's Camp treatment for every other lair and camp.

One data module drives the design docs (tools/sites_docs.py), the tier plan images (tools/sites_layout.py),
the ESP records (esp/sites_records.py, used by esp/build_esp.py) and the DLL tables (tools/sites_gen.py ->
src/SiteDefs.inl). Vanilla references are editor IDs; tools/sites_resolve.py turns them into plugin + FormID +
model + bounds (esp/sites_ids.json, committed, so builds need no game files).

Per site (balanced against the Hunter's Camp, docs/plans/hunters-camp-upgrades.md):
  * a board activator placed with the site: offerings give site points, its menu opens the ledger
  * ranks 0-V at 10/35/80/150/260 points (as Hunt Points); ranks I-V add a rank SPEL on top of the site's own
    sleep buff while that buff lasts (the base buff is rank 0)
  * 12 upgrades in tiers I-V (3/3/2/2/2), built from the board menu for materials + a slay objective at the needed rank
    (0.25.0: no gold; the gold= values below are only used with [Bundles] bGoldCosts=1)
  * 5 quests driven by the generic step engine in src/Sites.cpp (journal mirrored on scriptless QUST records)
  * quest rewards: extra rested effects, provisions into the site's storage and a companion (quest 5)
"""

# FormID blocks (ESL 0x800-0xFFF, no compaction). One 0x30 block per site; offsets in OFF.
BLOCK = {'Restoration': 0xD40, 'Alteration': 0xD70, 'Conjuration': 0xDA0, 'Dwemer': 0xDD0,
         'War': 0xE80, 'Roost': 0xEB0, 'Caravan': 0xF80,
         'Destruction': 0x940, 'Illusion': 0x970, 'Arcane': 0x9A0}  # 0.20.0
SHARED = 0xFB0  # 0xFB0 SPEL HW_CampBuff_WayfarersRest (Caravan sleep buff), 0xFB1-0xFB2 its MGEFs
OFF = dict(board=0x00, chest=0x01, marker=0x02, misc=0x03,  # misc (trophies) 0x03-0x05
           station=0x06,  # 0x06-0x08
           quest=0x09,    # 0x09-0x0D quests 1..5
           rank=0x0E,     # 0x0E-0x12 rank I..V
           reward=0x13,   # 0x13-0x17 quest 1..5 rewards
           upbuff=0x18,   # 0x18-0x1A upgrade rested buffs
           mgef=0x1B,     # 0x1B-0x2E effects
           chestref=0x2F)  # camps with a site chest: its persistent REFR in HW_HoldingCell
RANK_POINTS = (10, 35, 80, 150, 260)
ENABLED = ["Restoration", "Alteration", "Conjuration", "Dwemer", "War", "Roost", "Caravan", "Destruction", "Illusion", "Arcane"]  # sites built into the ESP and the DLL (one more per version: 0.10.0 Restoration, ...)

# Actor value indices (CommonLibSSE-NG RE::ActorValue, checked in 0.9.0)
AV = dict(Health=24, Magicka=25, Stamina=26, SpeedMult=30, CarryWeight=32, DamageResist=39, PoisonResist=40,
          ResistFire=41, ResistShock=42, ResistFrost=43, ResistMagic=44, ResistDisease=45, OneHandedMod=96,
          TwoHandedMod=97, MarksmanMod=98, BlockMod=99, SmithingMod=100, HeavyArmorMod=101, LightArmorMod=102,
          PickpocketMod=103, LockpickingMod=104, SneakMod=105, AlchemyMod=106, SpeechcraftMod=107, AlterationMod=108,
          ConjurationMod=109, DestructionMod=110, IllusionMod=111, RestorationMod=112, EnchantingMod=113,
          SmithingPM=139, AlterationPM=147, ConjurationPM=148, DestructionPM=149, IllusionPM=150, RestorationPM=151, AttackDamageMult=154,
          HealRateMult=155, MagickaRateMult=156, StaminaRateMult=157)
SKILL = dict(OneHanded=6, TwoHanded=7, Archery=8, Block=9, Smithing=10, HeavyArmor=11, LightArmor=12, Pickpocket=13,
             Lockpicking=14, Sneak=15, Alchemy=16, Speech=17, Alteration=18, Conjuration=19, Destruction=20,
             Illusion=21, Restoration=22, Enchanting=23)

# Step types (src/Sites.cpp StepType). Stage = 10 * (step index + 1); done = 100.
#   ('offer', [(edid, n)], gold, log, objective)         hand in at the board (board menu > Ledger)
#   ('kill', 'kw'|'fac', edid, n, log, objective)        kills by the player of actors with that keyword/faction
#   ('unique', key, log, objective)                      a named foe at the end of a 3-marker trail; kill it, take its trophy
#   ('visit', [lctn edid], n, log, objective)            enter n of the listed locations (or their child locations)
#   ('visitkw', kw edid, n, log, objective)              enter n distinct locations with that location keyword
#   ('activate', [base edid], n, log, objective)         activate n distinct listed objects anywhere
#   ('sleep', n, log, objective)                         sleep n times at the site
#   ('build', bit, log, objective)                       build an upgrade
#   ('cast', school, n, log, objective)                  cast n spells of a school
#   ('hits', n, log, objective)                          hit the War Camp's training dummy n times
#   ('trips', n, log, objective)                         travel with the Nomad's Caravan n times
#   ('wait', days, log, objective)                       days pass (counted at the next sleep at the site)
# Rewards: ('buff', av, mag, label) rested effect | ('prov', [(edid, n)], days) provisions | ('companion', key)
#          ('item', edid, n) once | ('points', n)
# Upgrade effects: None | ('prov', [(edid, n)], days) | ('upbuff', slot, [(label, av, mag)]) | ('station', type, arg)
#          | ('chest',) | ('heal_followers',) | ('lover',)
# Station types: cure (arg 0 = all three bars, 1 = Health/Magicka), study (skill AV), transmute (0 ore, 1 scrap),
#          recharge, trade

# Transmute stations (arg -> rows (from, n, to, n); a daily cap of conversions per arg)
TRANSMUTE = {0: [('OreIron', 1, 'OreSilver', 1), ('OreSilver', 1, 'OreGold', 1)],       # like Transmute Mineral Ore
             1: [('DwarvenScrapBent', 1, 'IngotDwarven', 2), ('DwarvenScrapMetal', 1, 'IngotDwarven', 2)]}
TRANSMUTE_CAP = {0: 3, 1: 5}
# Unique-trail marker per site (ACTI at OFF['marker']): editor ID whose model it borrows, name
MARKER = {'Restoration': ('SovCandleStick03Static', 'Cold Votive Candle'),
          'Alteration': ('RockPileS03VolcanicTundraRocks01', 'Storm-scorched Stones'),
          'Conjuration': ('CandleHornTable01', 'Guttered Black Candles'),
          'Dwemer': ('DwarvenScrapBent', 'Scattered Dwemer Scrap'),
          'War': ('Campfire01LandOffDirt01', 'Cold Bandit Campfire'),
          'Roost': ('BoneHumanSkullFull', 'Drained Skull'),
          'Caravan': ('Spit01', 'Abandoned Cookspit'),
          'Destruction': ('FireSalts', 'Scorched Salt'),
          'Illusion': ('MothWingBlue', 'Fallen Moth Wing'),
          'Arcane': ('SoulGemPetty', 'Cracked Soul Gem')}

def P(edid, x, y, yaw=0, z=None, scale=1.0, yard=False):
    """A placed piece in the site's frame (units, yaw degrees). z None = the floor height at that spot (lairs) or
    0 (camps); yard = outside the lair floor, on the ground (land height)."""
    return dict(ed=edid, x=x, y=y, yaw=yaw, z=z, s=scale, yard=yard)

SITES = []

# ===== 1. Sanctuary of Mara's Mercy (Restoration lair) =====
SITES.append(dict(
    key='Restoration', host='lair', host_index=0, title="Sanctuary of Mara's Mercy", short='Sanctuary', points='Mercy',
    base_buff=0x830, storage='lair',
    board=dict(edid='HW_MercyBoard', name='Votive Ledger', model_of='NobleLectern01', verb='Make an Offering', at=P('HW_MercyBoard', 300, -235, 235)),
    tiers=['Wayside Shrine', "Pilgrim's Rest", 'Hospice', 'Sanctuary', 'Temple of Mercy', "Mara's Own Hearth"],
    ranks=['Novice of Mercy', 'Almsgiver', 'Caretaker', 'Healer', 'Matron of Mercy', 'Hand of Mara'],
    offer=[('RestoreHealth01', 1, 1), ('RestoreHealth02', 1, 1), ('RestoreHealth03', 1, 2), ('RestoreHealth04', 1, 2),
           ('RestoreHealth05', 1, 3), ('RestoreHealth06', 1, 4), ('CureDisease', 1, 3), ('Lavender', 3, 1),
           ('MountainFlower01Blue', 3, 1), ('ReligiousMaraLove', 1, 10)],
    kill_points=[('kw', 'ActorTypeUndead', 1)],
    rank_buffs=[
        [('Gentle Hands', 'RestorationMod', 5)],
        [('Gentle Hands', 'RestorationMod', 8), ('Quiet Mind', 'MagickaRateMult', 10)],
        [('Gentle Hands', 'RestorationMod', 10), ('Quiet Mind', 'MagickaRateMult', 15), ('Clean Blood', 'PoisonResist', 15)],
        [('Gentle Hands', 'RestorationMod', 12), ('Quiet Mind', 'MagickaRateMult', 15), ('Clean Blood', 'PoisonResist', 25), ('Warm Heart', 'Health', 15)],
        [('Gentle Hands', 'RestorationMod', 15), ('Quiet Mind', 'MagickaRateMult', 20), ('Clean Blood', 'PoisonResist', 30), ('Warm Heart', 'Health', 25)]],
    upgrades=[
        dict(bit=0, rank=1, name='Pilgrim Candles', cost=[('IngotIron', 1)], gold=50, effect=None,
             desc='Tall candelabra on the outer steps light the way in.',
             pieces=[P('ImpCandelabraCandle02', -440, 30, 0, z=-64), P('ImpCandelabraCandle02', 440, -30, 0, z=-64)]),
        dict(bit=1, rank=1, name="Herbalist's Planters", cost=[('Firewood01', 2)], gold=60,
             effect=('prov', [('Lavender', 1), ('MountainFlower01Blue', 1), ('Wheat', 1)], 2),
             desc='Two planters of lavender and mountain flower. Every 2 days a few herbs go to the Lair Storage.',
             pieces=[P('HHBigPlanter01', -250, -370, 20, z=-32), P('HHBigPlanter01', 230, -410, 340, z=-32)]),
        dict(bit=2, rank=1, name='Cot for the Sick', cost=[('Leather01', 1), ('Firewood01', 2)], gold=40,
             effect=('upbuff', 0, [('Hardy', 'ResistDisease', 50)]),
             desc='Clean linens and a washbasin for the sick on the west steps. Rested here, you resist disease 50%.',
             pieces=[P('NobleWashBasin01', -420, -60, 90, z=-64)]),
        dict(bit=3, rank=2, name='Healing Font', cost=[('IngotSilver', 1), ('SaltPile', 2)], gold=150, effect=('station', 'cure', 0),
             desc="A basin blessed in Mara's name: cures disease and restores Health, Magicka and Stamina (once an hour).",
             pieces=[P('HW_MercyFont', 330, 250, 225)]),
        dict(bit=4, rank=2, name="Apothecary's Shelf", cost=[('Firewood01', 3), ('IngotIron', 1)], gold=120,
             effect=('prov', [('RestoreHealth02', 1), ('CureDisease', 1)], 3),
             desc='Every 3 days a Potion of Healing and a Cure Disease potion go to the Lair Storage.',
             pieces=[P('UpperShelf02', 420, -80, 270, z=-32)]),
        dict(bit=5, rank=2, name='Reliquary of Mara', cost=[('IngotGold', 1)], gold=200,
             effect=('upbuff', 1, [("Mara's Devotion", 'RestorationPM', 10)]),
             desc='Candles and a silver bowl before the statue. Rested here, healing spells are 10% stronger.',
             pieces=[P('SovCandleStick03Static', -250, 380, 0, z=-32), P('HW_Deco_SilverBowl01', -215, 395, 0, z=-32)]),
        dict(bit=6, rank=3, name='Scriptorium', cost=[('IngotIron', 2), ('Leather01', 1)], gold=250,
             effect=('station', 'study', SKILL['Restoration']),
             desc='A lectern of healing texts. Read it once a day for Restoration practice.',
             pieces=[P('HW_MercyLectern', -345, -175, 60)]),
        dict(bit=7, rank=3, name='Bell of Mercy', cost=[('IngotIron', 2), ('IngotSilver', 1)], gold=250,
             effect=('upbuff', 2, [('Bell of Mercy', 'HealRateMult', 20)]),
             desc='A bronze bowl-bell on the north steps. Rested here, you regenerate Health 20% faster.',
             pieces=[P('RiftenTempleofMaraBowl01', 200, 400, 0, z=-32, scale=0.6)]),
        dict(bit=8, rank=4, name='Hospice Ward', cost=[('Leather01', 2), ('Firewood01', 4)], gold=300, effect=('heal_followers',),
             desc='The follower beds get clean linens. Followers who sleep with you here wake fully healed (Health, Magicka, Stamina).',
             pieces=[]),
        dict(bit=9, rank=4, name='Lanterns of the Eight', cost=[('IngotSilver', 2)], gold=300, effect=None,
             desc='Braziers burn on the outer ring.',
             pieces=[P('ImpBrazier01', -280, -330, 0, z=-32), P('ImpBrazier01', 300, -290, 0, z=-32),
                     P('ImpBrazier01', -130, 410, 0, z=-32), P('ImpBrazier01', 330, 220, 0, z=-32)]),
        dict(bit=10, rank=5, name="Mara's Hearthstone", cost=[('IngotGold', 2), ('GemRubyFlawless', 1)], gold=500,
             effect=('upbuff', 0, [('Hardy', 'ResistDisease', 100), ("Mara's Hearthstone", 'Health', 25)]),
             desc='A ruby hearthstone on the bowl by the entrance. Rested here: immune to disease, +25 Health.',
             pieces=[P('HW_Deco_SilverBowl01', 0, -395, 0, z=-32)]),
        dict(bit=11, rank=5, name='Bridal Candles', cost=[('IngotSilver', 2), ('GemAmethystFlawless', 1)], gold=400, effect=('lover',),
             desc="Candles for a wedding night. Sleeping here near your spouse grants the Lover's Comfort.",
             pieces=[P('SovCandleStick03Static', 260, 380, 0, z=-32), P('SovCandleStick03Static', 170, 410, 0, z=-32)]),
    ],
    quests=[
        dict(name='The Fevered Pilgrim', start=0, npc=('WEFarmerFemale', 'Fevered Pilgrim'), steps=[
            ('offer', [('CureDisease', 1)], 0, 'A pilgrim came to the shrine burning with fever. A Cure Disease potion would help.',
             'Bring a Cure Disease potion to the Votive Ledger'),
            ('sleep', 1, 'I gave the pilgrim the cure. She needs a night of rest by the shrine.', 'Sleep at the sanctuary'),
            ('offer', [('Lavender', 2), ('MountainFlower01Blue', 2)], 0, 'The fever broke. She asked for herbs for a poultice.',
             'Bring 2 Lavender and 2 Blue Mountain Flowers')],
            done='The pilgrim went on her way and left a blessing on the sanctuary.',
            reward=[('buff', 'ResistDisease', 25, "Pilgrim's Blessing"), ('points', 10)]),
        dict(name='The Restless Dead', start=1, steps=[
            ('kill', 'kw', 'ActorTypeUndead', 10, 'Mara grieves for the restless dead. Lay ten of them to rest.', 'Lay 10 undead to rest'),
            ('unique', 'HollowPriest', 'They whisper of a priest who wears death like a robe. Follow the cold trail.', 'Lay the Hollow Priest to rest'),
            ('offer', [('HW_TrophyRestoration', 1)], 0, 'His censer still smokes. Set it on the Votive Ledger.', 'Bring the Hollow Censer to the Votive Ledger')],
            done='The censer burns clean now.', reward=[('buff', 'ResistFrost', 15, 'Warm Vigil'), ('buff', 'ResistMagic', 5, 'Warm Vigil')]),
        dict(name='A Knot of Two Hearts', start=2, steps=[
            ('visit', ['RiftenTempleofMaraLocation'], 1, 'The priests of Mara in Riften keep the old rites of the sanctuary.', 'Visit the Temple of Mara in Riften'),
            ('offer', [('ReligiousMaraLove', 1), ('IngotSilver', 1)], 0, 'They asked for an Amulet of Mara and silver to bless a new hearth.', 'Bring an Amulet of Mara and a silver ingot'),
            ('build', 5, 'Raise the Reliquary of Mara to keep the blessing.', 'Build the Reliquary of Mara')],
            done='Mara knots her blessing into the sanctuary.', reward=[('buff', 'HealRateMult', 15, "Mara's Embrace"), ('item', 'ReligiousMaraLove', 1)]),
        dict(name='The Garden of Mercy', start=3, steps=[
            ('build', 1, 'A garden needs planters first.', "Build the Herbalist's Planters"),
            ('offer', [('Lavender', 3), ('MountainFlower01Blue', 3), ('Wheat', 3)], 0, 'Seed the planters.', 'Bring 3 each of Lavender, Blue Mountain Flower and Wheat'),
            ('wait', 3, 'Tend the garden for three days.', 'Let the garden grow (3 days)')],
            done='The garden blooms in any weather.', reward=[('prov', [('RestoreHealth03', 1), ('RestoreMagicka02', 1)], 2), ('buff', 'AlchemyMod', 10, 'Green Thumb')]),
        dict(name='The Acolyte', start=4, steps=[
            ('cast', 'Restoration', 25, 'A young priestess asks to learn from you. Show her healing: cast 25 Restoration spells.', 'Cast 25 Restoration spells'),
            ('offer', [('RestoreHealth03', 3)], 0, 'She wants to keep potions for the needy.', 'Bring 3 Potions of Vigorous Healing'),
            ('sleep', 2, 'Let her keep vigil with you.', 'Sleep at the sanctuary twice')],
            done='The acolyte stays to tend the sanctuary.', reward=[('companion', 'Acolyte'), ('buff', 'RestorationMod', 5, 'Shared Prayer')]),
    ],
    uniques=dict(HollowPriest=dict(base='LCharWarlockBossNecro', name='The Hollow Priest', scale=1.05, hp=1.5, trophy=0)),
    trophies=[dict(edid='HW_TrophyRestoration', name='Hollow Censer', model_of='RiftenTempleofMaraBowl01', value=150)],
    companion=dict(key='Acolyte', base='WEAdventurerSpellswordBretonF', name='Acolyte Ilsabet', home=(-300, 120), heals=True),
    stations=[dict(edid='HW_MercyFont', name='Healing Font', model_of='NobleWashBasin01', verb='Pray'),
              dict(edid='HW_MercyLectern', name='Book of Mercy', model_of='NobleLectern01', verb='Read')],
))

# ===== 2. Bastion of Stone (Alteration lair) =====
SITES.append(dict(
    key='Alteration', host='lair', host_index=1, title='Bastion of Stone', short='Bastion', points='Resonance',
    base_buff=0x831, storage='lair',
    board=dict(edid='HW_ResonanceBoard', name='Resonance Stone', model_of='GiantObeliskBlue04', verb='Attune', at=P('HW_ResonanceBoard', 0, -500, 0, yard=True, scale=0.6)),
    tiers=['Standing Ring', 'Stone Circle', 'Henge', 'Observatory', 'Bastion', 'Crown of Stone'],
    ranks=['Stone-Listener', 'Shaper', 'Mason of Kynareth', 'Stoneward', 'Warden of the Ring', 'Keeper of the Thirteen'],
    offer=[('OreIron', 3, 1), ('OreSilver', 2, 1), ('OreCorundum', 2, 1), ('OreMoonstone', 1, 1), ('OreMalachite', 1, 2),
           ('OreEbony', 1, 3), ('OreQuicksilver', 1, 2), ('GemAmethyst', 1, 2), ('GemDiamond', 1, 4),
           ('SoulGemPettyFilled', 1, 1), ('SoulGemLesserFilled', 1, 2), ('SoulGemCommonFilled', 1, 3)],
    kill_points=[],
    rank_buffs=[
        [('Stoneskin', 'DamageResist', 15)],
        [('Stoneskin', 'DamageResist', 25), ('Shaper', 'AlterationMod', 5)],
        [('Stoneskin', 'DamageResist', 35), ('Shaper', 'AlterationMod', 8), ('Grounded', 'ResistShock', 10)],
        [('Stoneskin', 'DamageResist', 45), ('Shaper', 'AlterationMod', 10), ('Grounded', 'ResistShock', 15), ('Deep Well', 'Magicka', 15)],
        [('Stoneskin', 'DamageResist', 60), ('Shaper', 'AlterationMod', 15), ('Grounded', 'ResistShock', 20), ('Deep Well', 'Magicka', 25)]],
    upgrades=[
        dict(bit=0, rank=1, name='Wayfinder Cairns', cost=[('OreIron', 2)], gold=40, effect=None,
             desc='Cairns of stacked stone mark the path in.',
             pieces=[P('GiantObelisk04', -160, -490, 20, yard=True, scale=0.5), P('GiantObelisk04', 160, -490, 340, yard=True, scale=0.5)]),
        dict(bit=1, rank=1, name='Lodestone Brazier', cost=[('OreIron', 2), ('Firewood01', 2)], gold=60, effect=None,
             desc='A brazier of lodestone at the entrance.',
             pieces=[P('WRBrazierBowl01', 100, -190, 0)]),
        dict(bit=2, rank=1, name='Mineral Cache', cost=[('Firewood01', 2)], gold=60, effect=('prov', [('OreIron', 2), ('OreCorundum', 1)], 3),
             desc='Every 3 days the stones give up a little ore into the Lair Storage.',
             pieces=[P('RockCartPile01', -480, -230, 60, yard=True, scale=0.8)]),
        dict(bit=3, rank=2, name='Transmutation Table', cost=[('IngotIron', 2), ('OreQuicksilver', 1)], gold=200, effect=('station', 'transmute', 0),
             desc='Once a day turn up to 3 iron ore into silver ore, or silver into gold (like Transmute Mineral Ore).',
             pieces=[P('HW_ResonanceTable', 470, -230, 300, yard=True)]),
        dict(bit=4, rank=2, name="Kynareth's Windchimes", cost=[('IngotIron', 1), ('HawkFeathers', 2)], gold=120,
             effect=('upbuff', 0, [('Light Step', 'SpeedMult', 5)]),
             desc='Chimes of hawk feathers and iron by the entrance. Rested here, you move 5% faster.',
             pieces=[P('Lantern', -100, -190, 0, z=150)]),
        dict(bit=5, rank=2, name='Geode Garden', cost=[('GemAmethyst', 1), ('GemGarnet', 1)], gold=150, effect=None,
             desc='Crystal clusters glitter between the outer stones.',
             pieces=[P('GiantObeliskBlue04', 450, 190, 60, yard=True, scale=0.45), P('GiantObeliskBlue04', -450, 190, 300, yard=True, scale=0.45)]),
        dict(bit=6, rank=3, name='Stargazer', cost=[('IngotDwarven', 2), ('IngotGold', 1)], gold=300, effect=('station', 'study', SKILL['Alteration']),
             desc='A Dwemer astrolabe on the yard. Look through it once a day for Alteration practice.',
             pieces=[P('HW_ResonanceLens', -310, -330, 45, yard=True, scale=0.7)]),
        dict(bit=7, rank=3, name='Ward-Runes', cost=[('OreMoonstone', 2)], gold=250, effect=('upbuff', 1, [('Ward-Runes', 'ResistMagic', 10)]),
             desc='Runes cut into the floor stones. Rested here, you resist magic 10%.', pieces=[]),
        dict(bit=8, rank=4, name='Henge Lintel', cost=[('OreIron', 6), ('IngotSteel', 2)], gold=350, effect=None,
             desc='A great slab joins the north stones into a henge.',
             pieces=[P('GiantObelisk03', 0, 560, 0, yard=True, scale=0.5)]),
        dict(bit=9, rank=4, name='Stone Familiar Plinth', cost=[('SoulGemCommonFilled', 1), ('OreMalachite', 2)], gold=300,
             effect=('upbuff', 2, [('Stone Familiar', 'DamageResist', 25)]), desc='Rested here, +25 armor rating.',
             pieces=[P('DweClutterPedestal01', 300, -380, 300, yard=True, scale=0.6)]),
        dict(bit=10, rank=5, name='Crown of Stone', cost=[('OreEbony', 2), ('GemDiamondFlawless', 1)], gold=500,
             effect=('upbuff', 0, [('Light Step', 'SpeedMult', 5), ('Crown of Stone', 'AlterationPM', 15)]),
             desc='A tall blue stone crowns the ring. Rested here, Alteration spells are 15% stronger.',
             pieces=[P('GiantObeliskBlue01', 0, 650, 0, yard=True, scale=0.7)]),
        dict(bit=11, rank=5, name="Shaper's Vein", cost=[('IngotEbony', 1), ('IngotQuicksilver', 2)], gold=400,
             effect=('prov', [('OreEbony', 1), ('OreMoonstone', 1)], 5), desc='Every 5 days a little ebony and moonstone ore goes to the Lair Storage.',
             pieces=[P('RockCartPile01', 470, -380, 330, yard=True, scale=0.8)]),
    ],
    quests=[
        dict(name='The Thirteen Stones', start=0, steps=[
            ('activate', ['DoomstoneWarrior', 'DoomstoneMage', 'DoomstoneThief'], 1, 'The ring wants to hear the Guardian Stones. Touch one of them.', 'Touch one of the Guardian Stones'),
            ('activate', ['DoomstoneLady', 'DoomstoneApprentice', 'DoomstoneLover', 'DoomstoneSteed', 'DoomstoneAtronach', 'DoomstoneShadow',
                          'DoomstoneLord', 'DoomstoneRitual', 'DoomstoneTower', 'DoomstoneSerpent'], 3, 'Now three of the other standing stones.', 'Touch 3 more standing stones'),
            ('sleep', 1, 'Sleep within the ring and listen.', 'Sleep at the Bastion')],
            done='The ring hums with the voices of the Thirteen.', reward=[('buff', 'ResistMagic', 10, 'Thirteen Voices'), ('points', 10)]),
        dict(name='Shards of the Sky', start=1, steps=[
            ('offer', [('VoidSalts', 1), ('FireSalts', 1), ('FrostSalts', 1)], 0, 'The resonance needs the salts of the three storms.', 'Bring Fire, Frost and Void Salts'),
            ('unique', 'StormShard', 'Something answered: a storm atronach bound to a fallen sky-shard. Track it down.', 'Break the Storm-Bound Shard'),
            ('offer', [('HW_TrophyAlteration', 1)], 0, 'Set the shard in the Resonance Stone.', 'Bring the Sky-Shard to the Resonance Stone')],
            done='The shard sings in the stone.', reward=[('buff', 'ResistShock', 20, 'Sky-Shard'), ('buff', 'MagickaRateMult', 10, 'Sky-Shard')]),
        dict(name='Wind of Kynareth', start=2, steps=[
            ('visit', ['WhiterunTempleofKynarethLocation'], 1, "Kynareth's priests know how to set wind into stone.", 'Visit the Temple of Kynareth in Whiterun'),
            ('offer', [('HawkFeathers', 3), ('IngotIron', 1)], 0, 'Feathers for the chimes, iron to hang them.', 'Bring 3 Hawk Feathers and an iron ingot'),
            ('build', 4, "Hang Kynareth's Windchimes.", "Build Kynareth's Windchimes")],
            done='The wind never quite stops at the Bastion now.', reward=[('buff', 'StaminaRateMult', 15, 'Fair Winds'), ('buff', 'CarryWeight', 25, 'Fair Winds')]),
        dict(name='The Rogue Transmuter', start=3, steps=[
            ('kill', 'fac', 'WarlockFaction', 5, 'A transmuter is stripping standing stones for gold. Thin out the mages who work for him.', 'Defeat 5 hostile mages'),
            ('unique', 'Transmuter', 'His trail leads into the wild.', 'Stop the Rogue Transmuter'),
            ('offer', [('HW_TrophyAlteration2', 1)], 0, "Return his stolen stone to the ring.", "Bring the Transmuter's Stone to the Resonance Stone")],
            done='The stone is returned.', reward=[('buff', 'AlterationMod', 10, 'Stolen Secrets'), ('prov', [('IngotGold', 1)], 7)]),
        dict(name='Apprentice of Stone', start=4, steps=[
            ('cast', 'Alteration', 25, 'A young mage wants to learn stone-craft. Show him: cast 25 Alteration spells.', 'Cast 25 Alteration spells'),
            ('offer', [('SoulGemCommonFilled', 1), ('OreMoonstone', 2)], 0, 'He needs a filled common soul gem and moonstone for his focus.', 'Bring a filled Common Soul Gem and 2 moonstone ore'),
            ('sleep', 2, 'Watch the stars with him.', 'Sleep at the Bastion twice')],
            done='The apprentice stays to listen to the stones.', reward=[('companion', 'StoneApprentice'), ('buff', 'DamageResist', 20, 'Shared Ward')]),
    ],
    uniques=dict(StormShard=dict(base='EncAtronachStorm', name='Storm-Bound Shard', scale=1.15, hp=1.5, trophy=0),
                 Transmuter=dict(base='LCharWarlockBossConjurer', name='The Rogue Transmuter', scale=1.0, hp=1.4, trophy=1)),
    trophies=[dict(edid='HW_TrophyAlteration', name='Sky-Shard', model_of='GemSapphireFlawless', value=150),
              dict(edid='HW_TrophyAlteration2', name="Transmuter's Stone", model_of='GemAmethystFlawless', value=200)],
    companion=dict(key='StoneApprentice', base='WEAdventurerBattlemageBretonM', name='Apprentice Corvin', home=(-60, 160), heals=False),
    stations=[dict(edid='HW_ResonanceTable', name='Transmutation Table', model_of='UpperTableSquare01', verb='Transmute'),
              dict(edid='HW_ResonanceLens', name='Stargazer', model_of='DweAstrolabe', verb='Observe')],
))

# ===== 3. Daedric Pocket Lair (Conjuration lair) =====
SITES.append(dict(
    key='Conjuration', host='lair', host_index=2, title='Daedric Pocket Lair', short='Pocket Lair', points='Dominion',
    base_buff=0x832, storage='lair',
    board=dict(edid='HW_DominionBoard', name='Sigil Altar', model_of='MehrunesDagonAltar01', verb='Offer', at=P('HW_DominionBoard', 150, 10, 270, scale=0.7)),
    tiers=['Pocket of Oblivion', 'Warded Circle', 'Summoning Hall', 'Sigil Sanctum', 'Dark Bastion', 'Throne of Dominion'],
    ranks=['Supplicant', 'Binder', 'Summoner', 'Sigil-Keeper', 'Daedra-Lord', 'Master of the Pact'],
    offer=[('DaedraHeart', 1, 5), ('VoidSalts', 1, 2), ('FireSalts', 1, 1), ('FrostSalts', 1, 1), ('Ectoplasm', 2, 1), ('BoneMeal', 3, 1),
           ('SoulGemPettyFilled', 1, 1), ('SoulGemLesserFilled', 1, 2), ('SoulGemCommonFilled', 1, 3), ('SoulGemGreaterFilled', 1, 4),
           ('SoulGemGrandFilled', 1, 6), ('SoulGemBlackFilled', 1, 8)],
    kill_points=[('kw', 'ActorTypeDaedra', 1)],
    rank_buffs=[
        [('Binding', 'ConjurationMod', 5)],
        [('Binding', 'ConjurationMod', 8), ('Oblivion Ward', 'ResistFire', 10)],
        [('Binding', 'ConjurationMod', 10), ('Oblivion Ward', 'ResistFire', 15), ('Dark Pact', 'ConjurationPM', 10)],
        [('Binding', 'ConjurationMod', 12), ('Oblivion Ward', 'ResistFire', 20), ('Dark Pact', 'ConjurationPM', 15), ('Soul Well', 'Magicka', 20)],
        [('Binding', 'ConjurationMod', 15), ('Oblivion Ward', 'ResistFire', 25), ('Dark Pact', 'ConjurationPM', 20), ('Soul Well', 'Magicka', 30)]],
    upgrades=[
        dict(bit=0, rank=1, name='Warding Candles', cost=[('BoneMeal', 2)], gold=40, effect=None,
             desc='Horn candles ring the summoning pedestal.',
             pieces=[P('CandleHornFloor01', 0, 110, 0), P('CandleHornFloor01', -150, 20, 0)]),
        dict(bit=1, rank=1, name='Soul Gem Reliquary', cost=[('IngotIron', 1), ('SoulGemPetty', 1)], gold=80, effect=('prov', [('SoulGemPetty', 1)], 3),
             desc='Every 3 days an empty petty soul gem forms in the Lair Storage.',
             pieces=[P('DLC2DweClutterBrazierPed01', -460, -120, 0, yard=True, scale=0.7)]),
        dict(bit=2, rank=1, name='Bone Pile', cost=[('BoneMeal', 3)], gold=40, effect=('prov', [('BoneMeal', 2)], 2),
             desc='Every 2 days some bone meal goes to the Lair Storage.',
             pieces=[P('BoneHumanSkullFullStatic', -460, 60, 30, yard=True)]),
        dict(bit=3, rank=2, name='Summoning Circle', cost=[('VoidSalts', 1), ('SoulGemLesserFilled', 1)], gold=200,
             effect=('upbuff', 0, [('Strong Bonds', 'ConjurationPM', 10)]),
             desc='A rug of sigils by the entrance. Rested here, summons and bound weapons are 10% stronger.',
             pieces=[P('RugRound03', -60, -120, 0, scale=0.8)]),
        dict(bit=4, rank=2, name='Altar of Recharging', cost=[('SoulGemCommon', 1), ('IngotGold', 1)], gold=200, effect=('station', 'recharge', 0),
             desc='Once a day, fully recharges the enchanted weapons you have equipped.',
             pieces=[P('HW_DominionAltar', 330, -330, 315, yard=True, scale=0.6)]),
        dict(bit=5, rank=2, name='Deadlands Brazier', cost=[('FireSalts', 1), ('IngotIron', 1)], gold=150, effect=None,
             desc='A brazier of Deadlands fire outside the pocket.',
             pieces=[P('WRBrazier01', 460, 120, 0, yard=True)]),
        dict(bit=6, rank=3, name='Grimoire Stand', cost=[('Leather01', 2), ('Ectoplasm', 2)], gold=250, effect=('station', 'study', SKILL['Conjuration']),
             desc='Read the grimoire once a day for Conjuration practice.',
             pieces=[P('HW_DominionGrimoire', -460, -280, 60, yard=True)]),
        dict(bit=7, rank=3, name='Brazier of Coldharbour', cost=[('FrostSalts', 1), ('IngotIron', 2)], gold=250,
             effect=('upbuff', 1, [('Coldharbour Flame', 'ResistFire', 15), ('Coldharbour Flame', 'ResistFrost', 15)]),
             desc='Rested here, you resist fire and frost 15%.',
             pieces=[P('WRBrazier01', -460, 230, 0, yard=True)]),
        dict(bit=8, rank=4, name='Soul Trap Sigils', cost=[('SoulGemGreater', 1), ('VoidSalts', 2)], gold=350, effect=('prov', [('SoulGemLesser', 1)], 4),
             desc='Every 4 days an empty lesser soul gem forms in the Lair Storage.',
             pieces=[P('GlazedCandlesStatic02', 460, 280, 0, yard=True)]),
        dict(bit=9, rank=4, name='Oblivion Obelisk', cost=[('DaedraHeart', 2)], gold=400, effect=None,
             desc='A dark obelisk behind the pocket.',
             pieces=[P('GiantObelisk01', 0, 540, 0, yard=True, scale=0.5)]),
        dict(bit=10, rank=5, name='Throne of Dominion', cost=[('IngotEbony', 2), ('DaedraHeart', 2)], gold=600,
             effect=('upbuff', 0, [('Strong Bonds', 'ConjurationPM', 15), ('Dominion', 'Magicka', 25)]),
             desc='Rested here, summons are 15% stronger and you have +25 Magicka.',
             pieces=[P('DLC2DarkElfThrone01', 370, 350, 225, yard=True, scale=0.8)]),
        dict(bit=11, rank=5, name='Black Soul Font', cost=[('SoulGemBlack', 1), ('Nightshade', 3)], gold=500, effect=('prov', [('SoulGemCommon', 1)], 5),
             desc='Every 5 days an empty common soul gem forms in the Lair Storage.',
             pieces=[P('HagravenBloodbowl01', -300, -420, 40, yard=True)]),
    ],
    quests=[
        dict(name='Bound in Service', start=0, steps=[
            ('cast', 'Conjuration', 10, 'The pocket answers to those who command. Cast 10 Conjuration spells.', 'Cast 10 Conjuration spells'),
            ('offer', [('SoulGemPettyFilled', 1), ('BoneMeal', 2)], 0, 'Feed the sigil a soul and bone.', 'Bring a filled Petty Soul Gem and 2 bone meal'),
            ('sleep', 1, 'Sleep in the pocket and let it learn you.', 'Sleep at the Pocket Lair')],
            done='The pocket knows its master.', reward=[('buff', 'ConjurationMod', 5, 'Bound in Service'), ('points', 10)]),
        dict(name='The Sigil Thief', start=1, steps=[
            ('kill', 'kw', 'ActorTypeDaedra', 5, 'A dremora stole a sigil from the pocket. Banish the daedra that hide it.', 'Banish 5 daedra'),
            ('unique', 'SigilThief', 'The thief fled into Tamriel. Follow its burning trail.', 'Banish the Sigil Thief'),
            ('offer', [('HW_TrophyConjuration', 1)], 0, 'Return the sigil to the altar.', 'Bring the Stolen Sigil to the Sigil Altar')],
            done='The sigil is home.', reward=[('buff', 'ResistFire', 20, 'Sigil Bound'), ('buff', 'ConjurationPM', 10, 'Sigil Bound')]),
        dict(name="Azura's Twilight", start=2, steps=[
            ('visit', ['ShrineofAzuraLocation'], 1, "Azura's priestess knows how to keep a soul from going to waste.", 'Visit the Shrine of Azura'),
            ('offer', [('SoulGemGreaterFilled', 1), ('VoidSalts', 1)], 0, 'She asked for a filled greater soul gem and void salts.', 'Bring a filled Greater Soul Gem and Void Salts'),
            ('wait', 1, 'Wait for twilight.', 'Wait a day')],
            done='Twilight lingers in the pocket.', reward=[('buff', 'MagickaRateMult', 15, 'Twilight'), ('prov', [('SoulGemLesser', 1)], 4)]),
        dict(name="The Necromancer's Grimoire", start=3, steps=[
            ('kill', 'fac', 'NecromancerFaction', 5, 'Necromancers have been copying your sigils. Stop five of them.', 'Defeat 5 necromancers'),
            ('unique', 'Grimoire', 'Their master carries the grimoire.', 'Defeat the Grimoire-Keeper'),
            ('offer', [('HW_TrophyConjuration2', 1)], 0, 'Lay the grimoire on the altar.', 'Bring the Black Grimoire to the Sigil Altar')],
            done='You keep the grimoire.', reward=[('buff', 'ConjurationMod', 10, 'Black Grimoire'), ('buff', 'Magicka', 15, 'Black Grimoire')]),
        dict(name='The Familiar', start=4, steps=[
            ('offer', [('DaedraHeart', 1), ('SoulGemGrandFilled', 1)], 0, 'Offer a daedra heart and a grand soul to bind a servant.', 'Bring a Daedra Heart and a filled Grand Soul Gem'),
            ('cast', 'Conjuration', 25, 'Hold the binding: cast 25 Conjuration spells.', 'Cast 25 Conjuration spells'),
            ('sleep', 1, 'Sleep while the binding sets.', 'Sleep at the Pocket Lair')],
            done='A dremora now serves the pocket.', reward=[('companion', 'Familiar'), ('buff', 'ConjurationPM', 10, 'Familiar Bond')]),
    ],
    uniques=dict(SigilThief=dict(base='EncDremoraMelee02', name='The Sigil Thief', scale=1.05, hp=1.5, trophy=0),
                 Grimoire=dict(base='LCharWarlockBossNecro', name='The Grimoire-Keeper', scale=1.0, hp=1.5, trophy=1)),
    trophies=[dict(edid='HW_TrophyConjuration', name='Stolen Sigil', model_of='SoulGemGrand', value=200),
              dict(edid='HW_TrophyConjuration2', name='Black Grimoire', model_of='HighPolyConjurationBook', value=200)],
    companion=dict(key='Familiar', base='EncDremoraMelee02', name='Bound Dremora', home=(-60, -60), heals=False),
    stations=[dict(edid='HW_DominionAltar', name='Altar of Recharging', model_of='DweClutterPedestal01', verb='Recharge'),
              dict(edid='HW_DominionGrimoire', name='Grimoire Stand', model_of='NorBookPedestal', verb='Read')],
))

# ===== 4. Dwemer Field Station (Dwemer lair) =====
SITES.append(dict(
    key='Dwemer', host='lair', host_index=3, title='Dwemer Field Station', short='Field Station', points='Salvage',
    base_buff=0x833, storage='lair',
    board=dict(edid='HW_SalvageBoard', name='Salvage Ledger', model_of='DweClutterPedestal01', verb='Hand in Salvage', at=P('HW_SalvageBoard', 0, -520, 0, yard=True)),
    tiers=['Field Camp', 'Survey Post', 'Workshop', 'Tonal Lab', 'Field Station', 'Lost City Outpost'],
    ranks=['Scavenger', 'Tinker', 'Artificer', 'Tonal Scholar', 'Arch-Artificer', 'Heir of the Deep Folk'],
    offer=[('DwarvenScrapMetal', 1, 1), ('DwarvenScrapBent', 1, 1), ('DwarvenScrapLever', 1, 1), ('DwarvenScrapLever02', 1, 1), ('DwarvenGyro', 1, 3),
           ('DwarvenCog', 1, 1), ('IngotDwarven', 1, 2), ('DwarvenOil', 2, 1), ('DwarvenCenturionDynamo', 1, 10)],
    kill_points=[('kw', 'ActorTypeDwarven', 1)],
    rank_buffs=[
        [('Steady Hammer', 'SmithingMod', 5)],
        [('Steady Hammer', 'SmithingMod', 8), ('Tonal Ward', 'ResistShock', 10)],
        [('Steady Hammer', 'SmithingMod', 10), ('Tonal Ward', 'ResistShock', 15), ('Dwemer Plate', 'HeavyArmorMod', 10)],
        [('Steady Hammer', 'SmithingMod', 12), ('Tonal Ward', 'ResistShock', 20), ('Dwemer Plate', 'HeavyArmorMod', 15), ('Fine Mechanisms', 'LockpickingMod', 15)],
        [('Steady Hammer', 'SmithingMod', 15), ('Tonal Ward', 'ResistShock', 25), ('Dwemer Plate', 'HeavyArmorMod', 20), ('Fine Mechanisms', 'LockpickingMod', 20)]],
    upgrades=[
        dict(bit=0, rank=1, name='Survey Lanterns', cost=[('DwarvenScrapMetal', 2)], gold=40, effect=None,
             desc='Dwemer lanterns light the yard.',
             pieces=[P('DweFloorLantern', -480, -250, 30, yard=True, scale=0.6), P('DweFloorLantern', 480, -250, 330, yard=True, scale=0.6)]),
        dict(bit=1, rank=1, name='Scrap Bin', cost=[('Firewood01', 2)], gold=40, effect=('prov', [('DwarvenScrapMetal', 1), ('DwarvenOil', 1)], 3),
             desc='Every 3 days a little scrap and Dwarven oil go to the Lair Storage.',
             pieces=[P('RockCartPile01', -500, 100, 90, yard=True, scale=0.8)]),
        dict(bit=2, rank=1, name='Gear Works', cost=[('DwarvenCog', 1)], gold=60, effect=None,
             desc='A turning gear assembly behind the station.',
             pieces=[P('DwePipeGearAssembly02', 0, 520, 0, z=60, yard=True)]),
        dict(bit=3, rank=2, name='Smelting Crucible', cost=[('IngotDwarven', 2), ('Firewood01', 3)], gold=200, effect=('station', 'transmute', 1),
             desc='Once a day, melt up to 5 pieces of large Dwemer scrap into Dwarven metal ingots.',
             pieces=[P('HW_SalvageCrucible', 500, 0, 270, yard=True)]),
        dict(bit=4, rank=2, name='Tonal Resonator', cost=[('DwarvenGyro', 1), ('IngotDwarven', 1)], gold=150,
             effect=('upbuff', 0, [('Resonator', 'ResistShock', 15)]), desc='Rested here, you resist shock 15%.',
             pieces=[P('DwePipeValve01', -500, -110, 90, yard=True)]),
        dict(bit=5, rank=2, name="Tinker's Bench", cost=[('IngotIron', 2), ('Leather01', 1)], gold=150,
             effect=('upbuff', 1, [("Tinker's Hands", 'SmithingMod', 10)]), desc='Rested here, you smith 10% better.',
             pieces=[P('DweFurnitureTableSqA01', 300, 470, 0, yard=True)]),
        dict(bit=6, rank=3, name='Lexicon Reader', cost=[('IngotDwarven', 3), ('GemSapphire', 1)], gold=300, effect=('station', 'study', SKILL['Smithing']),
             desc='Study a Dwemer lexicon once a day for Smithing practice.',
             pieces=[P('HW_SalvageLexicon', -300, 470, 180, yard=True)]),
        dict(bit=7, rank=3, name='Steam Vent', cost=[('DwarvenOil', 2), ('IngotDwarven', 2)], gold=250, effect=None,
             desc='A warm steam vent keeps the station dry.',
             pieces=[P('DwePipe1wayVent01', 430, 110, 270, z=60, yard=True, scale=0.8)]),
        dict(bit=8, rank=4, name='Automaton Dock', cost=[('DwarvenCenturionDynamo', 1), ('IngotDwarven', 4)], gold=400,
             effect=('upbuff', 2, [('Automaton Guard', 'DamageResist', 30)]), desc='A centurion bust watches the yard. Rested here, +30 armor rating.',
             pieces=[P('DweCenturionBust01', -480, 300, 120, z=60, yard=True)]),
        dict(bit=9, rank=4, name='Aetherial Lens', cost=[('GemSapphireFlawless', 1), ('IngotDwarven', 2)], gold=350, effect=None,
             desc='A small astrolabe turns slowly in the yard.',
             pieces=[P('DweAstrolabe', 470, -410, 300, yard=True, scale=0.6)]),
        dict(bit=10, rank=5, name='Heart Stone Engine', cost=[('DwarvenCenturionDynamo', 2), ('IngotEbony', 1)], gold=600,
             effect=('upbuff', 0, [('Resonator', 'ResistShock', 25), ('Heart Engine', 'StaminaRateMult', 20)]),
             desc='A boiler hums behind the station. Rested here, you resist shock 25% and regenerate Stamina 20% faster.',
             pieces=[P('DwePipeBoiler01', 0, 620, 0, yard=True, scale=0.6)]),
        dict(bit=11, rank=5, name='Deep Folk Vault', cost=[('IngotDwarven', 5), ('IngotGold', 2)], gold=500,
             effect=('prov', [('IngotDwarven', 1), ('DwarvenGyro', 1)], 5), desc='Every 5 days a Dwarven ingot and a gyro go to the Lair Storage.',
             pieces=[P('DweShelf01', -470, -410, 60, yard=True)]),
    ],
    quests=[
        dict(name='Spare Parts', start=0, steps=[
            ('offer', [('DwarvenScrapMetal', 3), ('DwarvenCog', 1)], 0, 'The station is missing parts. Bring scrap and a cog.', 'Bring 3 Dwarven scrap metal and a Dwarven cog'),
            ('kill', 'kw', 'ActorTypeDwarven', 3, 'Spares come cheapest from automatons that still move.', 'Break 3 Dwemer automatons'),
            ('sleep', 1, 'Sleep while the station runs in its new parts.', 'Sleep at the Field Station')],
            done='The station hums.', reward=[('buff', 'SmithingMod', 5, 'Spare Parts'), ('points', 10)]),
        dict(name='The Tonal Lexicon', start=1, steps=[
            ('visitkw', 'LocTypeDwarvenAutomatons', 1, 'A tonal lexicon could tune the station. Search a Dwemer ruin.', 'Enter a Dwemer ruin'),
            ('unique', 'Centurion', 'A rogue centurion carries a lexicon in its chest. Track its tremors.', 'Destroy the Rogue Centurion'),
            ('offer', [('HW_TrophyDwemer', 1)], 0, 'Fit the lexicon into the ledger.', 'Bring the Tonal Lexicon to the Salvage Ledger')],
            done='The station sings in tune.', reward=[('buff', 'ResistShock', 20, 'Tonal Tuning'), ('buff', 'HeavyArmorMod', 10, 'Tonal Tuning')]),
        dict(name="Zenithar's Bargain", start=2, steps=[
            ('visit', ['MarkarthLocation'], 1, 'The smiths of Markarth trade in Dwemer metal.', 'Visit Markarth'),
            ('offer', [('IngotDwarven', 3)], 500, 'Strike a bargain: Dwarven ingots and broken automatons for their secrets.', 'Bring 3 Dwarven metal ingots and break 10 Dwemer automatons'),
            ('build', 5, "Build the Tinker's Bench to use what you learned.", "Build the Tinker's Bench")],
            done='A good bargain.', reward=[('buff', 'SpeechcraftMod', 10, "Zenithar's Bargain"), ('prov', [('IngotDwarven', 1)], 3)]),
        dict(name='Deep Survey', start=3, steps=[
            ('visitkw', 'LocTypeDwarvenAutomatons', 3, 'Map three Dwemer ruins.', 'Survey 3 Dwemer ruins'),
            ('offer', [('DwarvenGyro', 2), ('GemSapphire', 1)], 0, 'Fit a survey lens.', 'Bring 2 Dwarven gyros and a flawed sapphire'),
            ('sleep', 1, 'Sleep on your notes.', 'Sleep at the Field Station')],
            done='The survey is complete.', reward=[('buff', 'LockpickingMod', 15, 'Deep Survey'), ('buff', 'CarryWeight', 25, 'Deep Survey')]),
        dict(name='The Spider Assistant', start=4, steps=[
            ('offer', [('DwarvenCenturionDynamo', 1), ('DwarvenGyro', 2)], 0, 'Rebuild a spider worker: a dynamo core and gyros.', 'Bring a Centurion Dynamo Core and 2 Dwarven gyros'),
            ('kill', 'kw', 'ActorTypeDwarven', 5, 'It needs parts only working automatons carry.', 'Break 5 more automatons'),
            ('sleep', 1, 'Let it wind up overnight.', 'Sleep at the Field Station')],
            done='A spider worker now tends the station.', reward=[('companion', 'Spider'), ('buff', 'SmithingMod', 5, 'Spider Assistant')]),
    ],
    uniques=dict(Centurion=dict(base='EncDwarvenCenturion01', name='Rogue Centurion', scale=1.0, hp=1.3, trophy=0)),
    trophies=[dict(edid='HW_TrophyDwemer', name='Tonal Lexicon', model_of='DwarvenGyro', value=250)],
    companion=dict(key='Spider', base='EncDwarvenSpider01', name='Spider Worker', home=(60, -60), heals=False),
    stations=[dict(edid='HW_SalvageCrucible', name='Smelting Crucible', model_of='DLC2DweClutterBrazierPed01', verb='Smelt'),
              dict(edid='HW_SalvageLexicon', name='Lexicon Reader', model_of='DweClutterPedestal01', verb='Study')],
))

# ===== 5. War Camp =====
SITES.append(dict(
    key='War', host='camp', host_index=1, title='War Camp', short='War Camp', points='Renown',
    base_buff=0xE21, storage='chest',
    board=dict(edid='HW_RenownBoard', name='Muster Roll', model_of='Clutter\\Common\\CommonCounterHanger01.nif', verb='Read the Roll', at=P('HW_RenownBoard', 400, 40, 270)),
    chest=dict(edid='HW_WarChest', name='War Chest', model_of='NobleChest01'),
    tiers=['Bivouac', 'Picket Line', 'Fortified Camp', 'Stockade', 'Garrison', "Warlord's Hold"],
    ranks=['Sellsword', 'Sergeant', 'Captain', 'Commander', 'Marshal', 'Warlord'],
    offer=[('IngotIron', 1, 1), ('IngotSteel', 1, 2), ('IngotCorundum', 1, 2), ('IngotOrichalcum', 1, 3), ('IngotEbony', 1, 5),
           ('Leather01', 1, 1), ('LeatherStrips', 4, 1), ('Firewood01', 5, 1)],
    kill_points=[('fac', 'BanditFaction', 1), ('fac', 'ForswornFaction', 1)],
    rank_buffs=[
        [('Drill', 'AttackDamageMult', 5)],
        [('Drill', 'AttackDamageMult', 8), ('Shield Wall', 'BlockMod', 10)],
        [('Drill', 'AttackDamageMult', 10), ('Shield Wall', 'BlockMod', 15), ('Iron Hide', 'DamageResist', 30)],
        [('Drill', 'AttackDamageMult', 12), ('Shield Wall', 'BlockMod', 20), ('Iron Hide', 'DamageResist', 45), ('Second Wind', 'StaminaRateMult', 15)],
        [('Drill', 'AttackDamageMult', 15), ('Shield Wall', 'BlockMod', 25), ('Iron Hide', 'DamageResist', 60), ('Second Wind', 'StaminaRateMult', 20)]],
    upgrades=[
        dict(bit=0, rank=1, name='War Banners', cost=[('Leather01', 1), ('Firewood01', 2)], gold=60, effect=None,
             desc='Banners at the corners of the camp.',
             pieces=[P('CivilWarBanner01', -540, 260, 90, scale=0.6), P('CivilWarBanner01', 540, 260, 270, scale=0.6)]),
        dict(bit=1, rank=1, name='Weapon Racks', cost=[('Firewood01', 3), ('IngotIron', 1)], gold=60, effect=None,
             desc='Weapon racks by the forge.',
             pieces=[P('WeaponRackMid', -540, 80, 90), P('WeaponRackMid', -540, 130, 90)]),
        dict(bit=2, rank=1, name='War Chest', cost=[('Firewood01', 2), ('IngotIron', 1)], gold=50, effect=('chest',),
             desc='A chest that packs up with the camp kit. Provisions go here.',
             pieces=[P('HW_WarChest', 430, 140, 270)]),
        dict(bit=3, rank=2, name='Archery Butts', cost=[('Firewood01', 3), ('Leather01', 1)], gold=100,
             effect=('upbuff', 0, [('Range Drill', 'MarksmanMod', 10)]), desc='Rested here, bows do 10% more damage.',
             pieces=[P('ArcheryTarget', 520, -100, 270), P('ArcheryTarget', 520, -20, 270)]),
        dict(bit=4, rank=2, name='Field Kitchen', cost=[('Firewood01', 4), ('IngotIron', 1)], gold=120,
             effect=('prov', [('FoodBread01A', 1), ('FoodSalmonCooked', 1)], 2), desc='Every 2 days bread and a hot meal go to the war chest.',
             pieces=[P('CommonTableSquare01', -360, -290, 30)]),
        dict(bit=5, rank=2, name='Sparring Ring', cost=[('Firewood01', 4)], gold=100,
             effect=('upbuff', 1, [('Sparring', 'OneHandedMod', 10), ('Sparring', 'TwoHandedMod', 10)]),
             desc='A trampled ring of hay. Rested here, melee weapons do 10% more damage.',
             pieces=[P('HayMound01', 380, -380, 30)]),
        dict(bit=6, rank=3, name="Tactician's Table", cost=[('Leather01', 2), ('IngotSteel', 1)], gold=250, effect=('station', 'study', SKILL['Block']),
             desc='Plan a campaign once a day for Block practice.',
             pieces=[P('HW_RenownTactics', 0, -540, 0)]),
        dict(bit=7, rank=3, name='Palisade', cost=[('Firewood01', 8)], gold=200, effect=None,
             desc='Sharpened stakes along the camp edge.',
             pieces=[P('TrapWoodSpikeBed01', -470, -120, 90, scale=0.5), P('TrapWoodSpikeBed01', 480, 160, 270, scale=0.5)]),
        dict(bit=8, rank=4, name="Armorer's Stand", cost=[('IngotSteel', 3), ('Leather01', 2)], gold=300,
             effect=('upbuff', 2, [("Armorer's Care", 'HeavyArmorMod', 10), ("Armorer's Care", 'LightArmorMod', 10)]),
             desc='Rested here, armor protects 10% better.',
             pieces=[P('BYOHBYOHMannequinBase01', -440, -350, 40)]),
        dict(bit=9, rank=4, name='Watch Fire', cost=[('Firewood01', 6), ('IngotIron', 2)], gold=250, effect=None,
             desc='A tall brazier keeps watch at night.',
             pieces=[P('WRBrazier01', 250, 420, 0)]),
        dict(bit=10, rank=5, name="Warlord's Standard", cost=[('IngotEbony', 1), ('Leather01', 3)], gold=500,
             effect=('upbuff', 0, [('Range Drill', 'MarksmanMod', 10), ("Warlord's Standard", 'Health', 25)]), desc='Rested here, +25 Health.',
             pieces=[P('CivilWarBanner02', -280, 420, 0, scale=0.7)]),
        dict(bit=11, rank=5, name='Veteran Barracks', cost=[('Leather01', 4), ('Firewood01', 8)], gold=500, effect=('heal_followers',),
             desc='A rack of spare kit for your companions. Followers who sleep with you here wake healed.',
             pieces=[P('WeaponRackMid', 440, 250, 270)]),
    ],
    quests=[
        dict(name='Clear the Roads', start=0, steps=[
            ('kill', 'fac', 'BanditFaction', 5, 'The roads near camp are thick with bandits. Thin them out.', 'Defeat 5 bandits'),
            ('offer', [('IngotIron', 2)], 0, 'Turn their weapons into ingots for the forge.', 'Bring 2 iron ingots to the Muster Roll'),
            ('sleep', 1, 'Rest with the camp.', 'Sleep at the War Camp')],
            done='The roads are safer.', reward=[('buff', 'OneHandedMod', 5, 'Road Warden'), ('points', 10)]),
        dict(name="The Warlord's Banner", start=1, steps=[
            ('kill', 'fac', 'BanditFaction', 5, 'A bandit warlord flies a stolen war banner. Draw him out.', 'Defeat 5 more bandits'),
            ('unique', 'Warlord', 'His raiders left a trail.', 'Defeat the Bandit Warlord'),
            ('offer', [('HW_TrophyWar', 1)], 0, 'Hang his banner on the muster roll.', "Bring the Warlord's Banner to the Muster Roll")],
            done='The banner flies over your camp now.', reward=[('buff', 'AttackDamageMult', 5, 'Captured Banner'), ('buff', 'Stamina', 20, 'Captured Banner')]),
        dict(name="The Old Soldier's Map", start=2, steps=[
            ('visitkw', 'LocTypeMilitaryFort', 3, 'An old map marks the forts of the Reach and beyond. Scout three.', 'Scout 3 forts'),
            ('offer', [('IngotSteel', 2), ('Leather01', 1)], 0, 'Draw a proper campaign map.', 'Bring 2 steel ingots and a leather'),
            ('build', 6, "Build the Tactician's Table.", "Build the Tactician's Table")],
            done='The map is pinned to the table.', reward=[('buff', 'BlockMod', 10, 'Campaigner'), ('buff', 'CarryWeight', 25, 'Campaigner')]),
        dict(name='Steel and Sinew', start=3, steps=[
            ('hits', 100, 'Train hard: 100 hits on the dummy.', 'Land 100 hits on the training dummy'),
            ('kill', 'fac', 'ForswornFaction', 5, 'Test yourself against the Forsworn.', 'Defeat 5 Forsworn'),
            ('sleep', 1, 'Rest your sore arms.', 'Sleep at the War Camp')],
            done='You are harder than you were.', reward=[('buff', 'TwoHandedMod', 10, 'Steel and Sinew'), ('buff', 'StaminaRateMult', 15, 'Steel and Sinew')]),
        dict(name='The Recruit', start=4, steps=[
            ('hits', 50, 'A young recruit asks to train with you. Show her: 50 hits on the dummy.', 'Land 50 hits on the training dummy'),
            ('offer', [('IngotSteel', 2), ('Leather01', 2)], 0, 'Kit her out.', 'Bring 2 steel ingots and 2 leathers'),
            ('sleep', 1, 'Rest before her first campaign.', 'Sleep at the War Camp')],
            done='The recruit joins your camp.', reward=[('companion', 'Recruit'), ('buff', 'DamageResist', 20, 'Shield-Sister')]),
    ],
    uniques=dict(Warlord=dict(base='LCharBanditBoss', name='The Bandit Warlord', scale=1.05, hp=1.6, trophy=0)),
    trophies=[dict(edid='HW_TrophyWar', name="Warlord's Banner", model_of='Leather01', value=150)],
    companion=dict(key='Recruit', base='WEAdventurerWarriorNordF', name='Recruit Hilde', home=(250, -330), heals=False),
    stations=[dict(edid='HW_RenownTactics', name="Tactician's Table", model_of='CommonTableSquare01', verb='Plan')],
))

# ===== 6. Night Roost =====
SITES.append(dict(
    key='Roost', host='camp', host_index=2, title='Night Roost', short='Roost', points='Blood Tithe',
    base_buff=0xE22, storage='chest',
    board=dict(edid='HW_TitheBoard', name='Blood Altar', model_of='RuinsAltar', verb='Pay the Tithe', at=P('HW_TitheBoard', 0, -330, 0, scale=0.5)),
    chest=dict(edid='HW_RoostChest', name='Crypt Chest', model_of='NobleChest01'),
    tiers=['Hidden Roost', 'Shadowed Den', 'Crypt Hollow', 'Blood Court', 'Night Manor', 'Court of the Old Blood'],
    ranks=['Fledgling', 'Stalker', 'Night-Blooded', 'Shadow Courtier', 'Elder of the Roost', 'Lord of the Night'],
    offer=[('HumanFlesh', 1, 2), ('HumanHeart', 1, 4), ('vampireDust', 1, 3), ('Nightshade', 2, 1), ('deathBell', 2, 1),
           ('MoonSugar', 2, 1), ('BoneMeal', 3, 1), ('SoulGemBlackFilled', 1, 8)],
    kill_points=[('fac', 'VigilantOfStendarrFaction', 2), ('fac', 'VampireFaction', 1)],
    rank_buffs=[
        [('Night Stalker', 'SneakMod', 5)],
        [('Night Stalker', 'SneakMod', 8), ('Cold Blood', 'ResistFrost', 15)],
        [('Night Stalker', 'SneakMod', 12), ('Cold Blood', 'ResistFrost', 20), ('Mesmer', 'IllusionMod', 10)],
        [('Night Stalker', 'SneakMod', 15), ('Cold Blood', 'ResistFrost', 25), ('Mesmer', 'IllusionMod', 12), ('Dark Gift', 'Magicka', 20)],
        [('Night Stalker', 'SneakMod', 20), ('Cold Blood', 'ResistFrost', 30), ('Mesmer', 'IllusionMod', 15), ('Dark Gift', 'Magicka', 30)]],
    upgrades=[
        dict(bit=0, rank=1, name='Grave Candles', cost=[('BoneMeal', 2)], gold=40, effect=None,
             desc='Candles flicker among the stones.',
             pieces=[P('GlazedCandlesStatic02', -330, -60, 0), P('GlazedCandlesStatic02', 330, -60, 0)]),
        dict(bit=1, rank=1, name='Crypt Chest', cost=[('Firewood01', 2), ('IngotIron', 1)], gold=50, effect=('chest',),
             desc='A chest that packs up with the roost kit. Provisions go here.',
             pieces=[P('HW_RoostChest', 210, 330, 180)]),
        dict(bit=2, rank=1, name='Nightshade Bed', cost=[('Nightshade', 2)], gold=50, effect=('prov', [('Nightshade', 1), ('deathBell', 1)], 2),
             desc='Every 2 days some nightshade and deathbell go to the crypt chest.',
             pieces=[P('HHBigPlanter01', -330, 320, 0)]),
        dict(bit=3, rank=2, name='Bat Roosts', cost=[('Firewood01', 3)], gold=100, effect=('upbuff', 0, [('Night Wings', 'SpeedMult', 5)]),
             desc='Rested here, you move 5% faster.',
             pieces=[P('WerewolfHeadSpike1', -440, 250, 0, scale=0.8)]),
        dict(bit=4, rank=2, name='Blood Font', cost=[('IngotSilver', 1), ('HumanHeart', 1)], gold=200, effect=('station', 'cure', 1),
             desc='Drink to restore Health and Magicka (once an hour).',
             pieces=[P('HW_TitheFont', 215, -330, 0)]),  # 0.23.0: x 200 touched the camp kit
        dict(bit=5, rank=2, name='Shrouded Tapestry', cost=[('Leather01', 2)], gold=120, effect=('upbuff', 1, [('Shroud', 'SneakMod', 10)]),
             desc='A tapestry over the back of the tent. Rested here, you sneak 10% better.',
             pieces=[P('SOVTapestry01', 0, 430, 0, z=270, scale=0.8)]),
        dict(bit=6, rank=3, name="Mesmer's Mirror", cost=[('IngotSilver', 2), ('GemAmethyst', 1)], gold=250, effect=('station', 'study', SKILL['Illusion']),
             desc='Practice your gaze once a day for Illusion practice.',
             pieces=[P('HW_TitheMirror', 420, -150, 270)]),
        dict(bit=7, rank=3, name='Bone Garden', cost=[('BoneMeal', 5)], gold=200, effect=None,
             desc='Skulls on stakes ring the roost.',
             pieces=[P('WerewolfHeadSpike2', 440, 250, 0, scale=0.8), P('WerewolfHeadSpike3', -440, -250, 0, scale=0.8)]),
        dict(bit=8, rank=4, name='Grand Coffin', cost=[('IngotGold', 1), ('Leather01', 2)], gold=350,
             effect=('upbuff', 2, [('Deep Slumber', 'HealRateMult', 25)]), desc='Rested here, you regenerate Health 25% faster.',
             pieces=[P('VampireCoffin01', -450, 20, 90)]),
        dict(bit=9, rank=4, name='Moonlit Braziers', cost=[('FireSalts', 1), ('IngotIron', 2)], gold=250, effect=None,
             desc='Pale braziers either side of the altar.',
             pieces=[P('ImpBrazier01', 300, -330, 0), P('ImpBrazier01', -200, -330, 0)]),
        dict(bit=10, rank=5, name='Throne of the Old Blood', cost=[('IngotEbony', 1), ('HumanHeart', 2)], gold=600,
             effect=('upbuff', 0, [('Night Wings', 'SpeedMult', 5), ('Old Blood', 'Health', 25), ('Old Blood', 'ResistDisease', 100)]),
             desc='Rested here, +25 Health and immunity to disease.',
             pieces=[P('NorThroneSTATIC', 0, 520, 180)]),
        dict(bit=11, rank=5, name='Blood Cellar', cost=[('IngotSilver', 2), ('vampireDust', 2)], gold=500,
             effect=('prov', [('vampireDust', 1), ('HumanFlesh', 1)], 5), desc='Every 5 days vampire dust and flesh go to the crypt chest.',
             pieces=[P('Barrel02Static', 440, 110, 0), P('Barrel02Static', 470, 50, 0)]),
    ],
    quests=[
        dict(name='Hunters of the Night', start=0, steps=[
            ('kill', 'fac', 'VigilantOfStendarrFaction', 3, 'Vigilants are hunting the roost. Deal with them first.', 'Defeat 3 Vigilants of Stendarr'),
            ('offer', [('Nightshade', 2), ('deathBell', 2)], 0, 'Lay a warding of nightshade and deathbell.', 'Bring 2 nightshade and 2 deathbell'),
            ('sleep', 1, 'Sleep the day away in the roost.', 'Sleep at the Night Roost')],
            done='The roost is quiet.', reward=[('buff', 'SneakMod', 5, 'Hunter Hunted'), ('points', 10)]),
        dict(name='The Old Blood', start=1, steps=[
            ('offer', [('vampireDust', 2)], 0, 'An elder sleeps somewhere in the wild. Vampire dust will show the way.', 'Bring 2 vampire dust'),
            ('unique', 'Elder', 'Follow the blood trail.', 'Destroy the Elder Vampire'),
            ('offer', [('HW_TrophyRoost', 1)], 0, 'Pour its blood on the altar.', 'Bring the Ancient Blood to the Blood Altar')],
            done='The old blood is yours.', reward=[('buff', 'ResistFrost', 20, 'Old Blood'), ('buff', 'Magicka', 20, 'Old Blood')]),
        dict(name='Moonless Night', start=2, steps=[
            ('visit', ['BloodletThroneLocation', 'MovarthsLairLocation', 'DLC1VampireCastleLocation'], 1, 'Old vampire courts held their rites in hidden halls. Find one.', 'Visit an old vampire court'),
            ('offer', [('MoonSugar', 2), ('SoulGemBlackFilled', 1)], 0, 'A moonless rite needs moon sugar and a black soul.', 'Bring 2 moon sugar and a filled Black Soul Gem'),
            ('wait', 1, 'Wait for the moonless night.', 'Wait a day')],
            done='The rite is done.', reward=[('buff', 'IllusionMod', 10, 'Moonless'), ('buff', 'MagickaRateMult', 15, 'Moonless')]),
        dict(name='The Bone Garden', start=3, steps=[
            ('kill', 'fac', 'VampireFaction', 5, 'Rival vampires prowl your hunting ground.', 'Destroy 5 rival vampires'),
            ('build', 7, 'Plant their bones in a garden.', 'Build the Bone Garden'),
            ('sleep', 1, 'Sleep among the bones.', 'Sleep at the Night Roost')],
            done='Rivals keep away now.', reward=[('buff', 'DamageResist', 25, 'Bone Garden'), ('prov', [('BoneMeal', 2)], 3)]),
        dict(name='The Thrall', start=4, steps=[
            ('offer', [('HumanHeart', 1), ('HumanFlesh', 2)], 0, 'A lost soul offers you his service. Seal it in blood.', 'Bring a human heart and 2 human flesh'),
            ('cast', 'Illusion', 15, 'Bind his will: cast 15 Illusion spells.', 'Cast 15 Illusion spells'),
            ('sleep', 1, 'Sleep while he keeps watch.', 'Sleep at the Night Roost')],
            done='The thrall serves the roost.', reward=[('companion', 'Thrall'), ('buff', 'SneakMod', 5, 'Thrall Watch')]),
    ],
    uniques=dict(Elder=dict(base='LCharVampireBoss', name='The Elder Vampire', scale=1.05, hp=1.5, trophy=0)),
    trophies=[dict(edid='HW_TrophyRoost', name='Ancient Blood', model_of='DLC1BloodChaliceActivatorFull', value=200)],
    companion=dict(key='Thrall', base='WERJ07Thrall', name='Thrall Edric', home=(-250, -150), heals=False),
    stations=[dict(edid='HW_TitheFont', name='Blood Font', model_of='HagravenBloodbowl01', verb='Drink'),
              dict(edid='HW_TitheMirror', name="Mesmer's Mirror", model_of='NobleWashBasin01', verb='Gaze')],
))

# ===== 7. Nomad's Caravan =====
SITES.append(dict(
    key='Caravan', host='camp', host_index=3, title="Nomad's Caravan", short='Caravan', points='Fortune',
    base_buff=SHARED, storage='trunk',
    board=dict(edid='HW_FortuneBoard', name="Trader's Ledger", model_of='SMarketStall03', verb='Settle Accounts', at=P('HW_FortuneBoard', 430, 50, 270)),
    tiers=["Peddler's Cart", 'Trade Caravan', 'Merchant Train', 'Market Caravan', 'Grand Caravan', 'Caravan of the Sands'],
    ranks=['Peddler', 'Trader', 'Merchant', 'Caravan Master', 'Merchant Prince', 'Lord of the Roads'],
    offer=[('Gold001', 100, 1), ('GemGarnet', 1, 1), ('GemAmethyst', 1, 1), ('GemRuby', 1, 2), ('GemSapphire', 1, 2),
           ('GemEmerald', 1, 3), ('GemDiamond', 1, 4), ('IngotGold', 1, 2), ('IngotSilver', 1, 1), ('SaltPile', 5, 1)],
    kill_points=[], trip_points=3,
    rank_buffs=[
        [('Silver Tongue', 'SpeechcraftMod', 5)],
        [('Silver Tongue', 'SpeechcraftMod', 8), ('Pack Mule', 'CarryWeight', 25)],
        [('Silver Tongue', 'SpeechcraftMod', 10), ('Pack Mule', 'CarryWeight', 40), ('Road Legs', 'StaminaRateMult', 15)],
        [('Silver Tongue', 'SpeechcraftMod', 12), ('Pack Mule', 'CarryWeight', 50), ('Road Legs', 'StaminaRateMult', 20), ('Light Fingers', 'PickpocketMod', 10)],
        [('Silver Tongue', 'SpeechcraftMod', 15), ('Pack Mule', 'CarryWeight', 75), ('Road Legs', 'StaminaRateMult', 25), ('Light Fingers', 'PickpocketMod', 15)]],
    upgrades=[
        dict(bit=0, rank=1, name='Lantern Posts', cost=[('Firewood01', 2), ('IngotIron', 1)], gold=40, effect=None,
             desc='Lanterns hung around the wagon circle.',
             pieces=[P('Lantern', -420, 0, 0, z=0), P('Lantern', 380, -300, 0, z=0)]),
        dict(bit=1, rank=1, name='Spice Crates', cost=[('Firewood01', 2)], gold=60, effect=('prov', [('SaltPile', 2), ('Wheat', 1)], 2),
             desc='Every 2 days salt and grain go to the caravan trunk.',
             pieces=[P('CommonCrate01', 500, 260, 20), P('CommonCrate02', 470, 340, 340)]),
        dict(bit=2, rank=1, name='Road Shrine of Zenithar', cost=[('IngotIron', 1)], gold=80, effect=None,
             desc='A small shrine to the god of trade.',
             pieces=[P('ShrineofZenithar', -560, 60, 90)]),
        dict(bit=3, rank=2, name='Market Stall', cost=[('Firewood01', 4), ('Leather01', 1)], gold=200, effect=('station', 'trade', 0),
             desc='Sell loot at the stall: once a day, sell up to 500 gold of goods at 60% of value.',
             pieces=[P('HW_FortuneStall', 460, -170, 270)]),
        dict(bit=4, rank=2, name='Pack Mule Harness', cost=[('Leather01', 2), ('LeatherStrips', 4)], gold=150,
             effect=('upbuff', 0, [('Harness', 'CarryWeight', 25)]), desc='A handcart rigged for a mule. Rested here, +25 carry weight.',
             pieces=[P('HandCart01', -500, -150, 60)]),
        dict(bit=5, rank=2, name='Strongbox', cost=[('IngotIron', 2)], gold=150, effect=('prov', [('Gold001', 25)], 1),
             desc='Interest: every day 25 gold goes to the caravan trunk.',
             pieces=[P('StrongBox', 50, 110, 15, z=63)]),
        dict(bit=6, rank=3, name="Haggler's Table", cost=[('Firewood01', 3), ('IngotSilver', 1)], gold=250, effect=('station', 'study', SKILL['Speech']),
             desc='Rehearse your patter once a day for Speech practice.',
             pieces=[P('HW_FortuneTable', -420, 330, 150)]),
        dict(bit=7, rank=3, name="Zenithar's Favor", cost=[('IngotGold', 1)], gold=250, effect=('upbuff', 1, [("Zenithar's Favor", 'SpeechcraftMod', 10)]),
             desc='Gild the road shrine. Rested here, prices are better (Speech +10).', pieces=[]),
        dict(bit=8, rank=4, name='Second Wagon', cost=[('Firewood01', 8), ('IngotIron', 2)], gold=400, effect=None,
             desc='A second wagon joins the train.',
             pieces=[P('VendorCartStatic01', -470, -400, 60, z=40)]),
        dict(bit=9, rank=4, name="Guards' Fire", cost=[('Firewood01', 6)], gold=250, effect=('upbuff', 2, [('Guarded Road', 'DamageResist', 25)]),
             desc='A second fire for the caravan guards. Rested here, +25 armor rating.',
             pieces=[P('Campfire01Off', 330, -440, 0)]),
        dict(bit=10, rank=5, name='Silk Pavilion', cost=[('Leather01', 4), ('IngotGold', 1)], gold=600,
             effect=('upbuff', 0, [('Harness', 'CarryWeight', 50), ('Silk Pavilion', 'HealRateMult', 20)]), desc='A silk-hung stall. Rested here, +50 carry weight and faster healing.',
             pieces=[P('SMarketStall01', -150, 420, 200)]),
        dict(bit=11, rank=5, name="Factor's Office", cost=[('IngotGold', 2), ('GemEmeraldFlawless', 1)], gold=500,
             effect=('prov', [('Gold001', 100)], 3), desc='Every 3 days 100 gold of trade profit goes to the caravan trunk.',
             pieces=[P('NobleChestDrawers01', 260, 480, 180)]),
    ],
    quests=[
        dict(name='The Long Road', start=0, steps=[
            ('visitkw', 'LocTypeCity', 3, 'A caravan lives by its routes. Visit three of the great cities.', 'Visit 3 cities'),
            ('trips', 1, 'Travel with the caravan.', 'Travel with the caravan once'),
            ('sleep', 1, 'Rest at the wagons.', 'Sleep at the caravan')],
            done='The roads know your wheels.', reward=[('buff', 'StaminaRateMult', 10, 'Long Road'), ('points', 10)]),
        dict(name='The Bandit Toll', start=1, steps=[
            ('kill', 'fac', 'BanditFaction', 5, 'Bandits keep demanding tolls on your route.', 'Defeat 5 bandits'),
            ('unique', 'Tollkeeper', 'Their tollkeeper hides off the road.', 'Defeat the Tollkeeper'),
            ('offer', [('HW_TrophyCaravan', 1)], 0, 'Return the toll purse to your ledger.', "Bring the Toll Purse to the Trader's Ledger")],
            done='No more tolls.', reward=[('buff', 'OneHandedMod', 10, 'Toll-Breaker'), ('buff', 'CarryWeight', 25, 'Toll-Breaker')]),
        dict(name='Ledger of Debts', start=2, steps=[
            ('visitkw', 'LocTypeInn', 3, 'Three innkeepers owe the caravan money. Call on them.', 'Visit 3 inns'),
            ('offer', [], 300, 'Square the books: the roads must be safe before the debts are paid.', "Clear the roads: defeat 6 bandits in the open, then report to the Trader's Ledger"),
            ('trips', 2, 'Travel twice more.', 'Travel with the caravan twice')],
            done='Accounts settled.', reward=[('buff', 'SpeechcraftMod', 10, 'Good Credit'), ('prov', [('Gold001', 50)], 3)]),
        dict(name='The Strongbox', start=3, steps=[
            ('build', 5, 'Build a strongbox for the profits.', 'Build the Strongbox'),
            ('offer', [('GemRuby', 1), ('GemSapphire', 1), ('GemEmerald', 1)], 500, 'Stock it with gems, and make the roads safe for it.', 'Bring a ruby, a sapphire and an emerald, and defeat 10 bandits in the open'),
            ('wait', 3, 'Let the interest pile up.', 'Wait 3 days')],
            done='The strongbox pays.', reward=[('buff', 'PickpocketMod', 10, 'Deep Pockets'), ('prov', [('Gold001', 100)], 5)]),
        dict(name='The Factor', start=4, steps=[
            ('trips', 3, 'A factor will join if you prove the routes. Travel three more times.', 'Travel with the caravan 3 times'),
            ('offer', [], 1000, 'Stake her first trade: a road cleared end to end.', "Clear her trade road: defeat 20 bandits in the open, then report to the Trader's Ledger"),
            ('sleep', 1, 'Rest at the wagons.', 'Sleep at the caravan')],
            done='The factor joins the caravan.', reward=[('companion', 'Factor'), ('buff', 'SpeechcraftMod', 5, "Factor's Advice")]),
    ],
    uniques=dict(Tollkeeper=dict(base='LCharBanditBoss', name='The Tollkeeper', scale=1.0, hp=1.5, trophy=0)),
    trophies=[dict(edid='HW_TrophyCaravan', name='Toll Purse', model_of='StrongBox', value=200)],
    companion=dict(key='Factor', base='WEMerchantMiscFemaleCommoner', name='Factor Saadia', home=(120, 60), heals=False),
    stations=[dict(edid='HW_FortuneStall', name='Market Stall', model_of='SMarketStall02', verb='Trade'),
              dict(edid='HW_FortuneTable', name="Haggler's Table", model_of='CommonTableSquare01', verb='Rehearse')],
))

# ===== 8. Elemental Forgecamp (Destruction lair, 0.20.0: from a lair heart at an Arcane Camp) =====
SITES.append(dict(
    key='Destruction', host='lair', host_index=4, title='Elemental Forgecamp', short='Forgecamp', points='Embers',
    base_buff=0x834, storage='lair',
    board=dict(edid='HW_EmberBoard', name='Ember Ledger', model_of='WRBrazierBowl01', verb='Feed the Embers', at=P('HW_EmberBoard', 330, -480, 0, yard=True)),
    tiers=['Cinder Ring', 'Kindling Post', 'Ember Hall', 'Forgecamp', 'Crucible of Storms', 'Heart of the Three Flames'],
    ranks=['Kindler', 'Flamecaller', 'Frostbinder', 'Stormcaller', 'Elementalist', 'Master of the Three Flames'],
    offer=[('FireSalts', 1, 3), ('FrostSalts', 1, 3), ('VoidSalts', 1, 4), ('SoulGemPettyFilled', 1, 1), ('SoulGemLesserFilled', 1, 2),
           ('DragonsTongue', 2, 1), ('Firewood01', 5, 1)],
    kill_points=[('fac', 'WarlockFaction', 1), ('kw', 'ActorTypeDaedra', 1)],
    rank_buffs=[
        [('Kindled Focus', 'DestructionMod', 5)],
        [('Kindled Focus', 'DestructionMod', 8), ('Ember Skin', 'ResistFire', 10)],
        [('Kindled Focus', 'DestructionMod', 10), ('Ember Skin', 'ResistFire', 15), ('Rime Skin', 'ResistFrost', 15)],
        [('Kindled Focus', 'DestructionMod', 12), ('Ember Skin', 'ResistFire', 20), ('Rime Skin', 'ResistFrost', 20), ('Storm Skin', 'ResistShock', 15)],
        [('Kindled Focus', 'DestructionMod', 15), ('Ember Skin', 'ResistFire', 25), ('Rime Skin', 'ResistFrost', 25), ('Storm Skin', 'ResistShock', 25)]],
    upgrades=[
        dict(bit=0, rank=1, name='Ember Braziers', cost=[('IngotIron', 1), ('Firewood01', 2)], gold=50, effect=None,
             desc='Two braziers burn in the yard.',
             pieces=[P('ImpBrazier01', -480, -230, 0, yard=True, scale=0.6), P('ImpBrazier01', 480, -230, 0, yard=True, scale=0.6)]),
        dict(bit=1, rank=1, name='Salt Cellar', cost=[('Firewood01', 2)], gold=60, effect=('prov', [('FireSalts', 1)], 3),
             desc='Every 3 days a little fire salt goes to the Lair Storage.',
             pieces=[P('Barrel02Static', -500, 100, 0, yard=True)]),
        dict(bit=2, rank=1, name='Frost Trough', cost=[('IngotIron', 2)], gold=60, effect=('upbuff', 0, [('Frost Trough', 'ResistFrost', 15)]),
             desc='A basin of meltwater. Rested here, you resist frost 15%.',
             pieces=[P('NobleWashBasin01', 500, 100, 270, yard=True)]),
        dict(bit=3, rank=2, name='Elemental Crucible', cost=[('IngotIron', 2), ('FireSalts', 1)], gold=200, effect=('station', 'transmute', 0),
             desc='Once a day, refine up to 3 ores in elemental fire (iron to silver, silver to gold).',
             pieces=[P('HW_EmberCrucible', 500, -20, 270, yard=True)]),
        dict(bit=4, rank=2, name='Kindling Rack', cost=[('Firewood01', 4), ('FireSalts', 1)], gold=150,
             effect=('upbuff', 1, [('Kindled Hands', 'DestructionPM', 10)]), desc='Rested here, Destruction spells are 10% stronger.',
             pieces=[P('FirewoodPileSmall01', -500, -40, 90, yard=True)]),
        dict(bit=5, rank=2, name='Ash Garden', cost=[('Firewood01', 2), ('SaltPile', 2)], gold=120, effect=('prov', [('DragonsTongue', 1), ('FireSalts', 1)], 4),
             desc="Planters of dragon's tongue in warm ash. Every 4 days a flower and fire salt go to the Lair Storage.",
             pieces=[P('HHBigPlanter01', -300, 500, 0, yard=True)]),
        dict(bit=6, rank=3, name='Ember Codex', cost=[('IngotIron', 2), ('Leather01', 1)], gold=250, effect=('station', 'study', SKILL['Destruction']),
             desc='Read the Ember Codex once a day for Destruction practice.',
             pieces=[P('HW_EmberCodex', 300, 500, 180, yard=True)]),
        dict(bit=7, rank=3, name='Stormrod', cost=[('ingotSilver', 2), ('VoidSalts', 1)], gold=250,
             effect=('upbuff', 2, [('Stormrod', 'ResistShock', 20)]), desc='A tall stone that draws the lightning. Rested here, you resist shock 20%.',
             pieces=[P('GiantObeliskBlue01', 0, 560, 0, yard=True, scale=0.35)]),
        dict(bit=8, rank=4, name='Cooling Cots', cost=[('Leather01', 3), ('Firewood01', 4)], gold=300, effect=('heal_followers',),
             desc='Spare bedding by the trough. Followers who sleep with you here wake healed.',
             pieces=[P('PeltFloor03', -470, 320, 30, yard=True, scale=0.8)]),
        dict(bit=9, rank=4, name='Storm Lanterns', cost=[('IngotIron', 3), ('VoidSalts', 1)], gold=300, effect=None,
             desc='Tall braziers mark the way up the stairs.',
             pieces=[P('SOVBrazier01', -246, -452, 0, yard=True, scale=0.45), P('SOVBrazier01', 246, -452, 0, yard=True, scale=0.45)]),
        dict(bit=10, rank=5, name='Heart of the Three Flames', cost=[('FireSalts', 2), ('FrostSalts', 2), ('VoidSalts', 2)], gold=600,
             effect=('upbuff', 0, [('Frost Trough', 'ResistFrost', 25), ('Three Flames', 'Magicka', 30)]),
             desc='Three flames burn in one bowl. Rested here, you resist frost 25% and have 30 more Magicka.',
             pieces=[P('WRBrazierBowl01', -480, -420, 0, yard=True, scale=0.8)]),
        dict(bit=11, rank=5, name='Salt Vault', cost=[('IngotGold', 2), ('IngotEbony', 1)], gold=500,
             effect=('prov', [('FireSalts', 1), ('FrostSalts', 1), ('VoidSalts', 1)], 5), desc='Every 5 days fire, frost and void salts go to the Lair Storage.',
             pieces=[P('UpperShelf02', 480, 380, 270, yard=True)]),
    ],
    quests=[
        dict(name='Kindling', start=0, steps=[
            ('offer', [('FireSalts', 1)], 0, 'The forge wants a spark. Bring it fire salts.', 'Bring a fire salt to the Ember Ledger'),
            ('cast', 'Destruction', 15, 'Feed it with your own fire.', 'Cast 15 Destruction spells'),
            ('sleep', 1, 'Sleep by the coals.', 'Sleep at the Forgecamp')],
            done='The forge burns steady.', reward=[('buff', 'ResistFire', 15, 'Kindled'), ('points', 10)]),
        dict(name='The Ashen Pyromancer', start=1, steps=[
            ('kill', 'kw', 'ActorTypeDaedra', 5, 'Atronachs gather where an ash-mage walks. Banish them.', 'Banish 5 Daedra'),
            ('unique', 'Pyromancer', 'The ash trail leads to the mage herself.', 'Defeat the Ashen Pyromancer'),
            ('offer', [('HW_TrophyDestruction', 1)], 0, 'Set her brand in the ledger fire.', 'Bring the Ashen Brand to the Ember Ledger')],
            done='Her brand burns in your forge now.', reward=[('buff', 'DestructionMod', 5, 'Captured Flame'), ('buff', 'Magicka', 20, 'Captured Flame')]),
        dict(name='Three Flames', start=2, steps=[
            ('offer', [('FireSalts', 1), ('FrostSalts', 1), ('VoidSalts', 1)], 0, 'Fire, frost and storm: one salt of each.', 'Bring a fire, a frost and a void salt'),
            ('build', 3, 'Build the crucible to hold them.', 'Build the Elemental Crucible'),
            ('sleep', 1, 'Sleep while the three flames settle.', 'Sleep at the Forgecamp')],
            done='The three flames burn as one.', reward=[('buff', 'ResistShock', 15, 'Three Flames'), ('buff', 'ResistFrost', 10, 'Three Flames')]),
        dict(name='Storm Season', start=3, steps=[
            ('visitkw', 'LocTypeWarlockLair', 2, 'Mages hoard elemental lore. Search two of their lairs.', 'Enter 2 warlock lairs'),
            ('cast', 'Destruction', 40, 'Practise what you found.', 'Cast 40 Destruction spells'),
            ('wait', 2, 'Let the storm-lore settle.', 'Let the lessons settle (2 days)')],
            done='You call the storm more easily now.', reward=[('buff', 'MagickaRateMult', 15, 'Stormborn'), ('buff', 'DestructionPM', 5, 'Stormborn')]),
        dict(name='The Kindler', start=4, steps=[
            ('cast', 'Destruction', 25, 'A battlemage watches you work the forge. Show her your fire.', 'Cast 25 Destruction spells'),
            ('offer', [('SoulGemLesserFilled', 2)], 0, 'She asks for filled gems to charge her staff.', 'Bring 2 filled lesser soul gems'),
            ('sleep', 2, 'Rest while she decides.', 'Sleep twice at the Forgecamp')],
            done='Varro tends the forge now.', reward=[('companion', 'Kindler'), ('buff', 'DestructionMod', 5, 'Shared Flame')]),
    ],
    uniques=dict(Pyromancer=dict(base='LCharWarlockBossFire', name='The Ashen Pyromancer', scale=1.05, hp=1.5, trophy=0)),
    trophies=[dict(edid='HW_TrophyDestruction', name='Ashen Brand', model_of='FireSalts', value=200)],
    companion=dict(key='Kindler', base='WEAdventurerBattlemageBretonMFire', name='Kindler Varro', home=(90, -140), heals=False),
    stations=[dict(edid='HW_EmberCrucible', name='Elemental Crucible', model_of='WRBrazierBowl01', verb='Refine'),
              dict(edid='HW_EmberCodex', name='Ember Codex', model_of='NobleLectern01', verb='Read')],
))

# ===== 9. Veiled Hollow (Illusion lair, 0.20.0: from a lair heart at an Arcane Camp) =====
SITES.append(dict(
    key='Illusion', host='lair', host_index=5, title='Veiled Hollow', short='Hollow', points='Whispers',
    base_buff=0x835, storage='lair',
    board=dict(edid='HW_VeilBoard', name='Whispering Ledger', model_of='NobleLectern01', verb='Whisper a Secret', at=P('HW_VeilBoard', 330, -420, 0, yard=True)),
    tiers=['Hidden Hollow', 'Shadowed Rest', 'Veiled Hall', 'Hollow of Whispers', 'Mirror Court', 'Unseen Sanctum'],
    ranks=['Whisperer', 'Shade', 'Veilwalker', 'Mirrorwright', 'Master of Veils', 'The Unseen'],
    offer=[('Nightshade', 1, 1), ('deathBell', 1, 1), ('MothWingBlue', 2, 1), ('SoulGemPettyFilled', 1, 1), ('SoulGemLesserFilled', 1, 2),
           ('GemAmethyst', 1, 3), ('GemAmethystFlawless', 1, 5)],
    kill_points=[('fac', 'BanditFaction', 1), ('fac', 'WarlockFaction', 1)],
    rank_buffs=[
        [('Quiet Step', 'SneakMod', 10)],
        [('Quiet Step', 'SneakMod', 15), ('Veil Focus', 'IllusionMod', 8)],
        [('Quiet Step', 'SneakMod', 20), ('Veil Focus', 'IllusionMod', 10), ('Light Fingers', 'PickpocketMod', 10)],
        [('Quiet Step', 'SneakMod', 25), ('Veil Focus', 'IllusionMod', 12), ('Light Fingers', 'PickpocketMod', 15), ('Mirror Mind', 'IllusionPM', 10)],
        [('Quiet Step', 'SneakMod', 30), ('Veil Focus', 'IllusionMod', 15), ('Light Fingers', 'PickpocketMod', 20), ('Mirror Mind', 'IllusionPM', 15)]],
    upgrades=[
        dict(bit=0, rank=1, name='Veil Lanterns', cost=[('IngotIron', 1)], gold=50, effect=None,
             desc='Shuttered lanterns at the foot of the stairs.',
             pieces=[P('CandleLanternwithCandle01', -200, -460, 0, yard=True), P('CandleLanternwithCandle01', 200, -460, 0, yard=True)]),
        dict(bit=1, rank=1, name='Shade Garden', cost=[('Firewood01', 2)], gold=60, effect=('prov', [('Nightshade', 1), ('deathBell', 1)], 3),
             desc='Planters in the shadow of the hall. Every 3 days nightshade and deathbell go to the Lair Storage.',
             pieces=[P('HHBigPlanter01', -560, 120, 90, yard=True)]),
        dict(bit=2, rank=1, name='Muffled Steps', cost=[('Leather01', 2)], gold=60, effect=('upbuff', 0, [('Muffled Steps', 'SneakMod', 10)]),
             desc='Thick pelts muffle every step. Rested here, you sneak 10% better.',
             pieces=[P('PeltFloor03', 560, 120, 90, yard=True, scale=0.8)]),
        dict(bit=3, rank=2, name='Mirror of Veils', cost=[('ingotSilver', 2), ('GemAmethyst', 1)], gold=250, effect=('station', 'study', SKILL['Illusion']),
             desc='Study your reflection in the Mirror of Veils once a day for Illusion practice.',
             pieces=[P('HW_VeilMirror', 560, -100, 270, yard=True)]),
        dict(bit=4, rank=2, name="Thieves' Cache", cost=[('Firewood01', 3), ('IngotIron', 1)], gold=150, effect=('prov', [('Lockpick', 3)], 3),
             desc='Every 3 days a few lockpicks go to the Lair Storage.',
             pieces=[P('Barrel02Static', -560, -100, 0, yard=True)]),
        dict(bit=5, rank=2, name='Silent Bells', cost=[('ingotSilver', 1), ('deathBell', 2)], gold=150,
             effect=('upbuff', 1, [('Silent Bells', 'IllusionPM', 10)]), desc='Bells that never ring. Rested here, Illusion spells are 10% stronger.',
             pieces=[P('RiftenTempleofMaraBowl01', -330, -420, 0, yard=True, scale=0.6)]),
        dict(bit=6, rank=3, name='Moth Lights', cost=[('MothWingBlue', 3), ('IngotIron', 1)], gold=200, effect=None,
             desc='Pale crystals draw blue moths around the hollow.',
             pieces=[P('BlackreachCrystalS03', -460, 380, 0, yard=True), P('BlackreachCrystalS03', 460, 380, 0, yard=True)]),
        dict(bit=7, rank=3, name='Hidden Paths', cost=[('Leather01', 2), ('Nightshade', 2)], gold=250,
             effect=('upbuff', 2, [('Hidden Paths', 'SpeedMult', 10)]), desc='Paths only you can see. Rested here, you move 10% faster.',
             pieces=[P('BlackreachCrystalS02', 0, 520, 0, yard=True)]),
        dict(bit=8, rank=4, name='Veiled Cots', cost=[('Leather01', 3), ('RuinsLinenPile01', 2)], gold=300, effect=('heal_followers',),
             desc='Curtained cots behind the hall. Followers who sleep with you here wake healed.',
             pieces=[P('PeltFloor01', -300, 520, 0, yard=True, scale=0.8)]),
        dict(bit=9, rank=4, name='Nightshade Hedge', cost=[('Nightshade', 4), ('Firewood01', 4)], gold=250, effect=None,
             desc='A hedge of nightshade hides the hollow from the road.',
             pieces=[P('HHBigPlanter01', 300, 520, 0, yard=True), P('HHBigPlanter01', 560, 320, 90, yard=True)]),
        dict(bit=10, rank=5, name='Heart of Shadows', cost=[('GemAmethystFlawless', 1), ('SoulGemCommonFilled', 1)], gold=600,
             effect=('upbuff', 0, [('Muffled Steps', 'SneakMod', 20), ('Heart of Shadows', 'Magicka', 25)]),
             desc='A dark crystal drinks the light. Rested here, you sneak 20% better and have 25 more Magicka.',
             pieces=[P('BlackreachCrystalM02', -560, 320, 0, yard=True, scale=0.5)]),
        dict(bit=11, rank=5, name='Mirror Vault', cost=[('IngotGold', 2), ('GemAmethyst', 2)], gold=500,
             effect=('prov', [('GemAmethyst', 1), ('SoulGemLesserFilled', 1)], 5), desc='Every 5 days an amethyst and a filled soul gem go to the Lair Storage.',
             pieces=[P('UpperShelf02', 560, -300, 270, yard=True)]),
    ],
    quests=[
        dict(name='The Quiet Guest', start=0, steps=[
            ('offer', [('Nightshade', 2)], 0, 'The hollow keeps its secrets. Bring it nightshade.', 'Bring 2 nightshade to the Whispering Ledger'),
            ('cast', 'Illusion', 10, 'Learn to move as the hollow does.', 'Cast 10 Illusion spells'),
            ('sleep', 1, 'Sleep unseen.', 'Sleep at the Hollow')],
            done='The hollow knows you.', reward=[('buff', 'SneakMod', 10, 'Quiet Guest'), ('points', 10)]),
        dict(name='The Faceless Thief', start=1, steps=[
            ('kill', 'fac', 'BanditFaction', 8, 'A thief wearing borrowed faces runs with the bandits. Thin their ranks.', 'Defeat 8 bandits'),
            ('unique', 'Faceless', 'Follow the trail of masks.', 'Defeat the Faceless Thief'),
            ('offer', [('HW_TrophyIllusion', 1)], 0, 'Hang the mask by the ledger.', 'Bring the Faceless Mask to the Whispering Ledger')],
            done='The mask watches the hollow now.', reward=[('buff', 'IllusionMod', 5, 'Stolen Face'), ('buff', 'PickpocketMod', 10, 'Stolen Face')]),
        dict(name='Unseen', start=2, steps=[
            ('visitkw', 'LocTypeBanditCamp', 2, 'Walk into two bandit camps and out again.', 'Enter 2 bandit camps'),
            ('cast', 'Illusion', 30, 'Keep the veil about you.', 'Cast 30 Illusion spells'),
            ('sleep', 1, 'Rest where no one can find you.', 'Sleep at the Hollow')],
            done='No one saw you come or go.', reward=[('buff', 'SneakMod', 10, 'Unseen'), ('buff', 'LockpickingMod', 10, 'Unseen')]),
        dict(name='Moths and Mirrors', start=3, steps=[
            ('build', 3, 'Raise the Mirror of Veils.', 'Build the Mirror of Veils'),
            ('offer', [('GemAmethyst', 2), ('deathBell', 2)], 0, 'Polish it with amethyst dust and deathbell oil.', 'Bring 2 amethysts and 2 deathbell'),
            ('wait', 2, 'Let the mirror cloud and clear.', 'Let the mirror settle (2 days)')],
            done='The mirror shows only what you wish.', reward=[('buff', 'IllusionPM', 5, 'Mirror Sight'), ('buff', 'MagickaRateMult', 10, 'Mirror Sight')]),
        dict(name='The Silent Apprentice', start=4, steps=[
            ('cast', 'Illusion', 25, 'A quiet archer watches you weave the veil. Show her how.', 'Cast 25 Illusion spells'),
            ('offer', [('SoulGemLesserFilled', 1), ('Nightshade', 3)], 0, 'She asks for a filled gem and nightshade.', 'Bring a filled lesser soul gem and 3 nightshade'),
            ('sleep', 2, 'Rest while she decides.', 'Sleep twice at the Hollow')],
            done='Sela keeps watch from the shadows now.', reward=[('companion', 'Shade'), ('buff', 'IllusionMod', 5, 'Silent Partner')]),
    ],
    uniques=dict(Faceless=dict(base='LCharBanditBoss', name='The Faceless Thief', scale=1.0, hp=1.5, trophy=0)),
    trophies=[dict(edid='HW_TrophyIllusion', name='Faceless Mask', model_of='GemAmethystFlawless', value=250)],
    companion=dict(key='Shade', base='WEAdventurerRangedConjurerWoodElfF', name='Sela the Quiet', home=(60, -150), heals=False),
    stations=[dict(edid='HW_VeilMirror', name='Mirror of Veils', model_of='NobleLectern01', verb='Study')],
))

# ===== 10. Arcane Camp (0.20.0: the sixth camp style; rank III converts into a lair) =====
SITES.append(dict(
    key='Arcane', host='camp', host_index=5, title='Arcane Camp', short='Arcane Camp', points='Insight',
    base_buff=0xCD0, storage='chest',
    board=dict(edid='HW_InsightBoard', name='Insight Ledger', model_of='NobleLectern01', verb='Record Insight', at=P('HW_InsightBoard', 300, -120, 270)),
    chest=dict(edid='HW_ArcaneChest', name='Arcane Coffer', model_of='NobleChest01'),
    tiers=['Wayside Circle', "Scribe's Tent", 'Warded Camp', 'Arcane Camp', 'Circle of Wards', 'Seat of the Schools'],
    ranks=['Apprentice', 'Adept', 'Journeyman', 'Scholar', 'Master', 'Arch-Mage of the Road'],
    offer=[('SoulGemPetty', 1, 1), ('SoulGemPettyFilled', 1, 2), ('SoulGemLesserFilled', 1, 3), ('SoulGemCommonFilled', 1, 4),
           ('FireSalts', 1, 2), ('FrostSalts', 1, 2), ('VoidSalts', 1, 3), ('GemAmethyst', 1, 3)],
    kill_points=[('fac', 'WarlockFaction', 1)],
    rank_buffs=[
        [('Clear Mind', 'MagickaRateMult', 10)],
        [('Clear Mind', 'MagickaRateMult', 15), ('Deep Well', 'Magicka', 20)],
        [('Clear Mind', 'MagickaRateMult', 20), ('Deep Well', 'Magicka', 30), ('Warded', 'ResistMagic', 5)],
        [('Clear Mind', 'MagickaRateMult', 20), ('Deep Well', 'Magicka', 40), ('Warded', 'ResistMagic', 10), ('Steady Hands', 'EnchantingMod', 5)],
        [('Clear Mind', 'MagickaRateMult', 25), ('Deep Well', 'Magicka', 50), ('Warded', 'ResistMagic', 15), ('Steady Hands', 'EnchantingMod', 10)]],
    upgrades=[
        dict(bit=0, rank=1, name='Ward Candles', cost=[('IngotIron', 1)], gold=50, effect=None,
             desc='Horn candles mark the circle.',
             pieces=[P('CandleHornFloor01', -320, 260, 0), P('CandleHornFloor01', 320, 260, 0)]),
        dict(bit=1, rank=1, name='Herb Satchel', cost=[('Leather01', 1)], gold=50, effect=('prov', [('MountainFlower01Blue', 1), ('Lavender', 1)], 2),
             desc='Every 2 days a few herbs go to the Arcane Coffer.',
             pieces=[P('HHBigPlanter01', -420, -200, 0)]),
        dict(bit=2, rank=1, name='Arcane Coffer', cost=[('Firewood01', 2), ('IngotIron', 1)], gold=50, effect=('chest',),
             desc='A coffer that packs up with the camp kit. Provisions go here.',
             pieces=[P('HW_ArcaneChest', 420, 140, 270)]),
        dict(bit=3, rank=2, name='Soul Font', cost=[('SoulGemLesser', 1), ('ingotSilver', 1)], gold=200, effect=('station', 'recharge', 0),
             desc='Recharge your enchanted weapons at the font.',
             pieces=[P('HW_InsightFont', -380, 40, 90)]),
        dict(bit=4, rank=2, name="Scribe's Desk", cost=[('Firewood01', 3), ('Leather01', 1)], gold=150,
             effect=('upbuff', 0, [('Scribe', 'EnchantingMod', 10)]), desc='Rested here, enchantments you make are 10% stronger.',
             pieces=[P('CommonTableSquare01', 380, -300, 0)]),
        dict(bit=5, rank=2, name='Reagent Shelf', cost=[('Firewood01', 3)], gold=120, effect=('prov', [('SoulGemPetty', 1), ('SaltPile', 1)], 3),
             desc='Every 3 days a petty soul gem and some salt go to the Arcane Coffer.',
             pieces=[P('UpperShelf02', -460, 120, 90)]),
        dict(bit=6, rank=3, name='School Lectern', cost=[('IngotIron', 2), ('Leather01', 2)], gold=250, effect=('station', 'study', SKILL['Enchanting']),
             desc='Study the schools once a day for Enchanting practice.',
             pieces=[P('HW_InsightLectern', 0, -460, 0)]),
        dict(bit=7, rank=3, name='Ward Stones', cost=[('SoulGemCommon', 1), ('IngotIron', 2)], gold=250,
             effect=('upbuff', 1, [('Ward Stones', 'ResistMagic', 10)]), desc='Rested here, you resist magic 10%.',
             pieces=[P('TG08StandingStone', -480, -360, 0, scale=0.3), P('TG08StandingStone', 480, -360, 0, scale=0.3)]),
        dict(bit=8, rank=4, name='Star Charts', cost=[('Leather01', 2), ('GemAmethyst', 1)], gold=300, effect=None,
             desc='A table of star charts and loose notes.',
             pieces=[P('CommonTableSquare01', -300, -420, 30)]),
        dict(bit=9, rank=4, name='Apprentice Cots', cost=[('Leather01', 3), ('RuinsLinenPile01', 2)], gold=300, effect=('heal_followers',),
             desc='Spare bedrolls for your companions. Followers who sleep with you here wake healed.',
             pieces=[P('PeltFloor03', 460, 380, 300, scale=0.8)]),
        dict(bit=10, rank=5, name='Circle of the Schools', cost=[('SoulGemGreater', 1), ('IngotEbony', 1)], gold=600,
             effect=('upbuff', 2, [('Circle of the Schools', 'MagickaRateMult', 20)]), desc='Rested here, Magicka regenerates 20% faster.',
             pieces=[P('GiantObeliskBlue01', 0, 520, 0, scale=0.3)]),
        dict(bit=11, rank=5, name='Grand Soul Vault', cost=[('IngotGold', 2), ('SoulGemCommon', 2)], gold=500,
             effect=('prov', [('SoulGemCommonFilled', 1)], 5), desc='Every 5 days a filled soul gem goes to the Arcane Coffer.',
             pieces=[P('DweShelf01', -460, 360, 60)]),
    ],
    quests=[
        dict(name='First Lessons', start=0, steps=[
            ('offer', [('SoulGemPetty', 2)], 0, 'Every circle starts with gems. Bring two petty soul gems.', 'Bring 2 petty soul gems to the Insight Ledger'),
            ('cast', 'Alteration', 10, 'Practise the shaping words.', 'Cast 10 Alteration spells'),
            ('sleep', 1, 'Sleep inside the circle.', 'Sleep at the Arcane Camp')],
            done='The circle holds.', reward=[('buff', 'Magicka', 15, 'First Lessons'), ('points', 10)]),
        dict(name='The Rogue Scholar', start=1, steps=[
            ('kill', 'fac', 'WarlockFaction', 5, 'A scholar who stole from the College hides among hedge mages. Thin them out.', 'Defeat 5 hedge mages'),
            ('unique', 'Scholar', 'His notes left a trail.', 'Defeat the Rogue Scholar'),
            ('offer', [('HW_TrophyArcane', 1)], 0, 'Keep his grimoire by the ledger.', 'Bring the Stolen Grimoire to the Insight Ledger')],
            done='His notes are yours now.', reward=[('buff', 'ResistMagic', 5, 'Stolen Notes'), ('buff', 'MagickaRateMult', 10, 'Stolen Notes')]),
        dict(name='The College Road', start=2, steps=[
            ('visit', ['WinterholdCollegeLocation'], 1, 'The College keeps the oldest wards. Visit it.', 'Visit the College of Winterhold'),
            ('offer', [('SoulGemCommon', 1), ('GemAmethyst', 1)], 0, 'Set a common gem and an amethyst into the lectern.', 'Bring a common soul gem and an amethyst'),
            ('build', 6, 'Build the School Lectern.', 'Build the School Lectern')],
            done='The lectern hums with the College\'s wards.', reward=[('buff', 'EnchantingMod', 5, 'College Road'), ('buff', 'Magicka', 20, 'College Road')]),
        dict(name='Six Schools', start=3, steps=[
            ('cast', 'Conjuration', 20, 'Call something, and send it back.', 'Cast 20 Conjuration spells'),
            ('cast', 'Illusion', 20, 'Bend a mind, gently.', 'Cast 20 Illusion spells'),
            ('cast', 'Restoration', 20, 'Mend what you broke.', 'Cast 20 Restoration spells')],
            done='You know the shape of every school.', reward=[('buff', 'AlterationMod', 5, 'Six Schools'), ('buff', 'ConjurationMod', 5, 'Six Schools')]),
        dict(name='The Wandering Apprentice', start=4, steps=[
            ('cast', 'Destruction', 25, 'A young mage asks to learn on the road. Show her a little fire.', 'Cast 25 Destruction spells'),
            ('offer', [('SoulGemLesserFilled', 2)], 0, 'She needs gems for her staff.', 'Bring 2 filled lesser soul gems'),
            ('sleep', 2, 'Rest while she decides.', 'Sleep twice at the Arcane Camp')],
            done='Mirel studies at your camp now.', reward=[('companion', 'Apprentice'), ('buff', 'MagickaRateMult', 5, 'Apprentice')]),
    ],
    uniques=dict(Scholar=dict(base='LCharWarlockBossConjurer', name='The Rogue Scholar', scale=1.0, hp=1.5, trophy=0)),
    trophies=[dict(edid='HW_TrophyArcane', name='Stolen Grimoire', model_of='SpellTomeFirebolt', value=200)],
    companion=dict(key='Apprentice', base='WEAdventurerMageShieldStaffHighElfF', name='Apprentice Mirel', home=(-250, -150), heals=False),
    stations=[dict(edid='HW_InsightFont', name='Soul Font', model_of='NobleWashBasin01', verb='Recharge'),
              dict(edid='HW_InsightLectern', name='School Lectern', model_of='NobleLectern01', verb='Study')],
))

# Caravan sleep buff (new in 0.16.0; the caravan had none): "Wayfarer's Rest"
WAYFARER = dict(spell=SHARED, name="Wayfarer's Rest", desc="Slept at the Nomad's Caravan: carry 25 more, Stamina regenerates 10% faster. 24 game hours.",
                effects=[(SHARED + 1, "Wayfarer's Rest: Pack", 'CarryWeight', 25), (SHARED + 2, "Wayfarer's Rest: Road Legs", 'StaminaRateMult', 10)])


# ===== 0.17.0 planned features (docs/plans/planned-features.md) =====
# 2. War Camp bounty board: location keywords (edid, label, fort) a contract can target
BOUNTY_KW = [('LocTypeBanditCamp', 'Bandit camp', 0), ('LocTypeForswornCamp', 'Forsworn camp', 0), ('LocTypeMilitaryFort', 'Fort', 1)]
BOUNTY_SITES = ['War']
# 9. upkeep: what "Leave supplies" takes (food is any food item, counted by the DLL)
UPKEEP_FIREWOOD = ('Firewood01', 2)
# 15. day and night: rank + upgrade buff magnitudes x this after dark (rested-only spells, refreshed in place)
NIGHT_BOOST = {'Roost': 1.25}
# 16. customization (cosmetic only). Styles: (edid, label, scale); index 0 of each list is "none"/own colour.
BANNERS = [('CivilWarBanner01', 'War standard', 0.6), ('CivilWarBanner02', 'Old war standard', 0.6),
           ('FarmBannerPost01', 'Farmstead pennants', 0.6), ('DLC2RRBannerPost01', 'Raven Rock banner post', 0.75)]
RUGS = [('Rug01', 'Woven rug', 0.8), ('Rug03', 'Hearth rug', 0.8), ('Rug05', 'Long rug', 0.75), ('Rug08', 'Border rug', 0.8),
        ('RugRound01', 'Round rug', 0.7), ('RugRound02', 'Round woven rug', 0.75), ('PeltFloor01', 'Fur pelt', 0.65),
        ('PeltFloor03', 'Dark fur pelt', 0.65)]
DOME_COLOURS = [('Sun gold', 1.00, 0.78, 0.35), ('Azure', 0.35, 0.65, 1.00), ('Emerald', 0.30, 1.00, 0.55), ('Crimson', 1.00, 0.28, 0.25),
                ('Violet', 0.70, 0.40, 1.00), ('Frost', 0.80, 0.95, 1.00), ('Ember', 1.00, 0.50, 0.15), ('Dusk', 0.55, 0.40, 0.75)]
# one banner slot and one rug slot per site: preferred spots; tools/cosmetic_place.py moves them clear of every piece
# (esp/sites_placed.json keys <Site>/cosmetic-banner/0 and <Site>/cosmetic-rug/0). Lair banners stand in the yard.
COSMETIC = {
    'Restoration': dict(banner=P('CivilWarBanner01', 470, -330, 235, yard=True), rug=P('Rug03', 210, -150, 235)),
    'Alteration': dict(banner=P('CivilWarBanner01', 160, -560, 180, yard=True), rug=P('Rug03', 0, -360, 0)),
    'Conjuration': dict(banner=P('CivilWarBanner01', 360, 140, 90, yard=True), rug=P('Rug03', 60, 60, 90)),
    'Dwemer': dict(banner=P('CivilWarBanner01', 160, -560, 180, yard=True), rug=P('Rug03', 0, -330, 0)),
    'War': dict(banner=P('CivilWarBanner01', 470, -120, 90), rug=P('Rug03', 260, 40, 90)),
    'Roost': dict(banner=P('CivilWarBanner01', 160, -420, 180), rug=P('Rug03', 0, -200, 0)),
    'Caravan': dict(banner=P('CivilWarBanner01', 470, -140, 90), rug=P('Rug03', 300, 40, 90)),
    'Destruction': dict(banner=P('CivilWarBanner01', -160, -580, 180, yard=True), rug=P('Rug03', 0, -150, 0)),
    'Illusion': dict(banner=P('CivilWarBanner01', -160, -520, 180, yard=True), rug=P('Rug03', 0, -170, 0)),
    'Arcane': dict(banner=P('CivilWarBanner01', -470, -40, 90), rug=P('Rug03', -200, -250, 90)),
}
EXTRA_EDIDS = [e for e, l, f in BOUNTY_KW] + [UPKEEP_FIREWOOD[0]] + [e for e, l, sc in BANNERS] + [e for e, l, sc in RUGS]


# ===== 0.18.0 planned features, batch 2 (docs/plans/planned-features.md) =====
# Shared planned-features FormID block (free ESL range 0xC40-0xC4F; 0xC00-0xC02 are the tome records)
PF_BLOCK = dict(trophy_spell=0xC40, trophy_mgef=0xC41, followup_quest=0xC42)  # 0xC42-0xC4B: one follow-up QUST per site (ENABLED order)
# 3. raids: themed attackers (leveled lists) that come to an established site (rank I+) while you are there.
#    label, attackers (cycled), arrival line. The DLL: at most one raid per site every RAID_COOLDOWN days, a chance
#    per arrival (fSiteRaidChance), 2 + rank/2 attackers (max 4) at the site's edge; at the lairs they meet the dome first.
RAIDS = {
    'Restoration': ('Vampire raiders', ['LCharVampire'], 'Cold figures gather at the edge of the light. Vampires!'),
    'Alteration': ('Rogue mages', ['LCharWarlockStorm', 'LCharWarlockIce'], 'The stones hum a warning. Mages come for the Bastion.'),
    'Conjuration': ('Daedric hunters', ['LCharDremoraMelee', 'LCharWarlockConjurer'], 'Something has followed your sigils back. Daedra!'),
    'Dwemer': ('Rogue automatons', ['LCharDwarvenSpider', 'LCharDwarvenSphere'], 'Gears grind in the dark. The old machines have found the station.'),
    'War': ('Bandit reprisal', ['LCharBanditMelee1H', 'LCharBanditMissile', 'LCharBanditMelee2H'], 'Torches on the ridge. The bandits want their revenge.'),
    'Roost': ('The Hunt', ['LCharWerewolf'], 'Howls answer the night. The hunt has come to the Roost.'),
    'Caravan': ('Road bandits', ['LCharBanditMelee1H', 'LCharBanditMissile', 'LCharWolf'], 'Raiders on the road, after the caravan goods!'),
    'Destruction': ('Elemental storm', ['LCharAtronach', 'LCharWarlockFire'], 'The braziers flare. Something answers the forge fire!'),
    'Illusion': ('Seekers of the veil', ['LCharVampire', 'LCharBanditMissile'], 'Someone has found the hollow. Shadows move at the edge of the veil.'),
    'Arcane': ('Rival mages', ['LCharWarlockStorm', 'LCharWarlockFire'], 'Wards flicker at the edge of camp. Rival mages want your notes.'),
}
RAID_COOLDOWN = 5   # game days between raids at one site
RAID_REWARD = (6, 3)  # points = 6 + 3 x rank; comfort +10
# 4. companion life: lines the companion says (shown as a subtitle-style notification; no new voiced dialogue).
#    keys: day, night, low (comfort under 50), raid (after a raid), high (rank IV+)
COMPANION_LINES = {
    'Restoration': dict(day=["The candles want trimming again. I don't mind.", "A traveller left a coin at the steps. Mara provides."],
                        night=["Sleep. I'll keep the vigil.", "The stars are kind tonight."],
                        low=["The sanctuary feels cold. It needs tending."], raid=["They will not touch this place while I stand."],
                        high=["Pilgrims speak of this place in Riften now."]),
    'Alteration': dict(day=["I moved the stones a hair's breadth. Feel the difference?", "The wards hold. I checked them twice."],
                       night=["The Bastion sings quieter at night."], low=["Dust in the runes. We should tend the place."],
                       raid=["Shields up next time. I was ready."], high=["I could teach here, one day."]),
    'Conjuration': dict(day=["Your sigils are sloppy, mortal. Still, they hold.", "I have counted the candles. Eleven. Again."],
                        night=["Oblivion is never dark like this."], low=["This place grows shabby. It reflects on you."],
                        raid=["Pathetic. Send more."], high=["Even my lord would call this a fine pocket."]),
    'Dwemer': dict(day=["*click* *whirr* (the spider polishes a gear)", "*a pleased chime*"],
                   night=["*the spider folds its legs and hums*"], low=["*a sad, grinding click*"], raid=["*an angry, rising whine*"],
                   high=["*a bright, triumphant chime*"]),
    'War': dict(day=["Sharpened every blade in the rack. Twice.", "The recruits drill better when you're here."],
                night=["I'll take first watch."], low=["Camp's going to seed. Bad for discipline."],
                raid=["Ha! Did you see them run?"], high=["They sing about this camp in the inns now."]),
    'Roost': dict(day=["The sun... I'll stay in the shade, if you don't mind.", "I aired the furs. Night will come soon."],
                  night=["The night is ours. Go, hunt.", "I hear every heartbeat for a mile."], low=["The Roost smells of dust. It shames me."],
                  raid=["Dogs of Hircine. They won't come back."], high=["Even the old bloodlines know this Roost."]),
    'Caravan': dict(day=["Good weather for the road. Good weather for coin.", "I traded a ribbon for news. Worth it."],
                    night=["Lock the trunk. Always lock the trunk."], low=["The wagons need care, or the road will eat them."],
                    raid=["Bandits. Bad for business, good for loot."], high=["Every market from here to Elsweyr knows our banner."]),
    'Destruction': dict(day=["I banked the coals. They'll hold till dusk.", "Frost salt in the trough again. Don't drink it."],
                        night=["The forge glows prettier at night."], low=["Ash everywhere. A forge this dirty burns cold."],
                        raid=["They wanted fire? They got it."], high=["Mages in Winterhold ask about our forge now."]),
    'Illusion': dict(day=["Nobody followed you. I checked.", "The moths came back to the crystals."],
                     night=["Quiet. Just how I like it."], low=["The veil is thin. The hollow needs care."],
                     raid=["They never even saw me."], high=["Even the Guild couldn't find this place."]),
    'Arcane': dict(day=["I copied your notes. Neater, this time.", "The ward candles burned all night. That's good, I think?"],
                   night=["Can I read by the fire a little longer?"], low=["The circle is fraying. We should tend it."],
                   raid=["Did you see my ward hold? It held!"], high=["Tolfdir would be proud of this camp."]),
}
# 4. follow-up quests: a sixth ledger entry per site that opens when its companion has joined (quest 5 done).
#    Same step engine and record shape as the five (QUST at PF_BLOCK['followup_quest'] + site index).
FOLLOWUP = {
    'Restoration': dict(name="Ilsabet's Pilgrimage", start=4, steps=[
        ('visitkw', 'LocTypeDraugrCrypt', 2, 'Ilsabet wants to bless the restless tombs. Walk two crypts with her in mind.', 'Enter 2 Draugr crypts'),
        ('kill', 'kw', 'ActorTypeUndead', 15, 'Lay the dead of those crypts to rest.', 'Lay 15 undead to rest'),
        ('offer', [('RestoreHealth02', 3), ('Garlic', 3)], 0, 'She asks for potions and garlic for the next pilgrims.', 'Bring 3 Potions of Healing and 3 Garlic')],
        done='Ilsabet keeps a pilgrims\' shelf now.', reward=[('points', 15), ('prov', [('RestoreHealth02', 1), ('Garlic', 1)], 3)]),
    'Alteration': dict(name="Corvin's Ward", start=4, steps=[
        ('visitkw', 'LocTypeWarlockLair', 1, 'Corvin needs a rune etched by a hedge mage. Find a warlock lair.', 'Enter a warlock lair'),
        ('cast', 'Alteration', 30, 'Show him how a ward should hold.', 'Cast 30 Alteration spells'),
        ('offer', [('SoulGemCommon', 1), ('IngotCorundum', 2)], 0, 'He needs a soul gem and corundum to bind the rune.', 'Bring a common soul gem and 2 corundum ingots')],
        done='Corvin set a new ward stone in the Bastion.', reward=[('points', 15), ('item', 'SoulGemCommon', 2)]),
    'Conjuration': dict(name="The Dremora's Due", start=4, steps=[
        ('kill', 'kw', 'ActorTypeDaedra', 10, 'Your bound dremora wants rivals humbled.', 'Banish 10 Daedra'),
        ('offer', [('DaedraHeart', 1), ('VoidSalts', 2)], 0, 'It demands a tribute fit for its rank.', "Bring a daedra heart and 2 void salts"),
        ('sleep', 1, 'Let it stand guard over your sleep, as an equal.', 'Sleep at the Pocket Lair')],
        done='The dremora deigns to call this place its post.', reward=[('points', 15), ('item', 'SoulGemGreater', 1)]),
    'Dwemer': dict(name="Spare Parts", start=4, steps=[
        ('visitkw', 'LocTypeDwarvenAutomatons', 2, 'The spider worker chirps at a map. It wants parts from the old ruins.', 'Enter 2 Dwemer ruins'),
        ('offer', [('DwarvenGear', 2), ('DwarvenOil', 2)], 0, 'Gears and oil for its joints.', 'Bring 2 Dwemer gears and 2 Dwarven oil'),
        ('wait', 2, 'Let it rebuild itself.', 'Let the spider tinker (2 days)')],
        done='The spider worker hums with new gears.', reward=[('points', 15), ('prov', [('IngotDwarven', 1)], 3)]),
    'War': dict(name="Hilde's Oath", start=4, steps=[
        ('visitkw', 'LocTypeGiantCamp', 1, 'Hilde wants to prove herself against a giant. Find a giant camp.', 'Enter a giant camp'),
        ('kill', 'fac', 'BanditFaction', 15, 'Then thin the bandits on the roads.', 'Kill 15 bandits'),
        ('offer', [('IngotSteel', 3), ('LeatherStrips', 3)], 0, 'Steel and strips to forge her own blade.', 'Bring 3 steel ingots and 3 leather strips')],
        done='Hilde swore her blade to the War Camp.', reward=[('points', 15), ('item', 'Gold001', 300)]),
    'Roost': dict(name="Edric's Thirst", start=4, steps=[
        ('visitkw', 'LocTypeVampireLair', 1, 'Edric remembers an old lair of his kind. Find one.', 'Enter a vampire lair'),
        ('kill', 'fac', 'VampireFaction', 6, 'Rivals hold it. Clear them out.', 'Kill 6 vampires'),
        ('offer', [('Nightshade', 3), ('HumanHeart', 1)], 0, 'He asks for nightshade and a heart, for an old rite.', 'Bring 3 nightshade and a human heart')],
        done='Edric found his peace in the Roost.', reward=[('points', 15), ('item', 'SoulGemBlackFilled', 1)]),
    'Caravan': dict(name="Saadia's Ledger", start=4, steps=[
        ('visitkw', 'LocTypeInn', 3, 'Saadia wants the gossip of three inns before she sets prices.', 'Visit 3 inns'),
        ('trips', 3, 'Then take the caravan on the road.', 'Travel with the caravan 3 times'),
        ('offer', [('GemAmethyst', 1), ('GemGarnet', 1)], 0, 'Two gems to open a new trade line.', 'Bring an amethyst and a garnet')],
        done="Saadia's ledger runs from here to Elsweyr.", reward=[('points', 15), ('prov', [('Gold001', 60)], 3)]),
    'Destruction': dict(name="Varro's Kiln", start=4, steps=[
        ('visitkw', 'LocTypeDragonLair', 1, 'Varro wants dragonfire ash for the kiln. Find a dragon lair.', 'Enter a dragon lair'),
        ('kill', 'kw', 'ActorTypeDaedra', 8, 'Bring the atronachs down for their salts.', 'Banish 8 Daedra'),
        ('offer', [('FireSalts', 2), ('FrostSalts', 2)], 0, 'Fire and frost to temper the kiln.', 'Bring 2 fire salts and 2 frost salts')],
        done='The kiln burns with three colors now.', reward=[('points', 15), ('prov', [('FireSalts', 1)], 3)]),
    'Illusion': dict(name="Sela's Shadow", start=4, steps=[
        ('visitkw', 'LocTypeFalmerHive', 1, 'Sela wants to walk a Falmer hive unseen. Find one.', 'Enter a Falmer hive'),
        ('cast', 'Illusion', 30, 'Keep the veil up the whole way.', 'Cast 30 Illusion spells'),
        ('offer', [('GemAmethyst', 1), ('Nightshade', 2)], 0, 'An amethyst and nightshade, to mark it done.', 'Bring an amethyst and 2 nightshade')],
        done='Sela walked out of the hive without a sound.', reward=[('points', 15), ('item', 'SoulGemCommonFilled', 1)]),
    'Arcane': dict(name="Mirel's Thesis", start=4, steps=[
        ('visitkw', 'LocTypeWarlockLair', 2, 'Mirel needs field notes from two warlock lairs.', 'Enter 2 warlock lairs'),
        ('cast', 'Alteration', 20, 'Then a demonstration of the shaping words.', 'Cast 20 Alteration spells'),
        ('offer', [('SoulGemGreater', 1), ('GemAmethyst', 1)], 0, 'A greater gem and an amethyst for her proof.', 'Bring a greater soul gem and an amethyst')],
        done="Mirel's thesis is done. She dedicated it to you.", reward=[('points', 15), ('item', 'SoulGemGreater', 1)]),
}
# 7. trophy wall: named foes (unique actors, the sites' trail foes, dragons, giants) leave a trophy credit; mount
#    up to TROPHY_SLOTS at any site's board. Kinds: (key, match 'kw' keyword / 'named', edid, display STAT, scale, label)
TROPHY_KINDS = [('Dragon', 'kw', 'ActorTypeDragon', 'LoadScreenDragonSkull', 0.55, 'Dragon skull'),
                ('Giant', 'kw', 'ActorTypeGiant', 'BoneMammothSkull2', 0.45, "Giant's mammoth skull"),
                ('Named', 'named', None, 'BoneHumanSkullFullStatic', 2.5, 'Skull of a named foe')]
TROPHY_SLOTS = 5
TROPHY_BONUS = ('Health', 5)  # per trophy mounted at the site you are rested at (one shared SPEL, never stacks)
# preferred spots for the five trophy displays (tools/cosmetic_place.py moves them clear; keys <Site>/trophy/<n>)
TROPHY_AT = {
    'Restoration': (360, -120, 235), 'Alteration': (220, -260, 0), 'Conjuration': (180, 260, 90), 'Dwemer': (220, -260, 0),
    'War': (330, -260, 90), 'Roost': (260, -300, 0), 'Caravan': (380, -260, 90),
    'Destruction': (200, -230, 0), 'Illusion': (230, -200, 0), 'Arcane': (330, -260, 90),
}
# 12. rested dreams: on waking at a site (6+ hours, comfort 50+), a chance of a dream; some reveal a cache (a chest
#     with leveled loot) or an ingredient spot 40-80 m out, told by direction. (text, kind None|'cache'|'herbs')
DREAMS = {
    'Restoration': [("You dream of a priestess walking these steps long ago, a lantern in her hand.", None),
                    ("In the dream, Mara's bell rings once, and someone buried an offering beneath the stones nearby.", 'cache'),
                    ("You dream of a garden of mushrooms in the dark, glowing like candles.", 'herbs')],
    'Alteration': [("You dream of the Bastion rising from the earth, stone answering a single word.", None),
                   ("A mage in the dream hides a coffer under a cairn, close by.", 'cache'),
                   ("You dream of moss and caps growing where the wards touch the ground.", 'herbs')],
    'Conjuration': [("You dream of a black sky and a voice counting your sigils.", None),
                    ("In the dream a Daedra laughs and buries a chest of tribute, not far away.", 'cache'),
                    ("Strange fungi bloom where the summoning circles once burned.", 'herbs')],
    'Dwemer': [("You dream of brass halls and a song of gears.", None),
               ("A dwarf in the dream locks away a strongbox near the station.", 'cache'),
               ("You dream of mushrooms around a cracked steam vent.", 'herbs')],
    'War': [("You dream of an old battle on this ground, banners in the rain.", None),
            ("A soldier in the dream buries his pay before the charge. Nearby.", 'cache'),
            ("You dream of a healer gathering mushrooms after the battle.", 'herbs')],
    'Roost': [("You dream of wings over a red moon.", None),
              ("In the dream an old vampire hides a coffer from the hunters, close by.", 'cache'),
              ("Night-blooming caps grow where the shadows are deepest.", 'herbs')],
    'Caravan': [("You dream of the long road, and of every market on it.", None),
                ("A trader in the dream buries a strongbox to hide it from bandits. Not far.", 'cache'),
                ("You dream of a forager filling a basket by the road.", 'herbs')],
    'Destruction': [("You dream of three flames, red, white and blue, burning in one bowl.", None),
                    ("A pyromancer in the dream buries a strongbox before the fire takes her tower. Close by.", 'cache'),
                    ("You dream of caps growing in warm ash.", 'herbs')],
    'Illusion': [("You dream of a hall of mirrors, and none of them show you.", None),
                 ("In the dream a thief hides a purse where no one would look. Not far.", 'cache'),
                 ("Pale moths lead you to mushrooms in the dark.", 'herbs')],
    'Arcane': [("You dream of a lecture hall, and every seat is you.", None),
               ("A scholar in the dream hides her notes in a chest by the road. Nearby.", 'cache'),
               ("You dream of an apprentice gathering mushrooms for a lesson.", 'herbs')],
}
DREAM_CACHE = {'Restoration': 'TreasDraugrChest', 'Alteration': 'TreasWarlockChest', 'Conjuration': 'TreasWarlockChest',
               'Dwemer': 'TreasFalmerChest', 'War': 'TreasBanditChest', 'Roost': 'TreasVampireChest', 'Caravan': 'TreasBanditChest',
               'Destruction': 'TreasWarlockChest', 'Illusion': 'TreasBanditChest', 'Arcane': 'TreasWarlockChest'}
DREAM_HERBS = ['FloraMushroom01', 'FloraMushroom02', 'FloraMushroom03', 'FloraMushroom04', 'FloraMushroom05', 'FloraMushroom06']
DREAM_CHANCE, DREAM_DAYS = 0.35, 2  # chance per qualifying sleep; at most one dream per site every 2 days
EXTRA_EDIDS += sorted({e for v in RAIDS.values() for e in v[1]}) + [k[2] for k in TROPHY_KINDS if k[2]] + [k[3] for k in TROPHY_KINDS] \
    + sorted(set(DREAM_CACHE.values())) + DREAM_HERBS
for _f in FOLLOWUP.values():
    for _st in _f['steps']:
        if _st[0] in ('visitkw',):
            EXTRA_EDIDS.append(_st[1])
        elif _st[0] == 'kill':
            EXTRA_EDIDS.append(_st[2])
        elif _st[0] == 'offer':
            EXTRA_EDIDS += [e for e, n in _st[1]]
    EXTRA_EDIDS += [r[1] for r in _f['reward'] if r[0] == 'item'] + [e for r in _f['reward'] if r[0] == 'prov' for e, n in r[1]]
EXTRA_EDIDS = list(dict.fromkeys(EXTRA_EDIDS))


# ---- 0.18.1 planned features #5 seasons and #11 site recipes (FormIDs 0xC50-0xC7F, SEASON_BLOCK) ----
SEASON_BLOCK = dict(spell=0xC50, mgef=0xC54, site_here=0xC58, recipe_mgef=0xC60, alch=0xC70, cobj=0xC78)
# 5. seasons: one rested spell per season (only the current one is on, only while rested at a site, never stacks).
#    Season source: Seasons of Skyrim (po3_SeasonsOfSkyrim.dll + its INI month map), else the calendar
#    (Evening Star to Sun's Dawn winter, First Seed to Second Seed spring, Mid Year to Last Seed summer, the rest autumn).
#    name, label, (av, magnitude), extra rule shown in the description
SEASONS = [
    ('Winter', 'Winter Hearth', ('ResistFrost', 20), 'Warming at a site restores 50% more cold.'),
    ('Spring', 'Spring Thaw', ('HealRateMult', 15), ''),
    ('Summer', 'Summer Plenty', ('StaminaRateMult', 15), 'Site provisions yield one more of each item.'),
    ('Autumn', 'Harvest Moon', ('CarryWeight', 20), ''),
]
SEASON_WARMTH_MUL, SEASON_SUMMER_YIELD = 1.5, 1
SEASON_MONTHS = [1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 1]  # calendar fallback, Morning Star (0) .. Evening Star (11); 1 winter .. 4 autumn
# 11. site recipes: crafted at the site's own cooking fire or pot (vanilla CraftingCookpot keyword) while you stand in an
#    established site (rank II+). The DLL sets HW_SiteHere (SEASON_BLOCK['site_here']) to the ENABLED index + 1, or
#    RECIPE_HUNTER for the Hunter's Camp (Hunter rank II+), else 0.
#    site, edid, name, model (EDID of a vanilla form), food, yield, value, components [(edid, n)],
#    effects [(vanilla MGEF edid, mag, dur) or (own av, mag, dur)]
RECIPE_HUNTER = 20  # 0.20.0: was 8 (ENABLED index + 1 now reaches 10)
RECIPE_RANK = 2
RECIPES = [
    ('Restoration', 'HW_BlessedBandages', 'Blessed Bandages', 'RuinsLinenPile01', False, 2, 40,
     [('RuinsLinenPile01', 1), ('SaltPile', 1), ('MountainFlower01Blue', 1)],
     [('AlchRestoreHealth', 50, 0), ('AlchCureDisease', 5, 0)]),
    ('Alteration', 'HW_RuneEtchedPlate', 'Rune-Etched Plate', 'IngotCorundum', False, 2, 60,
     [('IngotIron', 1), ('IngotCorundum', 1), ('SoulGemPettyFilled', 1)],
     [('DamageResist', 60, 300)]),
    ('Conjuration', 'HW_BoundWeaponTuning', 'Bound Weapon Tuning', 'VoidSalts', False, 2, 60,
     [('VoidSalts', 1), ('SoulGemPetty', 1), ('Nightshade', 1)],
     [('OneHandedMod', 15, 300), ('TwoHandedMod', 15, 300), ('MarksmanMod', 15, 300)]),
    ('Dwemer', 'HW_DwemerGearRepair', 'Dwemer Gear Repair Kit', 'DwarvenGear', False, 2, 60,
     [('DwarvenGear', 1), ('DwarvenOil', 1), ('Leather01', 1)],
     [('SmithingMod', 20, 600), ('HeavyArmorMod', 10, 600), ('LightArmorMod', 10, 600)]),
    ('War', 'HW_RationsOfTheLine', 'Rations of the Line', 'FoodBread01A', True, 2, 20,
     [('FoodBeef', 1), ('FoodBread01A', 1), ('SaltPile', 1)],
     [('FoodRestoreStamina', 50, 0), ('Stamina', 25, 600)]),
    ('Roost', 'HW_NightwatchDraught', 'Nightwatch Draught', 'FoodWineAlto', True, 2, 30,
     [('FoodWineAlto', 1), ('Nightshade', 1), ('deathBell', 1)],
     [('SneakMod', 20, 600), ('IllusionMod', 10, 600)]),
    ('Caravan', 'HW_TrailBread', 'Trail Bread', 'FoodBread01A', True, 3, 15,
     [('Wheat', 2), ('SaltPile', 1), ('FoodHoney', 1)],
     [('FoodRestoreHealth', 10, 0), ('CarryWeight', 25, 900)]),
    ('Hunter', 'HW_TrackersTea', "Tracker's Tea", 'FoodMead', True, 2, 20,
     [('Snowberry', 1), ('JuniperBerries', 1), ('CanisRoot01', 1)],
     [('MarksmanMod', 15, 600), ('SneakMod', 10, 600)]),
    # 0.20.0 (index 8+: ALCH/COBJ in RECIPE_BLOCK2; the Hunter's entry stays at index 7 so the old FormIDs keep their recipe)
    ('Destruction', 'HW_EmberTea', 'Ember Tea', 'FoodMead', True, 2, 30,
     [('FireSalts', 1), ('JuniperBerries', 1), ('SaltPile', 1)],
     [('DestructionMod', 10, 600), ('ResistFrost', 20, 600)]),
    ('Illusion', 'HW_ShadeWine', 'Shade Wine', 'FoodWineAlto', True, 2, 30,
     [('FoodWineAlto', 1), ('MothWingBlue', 1), ('deathBell', 1)],
     [('IllusionMod', 15, 600), ('SneakMod', 10, 600)]),
    ('Arcane', 'HW_ScholarsTea', "Scholar's Tea", 'FoodMead', True, 2, 25,
     [('MountainFlower01Blue', 1), ('Lavender', 1), ('SaltPile', 1)],
     [('MagickaRateMult', 25, 600)]),
]
RECIPE_BLOCK2 = dict(alch=0xF58, cobj=0xF68)  # 0.20.0: recipes 8+ (0xC70-0xC7F is full)


def recipe_ids(i):
    """(ALCH, COBJ) local FormIDs of RECIPES[i]."""
    sb = SEASON_BLOCK
    return (sb['alch'] + i, sb['cobj'] + i) if i < 8 else (RECIPE_BLOCK2['alch'] + i - 8, RECIPE_BLOCK2['cobj'] + i - 8)
VANILLA_MGEFS = {'AlchRestoreHealth', 'AlchCureDisease', 'FoodRestoreStamina', 'FoodRestoreHealth'}


def recipe_mgefs():
    """[(av, label)] own timed effects of the recipes, in id order (one MGEF per actor value)."""
    out = []
    for r in RECIPES:
        for e, m, d in r[8]:
            if e not in VANILLA_MGEFS and e not in [a for a, l in out]:
                out.append((e, r[2]))
    return out


EXTRA_EDIDS += [r[3] for r in RECIPES] + [c for r in RECIPES for c, n in r[7]] + sorted(VANILLA_MGEFS) + ['CraftingCookpot', 'VendorItemPotion', 'VendorItemFood']
EXTRA_EDIDS = list(dict.fromkeys(EXTRA_EDIDS))


# ===== 0.19.0 lair specialization core (docs/plans/lair-specialization.md rev 2) =====
# Site instances, the neutral starter camp, the builder workbench, type-unlock quests, slots. FormIDs:
#   0x874 FURN HW_BuilderCamp (the camp builder workbench, same Hearthfire workbench as the lair builders)
#   0xA40-0xA93 MISC HW_Tok_Up_<Site><bit> (upgrade tokens, ENABLED index * 12 + bit), 0xAA0-0xAA3 MISC dedication tokens
#   0xB40-0xB93 COBJ the upgrade recipes, 0xBA0-0xBA3 COBJ the dedication recipes (all under HW_LairBuilderKeyword)
#   0xC80-0xCAF INST_BLOCK (GLOBs, unlock QUSTs, the neutral camp's kit records)
INST_BLOCK = dict(bench_site=0xC80, bench_rank=0xC81, bench_built=0xC82,  # 0xC82-0xC8D HW_BenchBuilt0..11
                  free_slots=0xC8E, has_neutral=0xC8F, unlocked=0xC90, owns=0xC94,  # 0xC90-0xC93 / 0xC94-0xC97: Hunter, War, Roost, Caravan
                  unlock_quest=0xC98,  # 0xC98-0xC9B
                  neutral_bundle=0xCA0, neutral_recipe=0xCA1, neutral_kit=0xCA2, neutral_glob=0xCA3, neutral_chest=0xCA4,
                  bench_furn=0x874, up_token=0xA40, up_cobj=0xB40,
                  ded_token=0xAC0, ded_cobj=0xBC0,  # 0.20.0: moved from 0xAA0/0xBA0 (ten sites of upgrade tokens reach 0xAB7)
                  unlocked5=0xCA5, owns5=0xCA6,  # 0.20.0: the fifth style (Arcane)
                  attuned=0xCB0, attune_quest=0xCB6, free_lairs=0xCBC, bench_lair=0xCBD,  # 0.20.0, 6 each (Layouts kLairs order)
                  heart_token=0xCC0, heart_cobj=0xCC6,  # 0.20.0, 6 each
                  arcane_bundle=0xCCC, arcane_recipe=0xCCD, arcane_kit=0xCCE, arcane_glob=0xCCF, arcane_buff=0xCD0, arcane_mgef=0xCD1)
BENCH_NEUTRAL = 20  # HW_BenchSite while you stand in the neutral camp (1-10: ENABLED index + 1 for the ledger sites; 9 before 0.20.0)
CAMP_TYPES = ['Hunter', 'War', 'Roost', 'Caravan', 'Arcane']  # the camp styles a neutral camp can be dedicated to (unlocked/owns GLOB order)


def unlocked_id(n):
    return INST_BLOCK['unlocked'] + n if n < 4 else INST_BLOCK['unlocked5'] + 2 * (n - 4)


def owns_id(n):
    return INST_BLOCK['owns'] + n if n < 4 else INST_BLOCK['owns5'] + 2 * (n - 4)


def unlock_quest_id(n):
    return INST_BLOCK['unlock_quest'] + n if n < 4 else 0xC9C + (n - 4)
# Type-unlock quests (account-wide, once). The requirements are the ones the old camp bundles had, so nothing a
# player already earned is lost; finishing one rewards the dedication recipe at the builder workbench.
#   type, edid, name, objective, done text
UNLOCK_QUESTS = [
    ('Hunter', 'HW_Unlock_HuntersWay', "The Hunter's Way", 'Reach Archery 25', 'You can dedicate a camp as a Hunter\'s Camp at its builder workbench.'),
    ('War', 'HW_Unlock_Muster', 'Muster', 'Reach Smithing 30 and learn Steel Smithing', 'You can dedicate a camp as a War Camp at its builder workbench.'),
    ('Roost', 'HW_Unlock_BloodTithe', 'Blood Tithe', 'Be a vampire with Alchemy 30', 'You can dedicate a camp as a Night Roost at its builder workbench.'),
    ('Caravan', 'HW_Unlock_LongRoad', 'The Long Road', 'Reach Speech 25 and own a horse', "You can dedicate a camp as a Nomad's Caravan at its builder workbench."),
    ('Arcane', 'HW_Unlock_FirstWard', 'First Ward', 'Cast 50 spells at one of your standing camps or lairs',
     'You can dedicate a camp as an Arcane Camp at its builder workbench. The dedication takes a common soul gem.'),
]
FIRST_WARD_CASTS = 50
# ---- 0.20.0 Arcane Camp: school attunement, lair hearts, conversion (docs/plans/lair-specialization.md) ----
# Arcane Camp kit (crafted at any tanning rack once you own an Arcane Camp) and dedication materials
ARCANE_KIT = [('Leather01', 4), ('RuinsLinenPile01', 4), ('SoulGemPetty', 2), ('Firewood01', 4)]
ARCANE_DEDICATE = [('SoulGemCommon', 1), ('Leather01', 2), ('RuinsLinenPile01', 2)]
ARCANE_BUFF = dict(name='Arcane Rest', desc='Slept in an Arcane Camp: Magicka +25, Magicka regenerates 10% faster.',
                   effects=[('Arcane Rest: Deep Well', 'Magicka', 25), ('Arcane Rest: Clear Mind', 'MagickaRateMult', 10)])
# One attunement quest per lair school (Layouts kLairs order). Started when you own an Arcane Camp at rank III;
# done when its rule is met (src/SiteInstances.inl AttuneMet). Each sets HW_Attuned_<lair>.
#   lair, edid, name, objective, done text
ATTUNE = [
    ('Restoration', 'HW_Attune_MarasVigil', "Mara's Vigil", 'Reach Restoration 30', "You are attuned to Restoration. Craft a Heart of Mercy at your Arcane Camp's workbench."),
    ('Alteration', 'HW_Attune_StoneAnswers', 'Stone Answers', 'Reach Alteration 30', "You are attuned to Alteration. Craft a Heart of Stone at your Arcane Camp's workbench."),
    ('Conjuration', 'HW_Attune_SigilOath', 'Sigil Oath', 'Reach Conjuration 50', "You are attuned to Conjuration. Craft a Heart of Sigils at your Arcane Camp's workbench."),
    ('Dwemer', 'HW_Attune_TonalKey', 'The Tonal Key', 'Finish "Lost to the Ages"', "You are attuned to the Tonal Arts. Craft a Tonal Heart at your Arcane Camp's workbench."),
    ('Destruction', 'HW_Attune_ThreeFlames', 'Three Flames', 'Reach Destruction 30', "You are attuned to Destruction. Craft a Heart of Flame at your Arcane Camp's workbench."),
    ('Illusion', 'HW_Attune_Unseen', 'Unseen', 'Reach Illusion 30 or Sneak 40', "You are attuned to Illusion. Craft a Heart of Veils at your Arcane Camp's workbench."),
]
# Lair hearts: crafted at the Arcane Camp's builder workbench (rank III, attuned, a free lair slot). The token turns
# the Arcane Camp into a lair of that school. (lair, heart name, reagents [(edid, n)])
HEART_RANK = 3
HEART_GOLD = 500  # 0.25.0: legacy (bGoldCosts=1 only); a heart now takes its reagents + 15 kills of the school's theme
HEARTS = [
    ('Restoration', 'Heart of Mercy', [('SaltPile', 5)]),
    ('Alteration', 'Heart of Stone', [('IngotCorundum', 5)]),
    ('Conjuration', 'Heart of Sigils', [('VoidSalts', 5)]),
    ('Dwemer', 'Tonal Heart', [('DwarvenGear', 5)]),
    ('Destruction', 'Heart of Flame', [('FireSalts', 2), ('FrostSalts', 2), ('VoidSalts', 1)]),
    ('Illusion', 'Heart of Veils', [('Nightshade', 5)]),
]
HEART_COMMON = [('SoulGemGrand', 1)]
# Site slots from Hearth Renown (the sum of every instance's points): (renown, sites, of which lairs)
SLOTS = [(0, 1, 0), (100, 2, 1), (300, 3, 2), (700, 5, 3), (1300, 7, 5)]
# Neutral starter camp kit, crafted at any tanning rack: leather, linen wrap, firewood
NEUTRAL_KIT = [('Leather01', 2), ('LeatherStrips', 2), ('Firewood01', 2)]  # 0.36.1: leather strips (any tanning rack), not linen wraps from ruins
NEUTRAL_DEDICATE_GOLD = 100  # 0.25.0: legacy (bGoldCosts=1 only); dedicating now takes the style's old kit materials + 5 kills of the style's theme
# The camp builder workbench at the ledger camps: one slot per camp, placed by tools/cosmetic_place.py (key <Site>/bench/0)
BENCH_AT = {'War': P('HW_BuilderCamp', -150, 120, 90), 'Roost': P('HW_BuilderCamp', -300, -120, 90), 'Caravan': P('HW_BuilderCamp', 330, -300, 270),
            'Arcane': P('HW_BuilderCamp', -150, -330, 0)}
# 0.25.0 objectives (no gold): "objective met" GLOBs the DLL keeps current; every builder recipe also needs its one == 1
OBJ_BLOCK = dict(up_ok=0x890,     # 0x890-0x89B HW_ObjUp0..11 (the upgrade bits of the bench site)
                 ded_ok=0x89C,    # 0x89C-0x8A0 HW_ObjDedicate_<CAMP_TYPES>
                 heart_ok=0x8A1,  # 0x8A1-0x8A6 HW_ObjHeart_<lair> (Layouts kLairs order)
                 base_ok=0x8A7)   # 0x8A7-0x8AD HW_ObjBase0..6 (base_data.ALL_RECIPES order)
OBJ_BLOCK_END = 0x8AE
EXTRA_EDIDS += [e for e, n in NEUTRAL_KIT] + ['Gold001']
EXTRA_EDIDS += [e for e, n in ARCANE_KIT + ARCANE_DEDICATE + HEART_COMMON] + [e for h in HEARTS for e, n in h[2]]
EXTRA_EDIDS = list(dict.fromkeys(EXTRA_EDIDS))


# 0.26.0 the building bench: every ledger site's builder workbench (the lairs' own builder too) gets three decor
# pieces in its own style, each a recipe (materials, the site's rank), placed by the DLL at a slot that
# tools/cosmetic_place.py keeps clear (keys <Site>/decor/<n>). Cross-path elements: one signature element per style;
# any other site can build it into one of its two cross-path slots (<Site>/cross/<n>; every element must fit each slot)
# once that style's site is rank III. Sleeping at a site with another style's element also gives that style's rested
# blessing (it counts against the sleep-buff stack cap, [Sites] iSleepBuffStack).
DECOR_RANKS = (1, 2, 3)
DECOR = {  # site -> [(edid, label, scale, preferred P, [(material edid, n)])] x3
    'Restoration': [('CandleHornFloor01', 'Votive candles', 1.0, P('CandleHornFloor01', 260, 120, 0), [('IngotIron', 1), ('Firewood01', 1)]),
                    ('NobleWashBasin01', 'Healer\'s basin', 1.0, P('NobleWashBasin01', -200, 180, 90), [('IngotSilver', 1), ('IngotIron', 1)]),
                    ('HHBigPlanter01', 'Herb planter', 0.8, P('HHBigPlanter01', -260, -140, 0), [('Firewood01', 3), ('Leather01', 1)])],
    'Alteration': [('NobleLectern01', 'Lectern', 1.0, P('NobleLectern01', 200, 160, 180), [('Firewood01', 2), ('IngotIron', 1)]),
                   ('UpperShelf02', 'Reagent shelf', 0.9, P('UpperShelf02', -220, 160, 90), [('Firewood01', 3), ('IngotIron', 1)]),
                   ('ImpCandelabraCandle02', 'Candelabra', 0.9, P('ImpCandelabraCandle02', 220, -160, 0), [('IngotSilver', 1), ('IngotIron', 1)])],
    'Conjuration': [('BoneHumanSkullFullStatic', 'Ritual skull', 2.0, P('BoneHumanSkullFullStatic', 200, -160, 0), [('IngotIron', 1), ('Leather01', 1)]),
                    ('SovCandleStick03Static', 'Black candles', 1.2, P('SovCandleStick03Static', -200, -160, 0), [('IngotIron', 1), ('Firewood01', 1)]),
                    ('PeltFloor01', 'Summoning pelt', 0.7, P('PeltFloor01', -160, 200, 0), [('Leather01', 2), ('LeatherStrips', 2)])],
    'Dwemer': [('DweFloorLantern', 'Dwemer lantern', 0.8, P('DweFloorLantern', 240, 160, 0), [('IngotDwarven', 2)]),
               ('DweShelf01', 'Dwemer shelf', 1.0, P('DweShelf01', -240, 160, 90), [('IngotDwarven', 1), ('IngotIron', 1)]),
               ('DweFurnitureTableSqA01', 'Dwemer table', 0.9, P('DweFurnitureTableSqA01', 240, -160, 0), [('IngotDwarven', 2), ('IngotIron', 1)])],
    'War': [('CommonCrate01', 'Supply crate', 1.0, P('CommonCrate01', 200, 260, 0), [('Firewood01', 2), ('IngotIron', 1)]),
            ('Barrel02Static', 'Water barrel', 1.0, P('Barrel02Static', -220, 260, 0), [('Firewood01', 2), ('IngotIron', 1)]),
            ('FirewoodPileSmall01', 'Firewood stack', 1.0, P('FirewoodPileSmall01', 260, -220, 0), [('Firewood01', 4)])],
    'Roost': [('PeltFloor03', 'Dark pelt', 0.7, P('PeltFloor03', 220, 220, 0), [('Leather01', 2), ('LeatherStrips', 2)]),
              ('CandleHornTable01', 'Horn candle', 1.5, P('CandleHornTable01', -220, 220, 0), [('IngotIron', 1), ('Firewood01', 1)]),
              ('WRBrazierBowl01', 'Ember bowl', 0.8, P('WRBrazierBowl01', 240, -240, 0), [('IngotIron', 2), ('Firewood01', 2)])],
    'Caravan': [('CommonCrate02', 'Trade crate', 1.0, P('CommonCrate02', -200, 260, 0), [('Firewood01', 2), ('IngotIron', 1)]),
                ('HayMound01', 'Hay for the horses', 0.8, P('HayMound01', -300, -200, 0), [('Firewood01', 2), ('LeatherStrips', 2)]),
                ('Barrel02Static', 'Mead barrel', 1.0, P('Barrel02Static', 260, 260, 0), [('Firewood01', 2), ('IngotIron', 1)])],
    'Destruction': [('CandleLanternwithCandle01', 'Storm lantern', 1.5, P('CandleLanternwithCandle01', 220, 160, 0), [('IngotIron', 1), ('Firewood01', 1)]),
                    ('SOVBrazier01', 'Great brazier', 0.6, P('SOVBrazier01', -220, 160, 0), [('IngotIron', 2), ('IngotSteel', 1)]),
                    ('Campfire01Off', 'Cold hearth', 0.7, P('Campfire01Off', 220, -200, 0), [('Firewood01', 4)])],
    'Illusion': [('BlackreachCrystalS02', 'Glow crystal', 0.8, P('BlackreachCrystalS02', 200, 160, 0), [('GemAmethyst', 1), ('IngotSilver', 1)]),
                 ('GlazedCandlesStatic02', 'Glazed candles', 1.5, P('GlazedCandlesStatic02', -200, 160, 0), [('IngotIron', 1), ('Firewood01', 1)]),
                 ('RugRound03', 'Dreamer\'s rug', 0.7, P('RugRound03', 0, 200, 0), [('Leather01', 2), ('LeatherStrips', 1)])],
    'Arcane': [('DweClutterPedestal01', 'Focus pedestal', 0.8, P('DweClutterPedestal01', 220, 180, 0), [('IngotDwarven', 1), ('IngotSilver', 1)]),
               ('BlackreachCrystalM02', 'Arcane crystal', 0.6, P('BlackreachCrystalM02', -220, 180, 0), [('GemAmethyst', 1), ('IngotSilver', 1)]),
               ('ImpCandelabraCandle02', 'Candelabra', 0.9, P('ImpCandelabraCandle02', 220, -180, 0), [('IngotSilver', 1), ('IngotIron', 1)])],
}
CROSS = {  # style (site) -> (edid, label, scale): its signature element, buildable at the other sites
    'Restoration': ('RiftenTempleofMaraBowl01', "Mara's offering bowl", 0.8), 'Alteration': ('NorBookPedestal', 'Study pedestal', 0.8),
    'Conjuration': ('HagravenBloodbowl01', "Summoner's blood bowl", 1.0), 'Dwemer': ('DLC2DweClutterBrazierPed01', 'Dwemer brazier', 0.8),
    'War': ('ArcheryTarget', 'Practice target', 0.8), 'Roost': ('NorThroneSTATIC', 'Night throne', 0.7),
    'Caravan': ('HandCart01', "Trader's handcart", 0.7), 'Destruction': ('ImpBrazier01', 'Fire brazier', 1.0),
    'Illusion': ('BlackreachCrystalS03', 'Dream crystal', 0.8), 'Arcane': ('DweAstrolabe', 'Astrolabe', 0.45),
}
CROSS_SLOTS = 2
CROSS_RANK = 3        # the element's own style must be at this rank (its objectives) before others can build it
CROSS_COST = [('IngotIron', 2), ('Leather01', 1)]
CROSS_AT = {k: (P('X', 300, 0, 90), P('X', -300, 0, 270)) for k in ENABLED}  # preferred cross-path spots (moved clear)
EXTRA_EDIDS += sorted({d[0] for v in DECOR.values() for d in v} | {c[0] for c in CROSS.values()} |
                      {e for v in DECOR.values() for d in v for e, n in d[4]} | {e for e, n in CROSS_COST})
DECOR_BLOCK = dict(token=0x8B0,   # 0x8B0-0x8CD MISC HW_Tok_Decor_<site><n> (ENABLED order, 3 per site)
                   cobj=0x8D0,    # 0x8D0-0x8ED COBJ
                   cross_token=0x8EE,  # 0x8EE-0x8F7 MISC HW_Tok_Cross_<style>
                   cross_cobj=0xCD8,   # 0xCD8-0xCE1 COBJ
                   cross_ok=0xCE2,     # 0xCE2-0xCEB GLOB HW_CrossOk_<style> (that style's site is rank III and is not the bench site)
                   decor_built=0xCEC,  # 0xCEC-0xCEE GLOB HW_DecorBuilt0..2 (the bench site's decor)
                   cross_free=0xCEF)   # GLOB HW_CrossFree (free cross-path slots at the bench site)


def site(key):
    return next(s for s in SITES if s['key'] == key)


def check():
    """Static checks: unique bits, ranks ascending, ID budget, step shapes, MGEF budget."""
    errs = []
    for s in SITES:
        bits = [u['bit'] for u in s['upgrades']]
        if bits != list(range(len(bits))):
            errs.append(f"{s['key']}: bits {bits}")
        ranks = [u['rank'] for u in s['upgrades']]
        if ranks != sorted(ranks):
            errs.append(f"{s['key']}: ranks not ascending")
        if len(s['quests']) != 5:
            errs.append(f"{s['key']}: {len(s['quests'])} quests")
        labels = set()
        for rb in s['rank_buffs']:
            labels |= {(l, a) for l, a, m in rb}
        for u in s['upgrades']:
            if u['effect'] and u['effect'][0] == 'upbuff':
                labels |= {(l, a) for l, a, m in u['effect'][2]}
        for q in s['quests']:
            for r in q['reward']:
                if r[0] == 'buff':
                    labels.add((r[3], r[1]))
        s['_mgefs'] = sorted(labels)
        if len(labels) > OFF['chestref'] - OFF['mgef']:
            errs.append(f"{s['key']}: {len(labels)} effects > {OFF['chestref'] - OFF['mgef']}")
        slots = [u['effect'][1] for u in s['upgrades'] if u['effect'] and u['effect'][0] == 'upbuff']
        if any(x > 2 for x in slots):
            errs.append(f"{s['key']}: upbuff slot > 2")
        for q in s['quests']:
            for st in q['steps']:
                n = {'offer': 5, 'kill': 6, 'unique': 4, 'visit': 5, 'visitkw': 5, 'activate': 5, 'sleep': 4, 'build': 4,
                     'cast': 5, 'hits': 4, 'trips': 4, 'wait': 4}[st[0]]
                if len(st) != n:
                    errs.append(f"{s['key']} {q['name']}: step {st[0]} has {len(st)} fields")
                if st[0] == 'unique' and st[1] not in s['uniques']:
                    errs.append(f"{s['key']}: unique {st[1]}")
                if st[0] == 'build' and st[1] >= len(s['upgrades']):
                    errs.append(f"{s['key']}: build bit {st[1]}")
    for key, f in FOLLOWUP.items():  # 0.18.0 follow-up quests (the sixth entry)
        for st in f['steps']:
            n = {'offer': 5, 'kill': 6, 'visit': 5, 'visitkw': 5, 'activate': 5, 'sleep': 4, 'build': 4, 'cast': 5, 'hits': 4, 'trips': 4, 'wait': 4}[st[0]]
            if len(st) != n:
                errs.append(f"{key} {f['name']}: step {st[0]} has {len(st)} fields")
        if any(r[0] in ('buff', 'companion') for r in f['reward']):
            errs.append(f"{key} {f['name']}: follow-up rewards are points, items or provisions")
    if set(FOLLOWUP) != set(ENABLED) or set(RAIDS) != set(ENABLED) or set(DREAMS) != set(ENABLED) or set(TROPHY_AT) != set(ENABLED):
        errs.append('0.18.0 tables must cover every enabled site')
    if PF_BLOCK['followup_quest'] + len(ENABLED) > 0xC4F:  # 0.53.11: 0xC4F is HW_CampWolf (build_esp.py)
        errs.append('planned-features block overflow')
    sb = SEASON_BLOCK  # 0.18.1
    if len(SEASONS) != 4 or sb['spell'] + 4 > sb['mgef'] or sb['mgef'] + 4 > sb['site_here'] or len(SEASON_MONTHS) != 12:
        errs.append('season block layout')
    if sb['recipe_mgef'] + len(recipe_mgefs()) > sb['alch'] or len(RECIPES) > 8 + 16:
        errs.append('recipe block overflow')
    if [r[0] for r in RECIPES] != ENABLED[:7] + ['Hunter'] + ENABLED[7:]:
        errs.append('one site recipe per site (plus the Hunter)')
    for r in RECIPES:
        for e, m, d in r[8]:
            if e not in VANILLA_MGEFS and e not in AV:
                errs.append(f'recipe {r[1]}: unknown effect {e}')
    ib = INST_BLOCK  # 0.19.0
    if ib['up_token'] + 12 * len(ENABLED) > ib['ded_token'] or ib['up_cobj'] + 12 * len(ENABLED) > ib['ded_cobj'] or unlock_quest_id(len(UNLOCK_QUESTS) - 1) >= ib['neutral_bundle'] \
            or ib['ded_token'] + len(CAMP_TYPES) > 0xB00 or ib['ded_cobj'] + len(CAMP_TYPES) > 0xC00 or ib['arcane_mgef'] + 2 > 0xD00:
        errs.append('instance block layout')
    if [a[0] for a in ATTUNE] != [h[0] for h in HEARTS] or len(ATTUNE) != 6:
        errs.append('0.20.0: one attunement quest and one heart per lair, in kLairs order')
    if any(len(s['upgrades']) != 12 for s in SITES) or [q[0] for q in UNLOCK_QUESTS] != CAMP_TYPES:
        errs.append('0.19.0: twelve upgrades per site, unlock quests in CAMP_TYPES order')
    db = DECOR_BLOCK  # 0.26.0
    if db['token'] + 3 * len(ENABLED) > db['cobj'] or db['cobj'] + 3 * len(ENABLED) > db['cross_token'] or db['cross_token'] + len(ENABLED) > 0x900 \
            or db['cross_cobj'] + len(ENABLED) > db['cross_ok'] or db['cross_ok'] + len(ENABLED) > db['decor_built'] or db['cross_free'] > 0xCFF:
        errs.append('0.26.0 decor block layout')
    if sorted(DECOR) != sorted(ENABLED) or sorted(CROSS) != sorted(ENABLED) or any(len(v) != 3 for v in DECOR.values()):
        errs.append('0.26.0: three decor pieces and one cross-path element per site')
    for name, label, (av, mag), extra in SEASONS:
        if av not in AV:
            errs.append(f'season {name}: {av}')
    return errs


if __name__ == '__main__':
    e = check()
    print('\n'.join(e) if e else 'sites_data OK: ' + ', '.join(f"{s['key']}({len(s['_mgefs'])} fx)" for s in SITES))

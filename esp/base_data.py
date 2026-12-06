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
"""0.21.0 permanent bases: FormID block, compound stages (Hearth, Hall, Wings; 0.22.0 Walls and Keep), themes, bed
slots, recipes, the residents quest and (0.22.0) the portal stones. One data module drives the plugin records (esp/base_records.py), the DLL tables (tools/base_gen.py
writes src/BaseDefs.inl), the layout check (tools/basecheck.py) and the compound navmesh gate (tools/navcheck).

Local frame: the site's centre and heading (+Y is the site's front, as in sites_data). Angles below are math angles in
degrees (0 = +X, 90 = +Y); the palisade gate is at 270 (behind the site, -Y). Yaw is the game's (clockwise from +Y).
Every compound piece is a yard piece (it sits on the ground where it stands); nothing is placed inside the site's own
footprint (KEEP_OUT: the host and ledger pieces reach r 790 at most, see tools/basecheck.py).
"""
import math

# ---- FormID block 0xC03-0xC3F (0.21.0: 0xC03-0xC23; 0.22.0: 0xC24-0xC2A, see BLOCK2) ----
BLOCK = dict(anchor=0xC03,        # 0xC03-0xC05 REFR HW_BaseAnchor1..3 (XMarkerHeading, persistent, wait in the holding cell)
             loc=0xC06,           # 0xC06-0xC08 LCTN HW_BaseLocation1..3 (LocTypePlayerHouse, LocTypeDwelling)
             pack_sleep=0xC09,    # 0xC09-0xC0B PACK sleep near the slot's anchor
             pack_eat=0xC0C,      # 0xC0C-0xC0E PACK eat
             pack_sandbox=0xC0F,  # 0xC0F-0xC11 PACK sandbox
             quest=0xC12,         # QUST HW_Residents (30 aliases: slot * 10 + k; k 0 spouse, 1-6 children, 7-9 followers)
             glob=0xC13,          # 0xC13-0xC19 GLOB (GLOBS order)
             token=0xC1A,         # 0xC1A-0xC1E MISC (RECIPES order)
             cobj=0xC1F)          # 0xC1F-0xC23 COBJ
BLOCK_END = 0xC24
BLOCK2 = dict(glob=0xC24,         # 0xC24-0xC25 GLOB (GLOBS2 order)
              token=0xC26,        # 0xC26-0xC27 MISC (RECIPES2 order)
              cobj=0xC28,         # 0xC28-0xC29 COBJ
              portal=0xC2A)       # ACTI HW_PortalStone
BLOCK2_END = 0xC2B
BLOCK3 = dict(horse_mgef=0xC2B,   # 0.23.0 #13: 0xC2B-0xC2C MGEF Horse's Rest (stamina, stamina regeneration)
              horse_spell=0xC2D)  # SPEL HW_HorseRest (an ability on your horse, the DLL removes it after 12 game hours)
MAIN_QUEST = 0xC2E     # 0.24.0 QUST HW_MainQuest "The Hearthward Road" (linear progression; 0.29.0: kept so saves resolve, stopped)
BLOCK3_END = 0xC2F
CAMP_QUEST = 0xC2F     # 0.29.0 QUST HW_CampRoad "The Hearthward Road" rewritten for camp to base (docs/plans/camp-to-base.md)
# 0.31.0 home defense (docs/plans/home-defense-raids.md, camp-to-base.md section 5): 0xC30-0xC34
HOME = dict(quest=0xC30,          # QUST HW_HomeDefense "Defend Your Home" (alias 0 Home: the home's anchor, for the map marker)
            buff_mgef=0xC31,      # MGEF Hearth Defended (AttackDamageMult +0.1)
            buff_spell=0xC32,     # SPEL HW_HearthDefended (an ability; the DLL keeps it on you at home for 24 game hours)
            recover_mgef=0xC33,   # MGEF Recovering (HealRateMult -50, detrimental)
            recover_spell=0xC34)  # SPEL HW_Recovering (on a spouse hurt in a raid, a week)
HOME_END = 0xC35
# stage, journal entry, completes the quest
HOME_STAGES = [
    (10, 'Word came that raiders are gathering to strike my home. If I get back in time, I can defend it.', False),
    (20, 'The raiders are at my home. The children are hidden and safe; I must drive the attackers off before they reach the hearth.', False),
    (100, 'The home held. The raiders are broken and my family is safe.', True),
    (110, 'I was not there, but the defenses I built held the raiders off. My family is safe.', True),
    (150, 'The raiders broke through and wrecked part of my home. Nobody was taken and nothing was stolen; the damage can be repaired with materials at the workbench.', False),
    (160, 'The damage from the raid is repaired.', True),
]
# objective index, text (all point at alias 0, the home)
HOME_OBJECTIVES = [
    (10, 'Return home and defend it before the raiders strike'),
    (20, 'Drive off the raiders'),
    (25, 'Keep the raiders away from your hearth'),
    (30, 'Repair the wrecked pieces at your workbench'),
]
# 0.24.0: the main line. Stage/objective index = 10 * (step + 1); the DLL (Chain.inl) derives the step from what you own.
CHAIN = [
    ('Pitch camp', 'At a tanning rack, fashion a Camp Kit, then pitch your camp in open country. What you raise from here is paid in materials and in the work of your hands, never in coin.'),
    ("The Hunter's Way", "Reach Archery 25, then raise a hunter's add-on at your camp (a trophy board, a drying rack, or a Cat's Eye charm) after five beasts or kills with a bow."),
    ('Muster', 'Reach Smithing 30 with the Steel Smithing perk, then raise a war add-on at your camp (a training dummy or weapon rack) after five warriors felled.'),
    ('The Long Road', 'Reach Speech 25 and own a pack horse, then raise a hitching post or caravan trunk at your camp after five bandits on the roads.'),
    ('Blood Tithe', 'Reach Alchemy 30 as a vampire, or Alchemy 30 and Sneak 40 if you are not, then raise a blood chalice at your camp after five kills by night.'),
    ('First Ward', 'Cast spells while standing at your camp, then raise an arcane altar or enchanter there after five kills with magic.'),
    ('Attunement', "Grow your standing to the third degree and reach a school's attunement skill. When the time comes, a Lair Heart placed at your camp will attune that ground to the school."),
    ('First lair', "Craft a Lair Heart at your workbench and set it down at your camp or home, to attune that place to the school (its materials, fifteen kills of the school's theme, level 25)."),
    ('Permanent base', 'When your standing is sure (the third degree), found the camp as a lasting home.'),
    ('The Hall', 'Raise a hall at your home (materials, twenty kills of its theme, level 24). Your family may take up residence only when a proper house stands.'),
    ('The Wings', 'Raise the wings of your home (materials, thirty kills of its theme, level 30).'),
    ('The Walls', 'Raise the walls of your home (materials, forty kills of its theme, level 36).'),
    ('The Keep', 'Raise the keep of your home (materials, fifty kills of its theme, level 42). Portal stones stand at the fifth degree of standing.'),
    ('Portal stone', 'Bring a site to the fifth degree of standing (level 40 and its greatest foes) to raise its portal stone.'),
    ('The Factor and your staff', "Finish the Factor's charge, then hire a cook, a guard or a smith at a home of the third degree (five to eight kills of its theme)."),
]
# 0.29.0: The Hearthward Road, camp to base. Steps are derived from what you own (src/Chain.inl RoadStepDone); base
# steps come back with milestone 4 (bases grown piece by piece), appended after these.

CAMP_ROAD = [
    ('Pitch camp', 'At any tanning rack, bind leather, strips and firewood into a Camp Kit; carrying it teaches you to Set up Camp. Then, in open country, call upon Set up Camp: a fire, your kit and a hide to sleep on. What you raise from here is paid in materials and in the work of your hands, never in coin.'),
    ('First piece', 'Kneel at the fire or open your Camp Kit and choose Camp crafting. Fashion a piece for your camp, a workbench, a bedroll or a lean-to, and it will stand in its place by the fire.'),
    ('First standing', 'Your deeds at camp are remembered. When your standing has grown, furniture, small comforts and the first camp add-ons open at the bench.'),
    ('A floor of your own', 'Lay a floor of your own making beside the fire: a rug, a hide, planks, or a platform of wood or stone.'),
    ('Second standing', 'As your standing grows, the bench will yield crafting stations, braziers, tents, and further add-ons for the hunt, the road, and the night.'),
    ('A place to work', 'Set up a station at your camp: a tanning rack, grindstone, workbench, alchemy table, or enchanter — or a drying rack or fletching bench.'),
    ('Third standing', 'When your standing is sure, the camp may be founded as a lasting home.'),
    ('Foundations', 'Raise a platform of wood or stone and set it down at your camp.'),
    ('Fourth standing', 'Beds, tall shelves and fine furniture open at the bench.'),
    ('Fifth standing', 'The anvil, the smelter, and the finest pieces open at the bench.'),
    ('A camp of your own', 'Have five-and-twenty built pieces standing at your camp. Founding it as a lasting home comes next.'),
    # 0.30.0 milestone 4: the base steps (appended: quest stages only go forward)
    ('Found a base', 'When your standing is sure (the third degree), found the camp as a lasting home at the workbench. A hall, walls and a keep may follow. Those dear to you may take up residence only when a proper house stands: a hall, walls on every side, a door, and a bed for each who would live there.'),
    ('The Hall', 'Raise a hall at your home. Enclose it with walls and a door, and make beds within, before your family makes it their home.'),
    ('The Wings', 'Raise three buildings at your home: halls or tents.'),
    ('The Walls', 'At the fifth degree of standing, ring your home: eight wall or palisade sections and a gate.'),
    ('The Keep', 'Raise two towers and a keep at your home.'),
]
HORSE_REST = [  # (edid, name, ActorValue index, magnitude, description)
    ('HW_HorseRest_Stamina', "Horse's Rest: Wind", 26, 50, 'Stamina +50.'),
    ('HW_HorseRest_Regen', "Horse's Rest: Second Wind", 157, 50, 'Stamina regenerates 50% faster.'),
]
STAFF_HOME = (330.0, 2400.0)  # 0.23.0 #10: hired staff stand here at the Keep stage (theta, r: just inside the staff quarters)
STAFF_OFF = [(-90.0, -45.0), (90.0, -45.0), (0.0, -85.0)]  # cook, guard, smith (local x, y from STAFF_HOME)


def staff_spots():
    hx, hy = polar(STAFF_HOME[1], STAFF_HOME[0])
    return [(hx + dx, hy + dy) for dx, dy in STAFF_OFF]
SLOTS = 3
KIDS = 6
FOLLOWERS = 3
ALIASES_PER_SLOT = 10
GLOBS = ['HW_BaseHere', 'HW_BaseStage', 'HW_BaseHallOK', 'HW_BaseWingsOK', 'HW_BaseDouble', 'HW_BaseChildBeds', 'HW_BaseFollowerBeds']
GLOBS2 = ['HW_BaseWallsOK', 'HW_BaseKeepOK']  # 0.22.0

# vanilla forms (Skyrim.esm unless noted; no new masters, HearthFires is looked up at run time)
KW_PLAYER_HOUSE, KW_DWELLING = 0x0FC1A3, 0x0130DC
XMARKER_HEADING = 0x000034
PACK_TEMPLATES = {  # 0.21.0: copied from these vanilla packages, only the location changes (near our anchor)
    'sleep': ('DefaultSleepEditorLoc22x7', 0x01CB15, 2800),
    'eat': ('DefaultEatEditorLoc18x1', 0x01E61A, 1800),
    'sandbox': ('DefaultSandboxEditorLocation1024', 0x0317C8, 2400),
}
SPOUSE_QUEST = ('Skyrim.esm', 0x021382, 'LoveInterest')     # RelationshipMarriageFIN
ADOPTION_QUEST = ('HearthFires.esm', 0x0042B4, 'Child')     # BYOHRelationshipAdoption (aliases Child*)
FOLLOWER_QUEST = ('Skyrim.esm', 0x0750BA, 'Follower')       # DialogueFollower (DialogueFollowerScript)
POTENTIAL_FOLLOWER_FACTION = 0x05C84D
CURRENT_FOLLOWER_FACTION = 0x05C84E
QUEST_PRIORITY = 95

# ---- stages ----
UNITS_PER_M = 70.0
KEEP_OUT = 820.0  # compound pieces stay outside this radius (host + ledger pieces reach 790)
STAGES = [  # name, rank needed, palisade radius, height spread allowed under a building (units)
    dict(name='Hearth', rank=3, ring=1400.0, spread=210.0),
    dict(name='Hall', rank=4, ring=2100.0, spread=210.0),
    dict(name='Wings', rank=4, ring=2800.0, spread=315.0),
    # 0.22.0: the wall ring at 50 m for both (the plan's 45/60 m: a 60 m disk crosses up to 4 x 4 cells; see §13)
    dict(name='Walls', rank=5, ring=3500.0, spread=420.0),
    dict(name='Keep', rank=5, ring=3500.0, spread=420.0, renown=800),
]
NSTAGES = len(STAGES)
WALL_STAGE = 3
WALL_GATE_HALF = 300.0  # half the gate gap in the wall ring (units)
GATE_ANGLE = 270.0
GATE_HALF = 170.0  # half the gate gap (units)
SLOPE_P90_DEG = 12.0
GRID = 4.0 * UNITS_PER_M
KEEP_CLEAR = dict(road=20.0, marker=40.0, door=40.0, alias=40.0, base=60.0)  # metres beyond the palisade
WATER_DEPTH = 0.5 * UNITS_PER_M
SUGGEST_RADIUS_M = 150.0
BUDGET = dict(refs_per_stage=110, refs_total=190, lights=0)  # pieces placed by one stage-up (its buildings + its palisade or walls); all compound refs

THEMES = [  # name, palisade (edid, length, axis 'x'|'y', centre offset along the axis), small tent, large tent, large tent axis
    # fence_z: the fence's origin above the ground (WRFenceStr01's origin is at its middle: bounds z -53..53)
    dict(name='Imperial', fence=('WRFenceStr01', 282.0, 'y', 15.0), fence_z=48.0, small='ImperialTentSmall', large='ImperialTentLarge', large_axis='y',
         wall=('ImpExtWall01', 546.0, 'y', 0.0), wall_z=-30.0, tower='ImpExtTowerShort01', keep='ImpExtTower01', banner='CivilWarBanner01'),
    dict(name='Nordic', fence=('FenceWoven01', 287.0, 'x', 1.5), small='NorTentSmall', large='NorTentLarge', large_axis='x',
         wall=('WRWallStr01Stockades03', 690.0, 'x', 7.0), wall_z=100.0, tower='StockadeTower01', keep='NorTowerRuins01', banner='CivilWarBanner02'),
    dict(name='Wild', fence=('HagravenFence02', 182.0, 'y', 0.0), small='NorTentSmall', large='NorTentLarge', large_axis='x',
         wall=('StockadeWallStraight01', 422.0, 'x', -11.0), wall_z=120.0, tower='StockadeTower01', keep='NorTowerRuins01', banner='FarmBannerPost01'),
]
# 0.22.0 wall pieces: wall_z is the segment's origin above the ground (the stockades' origin is at their middle, the
# Imperial wall's at its foot; all sink a little so slopes don't show a gap). Towers flank the gate on the ring.
# default theme of each site type (0 neutral .. 11 Arcane; 0 and 1 never become bases)
TYPE_THEME = [0, 0, 0, 2, 1, 0, 1, 2, 1, 2, 0, 0]
FORGE_TYPES = {2, 3, 4, 8, 9}  # War, Roost, Caravan, Dwemer, Destruction: a forge wing; the rest a library

# extra forms the pieces use (base_gen resolves them from the forms cache)
EDIDS = ['XMarkerHeading', 'PlayerHouseChest', 'CommonBedDouble01', 'CommonBedChild01', 'CommonBed01', 'ImperialTentSmall', 'ImperialTentLarge',
         'NorTentSmall', 'NorTentLarge', 'WRFenceStr01', 'FenceWoven01', 'HagravenFence02', 'NobleTableLongBench01', 'CraftingBlacksmithAnvil',
         'CraftingBlacksmithArmorWorkbench', 'CraftingBlacksmithSharpeningWheel', 'CraftingTanningRackMarker', 'CraftingAlchemyWorkbench',
         'CraftingEnchantingWorkbench', 'NobleShelf01', 'CraftingBlacksmithForgeSTATIC', 'CraftingSmelterMarker1',
         # 0.22.0 walls, towers, keeps, banners, the portal stone's model
         'ImpExtWall01', 'WRWallStr01Stockades03', 'StockadeWallStraight01', 'ImpExtTowerShort01', 'StockadeTower01', 'ImpExtTower01',
         'NorTowerRuins01', 'CivilWarBanner01', 'CivilWarBanner02', 'FarmBannerPost01', 'GiantObeliskBlue01']

# ---- recipes at the builder workbench (HW_LairBuilderKeyword); the DLL takes the token back and builds ----
# (token edid, name, token model, components (edid, count), gold, conditions [(glob, op, value)]; op 0 ==, 3 >=, 4 <)
RECIPES = [
    ('HW_Tok_BaseHall', 'Compound: raise the Hall (rank IV)', 'Clutter\\Containers\\MiscSackLarge.nif',
     [('IngotIron', 10), ('Firewood01', 20), ('Leather01', 10)], 1500, [('HW_BaseHere', 0, 1), ('HW_BaseHallOK', 0, 1)]),
    ('HW_Tok_BaseWings', 'Compound: build the Wings (rank IV)', 'Clutter\\Containers\\MiscSackLarge.nif',
     [('IngotSteel', 10), ('Firewood01', 30), ('LeatherStrips', 10)], 2500, [('HW_BaseHere', 0, 1), ('HW_BaseWingsOK', 0, 1)]),
    ('HW_Tok_BaseDoubleBed', 'Compound: a double bed', 'Furniture\\Bedroll\\BedrollGround.nif',
     [('Firewood01', 6), ('Leather01', 2), ('LeatherStrips', 2)], 100, [('HW_BaseHere', 0, 1), ('HW_BaseDouble', 0, 0)]),
    ('HW_Tok_BaseChildBed', 'Compound: a child\'s bed', 'Furniture\\Bedroll\\BedrollGround.nif',
     [('Firewood01', 4), ('Leather01', 1)], 50, [('HW_BaseHere', 0, 1), ('HW_BaseChildBeds', 4, 0)]),  # value set per stage below
    ('HW_Tok_BaseFollowerBed', 'Compound: a bed for a follower', 'Furniture\\Bedroll\\BedrollGround.nif',
     [('Firewood01', 4), ('Leather01', 2)], 50, [('HW_BaseHere', 0, 1), ('HW_BaseFollowerBeds', 4, 0)]),
]
# HW_BaseChildBeds / HW_BaseFollowerBeds hold how many MORE beds the stage has room for (the DLL sets them), so the
# recipe condition is "> 0": op 2 (>) value 0.
RECIPES[3] = RECIPES[3][:5] + ([('HW_BaseHere', 0, 1), ('HW_BaseChildBeds', 2, 0)],)
RECIPES[4] = RECIPES[4][:5] + ([('HW_BaseHere', 0, 1), ('HW_BaseFollowerBeds', 2, 0)],)
# 0.22.0 (BLOCK2): the Walls and the Keep. HW_BaseKeepOK also needs Renown 800 (the DLL checks it).
RECIPES2 = [
    ('HW_Tok_BaseWalls', 'Compound: raise the Walls (rank V)', 'Clutter\\Containers\\MiscSackLarge.nif',
     [('IngotIron', 20), ('IngotSteel', 10), ('Firewood01', 40)], 4000, [('HW_BaseHere', 0, 1), ('HW_BaseWallsOK', 0, 1)]),
    ('HW_Tok_BaseKeep', 'Compound: raise the Keep (rank V, Renown 800)', 'Clutter\\Containers\\MiscSackLarge.nif',
     [('IngotSteel', 20), ('IngotIron', 10), ('Firewood01', 40), ('LeatherStrips', 10)], 6000, [('HW_BaseHere', 0, 1), ('HW_BaseKeepOK', 0, 1)]),
]
ALL_GLOBS = GLOBS + GLOBS2
ALL_RECIPES = RECIPES + RECIPES2


def glob_id(i):
    return BLOCK['glob'] + i if i < len(GLOBS) else BLOCK2['glob'] + i - len(GLOBS)


def token_id(i):
    return BLOCK['token'] + i if i < len(RECIPES) else BLOCK2['token'] + i - len(RECIPES)


def cobj_id(i):
    return BLOCK['cobj'] + i if i < len(RECIPES) else BLOCK2['cobj'] + i - len(RECIPES)


# ---- 0.22.0 portal stones (#6): a rank V site's stone; linked stones teleport between each other ----
PORTAL = dict(edid='HW_PortalStone', name='Portal Stone', model='Clutter\\Giant\\GiantObeliskBlue01.nif', model_of='GiantObeliskBlue01',
              verb='Touch', base_r=1000.0, base_theta=225.0, temp_r_min=900.0, temp_extra=250.0, temp_theta=225.0, mark_out=170.0)


# ---- layout ----
def _rad(d):
    return math.radians(d)


def outward_yaw(theta):
    """Yaw that points a piece's +Y away from the centre at math angle theta."""
    return (90.0 - theta) % 360.0


def tangent_yaw(theta, axis):
    """Yaw that lays a piece's long axis ('x' or 'y') along the circle at theta."""
    return (-theta) % 360.0 if axis == 'y' else (-theta - 90.0) % 360.0


def rot(dx, dy, yaw):
    """A piece-local offset turned by the piece's yaw (the game's convention, as Sites' Local())."""
    a = _rad(yaw)
    c, s = math.cos(a), math.sin(a)
    return dx * c + dy * s, -dx * s + dy * c


def polar(r, theta):
    return r * math.cos(_rad(theta)), r * math.sin(_rad(theta))


def P(ed, x, y, yaw, role, scale=1.0, slot=None, z=0.0):
    return dict(ed=ed, x=round(x, 1), y=round(y, 1), z=z, yaw=round(yaw % 360.0, 1), scale=scale, role=role, slot=slot)


def tower_arc(theme):
    """Arc distance (units) from the gate centre to each gate tower's centre."""
    return WALL_GATE_HALF + TOWER_HALF[THEMES[theme]['tower']]


TOWER_HALF = {'ImpExtTowerShort01': 528.0, 'StockadeTower01': 300.0}  # half the tower's width along the ring


def ring(theme, stage):
    """The palisade of a stage: segments along the circle, a gap at the gate. From the Walls on: the wall ring, its gate
    between two towers (role 'ring' too: they are part of the wall)."""
    walls = stage >= WALL_STAGE
    t = THEMES[theme]
    ed, length, axis, off = t['wall'] if walls else t['fence']
    R = STAGES[stage]['ring']
    n = math.ceil(2 * math.pi * R / (length * 0.96))
    out = []
    for k in range(n):
        th = GATE_ANGLE + (k + 0.5) * 360.0 / n
        d = (th - GATE_ANGLE + 180.0) % 360.0 - 180.0
        if walls:
            if abs(_rad(d)) * R < tower_arc(theme):  # the gate and the gate side of the towers
                continue
        elif abs(_rad(d)) * R < GATE_HALF + length / 2 + 20.0:
            continue
        x, y = polar(R, th)
        yaw = tangent_yaw(th, axis)
        ox, oy = rot(off, 0.0, yaw) if axis == 'x' else rot(0.0, off, yaw)
        out.append(P(ed, x - ox, y - oy, yaw, 'ring', z=t.get('wall_z' if walls else 'fence_z', 0.0)))
    if walls:
        for sgn in (-1.0, 1.0):
            th = GATE_ANGLE + sgn * math.degrees(tower_arc(theme) / R)
            x, y = polar(R, th)
            out.append(P(t['tower'], x, y, outward_yaw(th), 'ring'))
    return out


def tent(theme, size, theta, r):
    t = THEMES[theme]
    ed = t['small'] if size == 'small' else t['large']
    axis = 'x' if size == 'small' else t['large_axis']
    x, y = polar(r, theta)
    return P(ed, x, y, tangent_yaw(theta, axis), 'tent'), axis


def in_tent(tp, axis, offsets, ed, role, slot0=None, turn=0.0):
    """Pieces in a row along a tent's long axis."""
    out = []
    for i, o in enumerate(offsets):
        dx, dy = (o, 0.0) if axis == 'x' else (0.0, o)
        ox, oy = rot(dx, dy, tp['yaw'])
        out.append(P(ed, tp['x'] + ox, tp['y'] + oy, tp['yaw'] + turn, role, slot=None if slot0 is None else slot0 + i))
    return out


def stage_pieces(theme, stage, site_type):
    """Buildings of one stage (no ring, no beds) and its bed slots: ([pieces], {'double': [..], 'child': [..], 'follower': [..]})."""
    pieces, beds = [], dict(double=[], child=[], follower=[])
    if stage == 0:  # Hearth: a small tent with the double bed, a large tent with 2 child beds and a follower bed, the chest
        a, ax = tent(theme, 'small', 150.0, 1080.0)
        pieces.append(a)
        beds['double'] += in_tent(a, ax, [0.0], 'CommonBedDouble01', 'bed2')
        b, bx = tent(theme, 'large', 30.0, 1070.0)
        pieces.append(b)
        turn = 0.0 if bx == 'x' else 90.0
        beds['child'] += in_tent(b, bx, [-190.0, 0.0], 'CommonBedChild01', 'bed', turn=turn)
        beds['follower'] += in_tent(b, bx, [190.0], 'CommonBed01', 'bed', turn=turn)
    elif stage == 1:  # Hall: the hall tent with the long table, a workshop row, a large tent with 2 child beds and a follower bed
        h, hx = tent(theme, 'large', 90.0, 1700.0)
        pieces.append(h)
        pieces += in_tent(h, hx, [0.0], 'NobleTableLongBench01', 'table', turn=0.0 if hx == 'x' else 90.0)
        th = 330.0
        for o, ed in zip([-270.0, -90.0, 90.0, 270.0], ['CraftingBlacksmithAnvil', 'CraftingBlacksmithArmorWorkbench',
                                                         'CraftingBlacksmithSharpeningWheel', 'CraftingTanningRackMarker']):
            x, y = polar(1700.0, th)
            ox, oy = rot(o, 0.0, outward_yaw(th))
            pieces.append(P(ed, x + ox, y + oy, outward_yaw(th) + 180.0, 'station'))
        c, cx = tent(theme, 'large', 210.0, 1700.0)
        pieces.append(c)
        turn = 0.0 if cx == 'x' else 90.0
        beds['child'] += in_tent(c, cx, [-190.0, 0.0], 'CommonBedChild01', 'bed', turn=turn)
        beds['follower'] += in_tent(c, cx, [190.0], 'CommonBed01', 'bed', turn=turn)
    elif stage == 3:  # Walls: the wall ring (ring()) and two banners inside the gate
        for sgn in (-1.0, 1.0):
            th = GATE_ANGLE + sgn * math.degrees(320.0 / 2850.0)
            x, y = polar(2850.0, th)
            pieces.append(P(THEMES[theme]['banner'], x, y, outward_yaw(th) + 180.0, 'decor'))
    elif stage == 4:  # Keep: the keep at the back, staff quarters (three beds for 0.23.0's hired staff)
        x, y = polar(2700.0, 90.0)
        pieces.append(P(THEMES[theme]['keep'], x, y, outward_yaw(90.0) + 180.0, 'keep'))
        q, qx = tent(theme, 'large', 330.0, 2650.0)
        pieces.append(q)
        turn = 0.0 if qx == 'x' else 90.0
        pieces += in_tent(q, qx, [-190.0, 0.0, 190.0], 'CommonBed01', 'bed', turn=turn)
        for sgn in (-1.0, 1.0):
            th = 90.0 + sgn * 17.0
            x, y = polar(2600.0, th)
            pieces.append(P(THEMES[theme]['banner'], x, y, outward_yaw(th) + 180.0, 'decor'))
    else:  # Wings: quarters (2 child beds, a follower bed) and a library or a forge
        w, wx = tent(theme, 'large', 150.0, 2420.0)
        pieces.append(w)
        turn = 0.0 if wx == 'x' else 90.0
        beds['child'] += in_tent(w, wx, [-190.0, 0.0], 'CommonBedChild01', 'bed', turn=turn)
        beds['follower'] += in_tent(w, wx, [190.0], 'CommonBed01', 'bed', turn=turn)
        if site_type in FORGE_TYPES:
            th = 30.0
            for o, ed, sc in [(-260.0, 'CraftingBlacksmithForgeSTATIC', 1.0), (40.0, 'CraftingSmelterMarker1', 0.5), (300.0, 'CraftingBlacksmithAnvil', 1.0)]:
                x, y = polar(2420.0, th)
                ox, oy = rot(o, 0.0, outward_yaw(th))
                pieces.append(P(ed, x + ox, y + oy, outward_yaw(th) + 180.0, 'station' if ed != 'CraftingBlacksmithForgeSTATIC' else 'decor', scale=sc))
        else:
            e, ex = tent(theme, 'large', 30.0, 2420.0)
            pieces.append(e)
            turn = 0.0 if ex == 'x' else 90.0
            pieces += in_tent(e, ex, [-230.0, 230.0], 'NobleShelf01', 'decor', turn=turn)
            pieces += in_tent(e, ex, [-80.0], 'CraftingAlchemyWorkbench', 'station', turn=turn)
            pieces += in_tent(e, ex, [80.0], 'CraftingEnchantingWorkbench', 'station', turn=turn)
    return pieces, beds


CHEST = P('PlayerHouseChest', *polar(900.0, 90.0), outward_yaw(90.0) + 180.0, 'chest')  # placed once at founding, kept through theme changes


def compound(theme, stage, site_type):
    """Everything standing at a stage (0 Hearth, 1 Hall, 2 Wings, 3 Walls, 4 Keep): earlier stages' buildings, this
    stage's ring, and every bed slot unlocked so far."""
    pieces, beds = [], dict(double=[], child=[], follower=[])
    for s in range(stage + 1):
        p, b = stage_pieces(theme, s, site_type)
        pieces += p
        for k in beds:
            beds[k] += b[k]
    return [CHEST] + pieces + ring(theme, stage), beds


def portal_piece():
    """The portal stone's spot in a compound (inside the Hearth's palisade, clear of every stage's buildings)."""
    x, y = polar(PORTAL['base_r'], PORTAL['base_theta'])
    return P(PORTAL['model_of'], x, y, outward_yaw(PORTAL['base_theta']) + 180.0, 'portal')


def check():
    assert BLOCK['cobj'] + len(RECIPES) <= BLOCK_END and BLOCK['glob'] + len(GLOBS) <= BLOCK['token']
    assert BLOCK['token'] + len(RECIPES) <= BLOCK['cobj']
    assert BLOCK2['glob'] + len(GLOBS2) <= BLOCK2['token'] and BLOCK2['token'] + len(RECIPES2) <= BLOCK2['cobj']
    assert BLOCK2['cobj'] + len(RECIPES2) <= BLOCK2['portal'] < BLOCK2_END <= 0xC40 and BLOCK2['glob'] >= BLOCK_END
    assert BLOCK3_END <= CAMP_QUEST < 0xC40
    assert CAMP_QUEST < HOME['quest'] and max(HOME.values()) < HOME_END <= 0xC40 and len(set(HOME.values())) == len(HOME)
    assert BLOCK3['horse_mgef'] >= BLOCK2_END and BLOCK3['horse_mgef'] + len(HORSE_REST) <= BLOCK3['horse_spell'] < BLOCK3_END <= 0xC40
    for t in range(len(THEMES)):
        for st in range(NSTAGES):
            p, b = compound(t, st, 2)
            k = min(st, 2)
            assert len(b['double']) == 1 and len(b['child']) == 2 * (k + 1) and len(b['follower']) == k + 1, (t, st)
    assert len(compound(0, 2, 2)[1]['child']) == KIDS and len(compound(0, 2, 2)[1]['follower']) == FOLLOWERS


check()

#!/usr/bin/env python3
"""Renzo-Hearthward 0.2.1 lair layouts: single source of truth.

Every lair is a small room built on a real vanilla/DLC floor platform. This script
  * resolves every base form (Skyrim/DLC by EditorID, Wintersun by local ID, our own esp records),
  * measures every mesh (tools/preview/nif.py) and the floor's real top surface (height map),
  * sets each piece's height from the floor it stands on and rejects pieces that straddle two levels,
  * checks every pair of solid pieces for overlap, and that every bed/station/shrine/chest is
    reachable from the entrance on foot (grid BFS, 40-unit step limit),
  * writes src/Layouts.h, esp/generated.json (our decor statics) and tools/sizes.json,
  * with --plans renders docs/plans/<Lair>.png (top-down) and docs/plans/<Lair>-3q.png (3/4 view).

Coordinates: game units, lair-local. Origin = lair centre on the floor platform's origin. +Y points away
from you (the entrance is at -Y, where you stand when you cast). Yaw is the Skyrim Z angle in degrees
(clockwise seen from above): a piece with yaw a has its local +Y pointing at (sin a, cos a).
Workstations are used from their local -Y side; beds have the headboard at local -Y; chairs face -Y.
"""
import json, math, sys, itertools, os
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools' / 'preview'))
FORMS = json.loads(Path(os.environ.get('HW_FORMS', '/workspace/hw-forms-cache.json')).read_text())
BY_ED = {}
for f in FORMS:
    if f.get('ed'):
        BY_ED.setdefault(f['ed'], f)
PLUG = {'Skyr': 'Skyrim.esm', 'Upda': 'Update.esm', 'Dawn': 'Dawnguard.esm', 'Drag': 'Dragonborn.esm', 'Hear': 'HearthFires.esm'}
WINTERSUN = 'Wintersun - Faiths of Skyrim.esp'
ESP = 'Renzo-Hearthward.esp'
# Wintersun shrine activators (soft dependency: resolved at runtime, skipped if Wintersun is absent).
WSN = {
    'WSN_Altar_Misc_Magnus_Activator': (0x065C05, r'Clutter\Ruins\Ruins_Altar01.nif', 'Shrine of Magnus'),
    'WSN_Altar_Daedra_Azura_Activator_Idol': (0x2D00B0, r'Wintersun\Nickorasu\AzuraStatue01.nif', 'Shrine of Azura'),
    'WSN_Altar_Misc_Mannimarco_Activator': (0x3D283F, r'Clutter\Bones\HumanSkullFullStatic.nif', 'Shrine of Mannimarco'),
}
U = 70.0  # units per metre

# --------------------------------------------------------------------------------------------------
# Our own esp records referenced by layouts (fixed IDs) and generated decor statics (0x900+).
OWN = {'HW_LairStorageRef': 0x805}
LAIR_IDS = ('Restoration', 'Alteration', 'Conjuration', 'Dwemer', 'Destruction', 'Illusion')  # 0.20.0: + Destruction, Illusion
for i, t in enumerate(LAIR_IDS):
    OWN[f'HW_Light{t}'] = 0x860 + i
    OWN[f'HW_Builder{t}'] = 0x870 + i if i < 4 else 0x871 + i   # 0x874 is HW_BuilderCamp (0.19.0): 0.20.0 lairs at 0x875+
BUILDER_MODEL = {}   # filled from the lair definitions
NECRO = r'Renzo\Hearthward\HearthwardDome.nif'   # 0.16.1: Hearthward's own dome (tools/art/dome.py), same 296-unit radius as the old sphere
NECRO_R = 296.0
DECO = {}  # 'HW_Deco_<ed>' -> dict(id, model, bounds)
def deco(src):
    """A plain static copy of a vanilla container/misc mesh (decor only: nothing to loot, nothing to pick up)."""
    name = 'HW_Deco_' + src
    if name not in DECO:
        f = BY_ED[src]
        DECO[name] = dict(id=0x900 + len(DECO), model=f['m'], bounds=f.get('b') or [0] * 6, src=src)
    return name

def model_of(ed):
    if ed in WSN: return WSN[ed][1]
    if ed in DECO: return DECO[ed]['model']
    if ed == 'HW_LairStorageRef': return None
    if ed.startswith('HW_Builder'): return BUILDER_MODEL[ed[10:]]
    f = BY_ED.get(ed)
    return f.get('m') if f else None

# --------------------------------------------------------------------------------------------------
class P(dict):
    """One placed piece."""
def piece(ed, x, y, yaw=0.0, *, z=None, dz=0.0, scale=1.0, role='decor', solid=True, on=None, label=None, use=None, light=None, opt='core'):
    return P(ed=ed, x=float(x), y=float(y), yaw=float(yaw) % 360, z=z, dz=dz, scale=scale, role=role, solid=solid, on=on,
             label=label, use=use, light=light, opt=opt)
def out_yaw(x, y):   # local +Y points away from the centre (stations used from the centre side, chairs face in)
    return math.degrees(math.atan2(x, y)) % 360
def in_yaw(x, y):    # local +Y points to the centre (beds: headboard outward)
    return (out_yaw(x, y) + 180) % 360
def polar(deg, r):   # deg clockwise from +Y
    a = math.radians(deg); return r * math.sin(a), r * math.cos(a)

def shrine(divine, x, y, yaw, base='ShrineBaseStatic', base_h=56.0, opt='extra'):
    """A vanilla divine shrine (works with Wintersun worship as it does in the world) on its pedestal."""
    return [piece(base, x, y, yaw, opt=opt),
            piece(divine, x, y, yaw, dz=base_h - 55.0, role='shrine', solid=False, on=base, opt=opt,
                  label=divine.replace('Shrine', 'Shrine ').replace('of', 'of ').replace('Of', 'of '), use=(0, -55))]

def pedestal(x, y, yaw=0.0):
    """The lair's centre shrine pedestal: the DLL puts the chosen deity's shrine on (or in place of) it.
    The space it reserves is the footprint of the biggest floor-standing choice (Azura's statue)."""
    return [piece('ShrineBaseStatic', x, y, yaw, role='pedestal', label='Centre shrine', use=(0, -60))]

BENCH = r'_BYOH\Furniture\CraftingWorkbench01.nif'   # Hearthfire carpenter's workbench (mesh by path, no master)
def builder(lair, x, y, yaw, *_ignored, scale=1.0):
    """The lair builder: Hearthfire's carpenter's workbench, standing on the floor, used from local -Y (marker at the origin)."""
    return [piece(f'HW_Builder{lair}', x, y, yaw, scale=scale, role='builder', solid=True, label='Lair builder', use=(0, -30))]

def light(lair, x, y, dz, opt='core'):
    return piece(f'HW_Light{lair}', x, y, 0, dz=dz, role='light', solid=False, opt=opt)

# --------------------------------------------------------------------------------------------------
# The four lairs. Every lair has the same core: Lair Storage, a bed, a campfire with a cooking spit, the
# centre shrine pedestal and the planning table (lair builder). Crafting stations only where they fit the
# theme (option 'station'), themed decor (option 'extra'), extra lights (option 'lights', off by default)
# and up to three follower beds (options 'bed1'..'bed3', off by default). Nothing can be picked up or moved.
def restoration():
    """Sanctuary of Mara's Mercy: a pale hexagonal temple. The raised dais in the middle holds the centre
    shrine, facing you as you come up the steps, and the canopy bed behind it between two nightstands.
    The lower ring around the dais: Lair Storage at the back, the linen wardrobe and a follower bed back
    left, the hearth and kitchen on the left, the healer's corner (alchemy lab, herb planter) and the
    planning table on the right, two more follower beds back right."""
    F = [dict(ed='SERuinsWaygatePlatform01', x=0, y=0, yaw=0, scale=2.0)]
    I = []
    I += pedestal(0, -84)
    I += [piece('NobleBedDouble02L', 0, 66, 180, role='bed', label='Bed'),
          piece('NobleEndTable01', -102, 100, 0, label='Nightstand'), piece('SovCandleStick01Static', -102, 100, 0, on='NobleEndTable01', solid=False),
          piece('NobleEndTable01', 102, 100, 0, label='Nightstand'), piece('SovCandleStick01Static', 102, 100, 0, on='NobleEndTable01', solid=False),
          light('Restoration', 0, -40, 210), light('Restoration', 0, 120, 170)]
    def at(a, r=262): return polar(a, r)
    I += [piece('HW_LairStorageRef', *at(352, 265), out_yaw(*at(352)), role='chest', label='Lair Storage', use=(0, -45)),
          # 0.6.0: Mara's statue and her temple's offering bowl in the back corners.
          piece('RiftenTempleofMaraBowl01', *at(0, 396), 0, scale=0.65, label="Mara's offering bowl"),
          piece('StatueMara01', *at(332, 362), in_yaw(*at(332)), scale=0.5, label='Statue of Mara')]
    hx, hy = at(273, 315)
    I += [piece('Campfire01Off', hx, hy, 0, scale=0.45, solid=True, label='Eternal hearth'),
          piece('FXfireWithEmbers01_Cheap', hx, hy, 0, dz=10, scale=0.7, solid=False),  # 0.6.1: centred in the fire ring (the _lite mesh's embers spill to one side)
          piece('CraftingCookingFireSpit', hx, hy, 0, scale=0.7, role='cook', solid=False, label='Cooking spit', use=(0, -75)),
          # 0.6.0: no kettle or pot; a candle and a bowl of the temple's on the table instead.
          piece('UpperTableSquare01', *at(248, 262), out_yaw(*at(248)), scale=0.75, label='Cooking table'),
          piece('CandleHornTable01', *at(250, 268), 30, on='UpperTableSquare01', solid=False),
          piece(deco('SilverBowl01'), *at(244, 252), 0, on='UpperTableSquare01', solid=False),
          light('Restoration', hx, hy, 130, opt='lights')]
    I += [piece('CraftingAlchemyWorkbench', *at(80, 245), out_yaw(*at(80)), role='station', label='Alchemy lab', use=(0, -30), opt='station'),
          piece('HHBigPlanter01', *at(108, 325), 0, scale=0.7, label='Herb planter'),
          light('Restoration', *at(80, 260), 140, opt='lights')]
    I += builder('Restoration', *at(135, 232), out_yaw(*at(135)), 'UpperTableSquare01', 0.75)
    # 0.6.0: the way in - a round rug at the foot of the steps, tall candelabras and two small braziers either side,
    # flower planters along the front walls, soft light.
    I += [piece('RugRound01', 0, -275, 0, scale=0.8, solid=False, label='Rug'),  # 0.6.1: wholly on the entrance level (r 190..360)
          piece('ImpCandelabraCandle02', *at(6, 340), 0, scale=0.8, label='Candelabra'),
          piece('ImpCandelabraCandle02', *at(343, 342), 0, scale=0.8, label='Candelabra'),
          piece('ImpBrazier01', *at(164, 476), 0, scale=0.7, label='Brazier'),
          piece('FXfireWithEmbers01_Cheap', *at(164, 476), 0, dz=24, scale=0.6, solid=False),  # 0.6.1: flames above the bowl
          piece('ImpBrazier01', *at(196, 476), 0, scale=0.7, label='Brazier'),
          piece('FXfireWithEmbers01_Cheap', *at(196, 476), 0, dz=24, scale=0.6, solid=False),
          light('Restoration', *at(164, 476), 70), light('Restoration', *at(196, 476), 70),
          piece('HHBigPlanter01', *at(164, 410), 0, scale=0.5, label='Flower planter'),
          piece('HHBigPlanter01', *at(196, 410), 0, scale=0.5, label='Flower planter'),
          light('Restoration', 0, -300, 120),
          light('Restoration', *at(180, 440), 90)]
    # 0.6.0: the dais: small rugs either side of the bed.
    # 0.6.1: wholly on the raised dais (radius 160), centred between the bed's side and the dais edge, axis-aligned.
    I += [piece('RugRound03', -115, -5, 0, scale=0.45, solid=False, label='Rug'),
          piece('RugRound03', 115, -5, 0, scale=0.45, solid=False, label='Rug')]
    # 0.6.0: a low shelf with candles and a bowl by the way in, an end table with a candle by the herb planter.
    I += [piece('UpperShelf02', *at(150, 362), out_yaw(*at(150)), scale=0.7, label='Shelf'),
          piece('SovCandleStick03Static', *at(146, 362), 0, on='UpperShelf02', solid=False),
          piece(deco('SilverBowl01'), *at(154, 362), 0, on='UpperShelf02', solid=False),
          piece('NobleEndTable01', *at(64, 335), 0, label='End table'),
          piece('CandleHornTable01', *at(64, 335), 0, on='NobleEndTable01', solid=False)]
    I += [piece('HHFurnitureBedSingle01', *at(307, 272), out_yaw(*at(307)) + 90, role='bed2', label='Follower bed', opt='bed1'),
          piece('HHFurnitureBedSingle01', *at(31, 285), out_yaw(*at(31)) - 90, role='bed2', label='Follower bed', opt='bed2'),
          piece('HHFurnitureBedSingle01', *at(215, 275), out_yaw(*at(215)) + 90, role='bed2', label='Follower bed', opt='bed3')]
    # 0.16.3: the outer tiers are 32-unit ledges (a jump, not a step); a Snow Elf stair runs from the ground up the
    # front tiers to the main ring (rise 64, ~6-unit steps). Top tread 1 unit under the ring so nothing z-fights.
    ST = [dict(ed='SERuinsStairsFree01', x=0, y=-424, z=-37.0, yaw=0, scale=0.45)]
    return dict(id='Restoration', lift=4.0, stairs=ST, contact=-64.0, name="Sanctuary of Mara's Mercy", spell=0x820, buff=0x830, buffName="Mara's Mercy",
                floor=F, items=I, outline=('hex', 2.0), chest=r'Furniture\Noble\NobleChest01.nif', light=(255, 214, 150),
                dome_rgb=(1.0, 0.66, 0.0), shrine_default='Mara', shrine_room=55.0, builder_model=BENCH,
                builder_name="Mara's Ledger")

def alteration():
    """Bastion of Stone: a Nordic hall on a blue runic floor ringed by standing stones. The centre shrine
    stands in the middle of the hall; the beds in a row along the back wall (yours on the left, the
    follower beds beside it) with Lair Storage at the foot of yours; the enchanter's nook (arcane
    enchanter, alchemy lab) on the left wall; the fire pit and kitchen on the right; planning table front right."""
    S = 0.62; o = 512 * S
    F = [dict(ed='NorPlatBgCorOut01', x=-o, y=-o, yaw=0, scale=S), dict(ed='NorPlatBgCorOut01', x=-o, y=o, yaw=90, scale=S),
         dict(ed='NorPlatBgCorOut01', x=o, y=o, yaw=180, scale=S), dict(ed='NorPlatBgCorOut01', x=o, y=-o, yaw=270, scale=S)]
    I = []
    I += pedestal(0, 10)
    I += [piece('PeltFloor03', 0, 10, 0, scale=1.1, solid=False, opt='extra'), light('Alteration', 0, 10, 200)]
    I += [piece('HHFurnitureBedSingle01', -225, 200, 180, role='bed', label='Bed'),
          piece('NobleEndTable01', -145, 268, 0, label='Nightstand'),
          piece('CandleHornTable01', -145, 268, 0, on='NobleEndTable01', solid=False),
          piece('HW_LairStorageRef', -225, 62, 0, role='chest', label='Lair Storage', use=(0, -45)),
          light('Alteration', -170, 200, 150)]
    I += [piece('HHFurnitureBedSingle01', -65, 195, 180, role='bed2', label='Follower bed', opt='bed1'),
          piece('HHFurnitureBedSingle01', 50, 195, 180, role='bed2', label='Follower bed', opt='bed2'),
          piece('HHFurnitureBedSingle01', 165, 195, 180, role='bed2', label='Follower bed', opt='bed3')]
    I += [piece('HHFirePit01', 195, -15, 0, scale=0.8, solid=False, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', 195, -15, 0, dz=-8, scale=0.6, solid=False),
          piece('CraftingCookingFireSpit', 195, -15, 270, scale=0.7, role='cook', solid=False, label='Cooking spit', use=(0, -80)),
          piece('UpperTableSquare01', 265, 95, 0, scale=0.6, label='Cooking table'),
          piece(deco('GlazedPot01Nordic'), 265, 95, 0, on='UpperTableSquare01', solid=False),
          piece('FirewoodPileSmall01', 285, -80, 0, opt='extra'),
          light('Alteration', 195, -15, 120, opt='lights')]
    I += [piece('CraftingEnchantingWorkbench', -175, -95, 270, scale=0.85, role='station', label='Arcane enchanter', use=(0, -30), opt='station'),
          piece('CraftingAlchemyWorkbench', -180, -232, 270, scale=0.95, role='station', label='Alchemy lab', use=(0, -30), opt='station'),
          light('Alteration', -210, -160, 110, opt='lights')]
    I += builder('Alteration', 205, -215, 90, 'UpperTableSquare01', 0.7)
    I += [piece('CandleHornFloor01', 262, 268, 0, opt='extra'),
          piece('Barrel02Static', 265, 175, 0, label='Water barrel', opt='extra')]
    for k, a in enumerate((0, 45, 90, 135, 225, 270, 315)):
        I.append(piece('TG08StandingStone' if k % 2 else 'GiantObeliskBlue01', *polar(a, 470), a + 180, scale=0.9 if k % 2 else 0.55,
                       solid=True, role='stone', opt='extra'))
    # 0.16.3: raised to the Sanctuary's height (floor 64 above the ground it meets, like Mara's main ring). The
    # Nordic platform is 635 units deep, so its own flared stone sides reach the ground. The Nordic platform's own
    # stair set (cap, middle, cap) down the front at 0.35: 8-unit risers, top landing 1 unit under the floor edge;
    # the run carries on under the levelled ground (only the part above the ground counts as footprint).
    S2 = 0.35; w = 256 * S2
    ST = [dict(ed='NorPlatBgStairCapL01', x=-w, y=-307, z=-1.7, yaw=0, scale=S2),
          dict(ed='NorPlatBgStairMid02', x=0, y=-307, z=-1.7, yaw=0, scale=S2),
          dict(ed='NorPlatBgStairCapR01', x=w, y=-307, z=-1.7, yaw=0, scale=S2)]
    return dict(id='Alteration', lift=4.0, stairs=ST, contact=-64.0, raised=True, name='Bastion of Stone', spell=0x821, buff=0x831, buffName='Stoneward Repose',
                floor=F, items=I, outline=('square', 300.0), chest=r'Clutter\Ruins\Ruins_LargeChest.nif', light=(140, 185, 255),
                dome_rgb=(0.55, 0.95, 1.0), shrine_default='Kynareth', shrine_room=85.0, builder_model=BENCH,
                builder_name="Runecarver's Table")

def conjuration():
    """Daedric Pocket Lair: a round slab of Apocrypha stone. The centre shrine stands in the ritual circle
    (four dark candelabra, the sigil stone hanging above); the Dunmer bed at the back; Lair Storage, the hearth
    and the kitchen round the left; the arcane enchanter and the staff table (planning table) on the right;
    follower beds in the gaps round the rim."""
    S = 0.8
    F = [dict(ed='ApoPlatFree01', x=0, y=0, yaw=0, scale=S)]
    I = []
    I += pedestal(0, 0)
    I += [piece('AtrFrgSigilStoneStatic', 0, 0, 0, dz=240, scale=1.4, solid=False, opt='extra'),
          light('Conjuration', 0, 0, 190)]
    I += [piece('ImpCandelabraCandle01', *polar(a, 152), 0, scale=0.7, opt='extra') for a in (45, 135, 225, 315)]
    def at(a, r=300): return polar(a, r)
    I += [piece('DLC2DarkElfBedDouble01', 0, 298, 180, role='bed', label='Bed'),
          piece('DLC2DarkElfTableRound01', *at(22, 330), 0, scale=0.6, label='Nightstand'),
          piece('BoneHumanSkullFullStatic', *at(22, 330), 30, on='DLC2DarkElfTableRound01', solid=False, opt='extra'),
          piece('HW_LairStorageRef', *at(274, 300), out_yaw(*at(274)), role='chest', label='Lair Storage', use=(0, -45)),
          light('Conjuration', 0, 290, 150)]
    hx, hy = at(245, 290)
    I += [piece('Campfire01Off', hx, hy, 0, scale=0.5, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', hx, hy, 0, dz=4, scale=0.5, solid=False),
          piece('CraftingCookingFireSpit', hx, hy, out_yaw(hx, hy) + 90, scale=0.7, role='cook', solid=False, label='Cooking spit', use=(0, -75)),
          piece('DLC2DarkElfTableRound01', *at(205, 300), 0, scale=0.7, label='Cooking table'),
          piece(deco('GlazedPot02Nordic'), *at(205, 300), 0, on='DLC2DarkElfTableRound01', solid=False),
          piece(deco('DLC2DarkElfUrn01Food_NoRespawn'), *at(224, 345), 0, label='Water urn', opt='extra'),
          light('Conjuration', hx, hy, 120, opt='lights')]
    I += [piece('CraftingEnchantingWorkbench', *at(86, 265), out_yaw(*at(86)), scale=0.8, role='station', label='Arcane enchanter', use=(0, -30), opt='station'),
          light('Conjuration', *at(90, 240), 120, opt='lights')]
    I += builder('Conjuration', *at(160, 250), out_yaw(*at(160)))
    I += [piece('HHFurnitureBedSingle01', *at(316, 280), out_yaw(*at(316)) + 90, role='bed2', label='Follower bed', opt='bed1'),
          piece('HHFurnitureBedSingle01', *at(48, 290), out_yaw(*at(48)) - 90, role='bed2', label='Follower bed', opt='bed2'),
          piece('HHFurnitureBedSingle01', *at(122, 300), out_yaw(*at(122)) - 90, role='bed2', label='Follower bed', opt='bed3')]
    # 0.16.3: raised to the Sanctuary's height; the Apocrypha slab is 819 deep, so its sides reach the ground.
    # Apocrypha stepped stair block at the front (8-unit steps); its top landing tucks 1 unit under the slab edge.
    ST = [dict(ed='ApoPlatBStair01', x=0, y=-456.6, z=-77.2, yaw=0, scale=0.3)]
    return dict(id='Conjuration', lift=4.0, stairs=ST, contact=-64.0, raised=True, name='Daedric Pocket Lair', spell=0x822, buff=0x832, buffName="Oblivion's Pact",
                floor=F, items=I, outline=('circle', 512.0 * S), chest=r'DLC01\SoulCairn\sc_chest02.nif', light=(175, 105, 255),
                dome_rgb=(0.50, 0.05, 1.0), shrine_default='Azura', shrine_room=80.0, builder_model=BENCH,
                builder_name='Summoning Table')

def dwemer():
    """Dwemer Field Station: an orderly rectangle of Dwemer platform. The centre shrine stands in the middle;
    the bed, follower beds and Lair Storage along the back wall; the forge line (workbench, grindstone,
    smelter) down the right wing; the hearth in a bronze bowl on the left wing; the planning table front left."""
    S = 0.5; ax = 768 * S; ay = 512 * S; C = 'DLC2DwePlatBgCorOut01'; W = 'DLC2DwePlatBgWall02'
    F = [dict(ed=C, x=-ax, y=-ay, yaw=0, scale=S), dict(ed=C, x=-ax, y=ay, yaw=90, scale=S),
         dict(ed=C, x=ax, y=ay, yaw=180, scale=S), dict(ed=C, x=ax, y=-ay, yaw=270, scale=S),
         dict(ed=W, x=0, y=-ay, yaw=0, scale=S), dict(ed=W, x=0, y=ay, yaw=180, scale=S)]
    I = []
    I += pedestal(0, -45)
    I += [light('Dwemer', 0, -45, 190)]
    I += [piece('DweFurnitureBedDouble01', -140, 135, 180, role='bed', label='Bed'),
          
          piece('HW_LairStorageRef', -140, -5, 0, role='chest', label='Lair Storage', use=(0, -45)),
          light('Dwemer', -140, 150, 170)]
    I += [piece('DweFurnitureBedSingle01', 30, 140, 180, role='bed2', label='Follower bed', opt='bed1'),
          piece('DweFurnitureBedSingle01', 140, 140, 180, role='bed2', label='Follower bed', opt='bed2'),
          piece('DweFurnitureBedSingle01', 250, 140, 180, role='bed2', label='Follower bed', opt='bed3')]
    I += [piece('DweClutterBowlShape01', -295, -105, 0, scale=0.95, dz=14, solid=False, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', -295, -105, 0, dz=10, scale=0.6, solid=False),
          piece('CraftingCookingFireSpit', -295, -105, 90, scale=0.75, role='cook', solid=False, use=(0, 70), label='Cooking spit'),
          piece('DweFurnitureTableSqA01', -300, -10, 0, scale=0.6, label='Cooking table'),
          piece(deco('DwarvenPot01'), -300, -10, 0, on='DweFurnitureTableSqA01', solid=False),
          light('Dwemer', -295, -105, 130, opt='lights')]
    I += [piece('CraftingBlacksmithArmorWorkbench', 270, -5, 90, scale=0.9, role='station', label='Workbench', use=(0, -110), opt='station'),
          piece('CraftingBlacksmithSharpeningWheel', 150, -105, 180, scale=0.9, role='station', label='Grindstone', use=(0, -30), opt='station'),
          piece('CraftingSmelterMarker1', 290, -150, 90, scale=0.33, role='station', label='Smelter', use=(0, -80), opt='station'),
          light('Dwemer', 260, -40, 140, opt='lights')]
    I += builder('Dwemer', -165, -120, 180)
    I += [piece('DweFloorLanternOn', 335, 215, 0, scale=0.4, opt='extra'),
          piece('DweShelf01', -320, 200, 0, label='Shelf', opt='extra'), piece('DweClutterIncenseBrnr01', -320, 200, 0, scale=0.6, on='DweShelf01', solid=False, opt='extra')]
    # 0.16.3: raised to the Sanctuary's height; the Dwemer platform pieces are 512 deep. The Dwemer platform's own
    # stair set (cap, middle, cap) down the front at 0.3: 7-unit risers, top landing 1 unit under the floor edge;
    # the run carries on under the levelled ground (only the part above the ground counts as footprint).
    S2 = 0.3; w = 256 * S2
    ST = [dict(ed='DLC2DwePlatBgStairCapL01', x=-w, y=-249.6, z=1.4, yaw=0, scale=S2),
          dict(ed='DLC2DwePlatBgStairMid02', x=0, y=-249.6, z=1.4, yaw=0, scale=S2),
          dict(ed='DLC2DwePlatBgStairCapR01', x=w, y=-249.6, z=1.4, yaw=0, scale=S2)]
    return dict(id='Dwemer', lift=4.0, stairs=ST, contact=-64.0, raised=True, name='Dwemer Field Station', spell=0x823, buff=0x833, buffName='Tonal Attunement',
                floor=F, items=I, outline=('rect', 372.0, 250.0), chest=r'Clutter\Dwemer\DweChest01.nif', light=(255, 170, 80),
                dome_rgb=(0.95, 0.36, 0.04), shrine_default='Zenithar', shrine_room=78.0, builder_model=BENCH,
                builder_name="Engineer's Schematic Table")

def destruction():
    """0.20.0 Elemental Forgecamp: a square of warm Akaviri stone (Sky Haven Temple platform) for the Destruction
    school. The centre shrine stands between four braziers; the beds along the back wall with Lair Storage at the
    foot of yours; the forge line (anvil, arcane enchanter) on the left; the hearth and kitchen on the right;
    planning table front right. Hostiles who step inside the ward burn (src/Lair.cpp, ForgeWard)."""
    S = 0.62; o = 512 * S
    C = 'SkyHavenTmpExtPlatCorOut01'
    F = [dict(ed=C, x=-o, y=-o, yaw=0, scale=S), dict(ed=C, x=-o, y=o, yaw=90, scale=S),
         dict(ed=C, x=o, y=o, yaw=180, scale=S), dict(ed=C, x=o, y=-o, yaw=270, scale=S)]
    I = []
    I += pedestal(0, 10)
    I += [light('Destruction', 0, 10, 200)]
    I += [piece('ImpBrazier01', *polar(a, 160), 0, scale=0.5, opt='extra') for a in (135, 225)]
    I += [piece('HHFurnitureBedSingle01', -225, 200, 180, role='bed', label='Bed'),
          piece('NobleEndTable01', -145, 268, 0, label='Nightstand'),
          piece('CandleHornTable01', -145, 268, 0, on='NobleEndTable01', solid=False),
          piece('HW_LairStorageRef', -225, 62, 0, role='chest', label='Lair Storage', use=(0, -45)),
          light('Destruction', -170, 200, 150)]
    I += [piece('HHFurnitureBedSingle01', -65, 195, 180, role='bed2', label='Follower bed', opt='bed1'),
          piece('HHFurnitureBedSingle01', 50, 195, 180, role='bed2', label='Follower bed', opt='bed2'),
          piece('HHFurnitureBedSingle01', 165, 195, 180, role='bed2', label='Follower bed', opt='bed3')]
    I += [piece('Campfire01Off', 195, -40, 0, scale=0.5, solid=True, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', 195, -40, 0, dz=4, scale=0.55, solid=False),
          piece('CraftingCookingFireSpit', 195, -40, 270, scale=0.7, role='cook', solid=False, label='Cooking spit', use=(0, -80)),
          light('Destruction', 195, -40, 120, opt='lights')]
    I += [piece('CraftingBlacksmithAnvil', -200, -60, 270, scale=1.0, role='station', label='Anvil', use=(0, -30), opt='station'),
          piece('CraftingEnchantingWorkbench', -180, -205, 270, scale=0.85, role='station', label='Arcane enchanter', use=(0, -30), opt='station'),
          light('Destruction', -210, -130, 110, opt='lights')]
    I += builder('Destruction', 205, -215, 90)
    I += [piece('SOVBrazier01', 265, 265, 0, scale=0.45, opt='extra')]
    # Raised to the Sanctuary's height like the Bastion (the Sky Haven platform shares the Nordic platform's
    # shape: 635 units deep at 0.62, its sides reach the ground). Its own stair set (cap, middle, cap) at 0.35.
    S2 = 0.35; w = 256 * S2
    ST = [dict(ed='SkyHavenTmpExtPlatStairCapL01', x=-w, y=-307, z=-1.7, yaw=0, scale=S2),
          dict(ed='SkyHavenTmpExtPlatStairMid02', x=0, y=-307, z=-1.7, yaw=0, scale=S2),
          dict(ed='SkyHavenTmpExtPlatStairCapR01', x=w, y=-307, z=-1.7, yaw=0, scale=S2)]
    return dict(id='Destruction', lift=4.0, stairs=ST, contact=-64.0, raised=True, name='Elemental Forgecamp', spell=0x824, buff=0x834, buffName='Kindled Will',
                floor=F, items=I, outline=('square', 300.0), chest=r'Clutter\Ruins\Ruins_LargeChest.nif', light=(255, 120, 50),
                dome_rgb=(1.0, 0.30, 0.05), shrine_default='Akatosh', shrine_room=85.0, builder_model=BENCH,
                builder_name="Elementalist's Table")

def illusion():
    """0.20.0 Veiled Hollow: a long rectangle of dark castle stone for the Illusion school, kept hidden
    by its veil (hostiles further than 20 m lose track of you while you are inside; src/Lair.cpp, Veil). The centre
    shrine in the middle under a cloud of moths; the bed, follower beds and Lair Storage along the back wall; the
    alchemy lab and arcane enchanter down the right wing; the hearth on the left wing; the planning table front left."""
    # Castle Volkihar platform kit (Dawnguard): 3 x 2 flat tiles at 0.5 (768 x 512), sheer 256-deep faces on every
    # edge and corner caps, so the only way up is the stair.
    S = 0.5; t = 512 * S
    F = []
    for i in (-1, 0, 1):
        for j in (-0.5, 0.5):
            F.append(dict(ed='CasPlatMid01', x=i * t, y=j * t, yaw=0, scale=S))
        F.append(dict(ed='CasPlatFront01', x=i * t, y=-0.5 * t, yaw=0, scale=S))
        F.append(dict(ed='CasPlatFront01', x=i * t, y=0.5 * t, yaw=180, scale=S))
    for j in (-0.5, 0.5):
        F.append(dict(ed='CasPlatFront01', x=-t, y=j * t, yaw=90, scale=S))
        F.append(dict(ed='CasPlatFront01', x=t, y=j * t, yaw=270, scale=S))
    F += [dict(ed='CasPlatCorOut01', x=t, y=-0.5 * t, yaw=0, scale=S), dict(ed='CasPlatCorOut01', x=-t, y=-0.5 * t, yaw=90, scale=S),
          dict(ed='CasPlatCorOut01', x=-t, y=0.5 * t, yaw=180, scale=S), dict(ed='CasPlatCorOut01', x=t, y=0.5 * t, yaw=270, scale=S)]
    I = []
    I += pedestal(0, -45)
    I += [piece('DLC1AncestorMothStaticCloud', 0, -45, 0, dz=170, scale=0.6, solid=False, opt='extra'),
          light('Illusion', 0, -45, 190)]
    I += [piece('NobleBedDouble01', -140, 130, 180, role='bed', label='Bed'),
          piece('HW_LairStorageRef', -165, -5, 0, role='chest', label='Lair Storage', use=(0, -45)),
          light('Illusion', -140, 150, 170)]
    I += [piece('HHFurnitureBedSingle01', 30, 135, 180, role='bed2', label='Follower bed', opt='bed1'),
          piece('HHFurnitureBedSingle01', 140, 135, 180, role='bed2', label='Follower bed', opt='bed2'),
          piece('HHFurnitureBedSingle01', 250, 135, 180, role='bed2', label='Follower bed', opt='bed3')]
    I += [piece('HHFirePit01', -295, -100, 0, scale=0.7, solid=False, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', -295, -100, 0, dz=-8, scale=0.55, solid=False),
          piece('CraftingCookingFireSpit', -295, -100, 90, scale=0.7, role='cook', solid=False, use=(0, 70), label='Cooking spit'),
          piece('UpperTableSquare01', -305, 10, 0, scale=0.55, label='Cooking table'),
          piece(deco('GlazedPot01Nordic'), -305, 10, 0, on='UpperTableSquare01', solid=False),
          light('Illusion', -295, -100, 130, opt='lights')]
    I += [piece('CraftingAlchemyWorkbench', 240, -35, 90, scale=0.9, role='station', label='Alchemy lab', use=(0, -30), opt='station'),
          piece('CraftingEnchantingWorkbench', 160, -115, 180, scale=0.8, role='station', label='Arcane enchanter', use=(0, -30), opt='station'),
          light('Illusion', 260, -40, 140, opt='lights')]
    I += builder('Illusion', -165, -120, 180)
    I += [piece('BlackreachCrystalS03', -315, -205, 30, scale=0.5, solid=False, opt='extra'),
          piece('BlackreachCrystalS02', -315, 190, 200, scale=0.6, solid=False, opt='extra'),
          piece('BlackreachCrystalS02', 335, -200, 110, scale=0.6, solid=False, opt='extra')]
    # Raised to the Sanctuary's height. The castle's own stone stair at 0.4 (10-unit risers) climbs the front face;
    # its top step tucks 1 unit under the floor edge and the run carries on under the levelled ground.
    S2 = 0.4
    ST = [dict(ed='CasPlatStair01', x=0, y=-288 - 128 * S2 + 2, z=-1 - 244 * S2, yaw=0, scale=S2)]
    return dict(id='Illusion', lift=4.0, stairs=ST, contact=-64.0, raised=True, name='Veiled Hollow', spell=0x825, buff=0x835, buffName='Veil of Quiet',
                floor=F, items=I, outline=('rect', 416.0, 288.0), chest=r'Furniture\Noble\NobleChest01.nif', light=(200, 160, 255),
                dome_rgb=(0.78, 0.55, 1.0), shrine_default='Julianos', shrine_room=78.0, builder_model=BENCH,
                builder_name='Illusionist\'s Table')

LAIRS = [l for l in (restoration(), alteration(), conjuration(), dwemer(), destruction(), illusion()) if l]
for _L in LAIRS:
    BUILDER_MODEL[_L['id']] = _L['builder_model']

# --------------------------------------------------------------------------------------------------
# Centre shrine choices. 'ped' = stands on the centre pedestal; 'floor' = replaces the pedestal and stands
# on the floor (big statues/altars). z is the mesh origin above the pedestal origin / floor, computed from
# the real mesh bounds so nothing floats or sinks. Vanilla divine shrines already float their emblem 55 u
# above their origin, i.e. exactly on top of ShrineBaseStatic.
DIVINES = ['Akatosh', 'Arkay', 'Dibella', 'Julianos', 'Kynareth', 'Mara', 'Stendarr', 'Talos', 'Zenithar']
WSN_SHRINES = [  # key, Wintersun local id, mode, scale, how far the mesh is sunk (fraction of its height; None = own origin)
    ('Azura', 0x2D00B0, 'floor', 0.30, 0.0), ('Molag Bal', 0x0C6099, 'floor', 0.60, None), ('Malacath', 0x0C60C4, 'floor', 0.70, 0.0),
    ('Sanguine', 0x0C60C5, 'ped', 1.0, 0.0), ('Peryite', 0x0FDD3E, 'floor', 0.55, 0.35), ('Hircine', 0x107FC5, 'floor', 0.75, 0.0),
    ('Jyggalag', 0x107FC6, 'floor', 0.95, 0.0), ('Namira', 0x107FC7, 'ped', 1.6, 0.0), ('Sheogorath', 0x107FC8, 'ped', 1.3, 0.0),
    ('Vaermina', 0x09D7FA, 'ped', 1.6, 0.0), ('Hermaeus Mora', 0x107FC4, 'ped', 1.0, 0.0), ('Shor', 0x107FCB, 'floor', 1.0, 0.0),
    ('Sithis', 0x107FCC, 'floor', 1.0, 0.0), ('Trinimac', 0x107FCD, 'floor', 0.75, 0.0), ('Magnus', 0x065C05, 'floor', 0.75, 0.0),
    ('Mannimarco', 0x3D283F, 'ped', 1.6, 0.0), ('Phynaster', 0x0935B3, 'floor', 0.55, 0.0), ('Xarxes', 0x0F8C25, 'floor', 0.55, 0.0),
    ('Syrabane', 0x019B85, 'floor', 0.75, 0.0), ('Satakal', 0x1B964C, 'ped', 2.0, 0.0), ('the HoonDing', 0x1B964D, 'ped', 2.0, 0.0),
    ('Tall Papa', 0x1B964E, 'ped', 2.0, 0.0), ('Morwha', 0x1C89C7, 'ped', 2.0, 0.0), ('Leki', 0x26FD37, 'ped', 2.0, 0.0),
    ('Sai', 0x1B964F, 'ped', 1.0, 0.0), ('the Old Ways', 0x1B964B, 'ped', 1.0, 0.0), ('Baan Dar', 0x1B9650, 'floor', 0.9, 0.0),
    ('Rajhin', 0x1B9652, 'floor', 0.9, 0.0), ("Riddle'Thar", 0x1B9653, 'floor', 0.9, 0.0), ('Ebonarm', 0x1B9651, 'floor', 0.9, 0.0),
    ('Jephre', 0x2D0116, 'floor', 0.5, 0.0), ('the Magna-Ge', 0x3F5FA1, 'floor', 0.6, 0.0),
]
WSN_MODELS = {
    0x2D00B0: r'Wintersun\Nickorasu\AzuraStatue01.nif', 0x0C6099: r'Clutter\Statues\AltarOfMolagBal\AltarOfMolagBal01.nif',
    0x0C60C4: r'Landscape\Rocks\Cairns\RockCairnEvil04.nif', 0x0C60C5: r'Clutter\Hagraven\HagravenBloodbowl01.nif',
    0x0FDD3E: r'Clutter\Bones\MammothSkull3.nif', 0x107FC5: r'Clutter\Statues\ShrineofHircine.nif',
    0x107FC6: r'Wintersun\Runspect\statue_fem_warrior.nif', 0x107FC7: r'Clutter\Bones\HumanSkullFullStatic.nif',
    0x107FC8: r'Clutter\Food\CheeseWheel01B.nif', 0x09D7FA: r'Clutter\Bones\HumanSkullFullStatic.nif',
    0x107FC4: r'Wintersun\Nickorasu\DiscourseAmaranthineBook.nif', 0x107FCB: r'Wintersun\Oaristys\StatueWarrior_silver.nif',
    0x107FCC: r'Wintersun\Runspect\darkpriest_statue.nif', 0x107FCD: r'Clutter\Ruins\Ruins_Altar01.nif',
    0x065C05: r'Clutter\Ruins\Ruins_Altar01.nif', 0x3D283F: r'Clutter\Bones\HumanSkullFullStatic.nif',
    0x0935B3: r'Wintersun\Oaristys\StatueWithBird.nif', 0x0F8C25: r'Wintersun\Oaristys\StatueWithBird.nif',
    0x019B85: r'Clutter\Ruins\Ruins_Altar01.nif', 0x1B964C: r'Wintersun\Runspect\goldenbowl.nif', 0x1B964D: r'Wintersun\Runspect\goldenbowl.nif',
    0x1B964E: r'Wintersun\Runspect\goldenbowl.nif', 0x1C89C7: r'Wintersun\Runspect\goldenbowl.nif', 0x26FD37: r'Wintersun\Runspect\goldenbowl.nif',
    0x1B964F: r'Clutter\Hagraven\HagravenBloodbowl01.nif', 0x1B964B: r'Clutter\Hagraven\HagravenBloodbowl01.nif',
    0x1B9650: r'Clutter\Tombstones\Tombstone01.nif', 0x1B9652: r'Clutter\Tombstones\Tombstone01.nif', 0x1B9653: r'Clutter\Tombstones\Tombstone02.nif',
    0x1B9651: r'Wintersun\Oaristys\Bird_stone.nif', 0x2D0116: r'Clutter\WoodFires\Campfire01Burning.nif',
    0x3F5FA1: r'Clutter\Ruins\RuinsFurnitureRubble15.nif',
}
def deity_table():
    rows = []
    for d in DIVINES:
        ed = f'Shrineof{d}' if f'Shrineof{d}' in BY_ED else f'ShrineOf{d}'
        f = BY_ED[ed]
        rows.append(dict(key=d, name=f'Shrine of {d}', plugin=f['f'], id=int(f['id'], 16) & 0xFFFFFF, mode='ped', scale=1.0, z=0.0,
                         model=f['m'], wsn=False, half=21.0))
    for key, fid, mode, sc, sunk in WSN_SHRINES:
        m = WSN_MODELS[fid]
        b = render.bounds(m)
        lo, hi = b if b is not None else (np.array([-16., -12., 0.]), np.array([16., 12., 10.]))  # skinned book (renderer can't read skins)
        z = 0.0 if sunk is None else -lo[2] * sc - sunk * (hi[2] - lo[2]) * sc
        if mode == 'ped':
            z += 56.0           # top of ShrineBaseStatic
        rows.append(dict(key=key, name=f'Shrine of {key}', plugin=WINTERSUN, id=fid, mode=mode, scale=sc, z=round(float(z), 1), model=m, wsn=True,
                         size=[round(float(v), 1) for v in (hi - lo) * sc],
                         half=round(float(max(abs(lo[0]), abs(lo[1]), hi[0], hi[1]) * sc), 1)))
    return rows

# --------------------------------------------------------------------------------------------------
# Geometry from the real meshes.
import render, hmap  # noqa: E402  (tools/preview)
GRID = 4.0
HALF = 760.0

def local_bounds(ed):
    m = model_of(ed)
    if ed == 'HW_LairStorageRef':
        if CUR.get('chest'):
            return render.bounds(CUR['chest'])
        return np.array([-68., -25., 0.]), np.array([68., 25., 32.])
    if ed.startswith('HW_Light'):
        return np.array([-5., -5., 0.]), np.array([5., 5., 5.])
    if ed.startswith('HW_Builder'):  # Hearthfire workbench: CK bounds (the preview parser mis-rotates its child node)
        return np.array([-72., -10., 0.]), np.array([81., 75., 64.])
    if not m:
        raise SystemExit(f'no model for {ed}')
    b = render.bounds(m)
    if b is None:
        f = BY_ED.get(ed) or {}
        ob = f.get('b') or DECO.get(ed, {}).get('bounds') or [0] * 6
        print(f'  (no mesh for {ed}; using OBND)')
        return np.array(ob[:3], float), np.array(ob[3:], float)
    return b

def rot(yaw):
    a = math.radians(yaw)
    return np.array([[math.cos(a), math.sin(a)], [-math.sin(a), math.cos(a)]])  # local (x,y) -> world, clockwise

def rect(p, pad=0.0):
    lo, hi = local_bounds(p['ed']); s = p['scale']
    pts = np.array([[lo[0] - pad / s, lo[1] - pad / s], [hi[0] + pad / s, lo[1] - pad / s], [hi[0] + pad / s, hi[1] + pad / s], [lo[0] - pad / s, hi[1] + pad / s]]) * s
    return pts @ rot(p['yaw']).T + np.array([p['x'], p['y']])

def overlap(P1, P2):
    for poly in (P1, P2):
        for i in range(4):
            e = poly[(i + 1) % 4] - poly[i]; n = np.array([e[1], -e[0]])
            a = P1 @ n; b = P2 @ n
            if a.max() <= b.min() + 0.5 or b.max() <= a.min() + 0.5:
                return False
    return True

def floor_scene(L):
    return [dict(model=model_of(f['ed']), pos=(f['x'], f['y'], f['z']), yaw=f['yaw'], scale=f['scale']) for f in floor_parts(L)]

def floor_parts(L):
    """Floor pieces and (0.16.3) the access stairs, each with its own z (floor pieces at 0)."""
    return [dict(f, z=f.get('z', 0.0)) for f in L['floor']] + [dict(f) for f in L.get('stairs', [])]

def floor_heights(L):
    n = int(2 * HALF / GRID); Z = np.full((n, n), np.nan)
    for f in floor_parts(L):
        z = hmap.heightmap(model_of(f['ed']), f['scale'], f['yaw'], half=HALF, res=GRID) + f['z']
        if f['x'] or f['y']:
            z = np.roll(np.roll(z, int(round(f['y'] / GRID)), 0), int(round(f['x'] / GRID)), 1)
        Z = np.fmax(Z, z)
    return fill_cracks(Z)

def fill_cracks(Z, deep=30.0):
    """0.16.3: the height-map rays drop through the hairline seams between a stair's separate tread meshes (a few
    units wide; the havok collision has no such holes). Fill any cell lying far below both of its neighbours, 1-2
    cells away on the same axis, with the lower neighbour, so the walk check sees the treads as they are."""
    Z = Z.copy()
    for _ in range(2):
        best = np.full(Z.shape, -np.inf)
        for k in (1, 2):
            for ax in (0, 1):
                a = np.roll(Z, k, ax); b = np.roll(Z, -k, ax)
                m = np.fmin(a, b)
                m[np.isnan(a) | np.isnan(b)] = -np.inf
                best = np.maximum(best, m)
        hole = (np.isnan(Z) | (Z < best - deep)) & np.isfinite(best)
        # only fill cracks inside the floor, never extend the floor past its edge (both neighbours exist)
        Z[hole] = best[hole]
    return Z

def cell(x, y):
    return int((y + HALF) / GRID), int((x + HALF) / GRID)

def sample(Z, poly):
    """Floor heights under a footprint polygon."""
    (x0, y0), (x1, y1) = poly.min(0), poly.max(0)
    xs = np.arange(x0 + 2, x1 - 1, GRID); ys = np.arange(y0 + 2, y1 - 1, GRID)
    from matplotlib.path import Path as MP
    mp = MP(poly); out = []
    for y in ys:
        for x in xs:
            if mp.contains_point((x, y)):
                r, c = cell(x, y); out.append(Z[r, c])
    if not out:
        r, c = cell(*poly.mean(0)); out = [Z[r, c]]
    return np.array(out)

def top_of(ed, scale):
    return local_bounds(ed)[1][2] * scale

def is_rug(ed):
    return ed.startswith(('Rug', 'PeltFloor', 'Fur', 'BearSkin')) or 'rug' in ed.lower()

def settle(L, Z):
    """Give every piece its z: the floor under it, or the top of the piece it stands on."""
    probs = []
    byname = {}
    for p in L['items']:
        if p['on']:
            parent = byname.get(p['on'])
            if parent is None:
                parent = min((q for q in L['items'] if q['ed'] == p['on'] and q['z'] is not None), key=lambda q: math.hypot(q['x'] - p['x'], q['y'] - p['y']))
            base = parent['z'] + top_of(parent['ed'], parent['scale'])
            if p['ed'].startswith('Shrine'):
                base = parent['z']  # shrine emblem meshes already float 55 above their origin
            p['z'] = base + p['dz']
        elif p['role'] == 'stone':
            p['z'] = L.get('ground_z', 0.0) + p['dz']   # on the terrain outside the floor
        else:
            h = sample(Z, rect(p))
            if np.isnan(h).any():
                probs.append(f"{p['ed']} at ({p['x']:.0f},{p['y']:.0f}) hangs off the floor")
                h = h[~np.isnan(h)] if (~np.isnan(h)).any() else np.array([0.0])
            flat = is_rug(p['ed'])
            # 0.6.1: every floor-standing piece (not only solid ones; lights and fire FX excepted) must stand on one level;
            # rugs must lie flush: the whole rug on one floor surface, no step edge under it.
            if p['role'] not in ('light',) and not p['ed'].startswith('FX') and h.max() - h.min() > (2 if flat else 6):
                probs.append(f"{p['ed']} at ({p['x']:.0f},{p['y']:.0f}) straddles floor levels {h.min():.0f}..{h.max():.0f}")
            # a rug's origin goes where its bounds' bottom meets the floor (floor z minus its min z): flush, never floating
            p['z'] = float(h.max()) - (float(local_bounds(p['ed'])[0][2]) * p['scale'] if flat else 0.0) + p['dz']
        byname[p['ed']] = p
    return probs

def check_stairs(L):
    """0.16.3: nothing solid (furniture, standing stones, braziers) on the part of the access stairs outside the
    floor (their top landing tucks under the floor edge, where furniture standing on the floor is fine)."""
    from matplotlib.path import Path as MP
    probs = []
    for poly in stair_polys(L):
        sp = MP(poly)
        for p in L['items']:
            if not p['solid'] or p['role'] == 'light' or not overlap(poly, rect(p, pad=4.0)):
                continue
            r = rect(p, pad=4.0); (x0, y0), (x1, y1) = r.min(0), r.max(0)
            pts = [(x, y) for x in np.arange(x0, x1 + 1, 4.0) for y in np.arange(y0, y1 + 1, 4.0)]
            rp = MP(r)
            hit = [q for q in pts if rp.contains_point(q) and sp.contains_point(q)
                   and math.hypot(*q) > base_outline_radius(L, math.degrees(math.atan2(q[0], q[1])) % 360) - 2]
            if hit:
                probs.append(f"STAIRS blocked by {p['label'] or p['ed']} ({p['x']:.0f},{p['y']:.0f})")
    return probs

def check_overlaps(L):
    probs = []
    solids = [p for p in L['items'] if p['solid'] and p['role'] not in ('light', 'stone')]
    for a, b in itertools.combinations(solids, 2):
        if a['on'] == b['ed'] or b['on'] == a['ed']:
            continue
        if overlap(rect(a), rect(b)):
            probs.append(f"OVERLAP {a['ed']} ({a['x']:.0f},{a['y']:.0f}) x {b['ed']} ({b['x']:.0f},{b['y']:.0f})")
    return probs

_SP = {}
def stair_polys(L):
    """Footprints of the access stairs above the levelled ground (contact - 6): a stair run that carries on below
    the ground is cut where its surface meets the ground."""
    key = id(L)
    if key not in _SP:
        out = []
        ground = L.get('contact', 0.0) - 6.0
        for f in L.get('stairs', []):
            lo, hi = local_bounds(f['ed']); s = f['scale']
            z = hmap.heightmap(model_of(f['ed']), s, 0.0, half=HALF, res=GRID) + f['z']
            cols = z[:, int(HALF / GRID) - 2:int(HALF / GRID) + 3]
            vis = np.where(np.nanmax(np.where(np.isnan(cols), -1e9, cols), axis=1) >= ground)[0]
            ylo = max(lo[1], ((vis.min() * GRID - HALF) - GRID) / s) if len(vis) else lo[1]
            pts = np.array([[lo[0], ylo], [hi[0], ylo], [hi[0], hi[1]], [lo[0], hi[1]]]) * s
            out.append(pts @ rot(f['yaw']).T + np.array([f['x'], f['y']]))
        _SP[key] = out
    return _SP[key]

def ray_extent(poly, deg):
    """Furthest distance along the ray from the lair centre at deg (clockwise from +Y) inside a convex polygon."""
    dx, dy = polar(deg, 1.0); best = 0.0
    for i in range(len(poly)):
        (x1, y1), (x2, y2) = poly[i], poly[(i + 1) % len(poly)]
        ex, ey = x2 - x1, y2 - y1
        den = dx * ey - dy * ex
        if abs(den) < 1e-9:
            continue
        t = (x1 * ey - y1 * ex) / den
        u = (x1 * dy - y1 * dx) / den
        if t > 0 and -1e-9 <= u <= 1 + 1e-9:
            best = max(best, t)
    return best

def outline_radius(L, deg):
    """Floor outline radius at deg; 0.16.3: widened over the access stairs (the ground under them is levelled too)."""
    r = base_outline_radius(L, deg)
    for poly in stair_polys(L):
        r = max(r, ray_extent(poly, deg))
    return r

def base_outline_radius(L, deg):
    kind, s = L['outline'][:2]
    if kind == 'rect':
        dx, dy = polar(deg, 1.0)
        return 1.0 / max(abs(dx) / L['outline'][1], abs(dy) / L['outline'][2], 1e-9)
    if kind == 'circle':
        return s
    if kind == 'hex':      # SERuins waygate: corners on the X axis; flat sides facing +-Y
        R = 280.0 * s      # circumradius (mesh x extent)
        a = (math.radians(deg) - math.pi / 2) % (math.pi / 3) - math.pi / 6
        return R * math.cos(math.pi / 6) / math.cos(a)
    if kind == 'square':
        h = s; a = math.radians(deg)
        return h / max(abs(math.sin(a)), abs(math.cos(a)))
    raise ValueError(kind)

def walk_grid(L, Z):
    """Walkable cells: on the floor, inside the outline, clear of solid pieces (player radius 20)."""
    n = Z.shape[0]
    free = ~np.isnan(Z)
    ys, xs = np.mgrid[0:n, 0:n]
    X = xs * GRID - HALF + GRID / 2; Y = ys * GRID - HALF + GRID / 2
    from matplotlib.path import Path as MP
    for p in L['items']:
        if not p['solid'] or p['role'] in ('light', 'stone'):
            continue
        poly = rect(p, pad=20.0)
        (x0, y0), (x1, y1) = poly.min(0), poly.max(0)
        r0, c0 = cell(x0, y0); r1, c1 = cell(x1, y1)
        r0, c0 = max(r0, 0), max(c0, 0)
        sub = np.stack([X[r0:r1 + 1, c0:c1 + 1].ravel(), Y[r0:r1 + 1, c0:c1 + 1].ravel()], 1)
        inside = MP(poly).contains_points(sub).reshape(r1 + 1 - r0, c1 + 1 - c0)
        free[r0:r1 + 1, c0:c1 + 1] &= ~inside
    return free

def bfs(free, Z, start):
    n = free.shape[0]; seen = np.zeros_like(free)
    r, c = start
    if not free[r, c]:
        return seen
    from collections import deque
    q = deque([(r, c)]); seen[r, c] = True
    while q:
        r, c = q.popleft()
        for dr, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            rr, cc = r + dr, c + dc
            if 0 <= rr < n and 0 <= cc < n and free[rr, cc] and not seen[rr, cc] and abs(Z[rr, cc] - Z[r, c]) <= 40:
                seen[rr, cc] = True; q.append((rr, cc))
    return seen

def use_points(p):
    if p['use']:
        offs = [p['use']]
    elif p['role'] == 'bed':
        lo, hi = local_bounds(p['ed']); s = p['scale']
        offs = [(lo[0] * s - 35, 0), (hi[0] * s + 35, 0), (0, hi[1] * s + 35)]
    else:
        return []
    R = rot(p['yaw'])
    return [np.array([p['x'], p['y']]) + R @ np.array(o, float) for o in offs]

def check_reach(L, Z):
    free = walk_grid(L, Z)
    ent = L.get('_walk_from', L['entrance'])
    r, c = cell(*ent)
    reach = bfs(free, Z, (r, c))
    probs = [] if reach[r, c] else [f'entrance ({ent[0]:.0f},{ent[1]:.0f}) is blocked']
    L['_reach'] = reach; L['_free'] = free; L['_use'] = []
    for p in L['items']:
        pts = use_points(p)
        if not pts:
            continue
        ok = False
        for u in pts:
            rr, cc = cell(*u)
            # any reachable cell within 30 units of the use point counts
            k = int(30 / GRID)
            if reach[max(rr - k, 0):rr + k + 1, max(cc - k, 0):cc + k + 1].any():
                ok = True
            L['_use'].append((u, p))
        if not ok:
            probs.append(f"{p['label'] or p['ed']} at ({p['x']:.0f},{p['y']:.0f}) cannot be reached from the entrance")
    return probs

FRONT_NEG_Y = ('station', 'chest', 'builder')   # used from local -Y
FRONT_EDS = ('NobleWardrobe01', 'DLC2DarkElfShelf03', 'DweShelf01', 'CommonShelf04', 'UpperShelf02')
def check_facing(L):
    """Fronts must face the room: a station/chest/builder/shelf's front (local -Y) points at the floor's centre side."""
    probs = []
    for p in L['items']:
        if p['role'] not in FRONT_NEG_Y and not any(e in p['ed'] for e in FRONT_EDS):
            continue
        if p['role'] == 'cook':
            continue
        a = math.radians(p['yaw']); fx, fy = -math.sin(a), -math.cos(a)      # front direction (local -Y)
        d = math.hypot(p['x'], p['y'])
        if d < 60:
            continue
        if (fx * -p['x'] + fy * -p['y']) / d < -0.2:
            probs.append(f"FACING {p['label'] or p['ed']} at ({p['x']:.0f},{p['y']:.0f}) yaw {p['yaw']:.0f}: front faces away from the room")
    return probs

def check_shrine_room(L):
    """The centre pedestal reserves a square of shrine_room half-size for floor-standing shrines."""
    ped = next(p for p in L['items'] if p['role'] == 'pedestal')
    r = L['shrine_room']
    box = np.array([[-r, -r], [r, -r], [r, r], [-r, r]]) + np.array([ped['x'], ped['y']])
    probs = []
    for q in L['items']:
        if q is ped or not q['solid'] or q['role'] in ('light', 'stone'):
            continue
        if overlap(box, rect(q)):
            probs.append(f"SHRINE ROOM centre shrine space ({r:.0f}) overlaps {q['label'] or q['ed']}")
    return probs

CUR = {}
def finish(L):
    CUR['chest'] = L['chest']
    Z = floor_heights(L)
    L['_Z'] = Z
    R = max(outline_radius(L, d) for d in range(0, 360, 5))
    L['radius'] = R
    if L.get('stairs'):
        # 0.16.3: you stand on the ground just in front of the stairs; the walk check starts on their first tread
        foot = outline_radius(L, 180)
        L['entrance'] = (0.0, -foot - 32.0)
        y = -foot
        while np.isnan(Z[cell(0.0, y)]) and y < 0:
            y += GRID
        L['_walk_from'] = (0.0, y + GRID)
        top = max(f['y'] + local_bounds(f['ed'])[1][1] * f['scale'] for f in L['stairs'])
        L['landing'] = (0.0, top + 40.0)   # on the floor at the top of the stairs (follower assist target)
        # the barrier and the dome take in the spot you stand on when you cast (as the Sanctuary always did)
        L['radius'] = max(L['radius'], abs(L['entrance'][1]) + 16.0)
    else:
        L['entrance'] = (0.0, -outline_radius(L, 180) + 45)
        L['landing'] = L['entrance']
    probs = settle(L, Z) + check_overlaps(L) + check_stairs(L) + check_reach(L, Z) + check_facing(L) + check_shrine_room(L)
    # level of the floor's outer edge (the dome sits there) and of the entrance
    ring = []
    for d in range(0, 360, 5):
        r = outline_radius(L, d) - 12
        x, y = polar(d, r); rr, cc = cell(x, y)
        if not np.isnan(Z[rr, cc]): ring.append(Z[rr, cc])
    L['edge_z'] = float(np.median(ring))
    if 'contact' in L:
        L['edge_z'] = L['contact']   # 0.16.3: the level where the platform meets the ground (dome equator)
    rr, cc = cell(*L.get('_walk_from', L['entrance'])); L['entrance_z'] = float(Z[rr, cc])
    return probs


# --------------------------------------------------------------------------------------------------
# Preview renders (real meshes and textures, extracted from the game's archives into HW_ASSETS).
from PIL import Image, ImageDraw, ImageFont  # noqa: E402

def scene_of(L, with_dome=True, ground=True):
    sc = []
    for f in L['floor']:
        sc.append(dict(model=model_of(f['ed']), pos=(f['x'], f['y'], 0.0), yaw=f['yaw'], scale=f['scale']))
    for f in L.get('stairs', []):
        sc.append(dict(model=model_of(f['ed']), pos=(f['x'], f['y'], f['z']), yaw=f['yaw'], scale=f['scale']))
    for p in L['items']:
        m = model_of(p['ed'])
        if p['ed'] == 'HW_LairStorageRef':
            m = L['chest']
        if not m or p['role'] == 'light' or p['ed'].startswith('FX'):
            continue
        sc.append(dict(model=m, pos=(p['x'], p['y'], p['z']), yaw=p['yaw'], scale=p['scale']))
    if with_dome and L.get('dome_model'):
        sc.append(dict(model=L['dome_model'], pos=(0, 0, L['dome_z']), yaw=0, scale=L['dome_scale']))
    return sc

def ground_plane(z):
    return dict(model='__ground__', pos=(0, 0, z), yaw=0, scale=1)

FONT = None
def font(sz):
    try:
        return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', sz)
    except Exception:
        return ImageFont.load_default(size=sz)

def plan_image(L, path, size=1100):
    R = L['radius'] + 3 * U + 30
    P = render.ortho(R, R, -4000, 4000); V = render.look_at((0, 0, 2000), (0, 0, 0), (0, 1, 0))
    im = render.render(scene_of(L, with_dome=False) + [ground_plane(L['ground_z'] - 1)], (P, V), (size, size), bg=(0.42, 0.50, 0.33), sun=(0.35, -0.45, 0.85))
    d = ImageDraw.Draw(im, 'RGBA')
    def px(x, y): return (size / 2 + x / R * size / 2, size / 2 - y / R * size / 2)
    # dome rim (= floor edge) and hostile hold line
    rim = [px(*polar(a, outline_radius(L, a))) for a in range(0, 361, 3)]
    d.line(rim, fill=(*[int(c * 255) for c in L['dome_rgb']], 255), width=4)
    hold = [px(*polar(a, outline_radius(L, a) + 3 * U)) for a in range(0, 361, 3)]
    d.line(hold, fill=(200, 40, 40, 200), width=2)
    # walkable area reached from the entrance (faint)
    reach = L['_reach']; n = reach.shape[0]
    ov = Image.new('RGBA', (n, n), (0, 0, 0, 0)); a = np.zeros((n, n, 4), np.uint8)
    a[reach] = (60, 200, 255, 38); ov = Image.fromarray(np.flipud(a))
    scale = size / (2 * R) * GRID; full = ov.resize((int(n * scale), int(n * scale)), Image.NEAREST)
    off = int(size / 2 - HALF / R * size / 2)
    im.paste(full, (off, off), full); d = ImageDraw.Draw(im, 'RGBA')
    f = font(15)
    for u, p in L['_use']:
        x, y = px(*u); d.ellipse([x - 5, y - 5, x + 5, y + 5], fill=(255, 255, 255, 230), outline=(0, 0, 0, 255))
    for p in L['items']:
        if not p['label']:
            continue
        x, y = px(p['x'], p['y'])
        t = p['label']; w = d.textlength(t, font=f)
        d.rectangle([x - w / 2 - 3, y - 10, x + w / 2 + 3, y + 10], fill=(255, 255, 255, 190))
        d.text((x - w / 2, y - 9), t, fill=(0, 0, 0, 255), font=f)
    ex, ey = px(*L['entrance']); d.polygon([(ex, ey - 12), (ex - 10, ey + 8), (ex + 10, ey + 8)], fill=(40, 220, 40, 255))
    d.text((ex + 14, ey - 4), 'you arrive here', fill=(255, 255, 255, 255), font=f)
    ft = font(24)
    d.rectangle([0, 0, size, 64], fill=(0, 0, 0, 150))
    d.text((12, 6), f"{L['name']} ({L['id']})", fill=(255, 255, 255, 255), font=ft)
    d.text((12, 36), f"floor {L['floor'][0]['ed']} x{L['floor'][0]['scale']}  |  dome {L['radius'] / U:.1f} m to the rim, rim on the floor edge, {L['dome_z'] - L['edge_ref']:.0f} u above the ground  |  hostiles held at +3 m (red)", fill=(230, 230, 230, 255), font=font(15))
    im.save(path)

def three_quarter(L, path, size=(1400, 950)):
    R = L['radius']
    eye = np.array([R * 1.05, -R * 2.05, R * 1.25]); tgt = np.array([0, 0, 40.0])
    P = render.persp(42, size[0] / size[1], 30, 20000); V = render.look_at(eye, tgt)
    sc = scene_of(L, with_dome=False) + [ground_plane(L['ground_z'])]
    im = render.render(sc, (P, V), size, bg=(0.60, 0.70, 0.82), sun=(0.45, -0.55, 0.7))
    d = ImageDraw.Draw(im, 'RGBA'); d.rectangle([0, 0, size[0], 40], fill=(0, 0, 0, 140))
    d.text((12, 8), f"{L['name']} - 3/4 view (real meshes; force-field dome, lights and fire FX not drawn)", fill=(255, 255, 255, 255), font=font(20))
    im.save(path)


# --------------------------------------------------------------------------------------------------
# Outputs for the DLL and the esp.
ROLE = dict(decor='kDecor', bed='kBed', cook='kCook', chest='kChest', light='kLight', floor='kFloor', shrine='kShrine',
            station='kStation', stone='kStone', pedestal='kPedestal', builder='kBuilder', bed2='kFollowerBed')
OPT = dict(core='kCore', station='kStation', extra='kExtra', lights='kLights', bed1='kBed1', bed2='kBed2', bed3='kBed3')
DOME_BASE = 0x850

def resolve(ed):
    """(plugin, local id, optional) for a layout EditorID."""
    if ed in WSN:
        return WINTERSUN, WSN[ed][0], True
    if ed in DECO:
        return ESP, DECO[ed]['id'], False
    if ed in OWN:
        return ESP, OWN[ed], False
    f = BY_ED.get(ed)
    if not f:
        raise SystemExit(f'unresolved {ed}')
    return f['f'], int(f['id'], 16) & 0xFFFFFF, False

def samples(L):
    """Land-height probes for the slope rule: the outer edge ring and an interior grid, with the floor height there."""
    Z = L['_Z']; out = []
    low = L['contact'] if L.get('raised') else None   # 0.16.3: a raised floor's body reaches the ground everywhere
    for d in range(0, 360, 10):
        r = outline_radius(L, d) - 12; x, y = polar(d, r); rr, cc = cell(x, y)
        if not np.isnan(Z[rr, cc]):
            out.append((x, y, float(Z[rr, cc]) if low is None else low, 1))
    for y in np.arange(-HALF, HALF, 110.0):
        for x in np.arange(-HALF, HALF, 110.0):
            if math.hypot(x, y) > L['radius']:
                continue
            d = math.degrees(math.atan2(x, y)) % 360
            if math.hypot(x, y) > outline_radius(L, d) - 30:
                continue
            rr, cc = cell(x, y)
            if not np.isnan(Z[rr, cc]):
                out.append((float(x), float(y), float(Z[rr, cc]) if low is None else low, 0))
    return out

def clear_radius(L):
    Z = L['_Z']; n = Z.shape[0]
    ys, xs = np.mgrid[0:n, 0:n]
    X = xs * GRID - HALF + GRID / 2; Y = ys * GRID - HALF + GRID / 2
    m = ~np.isnan(Z) & (Z >= L['edge_z'] - L['lift'] - 40)
    r = float(np.hypot(X[m], Y[m]).max()) if m.any() else L['radius']
    for p in L['items']:
        if p['role'] == 'stone':
            lo, hi = local_bounds(p['ed'])
            r = max(r, math.hypot(p['x'], p['y']) + max(abs(lo[0]), abs(lo[1]), hi[0], hi[1]) * p['scale'])
    return r

def write_outputs():
    import gpl_header
    h = gpl_header.OWN.rstrip('\n').split('\n') + ['', '// Generated by tools/layouts.py. Do not edit by hand.', '#pragma once', '', 'namespace HW::Layouts', '{',
         '    enum class Role : std::uint8_t { kDecor, kBed, kCook, kChest, kLight, kFloor, kShrine, kStation, kStone, kPedestal, kBuilder, kFollowerBed };',
         '    // Which lair-builder option a piece belongs to (kCore is always there).',
         '    enum class Opt : std::uint8_t { kCore, kStation, kExtra, kLights, kBed1, kBed2, kBed3 };',
         '    struct Item { const char* plugin; RE::FormID id; float x, y, z, yaw, scale; Role role; Opt opt; bool optional; const char* editorID; };',
         '    struct Probe { float x, y, floorZ; bool edge; };',
         '    struct Lair',
         '    {',
         '        const char* id; const char* name; RE::FormID power; RE::FormID buff; const char* buffName;',
         '        RE::FormID dome;       // our STAT using the force-field sphere; centred on the floor edge level',
         '        float domeZ;           // floor edge level relative to the floor origin (the sphere equator sits here)',
         '        float domeScale;       // sphere scale so its equator runs just outside the floor outline',
         '        float domeR, domeG, domeB;  // per-lair force-field tint',
         '        float lift;            // how far the floor edge stands above flat ground',
         '        float rimRadius;       // furthest point of the floor outline (barrier radius)',
         '        float clearRadius;     // flora/grass clearing radius (floor at ground level + standing stones)',
         '        float entranceY;       // where you stand when you cast (lair-local, -Y side)',
         '        const char* chestModel;',
         '        RE::FormID builder;    // our crafting FURN (the lair builder)',
         '        const char* defaultShrine;  // deity key used when no choice was made and the player\'s deity is unknown',
         '        float shrineRoom;      // floor-standing centre shrines are scaled down to fit this half-extent',
         '        const float* outline;  // floor outline radius every 5 degrees, clockwise from local +Y (72 values)',
         '        const Item* items; std::size_t count; const Probe* probes; std::size_t probeCount;',
         '    };',
         '    // Centre shrine choices. pedestal=true: stands on the centre pedestal; false: replaces it, on the floor.',
         '    struct Deity { const char* key; const char* name; const char* plugin; RE::FormID id; bool pedestal; float scale; float z; float halfExtent; bool wintersun; };',
         '']
    sizes = {}; gen = dict(deco=[], domes=[], lights=[], builders=[], deities=[])
    for i, L in enumerate(LAIRS):
        rows = []
        for f in L['floor']:
            pl, fid, opt = resolve(f['ed'])
            rows.append((pl, fid, f['x'], f['y'], 0.0, f['yaw'], f['scale'], 'floor', 'core', opt, f['ed']))
        for p in L['items']:
            pl, fid, opt = resolve(p['ed'])
            rows.append((pl, fid, p['x'], p['y'], p['z'] if p['role'] != 'stone' else p['dz'], p['yaw'], p['scale'], p['role'], p['opt'], opt, p['ed']))
        for f in L.get('stairs', []):   # 0.16.3: last, so the item indices saved with a standing lair stay valid
            pl, fid, opt = resolve(f['ed'])
            rows.append((pl, fid, f['x'], f['y'], f['z'], f['yaw'], f['scale'], 'floor', 'core', opt, f['ed']))
        h.append(f"    inline constexpr Item k{L['id']}[] = {{")
        for pl, fid, x, y, z, yaw, sc, role, o, opt, ed in rows:
            h.append(f'        {{ "{pl}", 0x{fid:06X}, {x:.1f}f, {y:.1f}f, {z:.1f}f, {yaw % 360:.1f}f, {sc:.3f}f, Role::{ROLE[role]}, Opt::{OPT[o]}, {"true" if opt else "false"}, "{ed}" }},')
        h.append('    };')
        pr = samples(L)
        h.append(f"    inline constexpr Probe k{L['id']}Probes[] = {{")
        for x, y, fz, e in pr:
            h.append(f'        {{ {x:.1f}f, {y:.1f}f, {fz:.1f}f, {"true" if e else "false"} }},')
        h.append('    };')
        h.append(f"    inline constexpr float k{L['id']}Outline[72] = {{ " + ', '.join(f'{outline_radius(L, a * 5):.1f}f' for a in range(72)) + ' };')
        L['_clear'] = max(clear_radius(L), L['radius'] + 20.0)
        L['dome_scale'] = (L['radius'] + 14.0) / NECRO_R
        sizes[L['id']] = dict(rim=round(L['radius'], 1), clear=round(L['_clear'], 1), edge_z=round(L['edge_z'], 1), lift=L['lift'],
                              entrance=round(L['entrance'][1], 1), pieces=len(rows), probes=len(pr), dome_scale=round(L['dome_scale'], 3))
        R = round(L['radius'] + 14.0)
        gen['domes'].append(dict(id=DOME_BASE + i, edid=f"HW_Dome{L['id']}", model=NECRO, bounds=[-R, -R, -R, R, R, R]))
        gen['lights'].append(dict(id=OWN[f"HW_Light{L['id']}"], edid=f"HW_Light{L['id']}", rgb=list(L['light'])))
        gen['builders'].append(dict(id=OWN[f"HW_Builder{L['id']}"], edid=f"HW_Builder{L['id']}", model=L['builder_model'], name=L['builder_name'], lair=L['id']))
    h.append('    // 0.16.3: top of each lair\'s access stairs, on the floor (lair-local x, y; z = floor origin). Followers left')
    h.append('    // on the ground below a raised floor are brought up here (there is no navmesh on a summoned lair).')
    h.append('    inline constexpr float kLairLanding[][2] = { ' + ', '.join(f'{{ {L["landing"][0]:.1f}f, {L["landing"][1]:.1f}f }}' for L in LAIRS) + ' };')
    h.append('')
    h.append('    inline constexpr Lair kLairs[] = {')
    for i, L in enumerate(LAIRS):
        chest = L['chest'].replace('\\', '\\\\')
        r, g, b = L['dome_rgb']
        h.append(f'        {{ "{L["id"]}", "{L["name"]}", 0x{L["spell"]:03X}, 0x{L["buff"]:03X}, "{L["buffName"]}", 0x{DOME_BASE + i:03X}, '
                 f'{L["edge_z"]:.1f}f, {L["dome_scale"]:.4f}f, {r:.2f}f, {g:.2f}f, {b:.2f}f, '
                 f'{L["lift"]:.1f}f, {L["radius"]:.1f}f, {L["_clear"]:.1f}f, {L["entrance"][1]:.1f}f, "{chest}", 0x{OWN["HW_Builder" + L["id"]]:03X}, "{L["shrine_default"]}", {L["shrine_room"]:.1f}f, k{L["id"]}Outline, '
                 f'k{L["id"]}, std::size(k{L["id"]}), k{L["id"]}Probes, std::size(k{L["id"]}Probes) }},')
    h += ['    };', '']
    h.append('    inline constexpr Deity kDeities[] = {')
    for d in deity_table():
        h.append(f'        {{ "{d["key"]}", "{d["name"]}", "{d["plugin"]}", 0x{d["id"]:06X}, {"true" if d["mode"] == "ped" else "false"}, {d["scale"]:.3f}f, {d["z"]:.1f}f, {d["half"]:.1f}f, {"true" if d["wsn"] else "false"} }},')
        gen['deities'].append(dict(key=d['key'], name=d['name'], wsn=d['wsn'], mode=d['mode'], size=d.get('size'), model=d['model']))
    h += ['    };', '}', '']
    (ROOT / 'src' / 'Layouts.h').write_text('\n'.join(h))
    for name, d in DECO.items():
        gen['deco'].append(dict(id=d['id'], edid=name, model=d['model'], bounds=d['bounds']))
    (ROOT / 'esp' / 'generated.json').write_text(json.dumps(gen, indent=1))
    (ROOT / 'tools' / 'sizes.json').write_text(json.dumps(sizes, indent=1))
    print('wrote src/Layouts.h, esp/generated.json, tools/sizes.json')
    for k, v in sizes.items():
        print('  ', k, v)

if __name__ == '__main__':
    bad = False
    for L in LAIRS:
        probs = finish(L)
        print(f"== {L['id']}: radius {L['radius']:.0f} u ({L['radius'] / U:.2f} m), edge z {L['edge_z']:.0f}, entrance z {L['entrance_z']:.0f}, pieces {len(L['items'])}")
        for p in probs:
            print('   ', p); bad = True
    if bad and '--force' not in sys.argv:
        raise SystemExit('layout problems: fix them before writing outputs')
    write_outputs()
    if '--plans' in sys.argv:
        out = ROOT / 'docs' / 'plans'; out.mkdir(parents=True, exist_ok=True)
        for L in LAIRS:
            L.setdefault('dome_z', L['edge_z']); L.setdefault('edge_ref', L['edge_z'] - L['lift']); L.setdefault('ground_z', L['edge_z'] - L['lift'])
            L['dome_model'] = NECRO
            plan_image(L, out / f"{L['id']}.png"); three_quarter(L, out / f"{L['id']}-3q.png")
            print('wrote', out / f"{L['id']}.png", out / f"{L['id']}-3q.png")

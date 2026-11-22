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
for i, t in enumerate(('Restoration', 'Alteration', 'Conjuration', 'Dwemer')):
    OWN[f'HW_Light{t}'] = 0x860 + i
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
    f = BY_ED.get(ed)
    return f.get('m') if f else None

# --------------------------------------------------------------------------------------------------
class P(dict):
    """One placed piece."""
def piece(ed, x, y, yaw=0.0, *, z=None, dz=0.0, scale=1.0, role='decor', solid=True, on=None, label=None, use=None, light=None):
    return P(ed=ed, x=float(x), y=float(y), yaw=float(yaw) % 360, z=z, dz=dz, scale=scale, role=role, solid=solid, on=on,
             label=label, use=use, light=light)
def out_yaw(x, y):   # local +Y points away from the centre (stations used from the centre side, chairs face in)
    return math.degrees(math.atan2(x, y)) % 360
def in_yaw(x, y):    # local +Y points to the centre (beds: headboard outward)
    return (out_yaw(x, y) + 180) % 360
def polar(deg, r):   # deg clockwise from +Y
    a = math.radians(deg); return r * math.sin(a), r * math.cos(a)

def shrine(divine, x, y, yaw, base='ShrineBaseStatic', base_h=56.0):
    """A vanilla divine shrine (works with Wintersun worship as it does in the world) on its pedestal."""
    return [piece(base, x, y, yaw, label=None),
            piece(divine, x, y, yaw, dz=base_h - 55.0, role='shrine', solid=False, on=base,
                  label=divine.replace('Shrine', 'Shrine ').replace('of', 'of ').replace('Of', 'of '), use=(0, -55))]

# --------------------------------------------------------------------------------------------------
# The four lairs.
def restoration():
    """Sanctuary of Mara's Mercy: a pale snow-elf temple dais. You sleep at its heart under the altar of
    the Divines (Mara, flanked by Arkay and Stendarr); the living ring wraps the dais: hearth on the left,
    hide-and-herb work on the right, storage and linens at the back, the steps in front kept clear."""
    F = [dict(ed='SERuinsWaygatePlatform01', x=0, y=0, yaw=0, scale=2.0)]
    I = []
    # Sanctum on the central dais: canopy bed, head to the altar, a candle on a nightstand each side.
    I += [piece('NobleBedDouble02L', 0, -18, 180, role='bed', label='Bed'),
          piece('NobleEndTable01', -108, 52, 180, label='Nightstand'), piece('SovCandleStick01Static', -108, 52, 0, on='NobleEndTable01', solid=False),
          piece('NobleEndTable01', 108, 52, 180, label='Nightstand'), piece('SovCandleStick01Static', 108, 52, 0, on='NobleEndTable01', solid=False)]
    I += shrine('ShrineofArkay', -62, 128, 180)
    I += shrine('ShrineofMara', 0, 140, 180)
    I += shrine('ShrineofStendarr', 62, 128, 180)
    I += [piece('HW_LightRestoration', 0, 60, 0, dz=190, role='light', solid=False)]
    # Back of the ring: Lair Storage and the linen wardrobe either side behind the altar, a candle between.
    I += [piece('HW_LairStorageRef', *polar(30, 250), in_yaw(*polar(30, 250)), role='chest', label='Lair Storage', use=(0, 45)),
          piece(deco('NobleWardrobe01'), *polar(330, 262), out_yaw(*polar(330, 262)), label='Linen wardrobe'),
          piece('SovCandleStick02Static', *polar(0, 262), 0)]
    # Hearth corner (left): fire with the spit across it, firewood, cooking table with kettle and pot, water barrel.
    hx, hy = polar(270, 262)
    I += [piece('Campfire01Off', hx, hy, 0, scale=0.55, solid=True, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', hx, hy, 0, dz=4, scale=0.55, solid=False),
          piece('CraftingCookingFireSpit', hx, hy, 270, scale=0.75, role='cook', solid=False, label='Cooking spit', use=(0, -75)),
          piece('FirewoodPileMedium01', *polar(236, 300), in_yaw(*polar(236, 300))),
          piece('UpperTableSquare01', *polar(310, 245), out_yaw(*polar(310, 245)), scale=0.85, label='Cooking table'),
          piece('Kettle01', *polar(310, 245), 30, on='UpperTableSquare01', solid=False),
          piece(deco('GlazedPot02Nordic'), *polar(305, 232), 0, on='UpperTableSquare01', solid=False),
          piece('Barrel02Static', *polar(300, 318), 0, label='Water barrel'),
          piece(deco('Bucket01'), *polar(289, 322), 0, solid=False),
          piece('HW_LightRestoration', hx, hy, 0, dz=130, role='light', solid=False)]
    # Work area (right): tanning rack and grindstone side by side facing the dais, a hide on the floor, herb baskets.
    I += [piece('CraftingTanningRackMarker', *polar(75, 225), out_yaw(*polar(75, 225)), role='station', label='Tanning rack', use=(0, -30)),
          piece('CraftingBlacksmithSharpeningWheel', *polar(108, 215), out_yaw(*polar(108, 215)), scale=0.9, role='station', label='Grindstone', use=(0, -30)),
          piece(deco('Basket05'), *polar(55, 300), 0), piece(deco('FlowerBasketDrop'), *polar(125, 305), 40)]
    # Front: alchemy lab (right) and the herb planter (left), candles flanking the steps.
    I += [piece('CraftingAlchemyWorkbench', *polar(145, 225), out_yaw(*polar(145, 225)), role='station', label='Alchemy lab', use=(0, -30)),
          piece('HHBigPlanter01', *polar(212, 250), 0, label='Herb planter'),
          piece('SovCandleStick02Static', *polar(163, 300), 90), piece('SovCandleStick02Static', *polar(197, 300), 90),
          piece('HW_LightRestoration', 0, -250, 0, dz=120, role='light', solid=False)]
    return dict(id='Restoration', lift=4.0, name="Sanctuary of Mara's Mercy", spell=0x820, buff=0x830, buffName="Mara's Mercy",
                floor=F, items=I, outline=('hex', 2.0), chest=r'Furniture\Noble\NobleChest01.nif', light=(255, 214, 150),
                dome_rgb=(1.0, 0.85, 0.55), shrines='Mara (centre), Arkay, Stendarr - vanilla divine shrines')

def alteration():
    """Stoneward Circle: a blue runic disc ringed by standing stones. Nordic longhouse logic: the fire
    in the middle, sleeping on furs at the back, the mage's nook (enchanter, alchemy, Magnus altar) to
    the left, hides and grindstone to the right."""
    S = 0.62; o = 512 * S
    F = [dict(ed='NorPlatBgCorOut01', x=-o, y=-o, yaw=0, scale=S), dict(ed='NorPlatBgCorOut01', x=-o, y=o, yaw=90, scale=S),
         dict(ed='NorPlatBgCorOut01', x=o, y=o, yaw=180, scale=S), dict(ed='NorPlatBgCorOut01', x=o, y=-o, yaw=270, scale=S)]
    I = []
    # The fire in the middle of the hall, spit across it, used from the entrance side.
    I += [piece('HHFirePit01', 0, -10, 0, scale=0.9, solid=False, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', 0, -10, 0, dz=-8, scale=0.65, solid=False),
          piece('CraftingCookingFireSpit', 0, -10, 0, scale=0.75, role='cook', solid=False, label='Cooking spit', use=(0, -80)),
          piece('HW_LightAlteration', 0, -10, 0, dz=120, role='light', solid=False)]
    # Sleeping nook (back left): bed on furs against the back wall, nightstand with a horn candle,
    # Lair Storage at the foot of the bed.
    I += [piece('HHFurnitureBedSingle01', -190, 190, 180, role='bed', label='Bed'),
          piece('PeltFloor03', -190, 150, 0, scale=0.9, solid=False),
          piece('NobleEndTable01', -110, 262, 0, label='Nightstand'),
          piece('CandleHornTable01', -110, 262, 0, on='NobleEndTable01', solid=False),
          piece('HW_LairStorageRef', -190, 50, 0, role='chest', label='Lair Storage', use=(0, -45)),
          piece('HW_LightAlteration', -150, 200, 0, dz=150, role='light', solid=False)]
    # Kitchen (back centre): cooking table with a pot, water barrel, firewood by the fire.
    I += [piece('UpperTableSquare01', -40, 135, 0, scale=0.7, label='Cooking table'),
          piece(deco('GlazedPot01Nordic'), -40, 135, 0, on='UpperTableSquare01', solid=False),
          piece('Barrel02Static', -30, 245, 0, label='Water barrel'),
          piece('FirewoodPileMedium01', 62, 150, 0)]
    # Shrines on the back wall: Kynareth and Julianos (vanilla, Wintersun worship), Magnus altar (Wintersun) on the right wall.
    I += shrine('ShrineOfKynareth', 50, 262, 0)
    I += shrine('ShrineofJulianos', 125, 262, 0)
    I += [piece('WSN_Altar_Misc_Magnus_Activator', 228, 75, 270, scale=0.55, role='shrine', label='Shrine of Magnus', use=(0, 85)),
          piece('CandleHornFloor01', 250, 200, 0)]
    # Mage's nook (left wall): arcane enchanter and alchemy lab, used from the room.
    I += [piece('CraftingEnchantingWorkbench', -175, -70, 270, scale=0.85, role='station', label='Enchanter', use=(0, -30)),
          piece('CraftingAlchemyWorkbench', -180, -205, 270, scale=0.95, role='station', label='Alchemy lab', use=(0, -30)),
          piece('HW_LightAlteration', -210, -130, 0, dz=110, role='light', solid=False)]
    # Work area (right front): tanning rack and grindstone side by side, a hide on the floor.
    I += [piece('CraftingTanningRackMarker', 180, -110, 90, role='station', label='Tanning rack', use=(0, -30)),
          piece('CraftingBlacksmithSharpeningWheel', 175, -215, 90, scale=0.85, role='station', label='Grindstone', use=(0, -30)),
          piece('PeltFloor01', 110, -170, 20, scale=0.45, solid=False)]
    # Rune stones: a ring of blue standing stones on the ground just outside the hall (the entrance side left open).
    for k, a in enumerate((0, 45, 90, 135, 225, 270, 315)):
        I.append(piece('TG08StandingStone' if k % 2 else 'GiantObeliskBlue01', *polar(a, 470), a + 180, scale=0.9 if k % 2 else 0.55,
                       solid=True, role='stone'))
    return dict(id='Alteration', lift=12.0, name='Bastion of Stone', spell=0x821, buff=0x831, buffName='Stoneward Repose',
                floor=F, items=I, outline=('square', 300.0), chest=r'Clutter\Ruins\Ruins_LargeChest.nif', light=(140, 185, 255),
                dome_rgb=(0.55, 0.75, 1.0), shrines='Kynareth, Julianos (vanilla) + Magnus (Wintersun)')

def conjuration():
    """Daedric Pocket Lair: a round slab of Apocrypha stone. The ritual circle (necromantic altar, sigil
    stone hanging over it) is the centre; Azura's altar faces you across it; Dunmer bed and shelves at the
    back, the hearth to the left, the work corner to the right, dark candles all round."""
    S = 0.7
    F = [dict(ed='ApoPlatFree01', x=0, y=0, yaw=0, scale=S)]
    I = []
    # The ritual circle: necromantic altar with the sigil stone hanging over it, four dark candelabra around.
    I += [piece('MS06NecromanticAltarStatic', 0, 10, 0, scale=0.55, label='Ritual circle'),
          piece('AtrFrgSigilStoneStatic', 0, 10, 0, dz=170, scale=1.4, solid=False),
          piece('HW_LightConjuration', 0, 10, 0, dz=150, role='light', solid=False)]
    I.append(piece('ImpCandelabraCandle01', *polar(300, 292), 0, scale=0.8))   # dark candelabra beside Azura's shrine
    # Back: Dunmer bed between a shelf and a nightstand with a skull; Lair Storage beside.
    I += [piece('DLC2DarkElfBedDouble01', 0, 232, 180, role='bed', label='Bed'),
          piece('DLC2DarkElfTableRound01', 118, 280, 0, scale=0.6, label='Nightstand'),
          piece('BoneHumanSkullFullStatic', 118, 280, 30, on='DLC2DarkElfTableRound01', solid=False),
          piece('DLC2DarkElfShelf03', *polar(322, 292), out_yaw(*polar(322, 292)), scale=0.9, label='Shelf'),
          piece('HW_LairStorageRef', *polar(50, 250), in_yaw(*polar(50, 250)), role='chest', label='Lair Storage', use=(0, 45)),
          piece('HW_LightConjuration', 0, 230, 0, dz=150, role='light', solid=False)]
    # Wintersun: Azura's visible statue-idol on the left (not the bare Ruins_Altar01 activator), Mannimarco on a pedestal on the right.
    I += [piece('WSN_Altar_Daedra_Azura_Activator_Idol', *polar(280, 300), in_yaw(*polar(280, 300)), scale=0.15, role='shrine', label='Shrine of Azura', use=(0, 70)),
          piece('ShrineBaseStatic', *polar(72, 290), in_yaw(*polar(72, 290))),
          piece('WSN_Altar_Misc_Mannimarco_Activator', *polar(72, 290), in_yaw(*polar(72, 290)) + 180, dz=9, scale=1.6, on='ShrineBaseStatic', role='shrine', solid=False,
                label='Shrine of Mannimarco', use=(0, 45))]
    # Hearth (front left): fire with the spit across it, firewood, cooking table with a pot, water urn.
    hx, hy = polar(226, 255)
    I += [piece('Campfire01Off', hx, hy, 0, scale=0.5, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', hx, hy, 0, dz=4, scale=0.5, solid=False),
          piece('CraftingCookingFireSpit', hx, hy, out_yaw(hx, hy), scale=0.75, role='cook', solid=False, label='Cooking spit', use=(0, -75)),
          piece('FirewoodPileSmall01', *polar(199, 292), in_yaw(*polar(199, 292))),
          piece('DLC2DarkElfTableRound01', *polar(256, 168), 0, scale=0.8, label='Cooking table'),
          piece(deco('GlazedPot02Nordic'), *polar(256, 168), 0, on='DLC2DarkElfTableRound01', solid=False),
          piece(deco('DLC2DarkElfUrn01Food_NoRespawn'), *polar(246, 292), 0, label='Water urn')]
    # Work (right): tanning rack and grindstone facing the circle, alchemy lab at the front right.
    I += [piece('CraftingTanningRackMarker', *polar(100, 205), out_yaw(*polar(100, 205)), role='station', label='Tanning rack', use=(0, -30)),
          piece('CraftingBlacksmithSharpeningWheel', *polar(125, 200), out_yaw(*polar(125, 200)), scale=0.85, role='station', label='Grindstone', use=(0, -30)),
          piece('CraftingAlchemyWorkbench', *polar(150, 195), out_yaw(*polar(150, 195)), role='station', label='Alchemy lab', use=(0, -30)),
          piece('HW_LightConjuration', *polar(120, 230), 0, dz=120, role='light', solid=False)]
    return dict(id='Conjuration', lift=10.0, name='Daedric Pocket Lair', spell=0x822, buff=0x832, buffName="Oblivion's Pact",
                floor=F, items=I, outline=('circle', 512.0 * S), chest=r'DLC01\SoulCairn\sc_chest02.nif', light=(175, 105, 255),
                dome_rgb=(0.70, 0.40, 1.0), shrines='Azura + Mannimarco (Wintersun)')

def dwemer():
    """Dwemer Field Station: an orderly square of Dwemer platform. Everything on a grid: bed and shelves
    on the back wall, workbenches down both sides, boilers and lanterns in the corners, the hearth in a
    bronze bowl at the front-left, a clear aisle from the entrance to the bed."""
    S = 0.5; ax = 768 * S; ay = 512 * S; C = 'DLC2DwePlatBgCorOut01'; W = 'DLC2DwePlatBgWall02'
    F = [dict(ed=C, x=-ax, y=-ay, yaw=0, scale=S), dict(ed=C, x=-ax, y=ay, yaw=90, scale=S),
         dict(ed=C, x=ax, y=ay, yaw=180, scale=S), dict(ed=C, x=ax, y=-ay, yaw=270, scale=S),
         dict(ed=W, x=0, y=-ay, yaw=0, scale=S), dict(ed=W, x=0, y=ay, yaw=180, scale=S)]
    I = []
    # Back wall: bed centred against a run of shelves; Zenithar and Julianos on Dwemer pedestals either side.
    I += [piece('DweFurnitureBedDouble01', 0, 140, 180, role='bed', label='Bed'),
          piece('DweShelf01', -115, 212, 0, label='Shelf'), piece('DweShelf01', 115, 212, 0, label='Shelf'),
          piece('DweClutterPedestal01', -215, 180, 0), piece('ShrineOfZenithar', -215, 180, 0, dz=87 - 55, on='DweClutterPedestal01', role='shrine', solid=False, label='Shrine of Zenithar', use=(0, -115)),
          piece('DweClutterPedestal01', 215, 180, 0), piece('ShrineofJulianos', 215, 180, 0, dz=87 - 55, on='DweClutterPedestal01', role='shrine', solid=False, label='Shrine of Julianos', use=(0, -115)),
          piece('DweClutterIncenseBrnr01', -115, 212, 0, scale=0.6, on='DweShelf01', solid=False),
          piece('HW_LightDwemer', 0, 150, 0, dz=170, role='light', solid=False)]
    # Left wing, the hearth: a bronze bowl with the spit, firewood in front, cooking table with a pot, water barrel.
    I += [piece('DweClutterBowlShape01', -300, -70, 0, scale=0.95, dz=14, solid=False, label='Eternal hearth'),
          piece('FXfireWithEmbers01_lite', -300, -70, 0, dz=10, scale=0.6, solid=False),
          piece('CraftingCookingFireSpit', -300, -70, 90, scale=0.75, role='cook', solid=False, use=(0, 70), label='Cooking spit'),
          piece('FirewoodPileSmall01', -235, -195, 0),
          piece('DweFurnitureTableSqA01', -322, 85, 0, scale=0.65, label='Cooking table'),
          piece(deco('DwarvenPot01'), -322, 85, 0, on='DweFurnitureTableSqA01', solid=False),
          piece('Barrel02Static', -335, 205, 0, label='Water barrel'),
          piece('HW_LightDwemer', -300, -70, 0, dz=130, role='light', solid=False)]
    # Right wing, the workshop: tanning rack and grindstone against the wall, Lair Storage (Dwemer chest) beside them.
    I += [piece('CraftingTanningRackMarker', 250, 90, 90, role='station', label='Tanning rack', use=(0, -30)),
          piece('CraftingBlacksmithSharpeningWheel', 235, -5, 90, scale=0.9, role='station', label='Grindstone', use=(0, -30)),
          piece('HW_LairStorageRef', 300, -100, 90, role='chest', label='Lair Storage', use=(0, -45)),
          piece('DweClutterIncenseBrnr01', 325, 205, 0, scale=0.8)]
    # Centre: a Dwemer table with two chairs, a bench at the foot of the bed; lanterns at the front corners.
    I += [piece('DweFurnitureTableSqA01', 0, -80, 0, scale=0.8, label='Table'),
          piece('DweFurnitureChair01STATIC', -90, -80, 90), piece('DweFurnitureChair01STATIC', 90, -80, 270),
          piece('DweFurnitureBench01Static', 0, 15, 0, scale=0.9),
          piece('DweFloorLanternOn', -320, -200, 45, scale=0.4), piece('DweFloorLanternOn', 320, -212, 315, scale=0.4),
          piece('HW_LightDwemer', 0, -80, 0, dz=140, role='light', solid=False)]
    return dict(id='Dwemer', lift=12.0, name='Dwemer Field Station', spell=0x823, buff=0x833, buffName='Tonal Attunement',
                floor=F, items=I, outline=('rect', 372.0, 250.0), chest=r'Clutter\Dwemer\DweChest01.nif', light=(255, 170, 80),
                dome_rgb=(1.0, 0.62, 0.25), shrines='Zenithar, Julianos (vanilla)')

LAIRS = [l for l in (restoration(), alteration(), conjuration(), dwemer()) if l]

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
    return [dict(model=model_of(f['ed']), pos=(f['x'], f['y'], 0), yaw=f['yaw'], scale=f['scale']) for f in L['floor']]

def floor_heights(L):
    n = int(2 * HALF / GRID); Z = np.full((n, n), np.nan)
    for f in L['floor']:
        z = hmap.heightmap(model_of(f['ed']), f['scale'], f['yaw'], half=HALF, res=GRID)
        if f['x'] or f['y']:
            z = np.roll(np.roll(z, int(round(f['y'] / GRID)), 0), int(round(f['x'] / GRID)), 1)
        Z = np.fmax(Z, z)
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
            if p['solid'] and p['role'] not in ('light',) and h.max() - h.min() > 6:
                probs.append(f"{p['ed']} at ({p['x']:.0f},{p['y']:.0f}) straddles floor levels {h.min():.0f}..{h.max():.0f}")
            p['z'] = float(h.max()) + p['dz']
        byname[p['ed']] = p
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

def outline_radius(L, deg):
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
    ent = L['entrance']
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

CUR = {}
def finish(L):
    CUR['chest'] = L['chest']
    Z = floor_heights(L)
    L['_Z'] = Z
    R = max(outline_radius(L, d) for d in range(0, 360, 5))
    L['radius'] = R
    L['entrance'] = (0.0, -outline_radius(L, 180) + 45)
    probs = settle(L, Z) + check_overlaps(L) + check_reach(L, Z)
    # level of the floor's outer edge (the dome sits there) and of the entrance
    ring = []
    for d in range(0, 360, 5):
        r = outline_radius(L, d) - 12
        x, y = polar(d, r); rr, cc = cell(x, y)
        if not np.isnan(Z[rr, cc]): ring.append(Z[rr, cc])
    L['edge_z'] = float(np.median(ring))
    rr, cc = cell(*L['entrance']); L['entrance_z'] = float(Z[rr, cc])
    return probs


# --------------------------------------------------------------------------------------------------
# Preview renders (real meshes and textures, extracted from the game's archives into HW_ASSETS).
from PIL import Image, ImageDraw, ImageFont  # noqa: E402

def scene_of(L, with_dome=True, ground=True):
    sc = []
    for f in L['floor']:
        sc.append(dict(model=model_of(f['ed']), pos=(f['x'], f['y'], 0.0), yaw=f['yaw'], scale=f['scale']))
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
    sc = scene_of(L) + [ground_plane(L['ground_z'])]
    im = render.render(sc, (P, V), size, bg=(0.60, 0.70, 0.82), sun=(0.45, -0.55, 0.7))
    d = ImageDraw.Draw(im, 'RGBA'); d.rectangle([0, 0, size[0], 40], fill=(0, 0, 0, 140))
    d.text((12, 8), f"{L['name']} - 3/4 view (real meshes; lights and fire FX not shown)", fill=(255, 255, 255, 255), font=font(20))
    im.save(path)


# --------------------------------------------------------------------------------------------------
# Outputs for the DLL and the esp.
ROLE = dict(decor='kDecor', bed='kBed', cook='kCook', chest='kChest', light='kLight', floor='kFloor', shrine='kShrine',
            station='kStation', stone='kStone')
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
    for d in range(0, 360, 10):
        r = outline_radius(L, d) - 12; x, y = polar(d, r); rr, cc = cell(x, y)
        if not np.isnan(Z[rr, cc]):
            out.append((x, y, float(Z[rr, cc]), 1))
    for y in np.arange(-HALF, HALF, 110.0):
        for x in np.arange(-HALF, HALF, 110.0):
            if math.hypot(x, y) > L['radius']:
                continue
            d = math.degrees(math.atan2(x, y)) % 360
            if math.hypot(x, y) > outline_radius(L, d) - 30:
                continue
            rr, cc = cell(x, y)
            if not np.isnan(Z[rr, cc]):
                out.append((float(x), float(y), float(Z[rr, cc]), 0))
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
    h = ['// Generated by tools/layouts.py. Do not edit by hand.', '#pragma once', '', 'namespace HW::Layouts', '{',
         '    enum class Role : std::uint8_t { kDecor, kBed, kCook, kChest, kLight, kFloor, kShrine, kStation, kStone };',
         '    struct Item { const char* plugin; RE::FormID id; float x, y, z, yaw, scale; Role role; bool optional; const char* editorID; };',
         '    struct Probe { float x, y, floorZ; bool edge; };',
         '    struct Lair',
         '    {',
         '        const char* id; const char* name; RE::FormID power; RE::FormID buff; const char* buffName;',
         '        RE::FormID dome;       // our STAT, shaped to the floor outline; its rim is at the mesh origin',
         '        float domeZ;           // floor edge level relative to the floor origin (the dome rim sits here)',
         '        float lift;            // how far the floor edge stands above flat ground',
         '        float rimRadius;       // furthest point of the floor outline (barrier radius)',
         '        float clearRadius;     // flora/grass clearing radius (floor at ground level + standing stones)',
         '        float entranceY;       // where you stand when you cast (lair-local, -Y side)',
         '        const char* chestModel;',
         '        const Item* items; std::size_t count; const Probe* probes; std::size_t probeCount;',
         '    };', '']
    sizes = {}; gen = dict(deco=[], domes=[], lights=[])
    for i, L in enumerate(LAIRS):
        rows = []
        for f in L['floor']:
            pl, fid, opt = resolve(f['ed'])
            rows.append((pl, fid, f['x'], f['y'], 0.0, f['yaw'], f['scale'], 'floor', opt, f['ed']))
        for p in L['items']:
            pl, fid, opt = resolve(p['ed'])
            rows.append((pl, fid, p['x'], p['y'], p['z'] if p['role'] != 'stone' else p['dz'], p['yaw'], p['scale'], p['role'], opt, p['ed']))
        h.append(f"    inline constexpr Item k{L['id']}[] = {{")
        for pl, fid, x, y, z, yaw, sc, role, opt, ed in rows:
            h.append(f'        {{ "{pl}", 0x{fid:06X}, {x:.1f}f, {y:.1f}f, {z:.1f}f, {yaw % 360:.1f}f, {sc:.3f}f, Role::{ROLE[role]}, {"true" if opt else "false"}, "{ed}" }},')
        h.append('    };')
        pr = samples(L)
        h.append(f"    inline constexpr Probe k{L['id']}Probes[] = {{")
        for x, y, fz, e in pr:
            h.append(f'        {{ {x:.1f}f, {y:.1f}f, {fz:.1f}f, {"true" if e else "false"} }},')
        h.append('    };')
        L['_clear'] = max(clear_radius(L), L['radius'] + 20.0)
        sizes[L['id']] = dict(rim=round(L['radius'], 1), clear=round(L['_clear'], 1), edge_z=round(L['edge_z'], 1), lift=L['lift'],
                              entrance=round(L['entrance'][1], 1), pieces=len(rows), probes=len(pr))
        gen['domes'].append(dict(id=DOME_BASE + i, edid=f"HW_Dome{L['id']}", model=f"Renzo\\Hearthward\\Dome{L['id']}.nif", radius=L['radius']))
        gen['lights'].append(dict(id=OWN[f"HW_Light{L['id']}"], edid=f"HW_Light{L['id']}", rgb=list(L['light'])))
    h.append('    inline constexpr Lair kLairs[] = {')
    for i, L in enumerate(LAIRS):
        chest = L['chest'].replace('\\', '\\\\')
        h.append(f'        {{ "{L["id"]}", "{L["name"]}", 0x{L["spell"]:03X}, 0x{L["buff"]:03X}, "{L["buffName"]}", 0x{DOME_BASE + i:03X}, '
                 f'{L["edge_z"]:.1f}f, {L["lift"]:.1f}f, {L["radius"]:.1f}f, {L["_clear"]:.1f}f, {L["entrance"][1]:.1f}f, "{chest}", '
                 f'k{L["id"]}, std::size(k{L["id"]}), k{L["id"]}Probes, std::size(k{L["id"]}Probes) }},')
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
            L.setdefault('dome_scale', 1.0)
            dm = ROOT / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / f"Dome{L['id']}.nif"
            if dm.exists():
                L['dome_model'] = str(dm)
            plan_image(L, out / f"{L['id']}.png"); three_quarter(L, out / f"{L['id']}-3q.png")
            print('wrote', out / f"{L['id']}.png", out / f"{L['id']}-3q.png")

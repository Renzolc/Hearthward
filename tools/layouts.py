#!/usr/bin/env python3
"""Single source of truth for the first-wave lair layouts.

Writes src/Layouts.h (compiled into the DLL), the [Lair:<Id>] size sections for the ini, and a
top-down plan PNG per lair in docs/plans/. Positions are in game units (about 70 per metre),
local to the summon point: +Y is the direction the player faces, +X is to the right.
Polar slots use degrees clockwise from forward. 'out' yaw points the object's +Y away from the
centre (crafting stations: you stand on the inside facing out); 'in' faces the centre.

Only vanilla Skyrim/Dawnguard/Dragonborn forms are referenced (by form ID); nothing is copied.
"""
import json, math, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FORMS = json.loads(Path(sys.argv[1] if len(sys.argv) > 1 else '/workspace/hw-forms-cache.json').read_text())
BY_ED = {(f['ed'], f['f']): f for f in FORMS if 'ed' in f}
U = 70.0

def form(ed, plugin='Skyrim.esm'):
    f = BY_ED[(ed, plugin)]
    return f

# role: decor | bed | cook | automaton | chest | light
def polar(deg, r):
    a = math.radians(deg)
    return r * math.sin(a), r * math.cos(a)

def item(ed, deg, r, yaw='out', z=0.0, scale=1.0, role='decor', plugin='Skyrim.esm', dx=0.0, dy=0.0):
    x, y = polar(deg, r)
    x += dx; y += dy
    out = math.degrees(math.atan2(x, y)) if (x or y) else 0.0
    if yaw == 'out': yw = out
    elif yaw == 'in': yw = out + 180.0
    elif yaw == 'tan': yw = out + 90.0
    else: yw = out + float(yaw)
    return dict(ed=ed, plugin=plugin, x=x, y=y, z=z, yaw=yw % 360.0, scale=scale, role=role)

def hearth(deg, r):
    """Everburning Hearth: unlit fire ring + flames + cooking spit (CraftingCookpot) + light."""
    return [
        item('Campfire01Off', deg, r, 'out', z=-4, scale=0.8),
        item('FXfireWithEmbers01_lite', deg, r, 'out', z=4, scale=0.7),
        item('CraftingCookingFireSpit', deg, r, 'out', role='cook'),
        item('DefaultTorch01NS', deg, r, 0, z=90, role='light'),
    ]

def kit(bed, a, b, extras):
    """Core kit every lair gets, plus the theme's one or two stations (a, b)."""
    out = [
        *hearth(0, 215),
        item('HW_HearthAutomaton', 52, 185, 'in', scale=0.75, role='automaton', plugin='Renzo-Hearthward.esp'),
        item(a, 90, 190, 'out'),
        *([item(b, 128, 200, 'out')] if b else []),
        item(bed, 180, 190, 'out', role='bed'),
        item('HW_LairStorageRef', -128, 245, 'in', role='chest', plugin='Renzo-Hearthward.esp'),
        item('CraftingTanningRackMarker', -58, 190, 'out'),
        item('CraftingBlacksmithSharpeningWheel', -96, 190, 'out'),
        item('FirewoodPileSmall01', -24, 300, 'in'),
        *extras,
    ]
    return out

LAIRS = [
    dict(id='Restoration', name="Sanctuary of Mara's Mercy", spell=0x820, buff=0x830, buffName="Mara's Mercy",
         items=kit('NobleBedDouble01', 'CraftingAlchemyWorkbench', None, [
             item('ShrineofMara', 135, 215, 'in', z=-55),
             item('HHBigPlanter01', 140, 330, 'in'),
             item('HHBigPlanter01', -150, 345, 'in'),
             item('RugRound01', 0, 0, 0, z=1),
             item('CandleHornFloor01', 30, 320, 'in'), item('DefaultCandleLight01NS', 30, 320, 0, z=130, role='light'),
             item('CandleHornFloor01', -40, 325, 'in'),
             item('CandleHornFloor01', 158, 345, 'in'), item('DefaultCandleLight01NS', 158, 345, 0, z=130, role='light'),
             item('CandleHornFloor01', -168, 345, 'in'),
             item('Barrel02Static', -78, 325, 'in'),
         ])),
    dict(id='Alteration', name='Bastion of Stone', spell=0x821, buff=0x831, buffName='Stoneward Repose',
         items=kit('UpperBedDouble01', 'CraftingEnchantingWorkbench', None, [
             item('Stonewall01', 154, 345, 'out', z=-10, scale=0.85), item('Stonewall01', 206, 345, 'out', z=-10, scale=0.85),
             item('GiantObeliskBlue04', 30, 325, 'in'), item('GiantObeliskBlue04', -40, 330, 'in'),
             item('BlackreachCrystalM01', 225, 330, 'tan', scale=0.4), item('DefaultLightBlue', 225, 330, 0, z=70, role='light'),
             item('BlackreachCrystalM01', 118, 340, 'tan', scale=0.4), item('DefaultLightBlue', 118, 340, 0, z=70, role='light'),
             item('RugRound03', 0, 0, 0, z=1),
             item('Barrel02Static', -78, 325, 'in'),
         ])),
    dict(id='Conjuration', name='Daedric Pocket Lair', spell=0x822, buff=0x832, buffName="Oblivion's Pact",
         items=kit('CommonBedDouble01', 'CraftingEnchantingWorkbench', 'CraftingAlchemyWorkbench', [
             item('MS06NecromanticAltarStatic', 0, 0, 0, z=-24, scale=0.7),
             item('AtrFrgSigilStoneStatic', 0, 0, 0, z=230, scale=1.6),
             item('MehrunesDagonAltar01', 180, 345, 'tan', scale=0.7),
             item('ImpBrazier01', 32, 320, 0), item('FXfireWithEmbers01_Cheap', 32, 320, 0, z=34, scale=0.6), item('DefaultTorch01NS', 32, 320, 0, z=90, role='light'),
             item('ImpBrazier01', -40, 325, 0), item('FXfireWithEmbers01_Cheap', -40, 325, 0, z=34, scale=0.6),
             item('ImpBrazier01', -160, 345, 0), item('FXfireWithEmbers01_Cheap', -160, 345, 0, z=34, scale=0.6), item('DefaultTorch01NS', -160, 345, 0, z=90, role='light'),
             item('BoneMammothRibsSulfur', 145, 330, 'tan', z=-30, scale=0.5),
             item('Barrel02Static', -78, 325, 'in'),
         ])),
    dict(id='Dwemer', name='Dwemer Field Station', spell=0x823, buff=0x833, buffName='Tonal Attunement',
         items=kit('DweFurnitureBedDouble01', 'CraftingBlacksmithArmorWorkbench', None, [
             item('CraftingSmelterMarker1', 132, 255, 'out', scale=0.45),
             item('DweFloorRaised01', 0, 0, 0, z=-14, scale=0.75),
             item('DwePipeBoiler01', -165, 345, 'in', scale=0.45), item('FXSteamJet', -165, 345, 0, z=150, scale=0.6),
             item('DwePipeGearAssemblyCW01', 205, 330, 'in', z=40, scale=0.7),
             item('DweFloorLanternOn', 32, 320, 'in', scale=0.55), item('DweLightFireLamp01', 32, 320, 0, z=105, role='light'),
             item('DweFloorLanternOn', -40, 330, 'in', scale=0.55),
             item('DweLightFireLamp01', 140, 330, 0, z=120, role='light'),
             item('DweClutterTrough01', -78, 335, 'in', scale=0.3),
         ])),
]

import itertools
def rect(it):
    f = BY_ED.get((it['ed'], it['plugin']))
    b = (f or {}).get('b') or [0] * 6
    if it['ed'] == 'HW_LairStorageRef': b = [-48, -23, 0, 48, 26, 49]
    if it['ed'] == 'HW_HearthAutomaton': b = [-57, -55, 0, 57, 55, 30]
    s = it['scale']; a = math.radians(it['yaw'])
    pts = []
    for (px, py) in [(b[0], b[1]), (b[3], b[1]), (b[3], b[4]), (b[0], b[4])]:
        px *= s; py *= s
        # clockwise yaw: +Y rotates toward +X
        pts.append((it['x'] + px * math.cos(a) + py * math.sin(a), it['y'] - px * math.sin(a) + py * math.cos(a)))
    return pts

def overlap(p, q):
    for poly in (p, q):
        for i in range(4):
            x1, y1 = poly[i]; x2, y2 = poly[(i + 1) % 4]
            nx, ny = y2 - y1, x1 - x2
            a = [nx * x + ny * y for x, y in p]; b = [nx * x + ny * y for x, y in q]
            if max(a) <= min(b) or max(b) <= min(a):
                return False
    return True

def extent(it):
    if it['role'] == 'light':
        return 0.0
    return max(math.hypot(x, y) for x, y in rect(it)) - math.hypot(it['x'], it['y'])

FLOORS = {'RugRound01', 'RugRound03', 'DweFloorRaised01', 'MS06NecromanticAltarStatic', 'AtrFrgSigilStoneStatic'}
def solid(i):
    return i['role'] != 'light' and i['ed'] not in FLOORS and not i['ed'].startswith(('FX', 'Campfire'))

def relax(L):
    """Nudge pieces (angle first, then radius) until nothing solid overlaps. Hearth and bed stay put;
    lights and FX that share a piece's spot move with it."""
    placed = [it for it in L['items'] if solid(it) and it['role'] in ('cook', 'bed')]
    for it in L['items']:
        if not solid(it) or it['role'] in ('cook', 'bed'):
            continue
        r0 = math.hypot(it['x'], it['y']); a0 = math.degrees(math.atan2(it['x'], it['y']))
        yawoff = (it['yaw'] - a0) % 360.0
        ox, oy = it['x'], it['y']
        ok = False
        for dr in (0, 12, 24, 36, 48, 60):
            for k in range(0, 31):
                for sign in ((1,) if k == 0 else (1, -1)):
                    a = a0 + sign * k * 2
                    x, y = polar(a, r0 + dr)
                    cand = dict(it, x=x, y=y, yaw=(a + yawoff) % 360.0)
                    if not any(overlap(rect(cand), rect(q)) for q in placed):
                        it.update(x=x, y=y, yaw=cand['yaw']); ok = True; break
                if ok: break
            if ok: break
        for att in L['items']:
            if att is not it and not solid(att) and abs(att['x'] - ox) < 0.01 and abs(att['y'] - oy) < 0.01:
                att.update(x=it['x'], y=it['y'])
        placed.append(it)

def check(L):
    solid = [i for i in L['items'] if i['role'] != 'light' and i['ed'] not in FLOORS and not i['ed'].startswith(('FX', 'Campfire'))]
    for a, b in itertools.combinations(solid, 2):
        if overlap(rect(a), rect(b)):
            print(f"  OVERLAP {L['id']}: {a['ed']} x {b['ed']}")

ESP_LOCAL = {'HW_HearthAutomaton': 0x803, 'HW_LairStorageRef': 0x805}

def resolve(it):
    if it['plugin'] == 'Renzo-Hearthward.esp':
        return ESP_LOCAL[it['ed']]
    f = form(it['ed'], it['plugin'])
    return int(f['id'], 16) & 0xFFFFFF

ROLE = dict(decor='kDecor', bed='kBed', cook='kCook', automaton='kAutomaton', chest='kChest', light='kLight')
SIZES = {}
for L in LAIRS:
    relax(L)
    check(L)
    fp = max(math.hypot(i['x'], i['y']) + extent(i) for i in L['items'] if i['ed'] != 'AtrFrgSigilStoneStatic') / U
    fp = math.ceil(fp * 4) / 4.0
    L['footprint'] = fp
    L['dome'] = math.ceil((fp + 1.0) * 2) / 2.0  # dome edge 1 m past the outermost piece
    SIZES[L['id']] = (L['dome'], fp)

def header():
    o = ['// Generated by tools/layouts.py. Do not edit by hand.', '#pragma once', '', 'namespace HW::Layouts', '{',
         '    enum class Role : std::uint8_t { kDecor, kBed, kCook, kAutomaton, kChest, kLight };',
         '    struct Item { const char* plugin; RE::FormID id; float x, y, z, yaw, scale; Role role; const char* editorID; };',
         '    struct Lair { const char* id; const char* name; RE::FormID power; RE::FormID buff; const char* buffName; float domeMeters; float footprintMeters; const Item* items; std::size_t count; };', '']
    for L in LAIRS:
        o.append(f'    inline constexpr Item k{L["id"]}[] = {{')
        for i in L['items']:
            o.append(f'        {{ "{i["plugin"]}", 0x{resolve(i):06X}, {i["x"]:.1f}f, {i["y"]:.1f}f, {i["z"]:.1f}f, {i["yaw"]:.1f}f, {i["scale"]:.2f}f, Role::{ROLE[i["role"]]}, "{i["ed"]}" }},')
        o.append('    };')
    o.append('    inline constexpr Lair kLairs[] = {')
    for L in LAIRS:
        o.append(f'        {{ "{L["id"]}", "{L["name"]}", 0x{L["spell"]:03X}, 0x{L["buff"]:03X}, "{L["buffName"]}", {L["dome"]:.2f}f, {L["footprint"]:.2f}f, k{L["id"]}, std::size(k{L["id"]}) }},')
    o += ['    };', '}', '']
    return '\n'.join(o)

def plans():
    import matplotlib; matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle, Rectangle
    from matplotlib.transforms import Affine2D
    colors = dict(decor='#9a8f7a', bed='#4a78c2', cook='#d9542b', automaton='#c9a227', chest='#6b4f2a', light='#ffd75e')
    paths = []
    for L in LAIRS:
        fig, ax = plt.subplots(figsize=(7, 7), dpi=110)
        R = L['dome'] * U
        ax.add_patch(Circle((0, 0), R + 3 * U, fill=False, ls=':', ec='#b03030', lw=1))
        ax.add_patch(Circle((0, 0), R, fill=True, fc='#e8f0ff', ec='#3060c0', lw=2, alpha=0.5))
        ax.add_patch(Circle((0, 0), L['footprint'] * U, fill=True, fc='#e9e2cf', ec='#8a7a50', ls='--', lw=1))
        for i in L['items']:
            if i['role'] == 'light':
                ax.plot(i['x'], i['y'], marker='*', color=colors['light'], ms=12, mec='#a08000'); continue
            from matplotlib.patches import Polygon
            ax.add_patch(Polygon(rect(i), closed=True, fc=colors[i['role']], ec='k', lw=0.6, alpha=0.5 if i['ed'] in FLOORS else 0.85))
            if i['role'] != 'decor' or i['ed'].startswith('Crafting'):
                lbl = {'bed': 'Bed', 'cook': 'Hearth + spit', 'automaton': 'Automaton', 'chest': 'Lair Storage'}.get(i['role'], i['ed'].replace('Crafting', '').replace('Blacksmith', '').replace('Marker', '').replace('Workbench', ' bench'))
                ax.annotate(lbl, (i['x'], i['y']), fontsize=7, ha='center', va='center', color='k', bbox=dict(fc='white', alpha=0.7, lw=0, pad=1))
        ax.plot(0, 0, marker='^', color='#2a2', ms=10)
        ax.annotate('you (facing up)', (0, -35), fontsize=7, ha='center', color='#2a2')
        lim = R + 3 * U + 20
        ax.set_xlim(-lim, lim); ax.set_ylim(-lim, lim); ax.set_aspect('equal')
        ax.set_title(f"{L['name']} ({L['id']})\ndome {L['dome']:g} m, footprint {L['footprint']:g} m, hostiles held at {L['dome'] + 3:g} m", fontsize=10)
        ax.set_xticks([]); ax.set_yticks([])
        p = ROOT / 'docs' / 'plans' / f"{L['id']}.png"
        fig.tight_layout(); fig.savefig(p); plt.close(fig); paths.append(p)
    return paths

(ROOT / 'src' / 'Layouts.h').write_text(header())
for L in LAIRS:
    far = max((i for i in L['items'] if i['ed'] != 'AtrFrgSigilStoneStatic'), key=lambda i: math.hypot(i['x'], i['y']) + extent(i))
    print(f"[Lair:{L['id']}] outermost {far['ed']} dome {L['dome']} m footprint {L['footprint']} m items {len(L['items'])}")
json.dump(SIZES, open(ROOT / 'tools' / 'sizes.json', 'w'), indent=1)
if '--plans' in sys.argv:
    for p in plans(): print(p)

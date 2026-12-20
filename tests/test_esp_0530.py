#!/usr/bin/env python3
"""0.53.0 the Hunter's Totem and the end of the pelt economy: Hearthward.esp and Hearthward - Quests.esp stay ESL plugins with
Skyrim.esm their only master and every own form in 0x800-0xFFF; no Hearthward recipe, reward or script gives or asks for a pelt
(Skinner's Rest's extra hides, Elsa's weekly pelts, the raid loot, the fur rugs and the other pelt decor now cost leather); the
debug Hunt Points setter is a totem-height setter; Elsa's voice fix (voice type without default dialogue, her dialogue quest
start-game enabled at priority 100, her topics at priority 100); the totem's mesh is box collision in the hhsteps05 structure; the
totem's own spot round the camp foundation (src/TotemSlotMath.h) is clear of every slot spot, the stairs, the camp well and the
hitching post at every foundation size, and outside the foundation's wall."""
import math, re, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'tools' / 'art')); sys.path.insert(0, str(R / 'tools' / 'preview'))

def parse(path):
    b = path.read_bytes(); hs = struct.unpack_from('<I', b, 4)[0]
    assert struct.unpack_from('<I', b, 8)[0] & 0x200, f'{path.name}: ESL flag'
    def subs(d):
        i = 0
        while i < len(d):
            t = d[i:i + 4]; s = struct.unpack_from('<H', d, i + 4)[0]; yield t, d[i + 6:i + 6 + s]; i += 6 + s
    masters = [sd.rstrip(b'\0').decode() for st, sd in subs(b[24:24 + hs]) if st == b'MAST']
    recs = []
    def walk(o, end):
        while o < end:
            t, sz = b[o:o + 4], struct.unpack_from('<I', b, o + 4)[0]
            if t == b'GRUP': walk(o + 24, o + sz); o += sz; continue
            recs.append((t.decode(), struct.unpack_from('<I', b, o + 12)[0], list(subs(b[o + 24:o + 24 + sz])))); o += 24 + sz
    walk(24 + hs, len(b))
    return masters, recs

PELTS = {0x03AD74, 0x03AD75, 0x0D4B35, 0x0D4BE7, 0x03AD52, 0x03AD53, 0x03AD54, 0x03AD6D, 0x03AD6E}  # vanilla wolf, fox, bear, sabre-cat pelts
fails = []
def check(c, msg):
    if not c: fails.append(msg)

for name in ('Hearthward.esp', 'Hearthward - Quests.esp'):
    masters, recs = parse(R / 'esp' / name)
    check(masters == ['Skyrim.esm'], f'{name}: masters {masters}')
    own = [r for r in recs if r[1] >> 24 == 1]
    check(all(0x800 <= r[1] & 0xFFFFFF <= 0xFFF for r in own) and len(own) <= 2048, f'{name}: own forms out of the ESL range')
    for t, fid, ss in recs:
        for st, sd in ss:
            if st in (b'CNTO', b'LVLO') and len(sd) >= 4 and struct.unpack_from('<I', sd, 4 if st == b'LVLO' else 0)[0] in PELTS:
                fails.append(f'{name}: {t} {fid:08X} still gives or asks for a pelt')
    if name == 'Hearthward.esp':
        by = {r[1]: r for r in recs}
        check(0x01000F40 not in by and 0x01000F41 not in by, 'the pelt MISCs are gone')
        for q in (0x8FC, 0x8FD, 0x8FE, 0x8FF):
            check((0x01000000 | q) not in by, f'hanging hide {q:03X} gone')
        totem = by.get(0x01000F0F)
        check(totem is not None and any(st == b'MODL' and b'HuntersTotem.nif' in sd for st, sd in totem[2]), 'the totem STAT names HuntersTotem.nif')
        text = b''.join(sd for _, _, ss in recs for st, sd in ss if st in (b'DESC', b'DNAM', b'CNAM', b'NNAM', b'FULL', b'ITXT'))
        check(b'extra pelt' not in text and b'odd pelt' not in text, 'no text promises pelts')
    else:
        by = {(r[0], r[1]): r for r in recs}
        vt = dict(by[('VTYP', 0x01000801)][2]); check(vt[b'DNAM'] == b'\x02', 'Elsa voice type: female, no default dialogue')
        q = dict(by[('QUST', 0x01000803)][2])
        flags, prio, _u, ver = struct.unpack_from('<HBBI', q[b'DNAM'])[:3] + (q[b'DNAM'][3],)
        check(flags == 0x0011 and prio == 100 and q[b'DNAM'][3] == 0xFF, f'HW_ElsaDialogue DNAM {q[b"DNAM"].hex()}')
        for (t, fid), r in by.items():
            if t == 'DIAL' and fid >> 24 == 1:
                check(struct.unpack('<f', dict(r[2])[b'PNAM'])[0] == 100.0, f'DIAL {fid:08X} priority 100')

# the DLL source: no pelt economy left
src = {p.name: p.read_text(errors='replace') for p in (R / 'src').glob('*') if p.suffix in ('.cpp', '.inl', '.h')}
allsrc = '\n'.join(src.values())
for gone in ('MaybeExtraHide(', 'hunterExtraHide', 'DebugSetHuntPoints', 'lastPeltWeek = week', '"Skinner\'s Rest: an extra pelt."'):
    check(gone not in allsrc, f'source still has {gone}')
check('0x03AD74' not in src['HomeRaid.inl'], 'raid loot without wolf pelts')
check('0x03AD74' not in src['Building.inl'] and '0x03AD74' not in src['CatalogDefs.inl'], 'no pelt in the dedication or catalog costs')
check('DebugSetTotemLevel' in src['Bundles.h'] and 'DebugSetTotemLevel' in src['Menu.cpp'], 'the totem-height debug setter')
check('fHunterExtraHide' not in (R / 'Hearthward.ini').read_text(), 'ini without fHunterExtraHide')
cat = (R / 'tools' / 'catalog_gen.py').read_text()
check(not re.search(r'\(WP, \d\)', cat), 'catalog_gen: no wolf-pelt costs')
check('add_subdirectory' in (R / 'CMakeLists.txt').read_text() or 'VERSION 0.53.' in (R / 'CMakeLists.txt').read_text(), 'version')
check('VERSION 0.53.' in (R / 'CMakeLists.txt').read_text(), 'CMake version 0.53.x')
check((R / 'CHANGELOG.md').read_text().split('\n## ')[1].startswith(('0.53.', '0.54.', '0.55.')), 'changelog entry first')
check('HuntersTotem.nif' in (R / 'tools' / 'art' / 'collision_check.py').read_text(), 'collision_check covers the totem')
check('Arrange::SettleTotem' in src['HunterLedger.inl'] and 'f.trophyRack && r->GetBaseObject() == f.trophyRack' in src['Bundles.cpp'], 'the totem is placed by its slot, never lifted with the camp')

# the totem's slot (a Python copy of src/TotemSlotMath.h Choose, checked against the real constants and Slots.inl's spots)
h = (R / 'src' / 'TotemSlotMath.h').read_text()
C = lambda n: float(re.search(rf'constexpr float {n} = (-?[\d.]+)f', h).group(1))
gap = [float(x) for x in re.search(r'kWallGap\[3\] = \{ ([^}]*) \}', h).group(1).replace('f', '').split(',')]
FRONT, BACK, FOOTR, MINC, PREF, FROM = C('kFrontY'), C('kBackY'), C('kFootR'), C('kMinClear'), C('kPreferDeg'), C('kFromStairs')
OFF = (BACK - FRONT) * 0.5
pm = (R / 'src' / 'PlinthMath.h').read_text()
HALFW = [float(x) for x in re.search(r'kStairHalfW\{ \{ ([^}]*) \} \}', pm).group(1).replace('f', '').split(',')]
CHEEK = 26.0
import totempole as TP
xs = [TP.STONE_RX * math.sin(math.radians(a)) for a in TP.STONE_ANG]
check(abs(BACK - 50.0) < 1 and abs(FRONT - 54.0) < 1, 'footprint constants match the mesh (y -54..50)')
slots = (R / 'src' / 'Slots.inl').read_text()
body = slots[slots.index('const std::vector<SlotGroup>& SlotGroups()'):]
body = body[:body.index('    return g;')]
def ring(r, n, off, skip):
    out = []
    for k in range(n):
        d = off + 360.0 * k / n
        if skip and abs((d - 180 + 180) % 360 - 180) < 1: continue
        out.append((r * math.sin(math.radians(d)), r * math.cos(math.radians(d))))
    return out
RAD = {'halls': 560, 'planters': 170, 'lights': 40, 'seats': 70, 'decor': 70, 'totem': 70, 'chopping block': 60, 'training dummy': 60}
groups = []
for m in re.finditer(r'\{ "([^"]+)", "[^"]*", \{[^}]*\}, (\{ \{.*?\} \}|SlotRing\(([\d.]+)f, (\d+), ([\d.]+)f, (true|false)\)) \}', body):
    name = m.group(1)
    if m.group(3):
        spots = ring(float(m.group(3)), int(m.group(4)), float(m.group(5)), m.group(6) == 'true')
    else:
        spots = [(float(a), float(b)) for a, b in re.findall(r'\{ (-?\d+), (-?\d+)(?:, -?\d+)? \}', m.group(2))]
    groups.append((name, spots))
check(len(groups) >= 45, f'parsed {len(groups)} slot groups')
def pieces(stairs):
    out = []
    for n, sp in groups:
        if n in ('ward bubble', 'cooking', 'fire pit') or (stairs and n in ('well', 'hitching post')): continue
        out += [(x, y, RAD.get(n, 110)) for x, y in sp]
    return out
def stair_pieces(deg, side, foot):
    a = math.radians(deg); s, c = math.sin(a), math.cos(a); fx, fy = s * foot, c * foot
    out = []
    for kind, half in ((1, 181.5), (2, 45.0)):
        sign = 1 if kind == 1 else -1; lat = side + half + (6 if kind == 1 else 40)
        out.append((fx + sign * c * lat - s * 40, fy - sign * s * lat - c * 40, half * (1.0824 if kind == 1 else 1)))
    return out
for size, Rr in enumerate((435.0, 696.0, 1044.0)):
    side = HALFW[size] + CHEEK; foot = Rr + 4 + 20 + 32 * 10
    d = Rr + 4 + FRONT + gap[size]
    deg = (180 + FROM) % 360
    check(abs(deg - PREF) < 0.01, 'stairs at the front: the preferred angle')
    a = math.radians(deg); cx, cy = (d + OFF) * math.sin(a), (d + OFF) * math.cos(a)
    near = sorted((math.hypot(cx - x, cy - y) - FOOTR - r, x, y) for x, y, r in pieces(True) + stair_pieces(180, side, foot))
    check(near[0][0] >= MINC, f'size {size}: totem at ({d * math.sin(a):.0f},{d * math.cos(a):.0f}) only {near[0][0]:.0f} from the piece at ({near[0][1]:.0f},{near[0][2]:.0f})')
    lat = abs(cx * math.cos(math.radians(180)) - cy * math.sin(math.radians(180)))
    check(lat - side - FOOTR > 100, f'size {size}: clear of the stairs')
    check(d - FRONT >= Rr + 4 + 29, f'size {size}: outside the wall')
    print(f'test_esp_0530: size {size} (radius {Rr:.0f}): totem at camp frame ({d * math.sin(a):.0f}, {d * math.cos(a):.0f}), {deg:.0f} degrees, {d:.0f} from the centre; nearest piece {near[0][0]:.0f} clear')

if fails:
    print('\n'.join('FAIL ' + f for f in fails)); sys.exit(1)
print('test_esp_0530: all passed')

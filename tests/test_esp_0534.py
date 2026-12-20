#!/usr/bin/env python3
"""0.53.4: the camp wayshrine (Wayshrines of the Holds support, no master): HW_CampWayshrine (ACTI 0xE17, vanilla RuinsAltar mesh; 0.53.9: NocturnalBasin mesh), its two
recipes gated on HW_HasWayshrines (material + free twin), no spell of Hearthward's (the mod's own Blessing of the Traveler is used);
HW_CampMissiveBoards (FLST 0xE1D) and the generic refresh event; the outer ring holds only the outdoor ground pieces; nothing in Hearthward
names another mod's compatibility patch."""
import struct, json, re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
b = (R / 'esp' / 'Hearthward.esp').read_bytes()
assert struct.unpack_from('<I', b, 8)[0] & 0x200, 'ESL flag'
def walk(o, end):
    while o < end:
        t = b[o:o + 4]; sz = struct.unpack_from('<I', b, o + 4)[0]
        if t == b'GRUP':
            yield from walk(o + 24, o + sz); o += sz; continue
        yield t.decode(), struct.unpack_from('<I', b, o + 12)[0], b[o + 24:o + 24 + sz]; o += 24 + sz
def subs(d):
    i = 0
    while i < len(d):
        t = d[i:i + 4]; s = struct.unpack_from('<H', d, i + 4)[0]; yield t, d[i + 6:i + 6 + s]; i += 6 + s
hs = struct.unpack_from('<I', b, 4)[0]
masters = [sd.rstrip(b'\0').decode() for st, sd in subs(b[24:24 + hs]) if st == b'MAST']
assert all('Missives' not in m for m in masters), masters
recs, own = {}, []
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue
    lo = fid & 0xFFFFFF
    assert 0x800 <= lo <= 0xFFF, hex(fid)
    own.append(lo)
    ss = list(subs(d))
    e = next((sd.rstrip(b'\0').decode() for st, sd in ss if st == b'EDID'), '')
    recs[e] = (t, fid, ss)
assert len(own) == len(set(own)) and len(own) <= 2048, (len(own), len(set(own)))

assert len([m for m in masters]) == 1 and masters == ['Skyrim.esm'], masters
ids = json.loads((R / 'esp' / 'build_ids.json').read_text())
assert ids['ACTI:HW_CampWayshrine'] == 0xE17 and ids['FLST:HW_CampMissiveBoards'] == 0xE1D, 'ids moved'
t, fid, ss = recs['HW_CampWayshrine']
assert t == 'ACTI' and fid & 0xFFF == 0xE17 and dict(ss)[b'MODL'].rstrip(b'\0') == b'Clutter\\Statues\\NocturnalBasin.nif'
assert recs['HW_CampMissiveBoards'][0] == 'FLST' and recs['HW_CampMissiveBoards'][1] & 0xFFF == 0xE1D
glob = {e: f for e, (t, f, _) in recs.items() if t == 'GLOB'}
g = glob['HW_HasWayshrines']
cobj = [(e, ss) for e, (t, f, ss) in recs.items() if t == 'COBJ' and 'HW_CampWayshrine' in e]
assert len(cobj) == 2, [e for e, _ in cobj]
for e, ss in cobj:
    globs = [struct.unpack_from('<I', sd, 12)[0] for st, sd in ss if st == b'CTDA']
    assert g in globs, e
assert not any('WayshrineFavor' in e for e in recs), 'no custom wayshrine spell'
src = lambda n: (R / 'src' / n).read_text()
w = src('Wayshrine.inl')
assert 'kCampWayshrineActi = 0xE17' in w and 'kTravelerBlessing = 0x1870E7' in w and '"Wayshrines of the Holds.esp"' in w
assert 'Hearthward_RefreshMissiveBoard' in src('Missives.cpp') and 'kCampBoardsList = 0xE1D' in src('Missives.cpp')
for p in [q for q in (R / 'src').rglob('*') if q.is_file()] + [R / 'Hearthward.ini', R / 'CHANGELOG.md', R / 'README.txt']:
    assert 'Missives 2026' not in p.read_text(errors='ignore'), p.name
ring = re.findall(r'\{ "([a-z ]+)", (-?[\d.]+)f, ([\d.]+)f \}', src('RingSlotMath.h'))
assert [n for n, _, _ in ring] == ['ward totem', 'wayfarer totem', 'tanning rack', 'drying rack', 'training dummy', 'missive board', 'wayshrine', 'chopping block', 'woodpile', 'smelter'], ring
assert 'bModWayshrines=1' in (R / 'Hearthward.ini').read_text()
print('test_esp_0534: OK', len(own), 'own forms')

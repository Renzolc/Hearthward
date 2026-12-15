#!/usr/bin/env python3
"""0.51.0 (Missives support, built in with no master): one camp Missive Board recipe (Camp basics, crafting folder Quest) that is listed
only while HW_HasMissives is 1; a free twin (0.53.2); still ESL with at most 2048 own forms; the board is Missives' own board container
(Missives.esp 0x0012CB, flag kMS); the Integrations entry, the INI keys, the co-save record and the Mod Support controls are wired."""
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
glob = {e: f for e, (t, f, _) in recs.items() if t == 'GLOB'}
has = glob['HW_HasMissives']
assert struct.unpack('<f', dict(recs['HW_HasMissives'][2])[b'FLTV'])[0] == 0.0
board = [(e, ss) for e, (t, f, ss) in recs.items() if t == 'COBJ' and any(st == b'CTDA' and struct.unpack_from('<I', sd, 12)[0] == has for st, sd in ss)]
# 0.53.2: two recipes, the material one (HW_BuildFree == 0) and its free twin (HW_BuildFree == 1, no materials), both gated on HW_HasMissives
assert sorted(e for e, _ in board) == ['HW_BuildFree__M_MissiveBoard', 'HW_Build__M_MissiveBoard'], [e for e, _ in board]
bd = dict(board)
free_glob = recs['HW_BuildFree'][1]
for name, want_free in (('HW_Build__M_MissiveBoard', 0.0), ('HW_BuildFree__M_MissiveBoard', 1.0)):
    seen = set()
    for st, sd in bd[name]:
        if st == b'CTDA' and struct.unpack_from('<I', sd, 12)[0] in (has, free_glob):
            g = struct.unpack_from('<I', sd, 12)[0]
            assert sd[0] >> 5 == 0 and struct.unpack_from('<f', sd, 4)[0] == (1.0 if g == has else want_free), (name, g)
            seen.add(g)
    assert seen == {has, free_glob}, (name, seen)
assert not any(st == b'CNTO' for st, _ in bd['HW_BuildFree__M_MissiveBoard'])
ss = bd['HW_Build__M_MissiveBoard']
assert 1 <= sum(1 for st, _ in ss if st == b'CNTO') <= 4
cats = json.loads((R / 'assets/SKSE/Plugins/CraftingCategories/Hearthward.json').read_text())['categories']
assert 'Quest' in json.dumps(cats), 'Quest folder'
src = lambda n: (R / 'src' / n).read_text()
assert 'Piece{ 0x200012CB, "Missive board"' in src('CatalogDefs.inl')
assert 'kMS = 0x20000000u' in src('Catalog.h')
assert 'kMissives' in src('Integrations.h') and '"Missives.esp"' in src('Integrations.cpp')
assert 'Missives::Save(a_intfc)' in src('Lair.cpp') and 'type == Missives::kRecord' in src('Lair.cpp') and 'Missives::Revert()' in src('Lair.cpp')
assert 'Missives::Tick()' in src('BuildKits.inl') and '"Missive board"' in src('Slots.inl') and '"Missive board"' in src('CatalogDesc.inl')
assert 'Integrations::Mod::kMissives' in src('Menu.cpp')
ini = (R / 'Hearthward.ini').read_text()
for k in ('bModMissives', 'iMissiveBountyChance', 'iMissiveBoardMax', 'fMissiveBoardRefreshDays'):
    assert k in ini, k
# published files never name the private Missives build
for p in list((R / 'src').glob('*.*')) + [R / 'README.md', R / 'CHANGELOG.md', R / 'Hearthward.ini'] + list((R / 'docs').rglob('*.*')):
    if p.is_file():
        assert not re.search(r'Missives 2026|M26_|_ME_Quest(?!\w*")', p.read_text(errors='ignore')) or p.name == 'Missives.cpp', p
v = tuple(map(int, re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', (R / 'CMakeLists.txt').read_text()).groups()))
assert v >= (0, 51, 0), v
print(f'0.51.0 Missives OK ({len(own)} own forms of 2048, recipe {e})')

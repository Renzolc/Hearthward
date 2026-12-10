#!/usr/bin/env python3
"""0.50.0 (Wintersun support, built into Hearthward.esp with no master): 41 camp shrines (9 Divines + 32 Wintersun deities) and the
Prayer mat in their own Shrines category; each recipe is listed only while HW_HasWintersun is 1 and its own unlock global
(HW_Shrine_<shrine>, HW_PrayerMatUnlocked) is 1; no free twin; still ESL (every own form 0x800-0xFFF, at most 2048, ids unique);
the Mod Support page, the co-save record and the lookups that honour a mod's switch are wired."""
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
assert masters == ['Skyrim.esm'] or all('Wintersun' not in m for m in masters), masters
assert all('Wintersun' not in m for m in masters), 'no Wintersun master'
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
has_ws = glob['HW_HasWintersun']
unlock = {e: f for e, f in glob.items() if e.startswith('HW_Shrine_')}
assert len(unlock) == 41, len(unlock)
assert 'HW_PrayerMatUnlocked' in glob
for e in list(unlock) + ['HW_PrayerMatUnlocked', 'HW_HasWintersun']:
    v = struct.unpack('<f', dict(recs[e][2])[b'FLTV'])[0]
    assert v == 0.0, (e, v)  # locked until the DLL says otherwise
kw = {e: f for e, (t, f, _) in recs.items() if t == 'KYWD'}
cat = kw['HW_BuildCat_Shrines']
shrine_cobj = []
for e, (t, f, ss) in recs.items():
    if t != 'COBJ':
        continue
    glob_refs = [struct.unpack_from('<I', sd, 12)[0] for st, sd in ss if st == b'CTDA']
    u = [g for g in glob_refs if g in set(unlock.values()) | {glob['HW_PrayerMatUnlocked']}]
    if u:  # (HW_Recipe_Shrine_<deity>, the lair's shrine choice since 0.2x, also reads HW_HasWintersun; not a camp shrine)
        shrine_cobj.append(e)
        assert len(u) == 1 and has_ws in glob_refs, (e, glob_refs)
        assert not e.endswith('_Free'), e
        # each condition is "== 1" (CTDA: type byte 0 high bits = 0 (==), comp value 1.0)
        for st, sd in ss:
            if st == b'CTDA' and struct.unpack_from('<I', sd, 12)[0] in (has_ws, u[0]):
                assert sd[0] >> 5 == 0 and struct.unpack_from('<f', sd, 4)[0] == 1.0, e
        n_mat = sum(1 for st, _ in ss if st == b'CNTO')
        assert 1 <= n_mat <= 4, (e, n_mat)
assert len(shrine_cobj) == 42, len(shrine_cobj)
assert not [e for e in recs if e.endswith('_Free') and any(e[:-5] == s for s in shrine_cobj)], 'no free twins for shrines'
cats = json.loads((R / 'assets/SKSE/Plugins/CraftingCategories/Hearthward.json').read_text())['categories']
assert 'Shrines' in cats, list(cats)
# DLL wiring
src = lambda n: (R / 'src' / n).read_text()
cd = src('CatalogDefs.inl')
assert cd.count('"Shrine of ') == 41 and '"Prayer mat"' in cd
assert 'Shrines::Save(a_intfc)' in src('Lair.cpp') and 'type == Shrines::kRecord' in src('Lair.cpp') and 'Shrines::Revert()' in src('Lair.cpp')
assert 'AddSectionItem("Mod Support", RenderMods)' in src('Menu.cpp')
assert 'bool PrayerMatUnder(const RE::NiPoint3& a_pos)' in src('Arrange.cpp')
sh = src('Shrines.cpp')
for k in ('0x40530A', '0x019BAF'):
    assert k in sh.upper().replace('0X', '0x'), k  # WSN_Misc_Global_MeditateMult, WSN_FavorBlessing_Global
# every lookup of another mod's plugin goes through the Integrations switch (Integrations.cpp detects; Shrines.cpp resolves Wintersun's ids once
# at data load and checks Active() / the switch on every event)
bare = []
for p in (R / 'src').glob('*.*'):
    if p.suffix not in ('.cpp', '.inl', '.h') or p.name in ('Integrations.h', 'Integrations.cpp', 'Shrines.cpp'):
        continue
    for i, line in enumerate(p.read_text().splitlines(), 1):
        if re.search(r'(?<!Integrations::)\b(dh|a_dh|data|handler)->Lookup(Form|FormID|ModByName|LoadedModByName|LoadedLightModByName)\b', line):
            bare.append(f'{p.name}:{i}')
assert not bare, bare
ini = (R / 'Hearthward.ini').read_text()
assert '[Integrations]' in ini and 'bModWintersun' in ini and 'fWintersunMatFavorMult' in ini
v = tuple(map(int, re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', (R / 'CMakeLists.txt').read_text()).groups()))
assert v >= (0, 50, 0), v
print(f'0.50.0 shrines OK ({len(own)} own forms of 2048, {len(shrine_cobj)} shrine recipes)')

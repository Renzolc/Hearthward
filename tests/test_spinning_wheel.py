#!/usr/bin/env python3
"""0.55.6: Spinning Wheel (Cloaks of Skyrim soft integration, no master):
- Catalog piece CraftingCloaksWheel (0x10017854, kCOS) in Camp basics / Crafting folder
- HW_HasCloaks GLOB + material and free twin COBJ recipes + Take down: spinning wheel
- Still ESL with Skyrim.esm as sole master and <= 2048 own forms
- Soft runtime lookup for Cloaks - No Imperial.esp / Cloaks.esp, Fryssa's Guide condition relaxed in place."""
import struct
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
assert masters == ['Skyrim.esm'], f'unexpected masters: {masters}'

recs, own = {}, []
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue
    lo = fid & 0xFFFFFF
    assert 0x800 <= lo <= 0xFFF, hex(fid)
    own.append(lo)
    ss = list(subs(d))
    e = next((sd.rstrip(b'\0').decode() for st, sd in ss if st == b'EDID'), '')
    recs[(t, e)] = (fid, ss)

assert len(own) == len(set(own)) and len(own) <= 2048, (len(own), len(set(own)))

assert ('GLOB', 'HW_HasCloaks') in recs, 'missing HW_HasCloaks'
g_has, g_ss = recs[('GLOB', 'HW_HasCloaks')]
assert struct.unpack('<f', dict(g_ss)[b'FLTV'])[0] == 0.0

cobjs = [(e, ss) for (t, e), (f, ss) in recs.items() if t == 'COBJ' and 'CraftingCloaksWheel' in e]
assert len(cobjs) == 2, [e for e, _ in cobjs]
for e, ss in cobjs:
    globs = [struct.unpack_from('<I', sd, 12)[0] for st, sd in ss if st == b'CTDA']
    assert g_has in globs, e

assert ('MISC', 'HW_Kit_CraftingCloaksWheel') in recs, 'missing kit MISC'
assert ('GLOB', 'HW_Take_spinning_wheel') in recs, 'missing take-down GLOB'
assert ('MISC', 'HW_Take_spinning_wheel') in recs, 'missing take-down MISC'
assert ('COBJ', 'HW_TakeDown_spinning_wheel') in recs, 'missing take-down COBJ'

src = lambda n: (R / 'src' / n).read_text()
assert 'Piece{ 0x10017854, "Spinning wheel"' in src('CatalogDefs.inl')
assert 'kCOS = 0x10000000u' in src('Catalog.h')
assert 'kCloaks' in src('Integrations.h') and '"Cloaks - No Imperial.esp"' in src('Integrations.cpp')
assert '"spinning wheel"' in src('Slots.inl') and '"Spinning wheel"' in src('CatalogDesc.inl')
assert 'SyncCloaksRecipes()' in src('BuildKits.inl') and '0x017855u' in src('BuildKits.inl') and '0x01682Au' in src('BuildKits.inl')
assert 'bModCloaks=1' in (R / 'Hearthward.ini').read_text()
print(f'test_spinning_wheel: OK ({len(own)} / 2048 own forms)')

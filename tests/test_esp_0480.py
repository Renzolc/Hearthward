#!/usr/bin/env python3
"""0.48.0 (GGMA-197): ESL with every own form in 0x800-0xFFF; the Soil container (CONT 0x868, "Soil") for the planters' crop
picker; GLOB HW_CatsEyeFallback (0x866) gating the Cat's Eye Night Eye effect; the stone foundations (flagstone, Nordic carved)
cost Quarried Stone, not Firewood; the old Structures and Floors category is "Rugs" and no recipe at the Builder Workbench makes
a plank floor, a platform or the hide lean-to."""
import struct, json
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
recs, byid, seen = {}, {}, set()
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue
    assert 0x800 <= (fid & 0xFFFFFF) <= 0xFFF, hex(fid)
    assert fid not in seen, ('duplicate', hex(fid))
    seen.add(fid)
    ss = list(subs(d))
    e = next((sd.rstrip(b'\0').decode() for st, sd in ss if st == b'EDID'), '')
    recs[e] = (t, fid, ss)
    byid[fid & 0xFFFFFF] = (t, e, ss)
assert len(seen) <= 2048, len(seen)
t, e, ss = byid[0x868]
assert t == 'CONT' and e == 'HW_Soil', (t, e)
assert next(sd for st, sd in ss if st == b'FULL').rstrip(b'\0') == b'Soil'
t, e, _ = byid[0x866]
assert t == 'GLOB' and e == 'HW_CatsEyeFallback', (t, e)
defs = (R / 'src' / 'BuildKitDefs.inl').read_text()
assert 'kSoilCont = 0x868' in defs and 'kCatsEyeFallbackGlob = 0x866' in defs
assert 'kCatsEyeFallback = 0x866' in (R / 'src' / 'HunterLedger.inl').read_text()
QUARRIED, FIREWOOD = 0x0F7337, 0x06F993
def cost(e):
    return {struct.unpack('<Ii', sd)[0]: struct.unpack('<Ii', sd)[1] for st, sd in recs[e][2] if st == b'CNTO'}
for n in (22, 23, 24, 28, 29, 30):  # flagstone, Nordic carved
    c = cost(f'HW_Build_Foundation{n}')
    assert QUARRIED in c and FIREWOOD not in c, (n, c)
for n in (25, 26, 27):  # dressed stone never had firewood
    assert FIREWOOD not in cost(f'HW_Build_Foundation{n}')
cats = json.loads((R / 'assets/SKSE/Plugins/CraftingCategories/Hearthward.json').read_text())['categories']
assert 'Rugs' in cats and 'Structures and Floors' not in cats, list(cats)
retired = {b'Plank floor', b'Plank floor (worn)', b'Stone platform', b'Wooden platform', b'Wooden platform open', b'Hide lean-to'}
builder = 0x880
for e, (t, f, ss) in recs.items():
    if t != 'COBJ':
        continue
    bn = next((struct.unpack('<I', sd)[0] for st, sd in ss if st == b'BNAM'), 0)
    if bn & 0xFFFFFF != builder:
        continue
    cn = next((struct.unpack('<I', sd)[0] for st, sd in ss if st == b'CNAM'), 0)
    tgt = byid.get(cn & 0xFFFFFF) if cn >> 24 else None
    if tgt:
        full = next((sd for st, sd in tgt[2] if st == b'FULL'), b'').rstrip(b'\0')
        assert full not in retired, (e, full)
print('test_esp_0480: OK', len(seen), 'own forms')

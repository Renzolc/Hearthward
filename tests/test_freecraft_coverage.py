#!/usr/bin/env python3
"""0.53.17: every Builder Workbench recipe is covered by debug free crafting: either it has a free twin (HW_BuildFree == 1, no
materials) or it is one of the twin-less Wintersun shrine / prayer mat recipes that src/BuildKits.inl SyncFreeSlots empties in place."""
import struct, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))
import json
ids = json.loads((R / 'esp' / 'build_ids.json').read_text())
g_free = ids['GLOB:HW_BuildFree']
b = (R / 'esp' / 'Hearthward.esp').read_bytes()
hs = struct.unpack_from('<I', b, 4)[0]
def subs(d):
    i = 0
    while i < len(d):
        t = d[i:i + 4].decode(); s = struct.unpack_from('<H', d, i + 4)[0]
        yield t, d[i + 6:i + 6 + s]; i += 6 + s
cobj = []
def walk(o, end):
    while o < end:
        t, sz = b[o:o + 4], struct.unpack_from('<I', b, o + 4)[0]
        if t == b'GRUP':
            walk(o + 24, o + sz); o += sz; continue
        if t == b'COBJ':
            cobj.append(list(subs(b[o + 24:o + 24 + sz])))
        o += 24 + sz
walk(24 + hs, len(b))
kits = {}
for r in cobj:
    edid = next(d for t, d in r if t == 'EDID').rstrip(b'\0').decode()
    if not edid.startswith(('HW_Build_', 'HW_BuildFree_')):
        continue
    cnam = struct.unpack('<I', next(d for t, d in r if t == 'CNAM'))[0]
    free = [struct.unpack_from('<f', d, 4)[0] for t, d in r if t == 'CTDA' and struct.unpack_from('<I', d, 12)[0] & 0xFFFFFF == g_free]
    mats = sum(1 for t, _ in r if t == 'CNTO')
    kits.setdefault(cnam, []).append((edid, free, mats))
twinless = []
for cnam, rs in kits.items():
    has_twin = any(f == [1.0] and m == 0 for _, f, m in rs)
    for edid, f, m in rs:
        if m and not f:
            twinless.append(edid)
        if m and f:
            assert f == [0.0], (edid, f)
            assert has_twin, f'{edid}: material recipe gated on HW_BuildFree 0 without a free twin'
# the twin-less ones are exactly the shrines and the prayer mat (SyncFreeSlots covers them; anything else would stay paid)
assert twinless, 'expected the shrine recipes'
import build_menu_records as M
cats, pieces = M.catalog()
shrine_edids = {f"HW_Build_{p['edid']}" for p in pieces if cats[p['cat']][0] == 'Shrines'}
bad = [e for e in twinless if e not in shrine_edids]
assert not bad, f'twin-less recipes outside the Shrines category: {bad}'
assert 'HW_Build_Rug12' in twinless, 'the prayer mat (Rug12)'
assert any('Akatosh' in e for e in twinless), twinless
assert set(twinless) == {e for e in shrine_edids if e in set(twinless) | {x for rs in kits.values() for x, _, _ in rs}}, 'every Shrines recipe is twin-less and covered'
src = (R / 'src' / 'BuildKits.inl').read_text()
assert 'SyncFreeSlots(d.freeCost)' in src and 'kGetGlobalValue' in src
print(f'freecraft coverage: {len(kits)} kits, {len(twinless)} twin-less shrine/prayer mat recipes made free in place: ok')

#!/usr/bin/env python3
"""0.46.0: the listed-locked recipes (esp/build_menu_records.py LOCK_LISTED) have no HW_BuildRank condition on their material
recipe and keep it on the free twin; the Supplies Chest CONT and its kit recipe exist; the plugin is ESL with every form in 0x800-0xFFF."""
import struct, sys, json
from pathlib import Path
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'esp'))
import build_menu_records as M
b = (R / 'esp' / 'Hearthward.esp').read_bytes()
flags = struct.unpack_from('<I', b, 8)[0]
assert flags & 0x200, 'ESL flag'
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
ids = json.loads((R / 'esp' / 'build_ids.json').read_text())
rank = 0x01000000 | ids['GLOB:HW_BuildRank']
recs = {}
for t, fid, d in walk(24 + hs, len(b)):
    assert fid >> 24 == 0 or 0x800 <= (fid & 0xFFFFFF) <= 0xFFF, hex(fid)
    e = next((sd.rstrip(b'\0').decode() for st, sd in subs(d) if st == b'EDID'), '')
    conds = [struct.unpack_from('<I', sd, 12)[0] for st, sd in subs(d) if st == b'CTDA']
    recs[e] = (t, fid, conds)
for ed in M.LOCK_LISTED:
    assert rank not in recs[f'HW_Build_{ed}'][2], ed
    assert rank in recs[f'HW_BuildFree_{ed}'][2], ed
assert recs['HW_SuppliesChest'][0] == 'CONT' and recs['HW_SuppliesChest'][1] & 0xFFFFFF == 0x80A
assert recs['HW_Build_HW_SuppliesChest'][0] == 'COBJ'
print(f'esp 0.46.0: ESL, {len(M.LOCK_LISTED)} listed-locked recipes, Supplies Chest OK')

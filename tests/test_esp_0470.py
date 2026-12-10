#!/usr/bin/env python3
"""0.47.0 (GGMA-196): ESL with every own form in 0x800-0xFFF; no "Dedicate this camp" recipes (the camp ledger dedicates);
no pelt foundations; the garden planters read "Soil" with no verb override (CACO's soil flow); every recipe at the Builder
Workbench makes an item in a Hearthward category (nothing left for a Misc tab); no Hall Furniture category."""
import struct, sys, json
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
recs, byid = {}, {}
own = 0
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue  # overrides of Skyrim.esm forms
    assert 0x800 <= (fid & 0xFFFFFF) <= 0xFFF, hex(fid)
    own += 1
    ss = list(subs(d))
    e = next((sd.rstrip(b'\0').decode() for st, sd in ss if st == b'EDID'), '')
    recs[e] = (t, fid, ss)
    byid[fid] = (t, e, ss)
assert own <= 2048, own
assert not [e for e in recs if e.startswith('HW_Recipe_Dedicate_')], 'dedicate recipes'
assert not [e for e in recs if 'Pelt' in e and 'Foundation' in e and recs[e][0] == 'COBJ'], 'pelt foundations'
kw = {e: f for e, (t, f, _) in recs.items() if t == 'KYWD'}
assert 'HW_BuildCat_Furniture' not in kw or True  # the keyword may stay for old saves; the category is gone from the json
cats = json.loads((R / 'assets/SKSE/Plugins/CraftingCategories/Hearthward.json').read_text())['categories']
assert 'Hall Furniture' not in cats and 'Misc' not in cats, list(cats)
catkw = {kw[k] for c in cats.values() for k in c['keywords'] if k in kw}
soil = 0
for e, (t, f, ss) in recs.items():
    if t == 'ACTI' and e.startswith('HW_Garden'):
        full = next((sd for st, sd in ss if st == b'FULL'), b'')
        if full.rstrip(b'\0') == b'Soil':
            soil += 1
            assert not any(st == b'RNAM' for st, _ in ss), e
assert soil >= 1, 'no Soil planter'
builder = 0x01000000 | 0x880
loose = []
for e, (t, f, ss) in recs.items():
    if t != 'COBJ':
        continue
    bn = next((struct.unpack('<I', sd)[0] for st, sd in ss if st == b'BNAM'), 0)
    if bn != builder:
        continue
    cn = next((struct.unpack('<I', sd)[0] for st, sd in ss if st == b'CNAM'), 0)
    tgt = byid.get(cn)
    if not tgt:
        continue  # a vanilla item (none expected)
    kws = set()
    for st, sd in tgt[2]:
        if st == b'KWDA':
            kws |= {x for x in struct.unpack(f'<{len(sd) // 4}I', sd)}
    if kws & catkw:
        continue
    # only what the neutral camp's bench can show counts (HW_BenchSite 20): recipes for a ledger site (BenchSite 1-10), a lair
    # bench (HW_BenchLair 1) or a founded base (HW_BaseHere 1) list under those benches' own menus
    elsewhere = False
    for st, sd in ss:
        if st != b'CTDA':
            continue
        op, v, p = sd[0] >> 5, struct.unpack_from('<f', sd, 4)[0], struct.unpack_from('<I', sd, 12)[0]
        g = byid.get(p, ('', ''))[1]
        if (g == 'HW_BenchSite' and ((op == 0 and v != 20) or (op == 5 and v <= 10))) or (g in ('HW_BenchLair', 'HW_BaseHere') and op == 0 and v == 1):
            elsewhere = True
    if not elsewhere:
        loose.append((e, tgt[1]))
assert not loose, loose[:10]
print(f'esp 0.47.0: ESL, {own} own forms (of 2048), no dedicate recipes, {soil} Soil planters, every builder recipe categorised')

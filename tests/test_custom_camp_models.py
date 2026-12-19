#!/usr/bin/env python3
"""Custom Nordic camp models regression checks:
  - CampfireHearth.nif, HitchingPost.nif, MissiveBoard.nif exist, pass nif_validate, use 250-byte bhkRigidBody + box collision
  - CampCraft.dds and CampCraft_n.dds exist and have valid DDS DXT1 headers
  - Hearthward.esp wires HW_HitchPost (ACTI 0xE1C), HW_CampfireHearth (STAT), and HW_CampMissiveBoard (CONT) with exact models/bounds
  - Compact MissiveBoard is much smaller than the old 192x211 vanilla board
  - ESL range 0x800..0xFFF and own forms <= 2048 preserved
"""
import json, struct, subprocess, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent

# 1. Validate NIF files + 250-byte bhkRigidBody + DDS textures
nifs = [
    R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'CampfireHearth.nif',
    R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'HitchingPost.nif',
    R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'MissiveBoard.nif',
]
for p in nifs:
    assert p.exists() and p.stat().st_size > 10000, f'missing/small nif: {p}'
res = subprocess.run([sys.executable, str(R / 'tools' / 'art' / 'nif_validate.py'), *[str(p) for p in nifs]],
                     capture_output=True, text=True)
assert res.returncode == 0, res.stdout + res.stderr

for tex in ('CampCraft.dds', 'CampCraft_n.dds'):
    tp = R / 'assets' / 'textures' / 'Renzo' / 'Hearthward' / tex
    assert tp.exists(), f'missing texture: {tp}'
    tb = tp.read_bytes()
    assert tb[:4] == b'DDS ' and tb[84:88] == b'DXT1', f'bad DDS header in {tp}'
    h, w = struct.unpack_from('<II', tb, 12)
    assert (w, h) == (2048, 2048), (w, h)

# 2. Check Hearthward.esp records
b = (R / 'esp' / 'Hearthward.esp').read_bytes()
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
recs, own = {}, []
for t, fid, d in walk(24 + hs, len(b)):
    if fid >> 24 == 0:
        continue
    lo = fid & 0xFFFFFF
    assert 0x800 <= lo <= 0xFFF, hex(fid)
    own.append(lo)
    ss = dict(subs(d))
    e = ss.get(b'EDID', b'').rstrip(b'\0').decode()
    recs[e] = (t, fid, ss)
assert len(own) == len(set(own)) and len(own) <= 2048, len(own)

# HW_HitchPost (ACTI 0xE1C)
t, fid, ss = recs['HW_HitchPost']
assert t == 'ACTI' and (fid & 0xFFF) == 0xE1C
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\HitchingPost.nif'
hp_b = struct.unpack('<6h', ss[b'OBND'])
assert hp_b == (-28, -15, 0, 28, 15, 113), hp_b

# HW_CampfireHearth (STAT)
t, fid, ss = recs['HW_CampfireHearth']
assert t == 'STAT'
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\CampfireHearth.nif'
cf_b = struct.unpack('<6h', ss[b'OBND'])
assert cf_b == (-74, -74, 0, 74, 74, 21), cf_b

# HW_CampMissiveBoard (CONT) — much smaller than old 192w x 211h vanilla board!
t, fid, ss = recs['HW_CampMissiveBoard']
assert t == 'CONT'
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\MissiveBoard.nif'
mb_b = struct.unpack('<6h', ss[b'OBND'])
assert mb_b == (-34, -14, 0, 34, 13, 136), mb_b
assert (mb_b[3] - mb_b[0]) < 80 and (mb_b[5] - mb_b[2]) < 150, 'MissiveBoard must be compact'

# 3. Check C++ wiring
arr = (R / 'src' / 'Arrange.cpp').read_text()
assert 'CampfireHearthForm()' in arr and 'IsFirePitBase(' in arr
mis = (R / 'src' / 'Missives.cpp').read_text()
assert 'kCampMissiveBoardCont' in mis
print(f'test_custom_camp_models: OK ({len(own)} own forms, 3 NIFs validated)')

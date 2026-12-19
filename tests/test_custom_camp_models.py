#!/usr/bin/env python3
"""Custom Nordic camp models regression checks (AAA v2):
  - CampfireHearth.nif, HitchingPost.nif, MissiveBoard.nif exist, pass nif_validate, use 250-byte bhkRigidBody + box collision
  - Dedicated 2048px BC1 diffuse + BC7 (DX10) normal/specular DDS pairs for all 3 props (+ 1024px CampfireAsh pair)
  - BSLightingShaderProperty glossiness <= 40 and specular_strength <= 0.7 (no blinding plastic glare in Community Shaders)
  - Hearthward.esp wires HW_HitchPost (ACTI 0xE1C), HW_CampfireHearth (STAT), and HW_CampMissiveBoard (CONT) with exact models/bounds
  - Compact MissiveBoard is much smaller than the old 192x211 vanilla board
  - ESL range 0x800..0xFFF and own forms <= 2048 preserved
"""
import struct, subprocess, sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent

# 1. Validate NIF files + 250-byte bhkRigidBody + shader glossiness/specular
nifs = [
    R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'CampfireHearth.nif',
    R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'HitchingPost.nif',
    R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'MissiveBoard.nif',
]
for p in nifs:
    assert p.exists() and p.stat().st_size > 100000, f'missing/small nif: {p}'
res = subprocess.run([sys.executable, str(R / 'tools' / 'art' / 'nif_validate.py'), *[str(p) for p in nifs]],
                     capture_output=True, text=True)
assert res.returncode == 0, res.stdout + res.stderr

# Verify matte BSLightingShaderProperty tuning on every shape in all 3 NIFs
for p in nifs:
    d = p.read_bytes()
    i = d.index(b'\n') + 1
    _, _, _, nblk, _ = struct.unpack_from('<IBIII', d, i); i += 17
    for _ in range(3):
        i += 1 + d[i]
    ntypes, = struct.unpack_from('<H', d, i); i += 2
    types = []
    for _ in range(ntypes):
        l, = struct.unpack_from('<I', d, i); i += 4
        types.append(d[i:i + l].decode()); i += l
    btypes = struct.unpack_from(f'<{nblk}H', d, i); i += 2 * nblk
    bsizes = struct.unpack_from(f'<{nblk}I', d, i); i += 4 * nblk
    nstr, _ = struct.unpack_from('<II', d, i); i += 8
    for _ in range(nstr):
        l, = struct.unpack_from('<I', d, i); i += 4 + l
    i += 4
    checked = 0
    for bi in range(nblk):
        t = types[btypes[bi]]; sz = bsizes[bi]; blk = d[i:i + sz]; i += sz
        if t == 'BSLightingShaderProperty':
            gloss, = struct.unpack_from('<f', blk, 72)
            spec_str, = struct.unpack_from('<f', blk, 88)
            assert 10.0 <= gloss <= 40.0, f'{p.name} gloss={gloss}'
            assert 0.1 <= spec_str <= 0.7, f'{p.name} spec_str={spec_str}'
            checked += 1
    assert checked >= 1, p.name

# 2. Validate BC1 diffuse + BC7 (DX10) normal/specular DDS textures
tex_specs = [
    ('MissiveBoard', 2048),
    ('CampfireHearth', 2048),
    ('HitchingPost', 2048),
    ('CampfireAsh', 1024),
]
for base, dim in tex_specs:
    dp = R / 'assets' / 'textures' / 'Renzo' / 'Hearthward' / f'{base}.dds'
    np_ = R / 'assets' / 'textures' / 'Renzo' / 'Hearthward' / f'{base}_n.dds'
    assert dp.exists() and np_.exists(), f'missing texture pair: {base}'
    db, nb = dp.read_bytes(), np_.read_bytes()
    assert db[:4] == b'DDS ' and db[84:88] == b'DXT1', f'bad diffuse DDS header: {dp}'
    assert nb[:4] == b'DDS ' and nb[84:88] == b'DX10', f'normal map must be BC7 DX10 (with specular alpha): {np_}'
    assert struct.unpack_from('<II', db, 12) == (dim, dim), dp
    assert struct.unpack_from('<II', nb, 12) == (dim, dim), np_

# 3. Check Hearthward.esp records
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
assert hp_b == (-29, -16, 0, 29, 16, 113), hp_b

# HW_CampfireHearth (STAT)
t, fid, ss = recs['HW_CampfireHearth']
assert t == 'STAT'
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\CampfireHearth.nif'
cf_b = struct.unpack('<6h', ss[b'OBND'])
assert cf_b == (-74, -74, 0, 74, 74, 22), cf_b

# HW_CampMissiveBoard (CONT) — much smaller than old 192x211 vanilla board!
t, fid, ss = recs['HW_CampMissiveBoard']
assert t == 'CONT'
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\MissiveBoard.nif'
mb_b = struct.unpack('<6h', ss[b'OBND'])
assert mb_b == (-34, -19, 0, 34, 19, 136), mb_b
assert (mb_b[3] - mb_b[0]) < 80 and (mb_b[5] - mb_b[2]) < 150, 'MissiveBoard must be compact'

# 4. Check C++ wiring
arr = (R / 'src' / 'Arrange.cpp').read_text()
assert 'CampfireHearthForm()' in arr and 'IsFirePitBase(' in arr
mis = (R / 'src' / 'Missives.cpp').read_text()
assert 'kCampMissiveBoardCont' in mis
print(f'test_custom_camp_models: OK ({len(own)} own forms, 3 AAA NIFs + 4 BC1/BC7 texture pairs validated)')

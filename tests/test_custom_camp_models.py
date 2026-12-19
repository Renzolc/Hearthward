#!/usr/bin/env python3
"""Custom Nordic camp models regression checks (v3 vanilla-NIF kitbash):
  - CampfireHearth.nif, HitchingPost.nif, MissiveBoard.nif exist, pass nif_validate, use 250-byte bhkRigidBody + box collision
  - ZERO custom/AI DDS textures remain for MissiveBoard, CampfireHearth, HitchingPost, or CampfireAsh
  - Every BSTriShape in all 3 NIFs references ONLY real vanilla Skyrim SE texture paths so Immersive 2026 replacers apply
  - MissiveBoard parchment notices face +Y (inward toward camp deck) and board stays compact
  - CampfireHearth has an open center pit (zero logs/stones blocking Campfire's real logs/flames)
  - Hearthward.esp wires HW_HitchPost (ACTI 0xE1C), HW_CampfireHearth (STAT), and HW_CampMissiveBoard (CONT) with ESL preserved
"""
import struct, subprocess, sys
from pathlib import Path
import numpy as np

R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'tools' / 'preview'))
import nif

# 1. Validate NIF files + 250-byte bhkRigidBody + vanilla texture paths
nifs = {
    'CampfireHearth': R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'CampfireHearth.nif',
    'HitchingPost':   R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'HitchingPost.nif',
    'MissiveBoard':   R / 'assets' / 'meshes' / 'Renzo' / 'Hearthward' / 'MissiveBoard.nif',
}
for name, p in nifs.items():
    assert p.exists() and p.stat().st_size > 20000, f'missing/small nif: {p}'

res = subprocess.run([sys.executable, str(R / 'tools' / 'art' / 'nif_validate.py'), *[str(p) for p in nifs.values()]],
                     capture_output=True, text=True)
assert res.returncode == 0, res.stdout + res.stderr

VANILLA_PREFIXES = (
    'textures\\architecture\\',
    'textures\\clutter\\',
    'textures\\landscape\\',
    'textures\\dungeons\\',
    'textures\\_byoh\\',
)

for name, p in nifs.items():
    shapes = nif.meshes(str(p))
    assert len(shapes) >= 2, f'{name}: expected multiple kitbashed vanilla shapes, got {len(shapes)}'
    for s in shapes:
        texs = [t for t in s.get('sh', {}).get('tex', []) if t]
        assert len(texs) >= 1, f'{name}/{s["name"]}: missing texture path'
        for t in texs:
            tl = t.lower().replace('/', '\\')
            assert 'renzo' not in tl and 'hearthward' not in tl, f'{name}: custom texture forbidden: {t}'
            assert tl.startswith(VANILLA_PREFIXES), f'{name}: non-vanilla texture path: {t}'

# 2. Verify AI-generated DDS textures were removed
for base in ('MissiveBoard', 'CampfireHearth', 'HitchingPost', 'CampfireAsh'):
    for suf in ('.dds', '_n.dds'):
        fp = R / 'assets' / 'textures' / 'Renzo' / 'Hearthward' / f'{base}{suf}'
        assert not fp.exists(), f'AI-generated custom texture should be removed: {fp}'

# 3. Geometry invariants:
#    - MissiveBoard: notices face +Y, compact bounds
mb_shapes = nif.meshes(str(nifs['MissiveBoard']))
mb_all = np.vstack([s['V'] for s in mb_shapes])
mb_sz = mb_all.max(0) - mb_all.min(0)
assert mb_sz[0] <= 72.0 and mb_sz[1] <= 44.0 and mb_sz[2] <= 140.0, f'MissiveBoard bounds too large: {mb_sz}'
note_shapes = [s for s in mb_shapes if any('clutter\\books\\' in t.lower() for t in s['sh'].get('tex', []))]
assert len(note_shapes) >= 4, f'Expected >=4 vanilla parchment note shapes on MissiveBoard, got {len(note_shapes)}'
for ns in note_shapes:
    assert ns['V'][:, 1].mean() > 2.0, f'MissiveBoard note {ns["name"]} must sit on +Y front face'

#    - CampfireHearth: open center pit (no stones inside r < 34u at z > 6u) and zero logs
cf_shapes = nif.meshes(str(nifs['CampfireHearth']))
cf_all = np.vstack([s['V'] for s in cf_shapes])
cf_sz = cf_all.max(0) - cf_all.min(0)
assert 135.0 <= cf_sz[0] <= 160.0 and 135.0 <= cf_sz[1] <= 160.0 and cf_all[:, 2].max() <= 26.0, f'CampfireHearth size: {cf_sz}'
for s in cf_shapes:
    tex0 = (s['sh'].get('tex') or [''])[0].lower()
    assert 'woodfires01' not in tex0, 'CampfireHearth must have ZERO fake logs'
    if 'mountainslab' in tex0:
        hi = s['V'][s['V'][:, 2] > 6.0]
        r_min = float(np.hypot(hi[:, 0], hi[:, 1]).min())
        assert r_min >= 34.0, f'CampfireHearth stone intrudes into open center pit: r_min={r_min:.1f}'

#    - HitchingPost: compact stable post with iron rings & rope
hp_shapes = nif.meshes(str(nifs['HitchingPost']))
hp_all = np.vstack([s['V'] for s in hp_shapes])
hp_sz = hp_all.max(0) - hp_all.min(0)
assert hp_sz[0] <= 64.0 and hp_sz[1] <= 34.0 and hp_all[:, 2].max() <= 114.0, f'HitchingPost size: {hp_sz}'

# 4. Check Hearthward.esp records & ESL limit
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

t, fid, ss = recs['HW_HitchPost']
assert t == 'ACTI' and (fid & 0xFFF) == 0xE1C
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\HitchingPost.nif'

t, fid, ss = recs['HW_CampfireHearth']
assert t == 'STAT'
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\CampfireHearth.nif'

t, fid, ss = recs['HW_CampMissiveBoard']
assert t == 'CONT'
assert ss[b'MODL'].rstrip(b'\0') == b'Renzo\\Hearthward\\MissiveBoard.nif'

# 5. Check C++ wiring
arr = (R / 'src' / 'Arrange.cpp').read_text()
assert 'CampfireHearthForm()' in arr and 'IsFirePitBase(' in arr
mis = (R / 'src' / 'Missives.cpp').read_text()
assert 'kCampMissiveBoardCont' in mis
print(f'test_custom_camp_models: OK ({len(own)} own forms, 3 vanilla-kitbash NIFs validated, 0 custom textures)')

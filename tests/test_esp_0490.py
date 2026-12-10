#!/usr/bin/env python3
"""0.49.0: the ward redesign. One calm shell (front faces only, no depth write, Soft_Effect, nothing scrolling or breathing),
an inner shell that is never coplanar with it, the rune ring as a lifted flat mesh with faint wisps, and hex ripples kept
hidden in the mesh until the DLL turns one to where the ward is struck. No 0.16-0.48 dome layers or their animation left."""
import struct, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'tools' / 'preview'))
import nif

A = R / 'assets'
n = nif.parse(str(A / 'meshes/Renzo/Hearthward/HearthwardDome.nif'))
shapes, nodes = {}, {}
for i, (t, o, sz) in enumerate(n['blocks']):
    if t == 'BSTriShape':
        av, V, T, sh, al, desc, UV, N, C = nif.trishape(n, i, nif.R(n['b'], o))
        shapes[av['name']] = dict(V=V, T=T, N=N, C=C, sh=sh, al=nif.alphaprop(n, al), av=av)
    elif t == 'NiNode':
        nodes[nif.avobj(nif.R(n['b'], o), n['strings'])['name']] = nif.avobj(nif.R(n['b'], o), n['strings'])
names = set(shapes)
assert names == {'HW_WardShell', 'HW_WardShellIn', 'HW_WardRing', 'HW_WardWisps'} | {f'HW_WardRipple{k}Patch' for k in range(4)}, names
for k in range(4):
    assert nodes[f'HW_WardRipple{k}']['flags'] & 1, k   # app-culled until struck
assert 'HW_WardBase' in nodes and not nodes['HW_WardBase']['flags'] & 1
SOFT, FALL, ZTEST, DOUBLE, ZWRITE = 0x40000000, 0x40, 0x80000000, 0x10, 0x1
for name, s in shapes.items():
    sh = s['sh']
    assert sh['type'] == 'BSEffectShaderProperty' and sh['end_ok'], name
    assert sh['f1'] & ZTEST and sh['f1'] & SOFT and not sh['f2'] & ZWRITE, (name, hex(sh['f1']), hex(sh['f2']))   # depth-tested, soft, no z-write
    assert s['al'] and s['al'][0] == 0x100D, (name, s['al'])                                                         # additive blend, no alpha test
    assert sh['src'].startswith('textures\\Renzo\\Hearthward\\Ward'), sh['src']
    assert (A / sh['src'].replace('\\', '/')).exists(), sh['src']
    # every face's winding agrees with its normals (front faces are the outward ones)
    V, T, N = s['V'], s['T'], s['N']
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    vn = N[T].sum(1)
    assert (np.einsum('ij,ij->i', fn, vn) > 0).mean() > 0.999, name
# the shells: single-sided, falloff (fresnel) on, the inner one 2.5% smaller and facing in
for name in ('HW_WardShell', 'HW_WardShellIn'):
    assert not shapes[name]['sh']['f2'] & DOUBLE and shapes[name]['sh']['f1'] & FALL, name
ro = np.linalg.norm(shapes['HW_WardShell']['V'], axis=1)
ri = np.linalg.norm(shapes['HW_WardShellIn']['V'], axis=1)
assert abs(ro.mean() - 296.0) < 0.5 and ro.std() < 0.5 and abs(ri.mean() - 0.975 * 296.0) < 0.5 and ri.max() < ro.min() - 6.0
assert (np.einsum('ij,ij->i', shapes['HW_WardShell']['V'], shapes['HW_WardShell']['N']) > 0).all()
assert (np.einsum('ij,ij->i', shapes['HW_WardShellIn']['V'], shapes['HW_WardShellIn']['N']) < 0).all()
_sv = shapes['HW_WardShell']
assert _sv['C'][_sv['V'][:, 2] > 0.3 * 296, 3].max() < 0.35   # the body is nearly clear: the glow is the falloff at the rim and the base band
# the ring: flat, faces up, a band 0.92-1.06 R; the ripples sit outside the shell (never coplanar with it)
rg = shapes['HW_WardRing']
assert np.ptp(rg['V'][:, 2]) < 1e-3 and (rg['N'][:, 2] > 0.9).all()
rr = np.hypot(rg['V'][:, 0], rg['V'][:, 1]); assert rr.min() > 0.91 * 296 and rr.max() < 1.07 * 296
for k in range(4):
    rp = np.linalg.norm(shapes[f'HW_WardRipple{k}Patch']['V'], axis=1)
    assert rp.min() > ro.max() + 1.0, k
# textures: the four ward textures with full mip chains; the old dome textures are gone
for t in ('WardVeil', 'WardRunes', 'WardWisps', 'WardRipple'):
    b = (A / f'textures/Renzo/Hearthward/{t}.dds').read_bytes()
    h, w = struct.unpack_from('<II', b, 12); mips = struct.unpack_from('<I', b, 28)[0]
    assert b[:4] == b'DDS ' and mips >= int(np.log2(min(h, w))) + 1, (t, mips)
for t in ('DomeHex', 'DomeAurora', 'DomeRunes'):
    assert not (A / f'textures/Renzo/Hearthward/{t}.dds').exists(), t
# DLL: WardFx draws both wards; nothing scrolls the shells, breathes or flashes the whole dome any more
src = {p.name: p.read_text() for p in (R / 'src').glob('*.*')}
wf, sl, la, lh, fo = src['WardFx.cpp'], src['Slots.inl'], src['Lair.cpp'], src['LairHeart.inl'], src['Foundation.inl']
assert 'src/WardFx.cpp' in (R / 'CMakeLists.txt').read_text()
assert 'WardFx::Show(r, { col.r, col.g, col.b, DayNight::DomeGain() }' in sl and 'WardFx::Show(dome,' in la
assert la.count('WardFx::ImpactToward(') == 2 and 'WardFx::ImpactToward(bubble,' in lh and 'WardFx::Tick();' in la and 'WardFx::Reset();' in la
for old in ('breathe =', 'FlashDome', 'g_fxFlash', 'AnimateFx', 'CollectFx', 'HW_DomeShell', 'HW_DomeAurora', 'texCoordOffset.x +='):
    for f in ('Slots.inl', 'Lair.cpp'):
        assert old not in src[f], (old, f)
assert 'return FM::Radius(s.tier) + WardMath::kWardMargin;' in fo
# WardFx writes materials only on a change, never re-spawns, disables or moves the ward reference
for s in ('if (!colourChanged && !alphaChanged && !gainChanged)', 'SetAppCulled(false)', 'SetAppCulled(true)', 'SegmentCrossesSphere'):
    assert s in wf, s
for bad in ('Disable()', 'MoveTo', 'SetPosition', 'PlaceObjectAtMe', 'Enable('):
    assert bad not in wf, bad
import re
v = tuple(map(int, re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', (R / 'CMakeLists.txt').read_text()).groups()))
assert v >= (0, 49, 0), v
print('0.49.0 ward OK')

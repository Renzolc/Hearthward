#!/usr/bin/env python3
"""0.49.1: the camp well's octagonal footing (WellSkirt.nif matches the well plinth's octagon, 2.5 inside it, going 106 under; the well is
set on the lowest ground, never more than 28 into the high side), the well and the hitching post are placed by the camp when crafted (no
placement mode), and the Builder Workbench's support level is its mesh's own (0), so the flush audit no longer lifts it 34."""
import math, re, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(R / 'tools' / 'preview'))
import nif as N

# the skirt: 8 flats at apothem 179 turned 22.5 degrees like the plinth (181.5), z -140..-20, outward normals, no collision
f = R / 'assets/meshes/Renzo/Hearthward/WellSkirt.nif'
raw = f.read_bytes()
assert b'bhkCollisionObject' not in raw and b'bhkRigidBody' not in raw
n = N.parse(str(f))
for i, (t, o, s) in enumerate(n['blocks']):
    if t == 'BSTriShape':
        av, V, T, sh, al, desc, UV, Nn, C = N.trishape(n, i, N.R(n['b'], o))
        assert len(V) == 32 and len(T) == 16
        r = np.hypot(V[:, 0], V[:, 1])
        assert np.allclose(r, 179.0 / math.cos(math.pi / 8), atol=0.05), r.min()
        ang = (np.degrees(np.arctan2(V[:, 1], V[:, 0])) - 22.5) % 45.0
        assert np.all((ang < 0.05) | (ang > 44.95)), 'corners at 22.5 + 45k'
        assert abs(V[:, 2].max() + 20.0) < 1e-3 and abs(V[:, 2].min() + 140.0) < 1e-3
        assert np.abs(V[:, :2]).max() <= 179.0 + 1e-3          # inside the plinth's 181.5 flats (and the vanilla 192 square): nothing pokes out
        assert (np.einsum('ij,ij->i', V[:, :2], Nn[:, :2]) > 0).all()
        fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
        assert (np.einsum('ij,ij->i', fn, Nn[T].sum(1)) > 0).all()
b = (R / 'esp/build_menu_records.py').read_text()
assert "[-180, -180, -140, 180, 180, -20]" in b
# DLL wiring
fo = (R / 'src/Foundation.inl').read_text()
assert 'WellMath::BaseGround(lo, std::max(ground, lo), a_r->GetScale())' in fo and 'kind == 1, &lo' in fo
assert 'bool StairSettleNow(RE::FormID a_id)' in fo and 'bool StairSettleOne(RE::FormID a_id, Free& f)' in fo
assert fo.count('StairSettleOne(') >= 3
bk = (R / 'src/BuildKits.inl').read_text()
i = bk.index('lbl == "Camp well" || lbl == "Hitching post"')
seg = bk[i:bk.index('continue;', i) + 9]
assert 'StairSettleNow(built)' in seg and 'continue;' in seg and 'g_holdAfterCraft' not in seg   # no hold for these two
assert bk.index('g_holdAfterCraft = SlotLastBuilt();') > i  # every other piece still goes in your hands
ar = (R / 'src/Arrange.cpp').read_text()
assert ('bench = dh->LookupFormID(0x874, "Hearthward.esp")' in ar or 'bench = ::HW::Integrations::LookupFormID(dh, 0x874, "Hearthward.esp")' in ar)  and 'a_minZ = 0.0f;\n                a_maxZ = 63.3f;' in ar  # 0.50.0: through the Mod Support switch
# the bench mesh the support level comes from: legs at 0, top 63.3 (CraftingWorkbench01.nif measured; Hearthfire bench)
assert 'WellMath.h' in ar
import re as _re
v = tuple(map(int, _re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', (R / 'CMakeLists.txt').read_text()).groups()))
assert v >= (0, 49, 1), v
print('0.49.1 well and bench OK')

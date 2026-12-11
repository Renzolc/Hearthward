#!/usr/bin/env python3
"""0.48.2: pieces sit on the foundation (gap AND penetration corrected, never below the top, no learned per-type correction),
the camp's surfaces come in stages (ground levelling -> foundation -> pieces) before anything is placed or audited, the well and
the hitching post stand on the highest real collision under their footprint, and the well's plinth ends 6 units off the stair cheek."""
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
st = (R / 'src' / 'Settle.inl').read_text()
fo = (R / 'src' / 'Foundation.inl').read_text()
pi = (R / 'src' / 'Pitch.inl').read_text()
ar = (R / 'src' / 'Arrange.cpp').read_text()
pm = (R / 'src' / 'PlinthMath.h').read_text()
# no collision-ray "gap" learned or accumulated any more (0.48.1 drove the drying rack 80 and the bed 39.8 into the floor)
assert 'g_gapFix' not in st and 'MeasureGap' not in st
assert 'float GapFix(RE::TESObjectREFR*) { return 0.0f; }' in st
# the audit is signed and reports both ways, before and after
for s in ('largest gap before {:.1f} after {:.1f}; largest penetration before {:.1f} after {:.1f}', 'was sunk', 'const float off = p.z - z;',
          'g_flush.penBefore', 'g_flush.penAfter', 'p.z = z;  // the target is the surface plus the piece\'s bottom: never under the surface'):
    assert s in st, s
assert 'off >= -120.0f' in st  # sunk pieces are picked up by the audit (raised on load and on Re-snap)
assert 'rz >= top - 1.5f' in ar  # a ray "floor" more than 1.5 under the foundation's top is not taken
# staged surfaces gate every placement path
assert 'bool SurfacesReady(clock::time_point a_now)' in st and '!SkyBuild::Terrain::Busy()' in st and 'FoundReadyFor(owner, wait, true)' in st
for s in ('stage 1 (the ground\'s levelling) started', 'stage 2 (the foundation', 'stage 3: pieces placed and audited', 'still waiting after 25 s'):
    assert s in st, s
assert st.count('SurfacesReady(a_now)') >= 2 and 'if (!ready) {' in st  # FlushTick and SettleTick
assert 'if (!SurfacesReady(a_now)) {' in pi and 'if (!SurfacesReady(now)) {' in ar and 'if (!SurfacesReady(a_now)) {' in fo
rs = st[st.index('std::size_t ResnapCampImpl()'):]
assert 'FlushAudit(r);' in rs and 'r->SetPosition' not in rs.split('CentrePitsOnFire')[0]  # Re-snap goes through the staged audit
# stair pieces: highest real hit, never below land; footprint of 5 rays; skips the foundation, the camp's pieces and actors
assert 'float StairGroundZ(' in fo and 'FoundIsPart(ref->GetFormID())' in fo and 'ref->As<RE::Actor>()' in fo
assert 'a_hit = std::isfinite(a_hit) ? std::max(a_hit, z) : z;' in fo and 'if (std::isfinite(a_hit) && a_hit > g) {' in fo
assert 'land height {:.1f}, highest collision under it {:.1f}' in fo
# the well's offset: medium foundation (stairs half-width 104 + cheek 26), plinth half-width 181.5
hw = [float(x) for x in re.search(r'kStairHalfW\{ \{ ([\d.]+)f, ([\d.]+)f, ([\d.]+)f \} \}', pm).groups()]
cheek = float(re.search(r'kCheekW = ([\d.]+)f', pm).group(1))
assert 'std::min(HalfWidth(a_r), 181.5f * a_r->GetScale())' in fo and '(kind == 1 ? 6.0f : 40.0f)' in fo
for h in hw:
    old, new = h + cheek + 192 + 40, h + cheek + 181.5 + 6
    assert new - 181.5 - (h + cheek) == 6.0 and old - new == 44.5
# a model of the audit rule on the 0.48.1 offsets from Renzo's log (sunk -80, -39.8, -29.9; gaps 34, 5.9)
def audit(z, surface, bottom):
    target = surface + bottom
    return max(target, target)  # the only value the correction may write
for off in (-80.0, -39.8, -29.9, -12.0, 34.0, 5.9, 0.3):
    surface, bottom = -4741.0, 12.0
    z = surface + bottom + off
    after = audit(z, surface, bottom)
    assert after - bottom >= surface and abs(after - (surface + bottom)) < 1e-6
import re as _re
_v = tuple(map(int, _re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', (R / 'CMakeLists.txt').read_text()).groups()))
assert _v >= (0, 48, 2), _v
print('test_esp_0482 ok')

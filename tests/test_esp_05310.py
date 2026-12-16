# Hearthward 0.53.10 checks (host only): the Hunter's Totem on a stepped round dais just north of the foundation (on the ground, outside it).
# SPDX-License-Identifier: GPL-3.0-or-later
import math
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src = lambda n: (R / 'src' / n).read_text()
tm, fo = src('TotemSlotMath.h'), src('Foundation.inl')
assert 'inline Pick NorthTotem(float a_radius, float a_stairDeg)' in tm and 'inline float DaisGround(float a_lo, float a_hi)' in tm
assert 'return a_radius + kOuterPad + kNorthGap + kDaisR;' in tm and 'kNorthGap = 16.0f' in tm
tt = fo[fo.index('bool TotemTarget('):fo.index('bool TotemSettleOne(')]
assert 'TotemSlot::NorthTotem(R, stairDeg)' in tt and 'EdgeTotem' not in tt and 'FoundTopAt' not in tt
assert 'StairGroundZ(a_r, a_at.x, a_at.y, a_yaw, TotemSlot::kDaisR, s.center.z, land, hit, true, &lo)' in tt
assert 'TotemSlot::DaisGround(lo, hi)' in tt and 'a_at.z = floor + TotemSlot::DaisTopZ();' in tt
assert 'TotemSlot::NorthTotem(a_e.R, a_e.stairDeg)' in fo  # EdgeKeep: other pieces pushed off the dais
assert 'fixed.push_back({ t.x, t.y, TotemSlot::kDressR });' in fo  # the ring makes room for it
assert '|| FoundIsDress(ref->GetFormID()));' in fo and 'bool FoundIsDress(RE::FormID a_id)' in fo
# the stand: three vanilla RuinsPuzzlePillarBase discs, no RuinsAltar; the old plinth is taken off existing camps
ds = fo[fo.index('constexpr TotemDressPiece kTotemDress[]'):fo.index('bool FoundIsDress(RE::FormID a_id)\n{')]
assert 'kDaisDisc = 0x017179' in fo and ds.count('{ kDaisDisc,') == 3 and '0x0289DA' not in ds
assert 'std::vector<RE::FormID> claimed;' in fo and 'is no longer part of the stand; removed' in fo and 'd = s.dress.erase(d);' in fo
# the dressing on the footing's ledge (r 95..142.5): its centres between the upper step and the edge, the candles' boxes inside the edge
pcs = re.findall(r'\{ (0x[0-9A-F]{6}), (-?[\d.]+)f, (-?[\d.]+)f, [^,]+, (-?[\d.]+)f, ([\d.]+)f, "([^"]+)" \}', ds)
assert len(pcs) == 5, pcs
half = {0x073CC2: 27, 0x073CD8: 9, 0x0C842B: 15, 0x0C841C: 7, 0x05C677: 0}  # the OBND reach across (deer skulls rotated, candle clusters)
for fid, x, y, yaw, sc, what in pcs:
    r = math.hypot(float(x), float(y))
    assert 95 < r < 142.5, (what, r)
    assert r + half[int(fid, 16)] * float(sc) <= 142.5 + 0.5, (what, r)
# no new forms: the stand is placed at run time from Skyrim.esm; the plugin stays ESL with Skyrim.esm its only master
esp = (R / 'esp' / 'Hearthward.esp').read_bytes()
flags = int.from_bytes(esp[8:12], 'little')
assert esp[:4] == b'TES4' and flags & 0x200, hex(flags)
assert b'Skyrim.esm' in esp[:400] and b'Update.esm' not in esp[:400]
assert 'VERSION 0.53.10' in (R / 'CMakeLists.txt').read_text()
print('test_esp_05310: all passed')


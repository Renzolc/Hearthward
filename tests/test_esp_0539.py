# Hearthward 0.53.9 checks (host only): the camp wayshrine on the vanilla NocturnalBasin mesh, centred at run time.
# SPDX-License-Identifier: GPL-3.0-or-later
import struct
from pathlib import Path
R = Path(__file__).resolve().parent.parent
d = (R / 'esp' / 'Hearthward.esp').read_bytes()
assert b'Clutter\\Statues\\NocturnalBasin.nif' in d
assert b'HW_CampWayshrine' in d
i = d.index(b'HW_CampWayshrine')
assert b'Clutter\\Ruins\\Ruins_Altar01.nif' not in d[i:i + 200]
a = (R / 'src' / 'Arrange.cpp').read_text()
assert 'void CentreWayshrine(RE::TESObjectREFR* a_ref)' in a and 'kBasinCX = 4.75f, kBasinCY = 91.0f' in a
assert 'kSyncOnUpdate' in a and 'kWayshrineFlameScale = 0.52f' in a
assert a.count('CentreWayshrine(') >= 3
c = (R / 'src' / 'CatalogDefs.inl').read_text()
assert 'NocturnalBasin.nif (0.53.9)' in c
assert 'VERSION 0.53.1' in (R / 'CMakeLists.txt').read_text()
assert 'SetPositionAndRotation(' in a and 'GetRotation(' in a, 'CentreWayshrine must sync collision rotation as well as position'
print('test_esp_0539: all passed')

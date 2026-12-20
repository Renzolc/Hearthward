# Hearthward Break Down Camp lesser power checks (host only).
# SPDX-License-Identifier: GPL-3.0-or-later
import struct
from pathlib import Path

R = Path(__file__).resolve().parent.parent
esp = (R / 'esp' / 'Hearthward.esp').read_bytes()
bs = (R / 'esp' / 'build_esp.py').read_text()
bmr = (R / 'esp' / 'build_menu_records.py').read_text()
layouts = (R / 'src' / 'BundleLayouts.h').read_text()
bun = (R / 'src' / 'Bundles.cpp').read_text()
menu = (R / 'src' / 'Menu.cpp').read_text()

# ESL flag on Hearthward.esp
assert esp[:4] == b'TES4' and (struct.unpack_from('<I', esp, 8)[0] & 0x200), 'ESL flag'

# Parse all records and verify zero duplicate FormIDs and ESL range
def walk(b, off, end, out):
    while off + 24 <= end:
        t = b[off:off + 4]
        if t == b'GRUP':
            sz = struct.unpack_from('<I', b, off + 4)[0]
            walk(b, off + 24, off + sz, out)
            off += sz
        else:
            sz, flags, fid = struct.unpack_from('<III', b, off + 4)
            out.append((t.decode(), fid, b[off + 24:off + 24 + sz]))
            off += 24 + sz

recs = []
walk(esp, 24 + struct.unpack_from('<I', esp, 4)[0], len(esp), recs)
ids = [fid for _, fid, _ in recs]
assert len(ids) == len(set(ids)), 'no FormID written twice'
by = {fid: (t, d) for t, fid, d in recs}

def subs(d):
    o = 0
    out = []
    while o + 6 <= len(d):
        st = d[o:o + 4].decode()
        ln = struct.unpack_from('<H', d, o + 4)[0]
        out.append((st, d[o + 6:o + 6 + ln]))
        o += 6 + ln
    return out

# Break Down Camp SPEL (0xE84) and MGEF (0xE85)
assert 0x01000E84 in by and by[0x01000E84][0] == 'SPEL'
assert 0x01000E85 in by and by[0x01000E85][0] == 'MGEF'
assert '(0xE84, 0xE85)' not in bmr, '0xE84/0xE85 must be removed from FREE_POOL'

sp_subs = subs(by[0x01000E84][1])
sp_map = dict(sp_subs)
assert sp_map['EDID'] == b'HW_Power_BreakDownCamp\0'
assert sp_map['FULL'] == b'Break Down Camp\0'
assert struct.unpack('<I', sp_map['ETYP'])[0] == 0x00025BEE, 'Voice / Power equip slot'
# SPIT: cost=0, flags=0x1, type=3 (Lesser Power), chargeTime=0, castType=1 (Fire and Forget), delivery=0 (Self)
spit = struct.unpack('<IIIfIIffI', sp_map['SPIT'])
assert spit[2] == 3 and spit[4] == 1 and spit[5] == 0, f'unexpected SPIT: {spit}'
assert [struct.unpack('<I', b)[0] for t, b in sp_subs if t == 'EFID'] == [0x01000E85]

# MGEF matches Set up Camp effect structure (0xE61)
mg_bd = dict(subs(by[0x01000E85][1]))
mg_su = dict(subs(by[0x01000E61][1]))
assert mg_bd['EDID'] == b'HW_BreakDownCampEffect\0'
assert mg_bd['FULL'] == b'Break Down Camp\0'
assert mg_bd['DATA'] == mg_su['DATA'], 'MGEF DATA should match HW_SetUpCampEffect'

# C++ wiring
assert 'kBreakDownCampPower = 0xE84;' in layouts
assert 'kBreakDownCampEffect = 0xE85;' in layouts
assert 'void HandleBreakDownCamp()' in bun
assert 'a_event->magicEffect == f.breakDownEffect->GetFormID()' in bun
assert 'player->AddSpell(f.breakDownPower);' not in bun, '0.55.3: no separate Break Down Camp power is granted'
assert 'player->RemoveSpell(f.breakDownPower);' in bun
assert 'pl->RemoveSpell(f.breakDownPower);' in bun
assert 'g_hunter.learned || stood' in bun
assert '"Break Down Camp (legacy)", kHW, 0xE84, Kind::kSpell' in menu

# 0.53.16: no distance limit
h = bun[bun.index('void HandleBreakDownCamp()', bun.index('OnRemoteBreakChoice(std::uint8_t')):]
h = h[:h.index('// 0.53.0: Skinner')]
assert "too far" not in h.lower() and 'Move closer' not in h, 'no distance limit message'
assert 'RemoteBreakDown(' in bun[bun.index('OnRemoteBreakChoice(std::uint8_t'):bun.index('void HandleBreakDownCamp()', bun.index('OnRemoteBreakChoice(std::uint8_t'))]
assert 'RemoteBreakDown(farKind)' in h
assert b'from any distance' in esp, 'description says any distance'

# 0.55.3: one combined power on 0xE60
su = dict(subs(by[0x01000E60][1]))
assert su['FULL'] == b'Set up / Break Down Camp\0', su['FULL']
assert su['EDID'] == b'HW_Power_SetUpCamp\0'
assert b'breaks it down' in su['DESC']
hs = bun[bun.index('void HandleSetUpCamp()\n'):]
hs = hs[:hs.index('// 0.53.16: Break Down Camp works at any distance')]
assert 'HandleBreakDownCamp();' in hs and 'SetUp(kNeutral);' in hs
assert 'still stands where you left it' not in hs
assert 'QueueMain([] { HandleBreakDownCamp(); });' in bun, 'legacy effect still routes'
print('Break Down Camp lesser power checks passed')

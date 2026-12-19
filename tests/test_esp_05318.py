"""0.53.18: Hunter's Path Predator Vision reward shows in Magic -> Active Effects via display-only ability HW_PredatorVision (0xEB5)
and visible script-archetype MGEF HW_PredatorVision_Show (0xEB4)."""
import struct
from pathlib import Path

R = Path(__file__).resolve().parent.parent
esp = (R / 'esp' / 'Hearthward.esp').read_bytes()
bs = (R / 'esp' / 'build_esp.py').read_text()
bm = (R / 'esp' / 'build_menu_records.py').read_text()
src = (R / 'src' / 'HunterLedger.inl').read_text()

assert b'HW_PredatorVision\0' in esp and b'HW_PredatorVision_Show\0' in esp
assert "record('MGEF', OWN | 0xEB4, [sub('EDID', z('HW_PredatorVision_Show'))" in bs
assert "ability2(0xEB5, 'HW_PredatorVision', 'Predator Vision'," in bs
assert '(0xEB4, 0xEB5)' not in bm, '0xEB4 and 0xEB5 must be out of FREE_POOL'

def walk(b, off, end, out):
    while off + 24 <= end:
        t = b[off:off + 4]
        if t == b'GRUP':
            sz = struct.unpack_from('<I', b, off + 4)[0]
            walk(b, off + 24, off + sz, out); off += sz
        else:
            sz, flags, fid = struct.unpack_from('<III', b, off + 4)
            out.append((t.decode(), fid, b[off + 24:off + 24 + sz])); off += 24 + sz

def subs(d):
    o = 0; out = []
    while o + 6 <= len(d):
        st = d[o:o + 4].decode(); ln = struct.unpack_from('<H', d, o + 4)[0]
        out.append((st, d[o + 6:o + 6 + ln])); o += 6 + ln
    return out

recs = []; walk(esp, 24 + struct.unpack_from('<I', esp, 4)[0], len(esp), recs)
ids = [fid for _, fid, _ in recs]
assert len(ids) == len(set(ids)), 'no FormID written twice'
by = {fid: (t, d) for t, fid, d in recs}

assert by[0x01000EB4][0] == 'MGEF' and by[0x01000EB5][0] == 'SPEL'
assert struct.unpack_from('<I', esp, 8)[0] & 0x200, 'Hearthward.esp must stay ESL-flagged'

m = dict(subs(by[0x01000EB4][1]))
assert m['EDID'] == b'HW_PredatorVision_Show\x00'
assert m['FULL'] == b'Predator Vision\x00'
assert b"Hunter's Path" in m['DNAM'] and b'Predator Vision' in m['DNAM']
flags = struct.unpack_from('<I', m['DATA'], 0)[0]
arch, av = struct.unpack_from('<Ii', m['DATA'], 64)
assert not (flags & 0x4), 'Hide in UI must be off'
assert arch == 1 and av == -1, 'script archetype, no actor value'
assert m == dict(subs(by[0x01000F84][1])) | {'EDID': m['EDID'], 'FULL': m['FULL'], 'DNAM': m['DNAM']}, 'same MGEF flags as HW_SabresBite_Show'

sp = subs(by[0x01000EB5][1])
spd = dict(sp)
assert spd['EDID'] == b'HW_PredatorVision\x00'
assert spd['FULL'] == b'Predator Vision\x00'
assert struct.unpack_from('<I', spd['SPIT'], 4)[0] == 0x1, 'must be a constant Ability'
assert [struct.unpack('<I', b)[0] for t, b in sp if t == 'EFID'] == [0x01000EB4]

# C++ wiring: constant, ApplyRewards, and SyncCatsEyePower (covers unlock, save load, and uninstall/revocation)
assert 'kPredatorVisionSpell = 0xEB5' in src
ar = src[src.index('void ApplyRewards(RE::PlayerCharacter* a_player)'):]
ar = ar[:ar.index('\n        }\n')]
assert 'spell(kPredatorVisionSpell, !un && CatsEyeOn());' in ar

sc = src[src.index('void SyncCatsEyePower(RE::PlayerCharacter* a_player)'):]
sc = sc[:sc.index('\n        }\n        // the totem was taken down')]
assert 'Own<RE::SpellItem>(kPredatorVisionSpell)' in sc
assert 'if (want && !a_player->HasSpell(pvBuff))' in sc
assert 'else if (!want && a_player->HasSpell(pvBuff))' in sc

print('0.53.18 Predator Vision Active Effects buff checks passed')

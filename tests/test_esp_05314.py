# Hearthward 0.53.14 checks (host only): the Hunter's Path totem gate (5 animals hunted) and its once-per-save popup; the foundation embed fix.
# SPDX-License-Identifier: GPL-3.0-or-later
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src = (R / 'src' / 'HunterLedger.inl').read_text()
bun = (R / 'src' / 'Bundles.cpp').read_text()
assert 'VERSION 0.53.14' in (R / 'CMakeLists.txt').read_text()
for p in ('Hearthward.esp', 'Hearthward - Quests.esp'):
    b = (R / 'esp' / p).read_bytes()
    assert b[:4] == b'TES4' and int.from_bytes(b[8:12], 'little') & 0x200, p + ' ESL flag'
assert 'constexpr std::int32_t kTotemHunts = 5;' in src
# a new camp gets the totem only once it is unlocked
w = bun[bun.index('bool Wanted(std::int32_t a_kind, const Piece& a_p)'):]
w = w[:w.index('\n        }\n')]
assert 'return Settings::Get().hunterQuests && TotemUnlocked();' in w
# a standing camp gets it the next time you are there
e = src[src.index('void EnsureRack(RE::PlayerCharacter* a_player)'):]
assert '!TotemUnlocked()' in e[:e.index('g_q.rackEnsured = true;')]
# the count: your (or a follower's) animal kills, in LedgerOnDeath after the by-player check
d = src[src.index('void LedgerOnDeath(RE::TESObjectREFR* a_dead, bool a_byPlayer)'):]
d = d[:d.index('\n        }\n        // A hide arrived')]
assert d.index('if (!a_byPlayer') < d.index('++g_q.totemHunts;') and 'IsAnimal(a)' in d and 'TotemUnlock("5 animals hunted");' in d
# older saves keep a totem they have (any Ledger progress, or one standing at the camp with no HWK4 record)
p = src[src.index('bool TotemProgress()'):src.index('bool TotemUnlocked()')]
for k in ('g_q.mounted != 0', 'g_q.packBond', 'g_q.stage[q] != 0'):
    assert k in p, k
t = src[src.index('void TotemDecide()\n'):]
t = t[:t.index('\n        }\n')]
assert '!g_q.totemLoaded' in t and '!RackRefs().empty()' in t
# saved in its own co-save record, read back
assert "OpenRecord('HWK4', 1)" in src and "a_type == 'HWK4'" in bun and 'SaveTotemPath(a_intfc);' in bun
# the popup: once per save, only with the totem standing and loaded at camp, never over a menu or in combat
i = src[src.index('void TotemIntroTick(RE::PlayerCharacter* a_player)\n'):]
i = i[:i.index('\n        // 0.53.0: the totem stands') if '\n        // 0.53.0: the totem stands' in i else i.index('const char* RankTitle')]
for k in ('g_q.totemIntro ||', 'PlayerAtCamp(a_player, 1500.0f)', 'Is3DLoaded()', 'IsInCombat()', '"MessageBoxMenu"', 'g_q.totemIntro = 1;', 'kTotemIntroText'):
    assert k in i, k
assert 'ui->GameIsPaused()' not in i
# RackTick runs it; the 0.53.13 stepper is untouched
r = src[src.index('void RackTick(RE::PlayerCharacter* a_player)'):]
r = r[:r.index('\n        }\n        // 0.53.12')]
assert 'TotemDecide();' in r and 'TotemIntroTick(a_player);' in r
assert src.count('std::string DebugStageStep(') == 1
# the foundation embed fix (0.53.14) is in
assert 'FoundFreeEmbedded' in (R / 'src' / 'Foundation.inl').read_text() or 'FoundFreeEmbedded' in ''.join(f.read_text() for f in (R / 'src').glob('*.inl'))

# Sabre's Bite shows in Active Effects: a display-only ability HW_SabresBite (0xF85) on its own visible script-archetype effect
# (0xF84, no actor value, Hide in UI off), added and removed under the same condition as the perk HW_Perk_SabresBite (0xF09)
import struct
esp = (R / 'esp' / 'Hearthward.esp').read_bytes()
assert b'HW_SabresBite\0' in esp and b'HW_SabresBite_Show\0' in esp and b'HW_Perk_SabresBite\0' in esp
bs = (R / 'esp' / 'build_esp.py').read_text()
assert "ability2(0xF85, 'HW_SabresBite', \"Sabre's Bite\", 'Critical hits do 15% more damage.', [(0xF84, 0, 0, [])])" in bs
assert "record('MGEF', OWN | 0xF84, [sub('EDID', z('HW_SabresBite_Show'))" in bs
assert "perk_mult_crit(0xF09, 'HW_Perk_SabresBite'" in bs, 'the perk that multiplies critical damage stays'
assert '(0xF84, 0xF85)' not in (R / 'esp' / 'build_menu_records.py').read_text(), 'the new ids are out of the allocation pool'
def walk(b, off, end, out):
    while off + 24 <= end:
        t = b[off:off + 4]
        if t == b'GRUP':
            sz = struct.unpack_from('<I', b, off + 4)[0]
            walk(b, off + 24, off + sz, out); off += sz
        else:
            sz, flags, fid = struct.unpack_from('<III', b, off + 4)
            out.append((t.decode(), fid, b[off + 24:off + 24 + sz])); off += 24 + sz
recs = []; walk(esp, 24 + struct.unpack_from('<I', esp, 4)[0], len(esp), recs)
ids = [fid for _, fid, _ in recs]
assert len(ids) == len(set(ids)), 'no FormID written twice'
by = {fid: (t, d) for t, fid, d in recs}
assert by[0x01000F84][0] == 'MGEF' and by[0x01000F85][0] == 'SPEL' and by[0x01000F09][0] == 'PERK'
def subs(d):
    o = 0; out = []
    while o + 6 <= len(d):
        st = d[o:o + 4].decode(); ln = struct.unpack_from('<H', d, o + 4)[0]; out.append((st, d[o + 6:o + 6 + ln])); o += 6 + ln
    return out
m = dict(subs(by[0x01000F84][1]))
flags = struct.unpack_from('<I', m['DATA'], 0)[0]; arch, av = struct.unpack_from('<Ii', m['DATA'], 64)
assert not flags & 0x4, 'Hide in UI off'
assert arch == 1 and av == -1, 'script archetype, no actor value'
assert m == dict(subs(by[0x010009F8][1])) | {'EDID': m['EDID'], 'FULL': m['FULL'], 'DNAM': m['DNAM']}, 'same flags as Friend of the Wild'
sp = subs(by[0x01000F85][1])
assert struct.unpack_from('<I', dict(sp)['SPIT'], 4)[0] == 0x1, 'a constant ability'
assert [struct.unpack('<I', b)[0] for t, b in sp if t == 'EFID'] == [0x01000F84]
assert struct.unpack_from('<I', esp, 8)[0] & 0x200, 'ESL flag'
assert 'kSabresBiteSpell = 0xF85' in src and 'kSabresBitePerk = 0xF09' in src
ar = src[src.index('void ApplyRewards(RE::PlayerCharacter* a_player)'):]
ar = ar[:ar.index('\n        }\n')]
assert 'const bool on = !un && g_q.catsEye && Mounted(kSlotSabreCat);' in ar
assert 'a_player->AddPerk(perk);' in ar and 'spell(kSabresBiteSpell, on);' in ar
print('0.53.14 Hunter\'s Path totem gate and Sabre\'s Bite display checks passed')

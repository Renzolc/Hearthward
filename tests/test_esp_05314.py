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
print('0.53.14 Hunter\'s Path totem gate checks passed')

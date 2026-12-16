# Hearthward 0.53.8 checks (host only): the camp wolf stays near the camp; Friend of the Wild ability; calm wildlife by package.
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
R = Path(__file__).resolve().parent.parent
hl = (R / 'src' / 'HunterLedger.inl').read_text()
assert 'kConfidence, 4.0f' in hl and 'kConfidence, 0.0f' not in hl  # 0.53.11: Foolhardy
assert 'void KeepWolfNearCamp(RE::Actor* a_wolf)' in hl and 'kWolfLeash = 900.0f' in hl and 'KeepWolfNearCamp(a_pup);' in hl
assert 'a_this->GetFormID() == g_campWolfId && !g_hunter.wolfFollow' in hl
assert 'kFriendOfWildSpell = 0x9F9' in hl and 'spell(kFriendOfWildSpell, !un && g_q.packBond && Mounted(kSlotOrphans));' in hl
assert 'void CalmPass()' in hl and 'PreyCalm::CalmPass();' in hl and 'PreyName(' in hl
assert b'HW_FriendOfTheWild' in (R / 'esp' / 'Hearthward.esp').read_bytes()
assert 'VERSION 0.53.1' in (R / 'CMakeLists.txt').read_text()
print('test_esp_0538: all passed')

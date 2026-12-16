# Hearthward 0.53.7 checks (host only): the new Orphans of the Pack reward (calm wildlife, wolf companion), the retired wolf truce,
# the White Stag quest marker. SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src = lambda n: (R / 'src' / n).read_text()
hl = src('HunterLedger.inl')
assert 'FleeHook' in hl and 'write_vfunc(0xDD, FleeHook::Thunk)' in hl and 'PreyCalm::g_on = !un && g_q.packBond && Mounted(kSlotOrphans);' in hl
assert 'kScareFor = 60s' in hl and 'kScareNear = 3000.0f' in hl and 'AddEventSink<RE::TESHitEvent>(&g_hitSink)' in hl
assert 'SetWolfTruce(false);\n                g_q.orphansSet = 0;' in hl
assert 'const bool truce = !un && g_q.packBond' not in hl and 'QuestWolvesHostile(a_player);' not in hl
assert 'void SetWolfFollow(bool a_follow)' in hl and 'QuestStage(1) < 100' in src('Bundles.cpp')
assert 'void StagMarkerSync()' in hl and 'StagMarkerSync();  // 0.53.7' in hl
assert "(10, 'Find the white stag near camp at dawn (5-8 am, clear weather)', 0)" in (R / 'esp' / 'build_esp.py').read_text()
assert 'gentle animals' in hl and 'leave you be' not in hl
assert 'VERSION 0.53.10' in (R / 'CMakeLists.txt').read_text()
print('test_esp_0537: all passed')

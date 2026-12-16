# Hearthward 0.53.13 checks (host only): the debug quest stage stepper (Hearthward page > Advanced and Debug).
# SPDX-License-Identifier: GPL-3.0-or-later
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src = (R / 'src' / 'HunterLedger.inl').read_text()
menu = (R / 'src' / 'Menu.cpp').read_text()
sites = (R / 'src' / 'Sites.cpp').read_text()
assert 'VERSION 0.53.13' in (R / 'CMakeLists.txt').read_text()
# both plugins stay ESL-flagged light plugins
for p in ('Hearthward.esp', 'Hearthward - Quests.esp'):
    b = (R / 'esp' / p).read_bytes()
    assert b[:4] == b'TES4' and int.from_bytes(b[8:12], 'little') & 0x200, p + ' ESL flag'
# the stepper's section is drawn only behind "Enable debug tools" (after its early return), on the SKSE Menu Framework page
dbg = menu.index('void __stdcall RenderDebug()')
gate = menu.index('if (!Dbg::g_enabled) {', dbg)
sec = menu.index('ImGui::SeparatorText("Quest stages (step by step)");')
assert dbg < gate < sec < menu.index('void __stdcall RenderAdvanced()'), 'stepper inside RenderDebug, after the debug gate'
assert 'MCM' not in menu[sec:sec + 4000]
# every stage completion is one named function, run by play (the event handler) and by the stepper alike
uses = {
    'PupTrustWon': 'void FeedWolf()', 'WolfGrown': 'void FeedWolf()', 'PupNightDone': 'void LedgerOnSleep(',
    'BeastSlain': 'void LedgerOnDeath(', 'StagSlain': 'void LedgerOnDeath(', 'WolvesHunted': 'void LedgerOnDeath(',
    'SabrePairDone': 'void LedgerOnDeath(', 'SkinLessonDone': 'void LedgerOnSkinned(', 'RangeLessonDone': 'void LedgerOnRangeHit()',
    'StagStalked': 'void StagUpkeep(', 'StagSpared': 'void OnStagChoice(std::uint8_t a_button)\n', 'StagHuntChosen': 'void OnStagChoice(std::uint8_t a_button)\n',
}
step = src[src.index('std::string DebugStageStep('):src.index('std::vector<::HW::DebugQuestRow> DebugStageRows()')]
for fn, handler in uses.items():
    assert src.count('void %s()' % fn) == 1, fn
    h = src.index(handler)
    body = src[h:src.index('\n        }\n', h)]
    assert fn + '();' in body, (fn, 'not run by ' + handler)
    assert fn + '();' in step, (fn, 'not run by the stepper')
for fn in ('Accept(a_q);', 'Mount(slot);', 'SettleWolf(a_alt == 1);', 'FoundTree(i);', 'StartApprenticeLessons();', 'FinishApprentice();', 'PlaceStagNear(player,'):
    assert fn in step, fn
assert 'PlaceStagNear(a_player, { 150.0f, 120.0f, 100.0f, 80.0f });' in src, 'play still places the stag 80-150 m out'
# one stage per press: the stepper never loops or jumps to the end
assert 'while' not in step and 'Advance(a_q, 100)' not in step
assert 'logger::info("{}", line);' in step and 'DEBUG stage: {}: stage {} -> {}' in step
# the road, home defense and the site ledgers
for k in ('r.key = "road";', 'r.key = "raid";', 'site:{}:{}', 'HRSpawn(h);', 'HRWon(h);', 'NextStep(i, qi);', 'DebugAdvanceRoad();'):
    assert k in sites, k
print('0.53.13 stage stepper checks passed')

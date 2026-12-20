# Hearthward 0.53.6 checks (host only): the totem group flush inside the foundation, the camp pup essential and unhunted.
# SPDX-License-Identifier: GPL-3.0-or-later
import math
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src = lambda n: (R / 'src' / n).read_text()
tm, fo, hl = src('TotemSlotMath.h'), src('Foundation.inl'), src('HunterLedger.inl')
# the placement rule, mirrored: the plinth's far corner and the board's far end stay kEdgeMargin inside the floor
HX, HY, M, BH, BB = 142 * 0.62, 97 * 0.62, 36.0, 100.0, 10.0
def inward(fr, half, reach):
    rr = fr - M
    return math.sqrt(max(rr * rr - half * half, 0)) - reach
for R_, want_t, want_b in ((435, 304, 351), (696, 570, 618), (1044, 920, 969)):
    fr = R_ - 24
    t, b = inward(fr, HX, HY), inward(fr, BH, BB)
    assert abs(t - want_t) < 1.5 and abs(b - want_b) < 1.5, (R_, t, b)
    assert math.hypot(HX, t + HY) <= fr - M + 0.01 and math.hypot(BH, b + BB) <= fr - M + 0.01
assert 'inline float InwardD(' in tm and 'kPlinthHalfX = 142.0f * 0.62f' in tm and 'kEdgeMargin = 36.0f' in tm
assert 'InwardD(a_floorR, kPlinthHalfX, kPlinthHalfY)' in tm and 'InwardD(a_floorR, kBoardHalfLen, kBoardBack, kBoardEdgeMargin)' in tm
# the heights (0.53.6's plinth constants retired in 0.53.10 with the RuinsAltar plinth; tests/test_esp_05310.py checks the dais)
assert 'a_at.z = floor + TotemSlot::DaisTopZ();' in fo and 'BottomOffset(a_r)' not in fo[fo.index('bool TotemTarget('):fo.index('bool TotemSettleOne(')]
assert 'g_totemSettled.find(a_id); st != g_totemSettled.end() && std::hypot' not in fo
assert 'kLedge - 2.1f * 0.85f, 90.0f' in fo and 'kLedge - 2.1f, 200.0f' in fo
assert 'g_rayIgnore' in src('Arrange.cpp') and 'std::abs(r->GetScale() - d.scale) > 0.001f' in fo
# the pup
bc = src('Bundles.cpp')
assert 'void GuardPup(RE::Actor* a_pup, bool a_scan)' in hl and 'BOOL_FLAGS::kEssential, RE::Actor::BOOL_FLAGS::kProtected' in hl
assert 'GuardPup(w, false);' in hl and 'GuardPup(RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef), true)' in hl and 'GuardPup(wolf, false);' in bc
assert 'ActorValue::kConfidence, 4.0f' in hl and 'ActorValue::kAggression, 0.0f' in hl and '"RemoveFromFaction", fa' in hl and 'for (const auto id : { kWolfFaction, kPredatorFaction, kBanditFaction, kCreatureFaction, kSprigganPredatorFaction })' in hl
for f in ('kPredatorFaction = 0x02E893', 'kBanditFaction = 0x01BCC0', 'kWolfFaction', 'kPlayerFaction'):
    assert f in hl
assert 'currentCombatTarget == self' in hl and 'a->StopCombat()' in hl
assert 'set(RE::Actor::BOOL_FLAGS::kEssential' in hl and 'encWolf->actorData' not in hl  # the shared base record is not touched
# the Missive Board (0.53.6): fills to the maximum, hold from the camp, takes over waiting jobs, retries when empty, no mod add-on named
mc = src('Missives.cpp')
assert 'pct(g_rng) >= s.missiveChance' not in mc and 'HoldOfLocation(pl->GetCurrentLocation())' in mc
assert 'ForceRefIntoAlias(b->boardAlias, a_board)' in mc and 'AddRefToBoard(a_board, note)' in mc and 'g_tried' in mc and 'std::chrono::seconds(5)' in mc
assert 'Addons' not in mc and 'Addons' not in src('Missives.h') and 'Missives 2026' not in mc
assert 'int   missiveMax{ 4 }' in src('Settings.h')
print('test_esp_0536: all passed')

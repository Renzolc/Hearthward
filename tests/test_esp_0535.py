# Hearthward 0.53.5 checks (host only): the totem quests' journal fix, the totem's north-edge plinth, the Missive Board on the west edge,
# the remote break-down. SPDX-License-Identifier: GPL-3.0-or-later
import re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
src = lambda n: (R / 'src' / n).read_text()
hl = src('HunterLedger.inl')
# the journal: no objective state written natively any more; the Papyrus calls run in order, each after the last returned
assert 'SetObjectiveNative' not in hl and 'ShowObjectivesNative' not in hl
assert 'class QuestStepDone' in hl and 'bool InJournal(' in hl and 'void JournalShow(' in hl and 'void WhenRunning(' in hl
assert 'GetPlayerRuntimeData().objectives' in hl
assert '"SetObjectiveDisplayed", [a_q, s]' in hl and 'static_cast<std::int32_t>(s), true, true)' in hl  # forced
assert 'NativeThen(q, "SetActive"' in hl and 'NativeThen(q, "SetCurrentStageID", objectives' in hl
assert 'JournalShow(i, "load repair")' in hl and 'JournalShow(a_q, "advance")' in hl
# the totem on the north edge, the board on the west edge, facing the centre (stairs at 180)
tm = src('TotemSlotMath.h')
assert 'inline Pick EdgeTotem(' in tm and 'inline Pick EdgeBoard(' in tm and 'a_stairDeg + 180.0f' in tm and '+ 270.0f' in tm
fo = src('Foundation.inl')
dress = re.findall(r'\{ (0x[0-9A-F]{6}|kDaisDisc), (-?[\d.]+)f, (-?[\d.]+)f, ([^,]+), (-?[\d.]+)f, ([^,]+), "([^"]+)" \}', fo)
assert len(dress) == 8, dress  # 0.53.10: three dais discs (RuinsPuzzlePillarBase) instead of the RuinsAltar plinth
ids = {int(d[0], 16) if d[0].startswith('0x') else 0x017179 for d in dress}
assert ids == {0x017179, 0x073CC2, 0x073CD8, 0x0C842B, 0x0C841C, 0x05C677}, ids  # Skyrim.esm only (no new Hearthward forms)
assert 'LookupForm(dh, d.id, "Skyrim.esm"sv)' in fo and 's.dress.push_back' in fo and 'a_s.dress.clear()' in fo
assert 'kFoundVersion = 5' in src('Arrange.h') and 'if (a_version >= 5)' in fo
assert 'std::string_view(a_g.name) == "missive board"' in fo and 'EdgePush(' in src('Slots.inl') and 'EnsureCampBoard(owner)' in fo
assert '0.53.10: the totem\'s dais stands on the ground just north of the wall again' in fo  # 0.53.10: the ring makes room for it again
# the remote break-down
bc, bh, mn = src('Bundles.cpp'), src('Bundles.h'), src('Menu.cpp')
assert 'void RemoteBreakDown(std::int32_t a_kind)' in bc and 'PackUp(a_kind);  // the same break-down as by hand' in bc
assert "OpenRecord('HWU5', 1)" in bc and "a_type == 'HWU5'" in bc and 'g_doomed.clear();  // 0.53.5' in bc
assert 'std::vector<PitchedCamp> PitchedCamps();' in bh
assert '"Break down camp (remote)"' in mn and '"Yes, break it down"' in mn and 'Bundles::RemoteBreakDown(kind)' in mn
assert 'OwnedRefs(std::uint32_t a_owner)' in src('Arrange.cpp') and 'OwnerGoneUnloaded' in src('Arrange.cpp')
print('test_esp_0535: all passed')

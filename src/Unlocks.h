// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
// Hearthward's own files are also available under the MIT license (LICENSE-MIT).

#pragma once

// 0.4.0: how the lair powers are earned (docs/plans/power-unlocks.md).
//   Sanctuary of Mara's Mercy   The Book of Love (T02) finished
//   Bastion of Stone            Alteration Ritual Spell (MGRitual05) finished
//   Dwemer Field Station        Lost to the Ages (Dawnguard DLC1LD) finished, any ending
//   Daedric Pocket Lair         Spell Tome: Daedric Pocket Lair (rare necromancer drop; court wizards and
//                               Phinis Gestor stock it once your Conjuration is 50)
// Quests are read at run time (no masters). Unearned powers are taken back once per save.
namespace HW::Unlocks
{
    constexpr std::uint32_t kRecord = 'HWU1';

    bool Install();                       // kDataLoaded, after Lair::Install
    void OnGameReady(bool a_newGame);      // kPostLoadGame / kNewGame
    void Tick();                           // main thread, every frame (throttled inside)
    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();
    void KeepCurrentPowers();  // 0.7.2 debug menu: powers given there are not taken back by the once-per-save relock (main thread)
}

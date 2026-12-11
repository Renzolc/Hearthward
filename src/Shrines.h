// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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


#pragma once
#include <cstdint>
#include <string>

// 0.50.0 Wintersun support, built into Hearthward (Renzo: "upon praying to a shine unlocks it for crafting at camp, also unlock a prayer mat
// for wintersun that boosts favor gain when praying on it by 10x"; "no this is built into hearthward"). Wintersun is found at run time
// (Integrations::Mod::kWintersun); nothing of it is a master and none of its files is changed.
//  * Unlocks: praying at a deity's shrine (activating any of that deity's shrine activators, or Wintersun's worship-request effect landing
//    on you) unlocks that deity's camp shrine at the Builder Workbench (Shrines). Kept per deity in the co-save ('HWW1'). The first
//    unlock, or the first prayer, unlocks the prayer mat.
//  * The prayer mat: Wintersun's prayer seats you in its own prayer-mat furniture (WSN_PrayerMat) and its sit effect calls
//    TrackerQuest.Pray(), whose favor is multiplied by WSN_Misc_Global_MeditateMult (and a shrine prayer adds WSN_FavorBlessing_Global).
//    When you sit down in Wintersun's mat on top of your camp's prayer mat, those two globals are multiplied by fWintersunMatFavorMult
//    (default 10) for that prayer and put back a few seconds after you stand up. Everything else (diminishing returns, conviction, the
//    favored race, the favor cap) stays Wintersun's own. A save made mid-prayer is put right on load (the originals are in the co-save).
namespace HW::Shrines
{
    constexpr std::uint32_t kRecord = 'HWW1';
    constexpr std::uint32_t kVersion = 1;

    void Install();                 // kDataLoaded: the event sinks
    void OnGameReady();             // after a load / new game: a boost left in the save is undone
    void Tick();                    // main thread, every ~2 s: the boost's delayed restore
    bool Active();                  // Wintersun installed and its Mod Support switch on
    bool ShrineUnlocked(std::size_t a_deity);  // Layouts::kDeities index
    bool MatUnlocked();
    bool ShrinesOn();               // Active() and bWintersunCampShrines
    bool MatOn();                   // Active() and bWintersunPrayerMat
    std::size_t UnlockedCount();
    bool  Boosting();
    float BoostMult();
    std::int32_t DeityOfBase(RE::FormID a_base);  // the kDeities index of a shrine activator base, or -1
    // a camp shrine piece's look: its kDeities scale, its origin's height above the ground and whether it stands on the pedestal
    bool ShrineGeom(RE::TESForm* a_base, float& a_scale, float& a_z, bool& a_pedestal);
    std::string Status();           // the Mod Support page's Wintersun lines
    void UnlockAllForDebug();       // the page's debug button (testing)

    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();
}

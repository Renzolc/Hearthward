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

// 0.6.0: a deity's centre shrine is craftable at the lair builder only once the player has received that
// deity's blessing at least once. Wintersun keeps no per-deity record of past blessings (its only one is Mara's
// "last prayed" time), so Hearthward keeps its own: the first time a blessing is seen on the player it is
// flagged for good (co-save 'HWB1'). Each shrine recipe reads a global HW_Blessed_<deity> (0xD00 + deity index).
//   Counts as blessed: an active "Blessing of <deity>" effect (vanilla altars, Wintersun shrines/altars, any mod
//   spell so named); a Wintersun "Follower of <deity>" spell (worship starts with a blessing at their shrine);
//   Wintersun's WSN_Effect_Global_MaraLastPrayed > 0 (Mara).
// bGateShrinesByBlessing=0 in the INI shows every shrine again.
namespace HW::Blessings
{
    constexpr std::uint32_t kRecord = 'HWB1';
    constexpr RE::FormID    kGlobBase = 0xD00;

    void Install();                        // kDataLoaded
    void OnGameReady();                    // kPostLoadGame / kNewGame: read the save, publish the globals
    void Tick();                           // main thread, throttled inside (every 2 s)
    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();
    bool Blessed(std::size_t a_deity);
}

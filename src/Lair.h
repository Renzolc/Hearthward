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

namespace HW::Lair
{
    bool Install();          // kDataLoaded: forms, event sinks, per-frame hook
    void OnGameReady(bool a_newGame);  // kPostLoadGame / kNewGame: test powers, unlocks, retire the M0 power, clean up old test domes
    void InstallSerialization();

    std::string_view StandingLair();  // id of the standing lair ("Restoration", ...), empty when none
    RE::SpellItem*   PowerFor(std::string_view a_lairId, std::string* a_name = nullptr);

    // 0.7.0 (camp bundles): where the standing lair is, and taking back its blessing when a camp buff replaces it.
    bool StandingCenter(RE::NiPoint3& a_center, RE::FormID& a_worldspace, float& a_radius);
    void ClearSleepBuff();
}

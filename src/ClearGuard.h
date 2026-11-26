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
// 0.6.0: the hard rule - a lair never disables, hides or moves a ref it placed itself.
// Pure (no game types) so tests/test_clear_guard.cpp can check it on the host.
#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <vector>

namespace ClearGuard
{
    using Id = std::uint32_t;

    // Run-time refs (FF index) are placed during play: a lair's own pieces always are; the clearing never touches them.
    constexpr bool IsRuntime(Id a_id) { return (a_id >> 24) == 0xFF; }

    constexpr bool IsOwned(Id a_id, const std::unordered_set<Id>& a_owned) { return IsRuntime(a_id) || a_owned.contains(a_id); }

    // Removes every owned/run-time id from a cleared list; returns what it removed (to re-enable and report).
    inline std::vector<Id> StripOwned(std::vector<Id>& a_cleared, const std::unordered_set<Id>& a_owned)
    {
        std::vector<Id> bad;
        std::erase_if(a_cleared, [&](Id a_id) {
            if (IsOwned(a_id, a_owned)) {
                bad.push_back(a_id);
                return true;
            }
            return false;
        });
        return bad;
    }

    inline std::size_t CountOwned(const std::vector<Id>& a_cleared, const std::unordered_set<Id>& a_owned)
    {
        return static_cast<std::size_t>(std::ranges::count_if(a_cleared, [&](Id a_id) { return IsOwned(a_id, a_owned); }));
    }

    // The filter ClearObjects applies to each candidate: false for anything the lair owns.
    constexpr bool MayClear(Id a_id, const std::unordered_set<Id>* a_owned) { return !IsRuntime(a_id) && !(a_owned && a_owned->contains(a_id)); }
}

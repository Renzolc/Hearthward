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
// 0.21.0 permanent bases: what a standing host (a lair or a camp) hands over when its site is founded as a base.
// The refs stay where they are (containers keep their things); the host forgets them and the base owns them.
#pragma once
#include <cstdint>
#include <vector>

namespace HW
{
    struct DetachedHost
    {
        std::vector<RE::FormID> objects;  // placed refs (no dome, no Lair Storage, no bundle kit)
        std::vector<RE::FormID> flora;    // world refs the host disabled (re-enabled when the base is abandoned)
        RE::FormID              worldspace{ 0 };
        RE::NiPoint3            center{};
        float                   heading{ 0.0f };
        float                   zOrigin{ 0.0f };
        float                   radius{ 0.0f };  // levelled/cleared footprint
        std::uint64_t           stroke{ 0 };     // the host's terrain edit (restored when the base is abandoned)
    };
}

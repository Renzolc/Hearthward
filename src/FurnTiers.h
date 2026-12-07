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

#pragma once
// 0.37.2 furniture tiers (Rough / Common / Fine / Noble): the plain-data side, free of CommonLib so tests/test_furntiers.cpp can check it.
// The tier of each piece is in esp/guide_data.py (TIERS); the Guide book is written from the same table. Every id is a Skyrim.esm form
// read from the master (FURN records with the vanilla sleep markers).
#include <array>
#include <cstdint>

namespace FurnTiers
{
    // a bed's base form -> tier (0 Rough, 1 Common, 2 Fine, 3 Noble)
    struct Bed
    {
        std::uint32_t base;
        int           tier;
    };
    inline constexpr std::array<Bed, 4> kBeds{ {
        { 0x036ED3, 0 },  // Bedroll01
        { 0x030091, 1 },  // CommonBed01
        { 0x021377, 2 },  // UpperBedSingle01
        { 0x06B36B, 3 },  // NobleBedSingle01
    } };
    constexpr int BedTier(std::uint32_t a_base)
    {
        for (const auto& b : kBeds) {
            if (b.base == a_base) {
                return b.tier;
            }
        }
        return -1;
    }

    // what sleeping in a bed of this tier does after a sleep long enough to count
    struct Rest
    {
        bool  any;      // false: no bonus (Rough)
        bool  well;     // Well Rested (Skyrim.esm SPEL 0x0FB984) instead of Rested (0x0FB981)
        float hours;    // game hours it lasts (a new sleep refreshes it)
        bool  restore;  // Noble: health, magicka and stamina come back full on waking
    };
    inline constexpr std::uint32_t kRested = 0x0FB981, kWellRested = 0x0FB984;
    constexpr Rest RestFor(int a_tier)
    {
        switch (a_tier) {
        case 1:
            return { true, false, 8.0f, false };
        case 2:
            return { true, true, 8.0f, false };
        case 3:
            return { true, true, 12.0f, true };
        default:
            return { false, false, 0.0f, false };
        }
    }

    // the Noble gate: the player owns a house when the pack holds one of these keys (Skyrim.esm KEYM, read from the master)
    inline constexpr std::array<std::uint32_t, 5> kHouseKeys{ {
        0x093B08,  // WhiterunBreezehomeKey
        0x0A7B37,  // SolitudeHouseKey
        0x0A7B36,  // RiftenHoneysideKey
        0x094391,  // MarkarthVlindrelHallKey
        0x021679,  // MS11HjerimKey (Windhelm)
    } };
}

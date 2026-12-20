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
#include <array>
#include <string_view>
#include <cstdint>

// 0.28.0 camp-to-base, milestone 2: the piece catalog (docs/plans/camp-to-base.md section 1). Each piece is a vanilla
// Skyrim.esm form built at a bench from materials (never gold) once its category's camp rank is reached; a built
// piece waits in the stash until it is placed. The table itself is generated (tools/catalog_gen.py).
namespace HW::Arrange::Catalog
{
    constexpr const char* kPlugin = "Skyrim.esm";
    // 0.32.2: a piece id with kHW is a Hearthward.esp form (the builder workbench, the trophy board)
    constexpr std::uint32_t kHW = 0x80000000u;
    // 0.50.0: a piece id with kWS is a Wintersun form (a camp shrine's activator), looked up by name at run time: no master. With
    // Wintersun missing (or its integration off, src/Integrations.h) the lookup finds nothing and the piece is not offered.
    constexpr std::uint32_t kWS = 0x40000000u;
    constexpr const char*   kWintersunPlugin = "Wintersun - Faiths of Skyrim.esp";
    // 0.51.0: a piece id with kMS is the Missives board container (Missives.esp 0x0012CB), but its base is the one Missives' own bounty
    // quests name for their board (src/Missives.cpp BoardBase(): the "MissiveBoard" alias's GetIsID), so a board built at camp is one
    // those quests post to. Never a master: with Missives missing (or switched off) nothing resolves and the piece is not offered.
    constexpr std::uint32_t kMS = 0x20000000u;
    constexpr const char*   kMissivesPlugin = "Missives.esp";
    // 0.55.6: a piece id with kCOS is a Cloaks of Skyrim form (CraftingCloaksWheel 0x017854 in Cloaks - No Imperial.esp or Cloaks.esp).
    // Never a master: with Cloaks of Skyrim missing (or switched off) nothing resolves and the piece is not offered.
    constexpr std::uint32_t kCOS = 0x10000000u;
    constexpr const char*   kCloaksPlugin = "Cloaks - No Imperial.esp";
    constexpr const char*   PluginOf(std::uint32_t a_id) { return (a_id & kHW) ? "Hearthward.esp" : (a_id & kWS) ? kWintersunPlugin : (a_id & kMS) ? kMissivesPlugin : (a_id & kCOS) ? kCloaksPlugin : kPlugin; }
    constexpr std::uint32_t LocalOf(std::uint32_t a_id) { return a_id & 0x00FFFFFFu; }
    struct Cost
    {
        std::uint32_t id{ 0 };  // Skyrim.esm local id of the material
        std::uint8_t  n{ 0 };
    };
    struct Extra  // 0.29.0: a light (LIGH) or flame (MSTT) placed with the piece
    {
        std::uint32_t id{ 0 };
        float         dz{ 0.0f };  // above the top of the piece's bounds
    };
    struct Piece
    {
        std::uint32_t        id{ 0 };  // Skyrim.esm local id of the placed form
        const char*          label{ "" };
        std::uint8_t         cat{ 0 };
        std::array<Cost, 3>  cost{};
        std::array<Extra, 2> extras{};
        std::uint8_t         role{ 0 };  // 0.30.0: kRole* (what it counts as when a base grows)
    };
    // 0.30.0 structure roles
    constexpr std::uint8_t kRoleWall = 1, kRoleGate = 2, kRoleTower = 3, kRoleKeep = 4, kRoleBuilding = 5, kRoleHall = 6, kRoles = 7;
    struct Cat
    {
        const char*  name{ "" };
        std::int32_t rank{ 0 };  // camp rank that unlocks it (0: the camp itself)
    };
#include "CatalogDefs.inl"
#include "CatalogDesc.inl"
}

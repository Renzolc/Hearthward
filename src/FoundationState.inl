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


// 0.37.0 the state of camp foundations, saved layouts and the bench's ward colour (Foundation.inl). Included in
// Arrange.cpp's private namespace before Slots.inl, which uses it.
namespace FM = ::FoundationMath;  // src/FoundationMath.h, included at the top of Arrange.cpp
struct FoundState
{
    std::uint8_t            tier{ 0 };
    bool                    up{ false };
    RE::FormID              ws{ 0 };
    RE::NiPoint3            center{};  // the camp's centre on its ground (Bundles' groundZ)
    float                   heading{ 0.0f };
    std::vector<RE::FormID> parts;
};
std::unordered_map<std::uint32_t, FoundState>                        g_found;   // by owner (the camp)
std::unordered_map<std::uint32_t, float>                             g_foundMigrate;  // 0.37.3: owner -> the old raised platform's height, until the camp is lowered onto its disc
FM::Layout                                                           g_layout;  // remembered spots
std::unordered_map<RE::FormID, std::pair<std::uint16_t, std::uint16_t>> g_slotOf;  // built piece -> (spot group index, spot)
std::int32_t                                                         g_wardColour{ -1 };  // this save's bench choice (-1: the INI's iWardBubbleColour)
std::unordered_map<RE::FormID, std::uint8_t>                         g_foundOf;   // foundation recipe token -> tier
std::unordered_map<RE::FormID, std::uint8_t>                         g_colourOf;  // ward colour token -> colour
RE::FormID                                                           g_takeAllTok{ 0 }, g_takeFoundTok{ 0 };

std::uint32_t CampOwner() { return OwnerId('C', "4"); }
std::int32_t  WardColourNow() { return std::clamp(g_wardColour >= 0 ? g_wardColour : Settings::Get().wardBubbleColour, 0, 7); }

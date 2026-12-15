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
    // 0.43.0 the raised plinth (src/PlinthMath.h)
    bool                    plinth{ false };     // a plinth stands (outdoors); indoors the tiles lie on the floor as before
    bool                    leveled{ false };    // the camp's ground was levelled under it (its plan assumed the levelled shape)
    float                   top{ 0.0f };         // the plinth's dirt top above centre.z
    std::vector<RE::FormID> cleared;             // refs it disabled on its stair sides (enabled again when it goes)
    std::uint64_t           grassStroke{ 0 };    // the SkyBuild grass stroke that mows its stair sides
    std::vector<std::array<float, 3>> grass;     // the mowed discs (world x, y, radius)
    std::vector<RE::FormID> dress;               // 0.53.5 the Hunter's Totem's stone plinth and its dressing (Skyrim.esm statics; co-save HWF1 v5)
};
std::unordered_map<std::uint32_t, FoundState>                        g_found;   // by owner (the camp)
std::vector<RE::FormID>                                              g_foundPending;  // 0.43.0: cleared refs to enable again once their cell is loaded
std::unordered_map<std::uint32_t, float>                             g_foundMigrate;  // 0.37.3: owner -> the old raised platform's height, until the camp is lowered onto its disc
FM::Layout                                                           g_layout;  // remembered spots
std::map<std::uint32_t, float> g_fireTurn;  // 0.48.0: owner -> the moved fire's yaw in the camp frame (radians)
std::map<std::uint32_t, float> g_spitTurn;  // 0.48.0: owner -> the cooking spit's yaw on its fire (radians; 0 = square to the fire)
std::map<std::uint32_t, std::pair<float, float>>                     g_fireAt;  // 0.44.0: owner -> where you moved its fire (camp frame)
std::unordered_map<RE::FormID, std::pair<std::uint16_t, std::uint16_t>> g_slotOf;  // built piece -> (spot group index, spot)
std::int32_t                                                         g_wardColour{ -1 };  // this save's bench choice (-1: the INI's iWardBubbleColour)
std::unordered_map<RE::FormID, std::uint8_t>                         g_foundOf;   // foundation recipe token -> tier
std::unordered_map<RE::FormID, std::uint8_t>                         g_colourOf;  // ward colour token -> colour
RE::FormID                                                           g_takeAllTok{ 0 }, g_takeFoundTok{ 0 };

std::uint32_t CampOwner() { return OwnerId('C', "4"); }
std::int32_t  WardColourNow() { return std::clamp(g_wardColour >= 0 ? g_wardColour : Settings::Get().wardBubbleColour, 0, 7); }

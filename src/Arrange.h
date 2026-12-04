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
#include <cstdint>
#include <functional>
#include <string_view>

// 0.27.0 camp-to-base, milestone 1: arrange mode. Every piece a camp, site or lair places (furniture, crafting
// stations, beds, decor, lights, boards, rugs...) can be picked up and moved, turned, raised or lowered, then set
// down onto the floor or ground under it. The arrangement is saved per spot (co-save record HWA1) and applied again
// whenever the site is rebuilt or pitched elsewhere. Docs: docs/plans/camp-to-base.md.
namespace HW::Arrange
{
    constexpr std::uint32_t kRecord = 'HWA1';
    constexpr std::uint32_t kVersion = 1;

    // An owner is a placing site: OwnerId('C', "4") a Bundles camp kind, ('S', key) a ledger site, ('L', id) a lair,
    // ('B', instance) a permanent base. Pieces of different owners never share an arrangement.
    std::uint32_t OwnerId(char a_kind, std::string_view a_key);

    // What a module offers to arrange: a placed ref and the frame (centre and heading) its layout was placed in.
    using Visit = std::function<void(RE::FormID a_ref, std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading)>;

    void Install();                          // kDataLoaded: the input sink
    void Tick(RE::PlayerCharacter* a_player);  // main thread, every PlayerCharacter::Update
    bool IsArranged(RE::FormID a_ref);         // moved by the player (the snap pass leaves it alone)
    bool Holding();
    std::int32_t ResetWithin(const RE::NiPoint3& a_center, float a_radius);  // put every arranged piece there back; returns how many
    std::int32_t CountWithin(const RE::NiPoint3& a_center, float a_radius);  // arranged pieces there
    std::string  HelpText();

    void Save(SKSE::SerializationInterface* a_intfc);
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    void Revert();
}

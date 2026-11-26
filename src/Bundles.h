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
// 0.7.0 camp bundles: non-magic items crafted at any tanning rack. Drop one to set up its camp in front of
// you; the camp kit (a sack by the entrance) packs it back into the bundle. No barrier, no power.

namespace HW::Bundles
{
    void Install();      // kDataLoaded, after the lairs
    void OnGameReady();  // kPostLoadGame / kNewGame
    void Tick();         // every PlayerCharacter::Update (main thread)

    void Save(SKSE::SerializationInterface* a_intfc);
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    void Revert();

    bool        AnyCampWithin(RE::FormID a_worldspace, const RE::NiPoint3& a_pos, float a_radius);
    void        ClearSleepBuff();  // one Hearthward after-sleep buff at a time: a lair blessing replaces a camp buff
    std::string StatusText();      // main thread
    std::string CachedStatus();    // any thread (the Menu Framework status page); refreshed once a second
}

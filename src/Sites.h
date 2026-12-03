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
// 0.10.0 Site Ledgers: the Hunter's Camp treatment (board, ranks, upgrades, quests, rested buffs, companion) for
// the lairs and the other camps. Data in src/SiteDefs.inl; design in docs/plans/site-ledgers.md.

namespace HW::Sites
{
    void Install();      // kDataLoaded (after Lair/Bundles): event sinks
    void OnGameReady();  // kPostLoadGame / kNewGame
    void Tick();         // every PlayerCharacter::Update (main thread), called by Lair::Tick

    void Save(SKSE::SerializationInterface* a_intfc);
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    void Revert();

    void OnDummyHit();     // War Camp training dummy hit (Bundles)
    void OnCaravanTrip();  // a caravan trip arrived (Bundles)

    std::string StatusText();  // main thread: one line per site

    float SeasonWarmthMul();  // 0.18.1 #5: 1.5 in winter (Seasons on), else 1

    // 0.17.0 #8: the Site Ledgers page of the SKSE menu. A main-thread snapshot, refreshed every second; safe to read
    // from the menu's render thread.
    struct LedgerView
    {
        std::string              title;
        std::string              header;  // rank, points, next rank
        std::string              state;   // comfort, rested or not, standing or packed away
        std::vector<std::string> buffs;   // rested effects active now
        std::vector<std::string> quests;  // name: current step / done / opens at rank
        std::vector<std::string> built;
        std::vector<std::string> next;    // not built yet: name (rank): cost
        std::vector<std::string> extra;   // bounty, cosmetics
    };
    std::vector<LedgerView> CachedLedger();
}

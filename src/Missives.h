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
#include <cstdint>
#include <string>

// 0.51.0 Missives support, built into Hearthward (Renzo: "add missive support for hearthward, with a craftable missive board that picks up
// local missives/bounties based on the hold / have it specifically go for bounties"). Missives (Nexus 17576) is found at run time
// (Integrations::Mod::kMissives); nothing of it is a master and none of its files is changed.
//  * How Missives posts a job: each town board (a container, _M_MissiveBoard) has a trigger box (_M_ActivatorScript) that, when you walk
//    in and the refresh time has passed, starts each quest of that hold's four job lists (_M_ListQuests<Hold><Low|Med|High|VeryHigh>) with
//    the list's chance. Each job quest's "Hold" alias is forced to its hold, its "MissiveBoard" alias is the closest loaded _M_MissiveBoard
//    reference (GetIsID), and its "Missive" alias creates the note inside that board. Taking the note sets stage 20.
//  * The camp Missive Board is a reference of that same board container (the base the bounty quests' MissiveBoard alias names), crafted
//    at the Builder Workbench (Camp basics). Walking up to it (within 6 m) when its refresh time has passed starts some of the hold's FREE
//    bounty jobs (quests named _M_Quest<Hold>Kill... and Track...: bandit, animal, giant, dragon and Forsworn jobs,
//    fugitives, thieves and vampires), so Missives' own quest puts its note into the camp board, exactly as a town board fills. Jobs
//    other mods' boards already show are left alone. If a job's board alias or note ended up elsewhere, the board is forced into the
//    alias and the note is moved into the board (ObjectReference.AddItem, as Missives' own scripts do).
//    0.53.6: a camp board fills to iMissiveBoardMax (4) every time (no per-job chance); when the hold's jobs are all out on a town board
//    and not yet taken, the camp board takes over the ones still waiting (its alias, the note moved in); an empty board is tried again
//    every 30 s you stand at it. The hold is the board's location, else where you stand, else the last hold seen: never the nearest town.
//  * The hold is the camp's: the location the board stands in, walked up to its hold (Whiterun Hold ... Winterhold, Solstheim).
// 0.53.4 for any mod that fills Missive Boards: HW_CampMissiveBoards (FormList, Hearthward.esp 0xE1D, filled at run time) lists the
// camp boards; send "Hearthward_RefreshMissiveBoard" from a camp board (Form.SendModEvent) to have Hearthward refresh it (src/Missives.cpp).
namespace HW::Missives
{
    constexpr std::uint32_t kRecord = 'HWM1';
    constexpr std::uint32_t kVersion = 1;

    void Install();               // kDataLoaded: find Missives' bounty jobs and its board
    bool Active();                // Missives installed, its Mod Support switch on, and its board found
    RE::TESBoundObject* BoardBase();  // the board container the bounty jobs post to (null: none)
    void Tick();                  // main thread, every ~2 s: walk-up refresh, then the posted jobs' check
    std::size_t PostNow();        // the Mod Support page: post at the nearest camp board now (ignores the refresh time)
    std::string Status();         // the Mod Support page's Missives lines
    std::size_t BountyCount();

    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();
}

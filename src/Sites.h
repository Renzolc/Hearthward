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
#include "Arrange.h"
#include "DebugQuests.h"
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

    // 0.19.0 site instances (docs/plans/lair-specialization.md). Types: 0 neutral camp, 1 Hunter, 2 War, 3 Roost,
    // 4 Caravan, 5 Restoration, 6 Alteration, 7 Conjuration, 8 Dwemer (lairs).
    enum class Claim
    {
        kGo,      // set up / raise now (the type's site is ready in the ledger)
        kAsk,     // a choice is on screen: a_resume runs after a pick, a_cancel on Cancel
        kRefuse,  // a_msg says why (no slot, style not unlocked)
    };
    // Main thread, before a camp is set up or a lair raised (its other checks passed).
    Claim ClaimHost(std::int32_t a_type, std::function<void()> a_resume, std::function<void()> a_cancel, std::string& a_msg);
    void  OnHostUp(std::int32_t a_type);

    struct InstanceView
    {
        std::uint32_t id{ 0 };
        std::string   name;
        std::string   kind;   // "Night Roost (camp)", "Bastion of Stone (lair)", ...
        std::string   state;  // standing / packed, founded day, where
        std::string   pet;    // 0.24.0: the chosen pet's name ("" = its own)
        bool          hasPet{ false };
    };
    struct InstancesView
    {
        bool                      on{ false };
        std::string               header;  // Renown, slots used / open, next slot
        std::vector<std::string>  unlocks;
        std::vector<InstanceView> list;
    };
    InstancesView CachedInstances();
    void          Rename(std::uint32_t a_id, std::string a_name);  // any thread (queued)
    void          RenamePet(std::uint32_t a_id, std::string a_name);  // 0.24.0: any thread (queued)

    // 0.24.2 test mode (src/TestMode.cpp, [Test] bAutoTest). Main thread only; nothing here runs unless the harness calls it.
    // A line is PASS, FAIL, WARN (suspicious, not a failure), SKIP (cannot be checked from where the player is) or INFO.
    struct TestLine
    {
        std::string status;
        std::string name;
        std::string detail;
    };
    struct ChainSnap  // The Hearthward Road quest as the save left it (taken at kPostLoadGame, before the first chain tick)
    {
        bool          have{ false };
        bool          enabled{ false };
        std::uint16_t stage{ 0 };
    };
    ChainSnap             TestChainSnapshot();
    std::vector<TestLine> TestChain(const ChainSnap& a_atLoad, bool& a_settled);  // a_settled: the quest has reached the step derived from ownership
    std::vector<TestLine> TestCounts();                                           // sites, ledgers, co-save version, instance consistency
    std::vector<TestLine> TestCustomize(bool a_reapply);                          // choices in range; placed refs match them; optionally rebuild first
    std::vector<TestLine> TestRefs();                                             // orphaned / duplicated refs
    std::vector<TestLine> TestDome();                                             // a standing site's dome (lairs) or camp anchor is there
    // 0.24.3: temporary test sites (bAutoTestSpawnSite). The run never saves.
    void                  TestForceClaims(bool a_on);                                     // let test-spawned sites past the unlock, slot and renown rules
    bool                  TestSiteNear();                                                 // a ledger site stands within reach of the player
    std::vector<TestLine> TestApplyChoices(int a_pass);                                   // 1 or 2: a set of Customize choices on every standing ledger site, then Rebuild
    std::vector<TestLine> TestSpawned();                                                  // the spawned sites are tracked; the neutral camp stands
    std::vector<TestLine> TestDomeNif();                                                  // the standing lair's dome has its NIF attached
    std::string           TestCustomizeDump();                                    // every Customize choice as text: compared across a save and load
    std::vector<TestLine> TestObjectives();  // 0.25.0: no gold anywhere; tier and level gates; kill counting; upgrade and pet objectives (undone after)
    // 0.26.0 (TestBench.inl): rank views for the screenshots, placement, the building bench, the sleep-buff stack (undone by TestBenchRestore)
    std::vector<TestLine>    TestBenchRank(std::int32_t a_rank);
    std::vector<std::string> TestStandingKeys();
    bool                     TestView(const std::string& a_key, std::int32_t a_view);
    std::vector<TestLine>    TestPlacement();
    std::vector<TestLine>    TestBenchFlow();
    void                     TestBenchRestore();
    std::vector<TestLine> TestDedicate();    // 0.25.0: dedicate the spawned neutral camp through its token, no gold

    // 0.21.0 permanent bases: a base's palisade (plus a_extra) covers this point
    bool        BaseWithin(RE::FormID a_worldspace, const RE::NiPoint3& a_pos, float a_extra);
    bool        AddonStandingInBases(RE::FormID a_base);  // 0.33.1: a built add-on piece stands at a founded base
    // 0.26.0 the sleep-buff stack: rested blessings from different sites kept at once ([Bundles] iSleepBuffStack)
    void        CarrySleepBuffs(RE::FormID a_new);  // main thread, before a camp or lair grants a_new: its current blessings join the stack
    bool        SleepStackHolds(RE::FormID a_spell);  // a carried blessing (the camp/lair clear-outs leave it on)
    std::string SleepStackText();                   // the blessings you have now, each with its hours left
    std::string BasesText();  // main thread: one line per base (debug menu)

    // 0.25.0 objectives instead of gold (src/Objectives.inl). Main thread.
    std::int32_t HuntRankCap(std::int32_t a_rank);                                          // the Hunter's Camp rank the tier gates allow (a rank you had is kept)
    std::string  HuntRankNeed(std::int32_t a_rank);                                         // what Hunter's Camp rank a_rank needs ("" if none)
    bool         HuntReq(std::int32_t a_n, std::int32_t a_gold, std::string& a_text, bool a_spend);  // a_n beasts or bow kills (or a_gold with bGoldCosts=1)
    std::int32_t HuntUpSpend(std::int32_t a_rank);                                          // kills a Hunter's Camp upgrade of that rank takes

    void ForEachArrangeable(const Arrange::Visit& a_fn);
    void OpenBuilding(RE::FormID a_bench);
    void OpenLedger();  // 0.47.0 (GGMA-196 #17): the camp ledger (camp styles: unlocks, dedication, what each gives)
    // 0.36.0 camp crafting (docs/plans/camp-crafting.md): the camp or base you stand at, whose layout a crafted piece
    // builds into (main thread). A base first, then your camp.
    struct CraftHome
    {
        RE::FormID    ws{ 0 };
        RE::NiPoint3  center{};
        std::uint32_t owner{ 0 };  // Arrange::OwnerId of the camp or base
        bool          base{ false };
        std::string   name;
    };
    bool CraftHomeAt(const RE::NiPoint3& a_pos, RE::FormID a_ws, CraftHome& a_out);
    void         CampPieceBuilt(std::uint16_t a_piece, const char* a_label);  // 0.37.2: +2 the first time each kind of piece is built at camp
    void         CampSlept(float a_hoursSlept, float a_gameHours);          // +1 for a sleep of 6+ hours at camp, once a game day
    void         CampGateOpened(std::uint16_t a_gate, const char* a_what);  // +5 once per quest gate opened
    std::string  CampPointsLine();
    std::int32_t CampRankNow();  // 0.32.2: the camp rank the building menu uses (the debug override included)
    std::string  RoadNow();           // 0.33.1: the current Hearthward Road step (debug menu)
    std::string  DebugAdvanceRoad();  // 0.33.1: mark the current road step done (this save only)
    std::vector<::HW::DebugQuestRow> DebugQuestRows();                                         // 0.53.13: road, home defense, running site-ledger quests
    std::string                      DebugQuestStep(const std::string& a_key, std::int32_t a_alt);  // 0.53.13: complete that quest's current stage
    std::vector<TestLine> TestCatalog();  // 0.28.0: catalog forms and materials resolve, rank gates in range
    std::vector<TestLine> TestLairHearts();
    std::vector<TestLine> TestSlots();       // 0.36.0: every catalog piece has a spot; a crafted piece builds into it, a variant swaps; the bedroll
    std::vector<TestLine> TestGgma196();     // 0.47.0: the GGMA-196 fixes (foundations, delete keys, camp ledger, warmth, Predator Vision)
    std::vector<TestLine> TestGarden();      // 0.38.0: the Alchemy totem (camp brews worth double) and the garden planters
    std::vector<TestLine> TestPitch();       // 0.42.0: the Set up Camp rules (enemies, interiors)
    std::vector<TestLine> TestWell();        // 0.41.0: the camp well (Tears of Kyne refills waterskins at it)
    std::vector<TestLine> TestAddons();   // 0.33.1: style ranks migrate into camp rank; placed add-on helpers
    std::vector<TestLine> TestMigration();       // 0.29.0: seed the spawned sites' storage, run the camp-to-base migration on them, check nothing was lost
    std::vector<TestLine> TestMigrationAfter();  // 0.29.0: a few seconds later: the hosts are gone, the road switched, ledger and stash kept
    std::string           TestFlatSite(int a_hop);  // 0.31.3: bAutoTestFlatSite: "STATUS|detail" (empty when off; HOP = moved, call again)
    std::vector<TestLine> TestArrangeFlow();     // 0.31.3: build into the stash, place, the arrange keys, set down, cancel, store
    std::vector<TestLine> TestArrangeFinish();
    std::vector<TestLine> TestCampReplace();     // 0.31.6: pack the neutral camp and pitch it again on the spot
    std::vector<TestLine> TestCampPlacement();   // 0.31.5: one of each camp prop, no overlaps, on the ground, G finds them   // 0.31.3: the camp piece held by TestArrangeFlow set down arranged, then reset
    bool                  TestBaseBuildPrep();   // 0.31.2: the camp set up first (true: it was set up now)
    std::vector<TestLine> TestBaseBuild();       // 0.30.0: found the camp as a base, set down hall, tents, walls, gate, towers, keep and style pieces
    std::vector<TestLine> TestBaseBuildAfter();  // 0.30.0: the stages, the road's base steps, the navmesh, style effects, a wall moved
    std::vector<TestLine> TestBaseBuildMoved();  // 0.30.0: the navmesh rebuilt after the move; masks and rank put back
    std::vector<TestLine> TestHomeRaid();        // 0.31.0: attackers matched to you, a raid on the test base, a child that hides and cannot be hurt, the defend quest
    std::vector<TestLine> TestHomeRaidWon();     // 0.31.0: the raid held (rewards, never gold), then lost (wrecked, not destroyed) and repaired
    std::vector<TestLine> TestHomeRaidAfter();   // 0.31.0: the repair stands, a raid left alone takes nothing, the cooldown, the cleanup
}

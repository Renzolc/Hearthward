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
#include <functional>
#include <array>
#include <string>
#include <string_view>
#include <vector>

// 0.27.0 camp-to-base, milestone 1: arrange mode. Every piece a camp, site or lair places (furniture, crafting
// stations, beds, decor, lights, boards, rugs...) can be picked up and moved, turned, raised or lowered, then set
// down onto the floor or ground under it. The arrangement is saved per spot (co-save record HWA1) and applied again
// whenever the site is rebuilt or pitched elsewhere. Docs: docs/plans/camp-to-base.md.
namespace HW::Arrange
{
    constexpr std::uint32_t kRecord = 'HWA1';
    constexpr std::uint32_t kDebugRecord = 'HWD1';  // 0.32.2: the debug menu's camp options, per save
    constexpr std::uint32_t kFoundRecord = 'HWF1';  // 0.37.0: camp foundations, saved layouts, the bench's ward colour
    constexpr std::uint32_t kFoundVersion = 5;  // 0.48.0: the moved fire's turn and the spit's turn on it; 5 (0.53.5): the totem's plinth and dressing
    // (was 3)  // 0.43.0: the plinth (top, levelled, cleared refs, mowed discs); 0.44.0: where you moved each camp's fire
    constexpr std::uint32_t kStorageRecord = 'HWQ1';  // 0.37.3: each site's holding container, an open crafting loan (0.37.4: was 'HWB1', which is the blessings record)
    constexpr std::uint32_t kStorageVersion = 1;
    struct DebugCamp
    {
        bool         freeCost{ false };  // pieces cost nothing
        bool         freeRank{ false };  // every category open, whatever the camp rank
        std::int32_t rank{ -1 };         // camp rank override 0-5 (-1: the real one)
        std::int32_t road{ 0 };          // 0.33.1: Hearthward Road steps forced done (0 = none)
    };
    DebugCamp& Debug();
    constexpr std::uint32_t kVersion = 4;  // 0.28.0 v2: the stash and built pieces; 0.29.0 v3: style pieces (any form) and lights; 0.32.0 v4: leaning spots. v1-v3 load

    // An owner is a placing site: OwnerId('C', "4") a Bundles camp kind, ('S', key) a ledger site, ('L', id) a lair,
    // ('B', instance) a permanent base. Pieces of different owners never share an arrangement.
    std::uint32_t OwnerId(char a_kind, std::string_view a_key);

    // What a module offers to arrange: a placed ref and the frame (centre and heading) its layout was placed in.
    using Visit = std::function<void(RE::FormID a_ref, std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading)>;

    void Install();                          // kDataLoaded: the input sink
    void Tick(RE::PlayerCharacter* a_player);  // main thread, every PlayerCharacter::Update
    void GiveGuideOnce();                      // 0.37.2: ask for the Camper's Guide (given once, on the next tick)
    bool IsArranged(RE::FormID a_ref);         // moved by the player (the snap pass leaves it alone)
    bool Holding();
    bool DogBedPos(RE::NiPoint3& a_out);
    std::int32_t ResetWithin(const RE::NiPoint3& a_center, float a_radius);
    bool PrayerMatUnder(const RE::NiPoint3& a_pos);
    // 0.51.0: the form a catalog piece id names (kHW Hearthward.esp, kWS Wintersun, kMS the Missives board base found at run time, else
    // Skyrim.esm), with the Mod Support switches applied; and the standing built pieces with this label (the camp Missive Boards)
    RE::TESBoundObject*              CatalogForm(std::uint32_t a_id);
    std::vector<RE::TESObjectREFR*> BuiltRefs(std::string_view a_label);  // 0.50.0: a built Prayer mat lies under this point (Shrines.cpp: the favor boost)  // put every arranged piece there back; returns how many
    std::int32_t CountWithin(const RE::NiPoint3& a_center, float a_radius);  // arranged pieces there
    std::string  HelpText();

    // ---- 0.37.0 camp foundations and saved layouts (src/Foundation.inl) ----
    float       FoundationLift(std::uint32_t a_owner);  // how high the camp's foundation top stands above its ground (0: the dirt pad)
    void        FoundationPitched(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws, bool a_leveled = false);  // Bundles: a camp was set up (its foundation is placed; a_leveled: its ground was levelled)
    // 0.43.0: before a camp goes up outdoors: what (if anything) keeps its plinth from standing flush there (a big kept static
    // in the footprint, ground too steep for its wall and stairs); empty when it can stand
    std::string FoundationCheck(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws, bool a_leveled);
    // 0.44.0: before the clearing: the name of what keeps the camp's foundation from standing here (a building, a door, a quest
    // object, a cliff over the centre, someone standing there); empty when the spot is free
    std::string FoundationClearAt(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws);
    std::vector<std::pair<RE::FormID, bool>> OwnedRefs(std::uint32_t a_owner);  // 0.53.5 remote break-down: the camp's refs (true: a storage chest)
    std::size_t OwnerGoneUnloaded(std::uint32_t a_owner);  // 0.53.5: built pieces not in memory into the stash
    void        FoundationPacked(std::uint32_t a_owner);   // Bundles: a camp was packed up (its foundation goes; the tier is kept)
    bool        FoundationTopAt(float a_x, float a_y, float& a_z);  // the top of a standing raised foundation under (x, y)
    std::int32_t TakeFromCampStores(std::uint32_t a_owner, RE::TESBoundObject* a_obj, std::int32_t a_n);  // 0.46.0 (Supplies.inl)
    bool CampfireSpot(std::uint32_t a_owner, float& a_x, float& a_y);
    bool CampfireTurn(std::uint32_t a_owner, float& a_rad);  // 0.48.0: the moved fire's yaw in the camp's frame (radians); false: its own  // 0.44.0: where you moved the camp's fire (camp frame); false: its own spot
    bool FirePitStanding();  // 0.37.4: the stone fire pit stands round the campfire (the campfire's own round stones are hidden then)
    void        FoundationFit(std::uint32_t a_owner, float& a_flat, float& a_clear);  // 0.37.3: the levelled and the cleared radius its foundation needs (0: none)
    // 0.53.0: the Hunter's Totem on its own spot round the foundation (src/TotemSlotMath.h), on the ground outside it like the well and
    // the hitching post; false until the camp's ground is levelled and its foundation is in, or the reference is not loaded
    bool        SettleTotem(std::uint32_t a_owner, RE::FormID a_ref);
    void        TotemForget();            // a new pitch: settle it afresh
    std::string TotemSpotNote();          // where it was last set (camp frame, ground heights), for the log and the test mode
    float       FoundationRadius(std::uint32_t a_owner);  // 0.47.0: the radius of the owner's foundation (its tier; the small dirt pad when none)
    std::size_t ResnapCamp();       // 0.48.0 Camp options / MCM "Re-snap camp": floor pieces onto the surface again
    float       MeshMinZ(RE::TESForm* a_base);  // KnownMeshZ-aware bottom Z of a base form (unscaled)
    std::size_t ResetCampLayout();  // MCM: forget where you put the camp's pieces; they go back to their own spots
    RE::TESBoundObject* Horsefeed();  // 0.43.0 HW_Horsefeed (MISC): one per Route Planning Table trip
    bool                IsHorseFeedItem(RE::TESBoundObject* a_obj);  // 0.48.0: Horsefeed, A Horse's Life's feed sacks and horse foods
    std::int32_t        CampFeedCount(std::uint32_t a_owner);        // 0.48.0: horse feed in a site's storage
    std::int32_t        TakeCampFeed(std::uint32_t a_owner, std::int32_t a_n, std::string& a_what);  // 0.48.0: taken from it (what: "2 Horsefeed, ...")

    // ---- 0.28.0 milestone 2: built pieces (src/Catalog.h) ----
    // A built piece is either in the stash (not placed) or a free piece standing at a camp, site or base. Placing one
    // holds it in arrange mode; it is set down within fArrangeMaxMeters of a standing camp, site or base and belongs to
    // the nearest one. The reset key (iArrangeReset, Delete) takes a held built piece back into the stash; a layout
    // piece goes back to its own spot as before. When a camp packs up or a lair is dismissed, its built pieces go back into the stash and remember their
    // spot, so "Put back the pieces as they were" places them again once the camp stands.
    constexpr std::uint16_t kFormPiece = 0xFFFF;  // 0.29.0: a style piece (a retired site's upgrade or layout piece), by base form
    struct StashLine
    {
        std::uint16_t piece{ 0 };    // index into Catalog::kPieces, or kFormPiece
        std::uint16_t count{ 0 };
        std::uint16_t spotted{ 0 };  // of them with a remembered spot
        RE::FormID    form{ 0 };     // kFormPiece: the base form
        std::string   label;
    };
    std::vector<StashLine> StashSummary();
    std::size_t            StashCount();
    std::size_t            FreeCount();
    std::size_t            RememberedReady();  // stash entries whose camp, site or base stands near you now
    void                   AddToStash(std::uint16_t a_piece);
    bool                   TakeFromStash(std::uint16_t a_piece);  // 0.33.0 scrap: one catalog piece out of the stash (no spot kept first)
    bool                   PlaceFromStash(std::uint16_t a_piece, RE::FormID a_form = 0);  // spawn one in front of you, held
    // 0.29.0 camp-to-base migration: a retired site's piece into the stash, by base form; a_owner != 0 remembers its
    // spot (local x/y/z and turn in a_owner's frame) for "Put back the pieces as they were"
    void                   StashForm(RE::FormID a_base, std::uint32_t a_owner, float a_x, float a_y, float a_z, float a_yaw);
    std::size_t            PlacedInCat(std::size_t a_cat);  // built catalog pieces of a category standing (set down)
    std::size_t            PlacedTotal();
    std::int32_t           PutBackRemembered();
    // 0.36.1 debug "Reset camp to basic": forget the camp's packed pieces (stash entries remembering a spot at the camp, and
    // those with no spot, which would be built into the camp),
    // so pitching it again is only the fire, the hides and the bench. Returns how many were forgotten.
    std::size_t            ForgetCampPieces();
    std::size_t            RetireCraftedBenches();  // 0.36.2: a bench crafted in 0.36.0/0.36.1 (the basic camp has its own)
    // a camp packed up / a lair dismissed there; a_newOwner != 0 (0.29.0 migration): the remembered spots move to that
    // owner's frame (same local spot), so they come back at your camp
    void                   OwnerGone(const RE::NiPoint3& a_center, float a_radius, std::uint32_t a_newOwner = 0);
    std::int32_t           BenchRecipesReady();                      // 0.32.2: the builder workbench's own recipes you can make now
    void                   OpenBenchRecipes(RE::FormID a_bench);     // 0.32.2: the game's crafting menu at this workbench
    bool                   HoldRef(RE::FormID a_ref);                                // pick up this piece (the bench's "Move this workbench")

    // ---- 0.30.0 milestone 4: bases built piece by piece ----
    struct Change  // the last piece set down, moved back, stored or put back (Sites rebuilds the navmesh there)
    {
        std::uint32_t serial{ 0 };
        RE::NiPoint3  pos{};
        RE::NiPoint3  from{};        // where it stood before (= pos for a new or stored piece)
        float         size{ 0.0f };  // the piece's larger horizontal extent (units)
        RE::FormID    ref{ 0 };
    };
    Change                     LastChange();
    void                       SetReach(std::uint32_t a_owner, float a_units);  // an owner whose pieces may stand farther out (a base's ring)
    std::vector<RE::FormID>    FreeRefsWithin(const RE::NiPoint3& a_center, float a_radius);  // built pieces standing there
    std::array<std::uint16_t, 8> RolesWithin(const RE::NiPoint3& a_center, float a_radius);  // built structure pieces there by Catalog role
    float                      FarthestWithin(const RE::NiPoint3& a_center, float a_radius);  // farthest built piece there (0 none)
    std::vector<RE::FormID>    PlacedBases();       // base forms of the built pieces standing (set down)
    bool                       IsFree(RE::FormID a_ref);
    bool                       IsFoundationPart(RE::FormID a_ref);  // 0.48.0: a foundation's own reference (the plinth, its tiles)
    std::size_t                CountForm(RE::FormID a_base);  // stash + standing, by base form
    void                       RenameOwner(std::uint32_t a_from, std::uint32_t a_to);  // a camp founded as a base: its pieces' spots follow
    // test mode: a built piece set down at a point (owner: the nearest standing camp, site or base); 0 if none is near
    RE::FormID                 PlaceFreeAt(std::uint16_t a_piece, RE::FormID a_form, const RE::NiPoint3& a_pos, float a_yaw);
    bool                       MoveFreeTo(RE::FormID a_ref, const RE::NiPoint3& a_pos);  // test mode: as if moved and set down there
    // 0.31.0 home defense: what a built piece is (false if it is not one); disabled ones too (a raid's wrecked pieces)
    bool                       FreeInfo(RE::FormID a_ref, std::uint16_t& a_piece, RE::FormID& a_form, bool& a_extras);
    std::string                KitDescription(RE::FormID a_kit);  // 0.33.1: catalog text for a crafting-list kit token (0.36.0: and where it is built)
    // 0.31.3 test mode: press an arrange key through the input handler (main thread; no input sent), read the held piece
    void                       TestKey(std::uint32_t a_code);
    void                       TestLook(RE::FormID a_ref);        // 0.31.5 test mode: the crosshair rests on this piece (0 = back to the real crosshair)
    std::string                TestKeyPoll(bool& a_ok);          // 0.31.6 test mode: the keyboard poll can map and read the arrange key
    bool                       TestRegistered(RE::FormID a_ref);  // 0.31.5 test mode: the piece is one the key can pick up (after a fresh scan)
    bool                       TestHeld(RE::FormID& a_ref, float& a_yawOff, float& a_raise, float& a_dist);
    // 0.32.0 live placement, test mode (main thread, no input sent)
    struct LiveProbe
    {
        bool         holding{ false };
        RE::NiPoint3 pos{};
        float        yaw{ 0 }, tiltX{ 0 }, tiltY{ 0 };
        float        bottomGap{ 0 };  // the piece's bottom minus the surface straight under it
        int          fit{ 0 };        // LivePlace::Fit
        std::string  why;
        bool         collision{ true };
        bool         hook{ false };
        std::string  leanSigns;
        float        drawnGap{ -1 };  // 0.32.1: how far its drawn 3D is from the reference's position (-1: no 3D)
    };
    void        TestAim(const RE::NiPoint3* a_eye, const RE::NiPoint3* a_dir);  // aim from a point along a direction (nullptr: the camera again)
    void        TestSetHeld(float a_dist, float a_raise, float a_yawOff);
    LiveProbe   TestLiveFrame();                                                // one frame of the held piece, then where it went and its verdict
    int         TestFitAt(const RE::NiPoint3& a_pos, float a_yaw, std::string& a_why);  // the held piece's verdict at a spot (it is not moved)
    void        TestAct(int a_act);                                             // 0 click, 1 Esc, 2 wheel up, 3 wheel down
    void        TestToggleSnap();
    const char* TestFitText(int a_fit);

    // ---- 0.36.0 camp crafting, Hearthfire style (src/Slots.inl, docs/plans/camp-crafting.md) ----
    std::vector<std::array<std::string, 3>> TestSlots();  // test mode, main thread: status, name, detail
    // ---- 0.38.0 the Alchemy totem and the garden planters (src/Garden.inl) ----
    std::vector<std::array<std::string, 3>> TestGarden();    // test mode, main thread: status, name, detail
    std::vector<std::array<std::string, 3>> TestWell();      // 0.41.0 test mode, main thread: the camp well (Tears of Kyne refills)
    std::vector<std::string>                GardenStatus();  // the Status page's lines (any thread; refreshed every 2 s on the main thread)

    void Save(SKSE::SerializationInterface* a_intfc);
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    void Revert();
}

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
    bool IsArranged(RE::FormID a_ref);         // moved by the player (the snap pass leaves it alone)
    bool Holding();
    std::int32_t ResetWithin(const RE::NiPoint3& a_center, float a_radius);  // put every arranged piece there back; returns how many
    std::int32_t CountWithin(const RE::NiPoint3& a_center, float a_radius);  // arranged pieces there
    std::string  HelpText();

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
    // a camp packed up / a lair dismissed there; a_newOwner != 0 (0.29.0 migration): the remembered spots move to that
    // owner's frame (same local spot), so they come back at your camp
    void                   OwnerGone(const RE::NiPoint3& a_center, float a_radius, std::uint32_t a_newOwner = 0);
    std::int32_t           BenchRecipesReady();                      // 0.32.2: the builder workbench's own recipes you can make now
    void                   OpenBenchRecipes(RE::FormID a_bench);     // 0.32.2: the game's crafting menu at this workbench
    bool                   OpenCampCrafting();  // 0.33.0: the building menu at the nearest workbench, or a temporary one (main thread)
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
    std::size_t                CountForm(RE::FormID a_base);  // stash + standing, by base form
    void                       RenameOwner(std::uint32_t a_from, std::uint32_t a_to);  // a camp founded as a base: its pieces' spots follow
    // test mode: a built piece set down at a point (owner: the nearest standing camp, site or base); 0 if none is near
    RE::FormID                 PlaceFreeAt(std::uint16_t a_piece, RE::FormID a_form, const RE::NiPoint3& a_pos, float a_yaw);
    bool                       MoveFreeTo(RE::FormID a_ref, const RE::NiPoint3& a_pos);  // test mode: as if moved and set down there
    // 0.31.0 home defense: what a built piece is (false if it is not one); disabled ones too (a raid's wrecked pieces)
    bool                       FreeInfo(RE::FormID a_ref, std::uint16_t& a_piece, RE::FormID& a_form, bool& a_extras);
    std::string_view           KitDescription(RE::FormID a_kit);  // 0.33.1: catalog text for a building-menu kit token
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

    // ---- 0.35.0 the workshop, Fallout 4 style (src/Workshop.inl, docs/plans/fo4-workshop-spec.md) ----
    struct WorkshopTile
    {
        std::string              label;
        std::uint16_t            stored{ 0 };  // copies in the stash (built again for free)
        bool                     locked{ false };
        bool                     afford{ true };
        std::string              lock;
        std::vector<std::string> cost;  // "Iron Ingot 2 (5)": need, have
        std::string              desc;
    };
    struct WorkshopView
    {
        bool                      active{ false };
        std::string               area;
        float                     radiusM{ 0 }, distM{ 0 };
        std::uint32_t             pieces{ 0 }, budget{ 0 };  // 0.35.1 the size bar: pieces against the area's budget
        std::vector<std::string>  folders, cats;
        int                       folder{ 0 }, cat{ 0 }, item{ 0 }, level{ 0 };
        std::vector<WorkshopTile> tiles;
        std::string               hover, hoverKeys, held, heldWhy, prompt, outside;
        bool                      heldOk{ true };
    };
    WorkshopView       WorkshopSnapshot();  // any thread (the HUD)
    bool               WorkshopActive();
    void               WorkshopEnter();     // any thread (queued)
    RE::TESObjectREFR* WorkshopStorage();   // the workbench storage (one persistent chest)

    void Save(SKSE::SerializationInterface* a_intfc);
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    void Revert();
}

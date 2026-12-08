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

// 0.42.0: where and when the camp can be pitched, as plain rules the host tests check (tests/test_camprules.cpp).
// Enemies: only a fight, or a living hostile that knows you are there (it detects you or is fighting) within a short
// radius, stops a camp. Places: interiors are allowed unless they belong to a settlement (city, town, inn, house,
// store, castle...) or are public; outdoors the old rules stay (walled cities, and bBlockInSettlements).
#pragma once
#include <cstdint>
#include <vector>

namespace HW::CampRules
{
    constexpr float kDefaultHostileRadius = 1200.0f;  // fPitchHostileRadius (game units, 70 = 1 m)
    constexpr float kMinHostileRadius = 0.0f;
    constexpr float kMaxHostileRadius = 4096.0f;
    inline float    ClampRadius(float a_r) { return a_r < kMinHostileRadius ? kMinHostileRadius : (a_r > kMaxHostileRadius ? kMaxHostileRadius : a_r); }

    struct ActorView
    {
        bool  dead{ false };
        bool  ally{ false };      // a teammate, a summon you command, a disabled or unloaded actor: never an enemy here
        bool  hostile{ false };   // hostile to you (faction / crime / aggression)
        bool  detects{ false };   // it detects you
        bool  fighting{ false };  // in combat (with you or anyone)
        float dist{ 0.0f };       // 3D distance to you
    };
    enum class Enemy : std::uint8_t
    {
        kNone,
        kPlayerInCombat,
        kHostileNear
    };
    // the first reason a camp can't go up (kNone: no enemy reason); a_nearest gets the closest blocking distance
    inline Enemy EnemyBlock(bool a_playerInCombat, const std::vector<ActorView>& a_actors, float a_radius, float* a_nearest = nullptr)
    {
        if (a_playerInCombat) {
            return Enemy::kPlayerInCombat;
        }
        bool  found = false;
        float best = 1.0e30f;
        for (const auto& a : a_actors) {
            if (a.dead || a.ally || !a.hostile || !(a.detects || a.fighting) || !(a.dist <= a_radius)) {
                continue;
            }
            found = true;
            best = a.dist < best ? a.dist : best;
        }
        if (found && a_nearest) {
            *a_nearest = best;
        }
        return found ? Enemy::kHostileNear : Enemy::kNone;
    }

    // location types, from LocType* keywords on the current location or any parent location
    enum Loc : std::uint32_t
    {
        kLocCity = 1u << 0,
        kLocTown = 1u << 1,
        kLocSettlement = 1u << 2,
        kLocInn = 1u << 3,
        kLocHouse = 1u << 4,
        kLocPlayerHouse = 1u << 5,
        kLocStore = 1u << 6,
        kLocCastle = 1u << 7,
        kLocHabitation = 1u << 8,
        kLocDwelling = 1u << 9,
        kLocTownish = kLocCity | kLocTown | kLocSettlement | kLocInn | kLocHouse | kLocPlayerHouse | kLocStore | kLocCastle | kLocHabitation | kLocDwelling,
        kLocCityOnly = kLocCity,
        kLocOldSettlement = kLocCity | kLocTown | kLocDwelling | kLocPlayerHouse  // the bBlockInSettlements list before 0.42.0
    };
    struct PlaceView
    {
        bool          interior{ false };
        bool          publicCell{ false };        // the interior cell's Public Area flag (inns, shops, temples, halls)
        std::uint32_t loc{ 0 };                   // Loc bits over the location chain (player's location and the cell's)
        bool          cityWorld{ false };         // outdoors in a child worldspace (a walled city's own world)
        bool          blockInSettlements{ false };  // bBlockInSettlements (outdoors only, as before)
    };
    enum class Place : std::uint8_t
    {
        kOk,
        kTownInterior,     // an interior inside a city, town, inn, house, store, castle...
        kPublicInterior,   // a public interior (no settlement keyword found, but flagged public)
        kCityStreets,      // outdoors inside a walled city
        kSettlement        // outdoors in a settlement with bBlockInSettlements=1
    };
    inline Place PlaceBlock(const PlaceView& a_p)
    {
        if (a_p.interior) {
            if (a_p.loc & kLocTownish) {
                return Place::kTownInterior;
            }
            if (a_p.publicCell) {
                return Place::kPublicInterior;
            }
            return Place::kOk;  // caves, dungeons, mines, ruins, forts, barrows...
        }
        if (a_p.blockInSettlements && (a_p.loc & kLocOldSettlement)) {
            return Place::kSettlement;
        }
        if (a_p.cityWorld && (a_p.loc & kLocCityOnly)) {
            return Place::kCityStreets;
        }
        return Place::kOk;
    }

    // ---- interior fit: what a piece needs around it (all heights relative to the camp's floor) ----
    struct FitProbe
    {
        bool  floorFound{ false };  // a floor under the piece within reach
        float floorDz{ 0.0f };      // that floor minus the camp's floor
        bool  ceilingHit{ false };  // something above the piece's top
        float headroom{ 0.0f };     // floor to ceiling (when hit)
        bool  wallBetween{ false }; // a wall between the camp's centre and the piece
    };
    enum class Fit : std::uint8_t
    {
        kOk,
        kNoFloor,      // over a drop, or the floor is far off the camp's level
        kLowCeiling,   // the piece is taller than the room
        kBehindWall    // the spot is past a wall (another room, inside rock)
    };
    constexpr float kFloorTolerance = 64.0f;  // a step or a slope inside a cave
    constexpr float kHeadMargin = 8.0f;
    inline Fit PieceFit(const FitProbe& a_p, float a_pieceHeight)
    {
        if (a_p.wallBetween) {
            return Fit::kBehindWall;
        }
        if (!a_p.floorFound || a_p.floorDz > kFloorTolerance || a_p.floorDz < -kFloorTolerance) {
            return Fit::kNoFloor;
        }
        if (a_p.ceilingHit && a_p.headroom < a_pieceHeight + kHeadMargin) {
            return Fit::kLowCeiling;
        }
        return Fit::kOk;
    }
    // the camp's own centre needs room for the fire and a person: this much headroom
    constexpr float kCentreHeadroom = 192.0f;
    inline bool CentreFits(bool a_floorFound, bool a_ceilingHit, float a_headroom) { return a_floorFound && (!a_ceilingHit || a_headroom >= kCentreHeadroom); }
}

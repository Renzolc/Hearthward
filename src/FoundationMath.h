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
// 0.37.0 camp foundations and saved layouts: the pure parts (no game types), checked on the host by
// tests/test_foundation.cpp. Coordinates are in the camp's frame (units, +y forward, the fire at 0,-60), z up from the
// camp's ground (Bundles' groundZ, the level the basic camp's ground is flattened to).
//
// 0.44.0: every foundation is Hearthward's own round raised foundation mesh (src/PlinthMath.h), one per material and size;
// the floor is the material (the pelt-covered one is the wood floor with hides laid on it). Before 0.44.0:
// 0.37.3: every foundation is a disc, a material in one of three sizes (Small 435, Medium 696, Large 1044 units of radius).
// The Small dirt pad comes with the basic camp. The others are vanilla floor tiles (Skyrim.esm statics with a flat
// two-triangle havok floor, checked with tools/preview/cmsd.py), laid as a 12-sided rosette: two rings of twelve square
// tiles turned to face the centre and one square in the middle. Each ring's tiles are as wide as the 12-gon's side, so the
// outer corners meet at 1.035 R and nothing is left uncovered; overlapping tiles stand a few tenths of a unit apart so
// they never flicker. The top is kTopLift above the levelled ground (no stairs). The ward, the levelled ground and the
// cleared ground all follow Radius(tier).
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include "PlinthMath.h"

namespace FoundationMath
{
    enum Material : int
    {
        kDirt = 0,
        kWood,
        kStone,
        kFine,
        kNordic,
        kPelt,
        kMaterials
    };
    constexpr int                    kSizes = 3;
    constexpr std::array<float, 3>   kRadius{ { 435.0f, 696.0f, 1044.0f } };  // 6.2, 9.9, 14.9 m
    constexpr float                  kTopLift = 3.0f;                         // 0.44.0: indoors, the foundation's floor above the cave floor
    constexpr float                  kRugLift = 0.6f;                         // a hide above the floor (no flicker)
    constexpr int                    kTierBase = 16;                          // 0.37.3 tiers: kTierBase + material * 3 + size
    constexpr int                    kTierMax = kTierBase + kMaterials * kSizes;

    // vanilla Skyrim.esm statics; OBND in the comments
    constexpr std::uint32_t kDirtPad = 0x07F631;    // RoadStraight01FallForestDirt01 (-486,-512,-37 .. 485,512,15) Landscape\Roads\RoadStraight01.nif
    constexpr std::uint32_t kWoodTile = 0x08780F;   // WRIntCastleFloorWoodMid01 (-128,-128,0 .. 128,128,0)
    constexpr std::uint32_t kStoneTile = 0x07BA2C;  // WRIntCHFloorStoneMid01 (-128,-128,0 .. 128,128,0)
    constexpr std::uint32_t kFineTile = 0x061737;   // WRIntFloorSTMid01 (-128,-128,-1 .. 128,128,0)
    constexpr std::uint32_t kNordicTile = 0x026F78; // NorTmpExtPlatMid02 (-256,-256,0 .. 256,256,0)
    constexpr std::array<std::uint32_t, 3> kPeltRugs{ { 0x05C015, 0x05C016, 0x05C017 } };  // PeltFloor01-03 (-96,-96,0 .. 96,96,0), no collision
    // the 0.37.0-0.37.2 square platform kit (kept so an old save's orphaned pieces are found and removed)
    constexpr std::array<std::uint32_t, 7> kLegacyKit{ { 0x03EACA, 0x03EAC8, 0x03EAC7, 0x03EACC, 0x03EACE, 0x03EACB, 0x07F631 } };

    struct Part
    {
        std::uint32_t form;  // Skyrim.esm local id
        float         x, y, z, yawDeg, scale;
    };
    struct MaterialDef
    {
        const char*   name;
        std::uint32_t tile;   // 0: the dirt pad
        float         size;   // the tile's side, unscaled
    };
    constexpr std::array<MaterialDef, kMaterials> kMaterialDefs{ {
        { "Dirt", 0, 0.0f },
        { "Wood plank", kWoodTile, 256.0f },
        { "Flagstone", kStoneTile, 256.0f },
        { "Dressed stone", kFineTile, 256.0f },
        { "Nordic carved stone", kNordicTile, 512.0f },
        { "Pelt-covered wood", kWoodTile, 256.0f },
    } };
    constexpr std::array<const char*, 3> kSizeNames{ { "small", "medium", "large" } };

    inline bool Decode(int a_tier, int& a_mat, int& a_size)
    {
        if (a_tier == 0) {
            a_mat = kDirt, a_size = 0;
            return true;
        }
        if (a_tier < kTierBase || a_tier >= kTierMax) {
            return false;
        }
        a_mat = (a_tier - kTierBase) / kSizes;
        a_size = (a_tier - kTierBase) % kSizes;
        return true;
    }
    inline int TierOf(int a_mat, int a_size) { return (a_mat == kDirt && a_size == 0) ? 0 : kTierBase + a_mat * kSizes + a_size; }
    // a saved tier from any version: 0.37.0-0.37.2's raised Nordic platforms (1: 10 m, 2: 14 m, 3: 20 m square) become the
    // Nordic carved disc of the nearest size; anything unknown is the dirt pad
    inline int Migrate(int a_tier)
    {
        int m = 0, z = 0;
        if (Decode(a_tier, m, z)) {
            // 0.47.0 (GGMA-196 #10): the pelt-covered foundations are retired; a saved one becomes the wood plank foundation of
            // the same size (the same floor mesh, without the hides)
            return m == kPelt ? kTierBase + kWood * kSizes + z : a_tier;
        }
        if (a_tier == 1) {
            return TierOf(kNordic, 1);
        }
        if (a_tier == 2 || a_tier == 3) {
            return TierOf(kNordic, 2);
        }
        return 0;
    }
    inline int   ClampTier(int a_t) { return Migrate(a_t); }
    inline int   MaterialOf(int a_tier) { int m = 0, z = 0; return Decode(Migrate(a_tier), m, z) ? m : 0; }
    inline int   SizeOf(int a_tier) { int m = 0, z = 0; return Decode(Migrate(a_tier), m, z) ? z : 0; }
    inline float Radius(int a_tier) { return kRadius[static_cast<std::size_t>(SizeOf(a_tier))]; }
    // 0.44.0: the walking top is the foundation mesh's own floor (flush with its timber ring) on every material
    inline float Lift(int) { return 0.0f; }
    // the floor's disc: inside the timber ring
    inline float TileRadius(int a_tier) { return Plinth::InnerRadius(Radius(a_tier)); }
    inline std::string Label(int a_tier)
    {
        const int m = MaterialOf(a_tier), z = SizeOf(a_tier);
        return std::string(kMaterialDefs[static_cast<std::size_t>(m)].name) + " foundation, " + kSizeNames[static_cast<std::size_t>(z)];
    }
    inline std::vector<int> AllTiers()
    {
        std::vector<int> v{ 0 };
        for (int m = 0; m < kMaterials; ++m) {
            for (int z = 0; z < kSizes; ++z) {
                if (TierOf(m, z) != 0) {
                    v.push_back(TierOf(m, z));
                }
            }
        }
        return v;
    }

    // the pieces laid on a tier's floor, in the camp's frame (z: the piece's origin above the floor). 0.44.0: the floor is the
    // foundation mesh's own; only the pelt-covered one adds hides (3, 5 or 7 round the middle, away from the fire)
    inline std::vector<Part> Parts(int a_tier)
    {
        const int         tier = Migrate(a_tier);
        std::vector<Part> v;
        if (MaterialOf(tier) != kPelt) {
            return v;
        }
        const float R = TileRadius(tier);
        const int   n = 3 + 2 * SizeOf(tier);
        const float rr = 0.62f * R, rs = 0.34f * R / 192.0f;  // a hide a third of the radius across
        for (int i = 0; i < n; ++i) {
            const float deg = 360.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
            const float a = deg * 3.14159265f / 180.0f;
            v.push_back({ kPeltRugs[static_cast<std::size_t>(i % 3)], rr * std::sin(a), rr * std::cos(a), kRugLift, deg + 20.0f, rs });
        }
        return v;
    }
    // the walking surface under a point of the camp's frame: true and its height above the foundation's floor inside the ring
    // (a margin in from it), false off it
    inline bool TopAt(int a_tier, float a_x, float a_y, float& a_z, float a_margin = 12.0f)
    {
        const int tier = Migrate(a_tier);
        if (std::hypot(a_x, a_y) > Plinth::InnerRadius(Radius(tier)) - a_margin) {
            return false;
        }
        a_z = Lift(tier);
        return true;
    }

    // 0.53.18: bounds for FoundFreeEmbedded's "ground round the foundation" rescue.
    // Never cast from above the player's own Z (which bootstrapped skyward every frame when CastDown hit a null-ref
    // character controller / SMP body), never lift someone already above the foundation's top, and never teleport
    // up onto an overhang/roof far above the foundation or far above the player's feet.
    constexpr float kFreeRoundCastAboveTop = 80.0f;
    constexpr float kFreeRoundMaxSurfaceOverTop = 40.0f;
    constexpr float kFreeRoundMaxLift = 220.0f;

    inline bool ShouldFreeToRoundGround(float a_playerZ, float a_topZ, float a_plinthDepth, float a_surfaceZ, float a_kUnder)
    {
        if (!std::isfinite(a_surfaceZ)) {
            return false;
        }
        if (a_playerZ >= a_topZ + kFreeRoundMaxSurfaceOverTop) {
            return false;
        }
        if (a_surfaceZ > a_topZ + kFreeRoundMaxSurfaceOverTop || a_surfaceZ < a_topZ - a_plinthDepth) {
            return false;
        }
        if (a_playerZ >= a_surfaceZ - a_kUnder) {
            return false;
        }
        if (a_surfaceZ - a_playerZ > kFreeRoundMaxLift) {
            return false;
        }
        return true;
    }

    // ---- saved layouts: where you put each crafted piece, by its spot, relative to the camp ----
    struct Rel
    {
        float x{ 0 }, y{ 0 }, z{ 0 }, yaw{ 0 };  // camp frame; yaw in radians relative to the camp's heading
    };
    inline void ToLocal(float a_heading, float a_wx, float a_wy, float& a_x, float& a_y)
    {
        const float c = std::cos(a_heading), s = std::sin(a_heading);
        a_x = a_wx * c - a_wy * s;
        a_y = a_wx * s + a_wy * c;
    }
    inline void ToWorld(float a_heading, float a_x, float a_y, float& a_wx, float& a_wy)
    {
        const float c = std::cos(a_heading), s = std::sin(a_heading);
        a_wx = a_x * c + a_y * s;
        a_wy = -a_x * s + a_y * c;
    }
    // a world pose -> relative to an anchor (centre and heading), and back
    inline Rel Relative(float a_cx, float a_cy, float a_cz, float a_heading, float a_wx, float a_wy, float a_wz, float a_wyaw)
    {
        Rel r;
        ToLocal(a_heading, a_wx - a_cx, a_wy - a_cy, r.x, r.y);
        r.z = a_wz - a_cz;
        r.yaw = a_wyaw - a_heading;
        return r;
    }
    inline void Absolute(const Rel& a_r, float a_cx, float a_cy, float a_cz, float a_heading, float& a_wx, float& a_wy, float& a_wz, float& a_wyaw)
    {
        float dx = 0, dy = 0;
        ToWorld(a_heading, a_r.x, a_r.y, dx, dy);
        a_wx = a_cx + dx, a_wy = a_cy + dy, a_wz = a_cz + a_r.z, a_wyaw = a_heading + a_r.yaw;
    }
    // the remembered layout: (owner, spot group, spot index) -> where you set that spot's piece down (z is above the
    // surface under it, so it is set on the ground or the foundation again wherever the camp stands)
    struct Layout
    {
        std::map<std::tuple<std::uint32_t, std::uint16_t, std::uint16_t>, Rel> spots;
        std::map<std::uint32_t, std::uint8_t>                              tier;  // the foundation tier each owner's layout was made with

        void Remember(std::uint32_t a_owner, std::uint16_t a_group, std::uint16_t a_k, const Rel& a_r) { spots[{ a_owner, a_group, a_k }] = a_r; }
        const Rel* Find(std::uint32_t a_owner, std::uint16_t a_group, std::uint16_t a_k) const
        {
            const auto it = spots.find({ a_owner, a_group, a_k });
            return it == spots.end() ? nullptr : &it->second;
        }
        void Forget(std::uint32_t a_owner, std::uint16_t a_group, std::uint16_t a_k) { spots.erase({ a_owner, a_group, a_k }); }
        std::size_t Reset(std::uint32_t a_owner)
        {
            std::size_t n = 0;
            for (auto it = spots.begin(); it != spots.end();) {
                if (std::get<0>(it->first) == a_owner) {
                    it = spots.erase(it);
                    ++n;
                } else {
                    ++it;
                }
            }
            return n;
        }
    };
}

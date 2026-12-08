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
    constexpr float                  kTopLift = 3.0f;                         // the tiles' top above the levelled ground
    constexpr float                  kCentreLift = kTopLift + 0.35f * 6.0f;   // 0.37.4: the middle tile, above every ring tile (the rings stay within 1.75)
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
            return a_tier;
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
    // 0.43.0: above the plinth's dirt top (src/PlinthMath.h): 0 on the dirt foundation, the middle tile's top on a tiled one
    inline float Lift(int a_tier) { return MaterialOf(a_tier) == kDirt ? 0.0f : kCentreLift; }  // the walking top (the middle tile; the rest within 2.1)
    // the tiles' disc: inside the plinth's wooden rim
    inline float TileRadius(int a_tier) { return Plinth::InnerRadius(Radius(a_tier)) - 2.0f; }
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

    // 0.37.4: the rim is a 24-gon (0.37.3's 12-gon read as straight sides): two outer rings of 24 square tiles, then one of 12, then
    // the middle tile. A ring's tiles have side 2 o tan(180/n), their outer edge on the n-gon of apothem o.
    struct RingDef
    {
        float outer, inner, side;
        int   n;
    };
    constexpr int kRingSides[3] = { 24, 24, 12 };
    inline std::vector<RingDef> Rings(float a_r)
    {
        std::vector<RingDef> v;
        float                o = a_r;
        for (const int n : kRingSides) {
            const float side = 2.0f * o * std::tan(3.14159265f / static_cast<float>(n));
            v.push_back({ o, o - side, side, n });
            o -= side;
        }
        return v;
    }
    inline float CentreSide(float a_r)
    {
        const auto last = Rings(a_r).back();
        return 2.0f * last.inner / std::cos(3.14159265f / static_cast<float>(last.n));
    }
    // the pieces of a tier, in the camp's frame (z: the piece's origin above the camp's ground)
    inline std::vector<Part> Parts(int a_tier)
    {
        const int         tier = Migrate(a_tier);
        const int         mat = MaterialOf(tier);
        const float       R = TileRadius(tier);  // 0.43.0: laid on the plinth's top, inside its rim
        std::vector<Part> v;
        if (mat == kDirt) {
            return v;  // 0.43.0: the plinth's own dirt top is the dirt foundation (the 0.37.0 road-dirt pad is gone)
        }
        const auto& md = kMaterialDefs[static_cast<std::size_t>(mat)];
        const auto  rings = Rings(R);
        for (std::size_t k = 0; k < rings.size(); ++k) {
            const float rc = rings[k].outer - rings[k].side / 2.0f;
            for (int i = 0; i < rings[k].n; ++i) {
                const float deg = 360.0f * static_cast<float>(i) / static_cast<float>(rings[k].n);
                const float a = deg * 3.14159265f / 180.0f;
                const float z = kTopLift + 0.35f * static_cast<float>(2 * k + (i & 1));
                v.push_back({ md.tile, rc * std::sin(a), rc * std::cos(a), z, deg, rings[k].side / md.size });
            }
        }
        v.push_back({ md.tile, 0.0f, 0.0f, kCentreLift, 0.0f, CentreSide(R) / md.size });
        if (mat == kPelt) {  // hides laid on the planks, away from the fire: 3, 5 or 7 round the middle
            const int   n = 3 + 2 * SizeOf(tier);
            const float rr = 0.62f * R, rs = 0.34f * R / 192.0f;  // a hide a third of the radius across
            for (int i = 0; i < n; ++i) {
                const float deg = 360.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
                const float a = deg * 3.14159265f / 180.0f;
                v.push_back({ kPeltRugs[static_cast<std::size_t>(i % 3)], rr * std::sin(a), rr * std::cos(a), kTopLift + 2.4f, deg + 20.0f, rs });
            }
        }
        return v;
    }
    // the walking surface under a point of the camp's frame: true and its height above the plinth's dirt top inside the rim
    // (a margin in from it), false off it. 0.43.0: the dirt foundation is raised too (its top is the plinth's dirt).
    inline bool TopAt(int a_tier, float a_x, float a_y, float& a_z, float a_margin = 12.0f)
    {
        const int tier = Migrate(a_tier);
        if (std::hypot(a_x, a_y) > Plinth::InnerRadius(Radius(tier)) - a_margin) {
            return false;
        }
        a_z = Lift(tier);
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

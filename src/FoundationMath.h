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
// 0.37.0 camp foundations and saved layouts: the pure parts (no game types), checked on the host by
// tests/test_foundation.cpp. Coordinates are in the camp's frame (units, +y forward, the fire at 0,-60), z up from the
// camp's ground (Bundles' groundZ, the level the basic camp's ground is flattened to).
//
// The dirt pad (tier 0) is part of the basic camp: a vanilla dirt-road patch, flush with the ground (nothing stands
// higher on it). Tiers 1-3 are raised stone platforms built from vanilla Nordic platform pieces (Skyrim.esm statics,
// the same modular kit as Bleak Falls' terraces): four outer corners for the small one, a 3x3 grid (corners, edge walls
// and a middle slab) for the two bigger ones, scaled so the square's half width is the ward bubble's radius (10 / 14 /
// 20 m). Their top is kLift above the ground; their sides reach 1024 units (scaled) down, so they sit into uneven ground.
// Stairs (the kit's own wide stair with its two caps, scaled to 0.35) go down from the front edge (-y).
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

namespace FoundationMath
{
    constexpr float kLift = 84.0f;  // 1.2 m: the raised platforms' walking surface above the camp's ground
    constexpr int   kTiers = 4;     // 0 dirt, 1 small (10 m), 2 (14 m), 3 great (20 m)

    // vanilla Skyrim.esm statics (Dungeons\Nordic\Platforms\*, Landscape\Roads\*); OBND in the comments
    constexpr std::uint32_t kDirtPad = 0x07F631;   // RoadStraight01FallForestDirt01 (-486,-512,-37 .. 485,512,15)
    constexpr std::uint32_t kCorOut = 0x03EACA;    // NorPlatBgCorOut01 (-185,-185,-1024 .. 512,512,0): rim on its -x and -y sides
    constexpr std::uint32_t kWall = 0x03EAC8;      // NorPlatBgWall01 (-512,-221,-1024 .. 512,512,0): rim on its -y side
    constexpr std::uint32_t kMid = 0x03EAC7;       // NorPlatBgMid01 (-512,-512,0 .. 512,512,0): the top slab
    constexpr std::uint32_t kStairMid = 0x03EACC;  // NorPlatBgStairMid01 (-512,-704,-512 .. 512,54,1): goes down toward -y
    constexpr std::uint32_t kStairCapL = 0x03EACE; // NorPlatBgStairCapL01 (-332,-704,-512 .. 0,54,1)
    constexpr std::uint32_t kStairCapR = 0x03EACB; // NorPlatBgStairCapR01 (0,-704,-512 .. 332,54,1)
    constexpr float         kStairScale = 0.35f;
    constexpr float         kStairDrop = 512.0f;   // the stair's full rise, unscaled
    constexpr float         kStairRun = 704.0f;    // its full run, unscaled

    struct Part
    {
        std::uint32_t form;  // Skyrim.esm local id
        float         x, y, z, yawDeg, scale;
    };
    struct Tier
    {
        const char* label;
        float       half;   // half width of the walking surface's square (its outer rim)
        float       lift;   // walking surface above the ground (0: flush)
        int         grid;   // 2: four corners, 3: corners, walls and a middle slab, 0: the dirt pad
        float       scale;  // the platform pieces' scale
    };
    // half widths: the corner piece's rim reaches 697 units from a 2x2 grid's centre and 1209 from a 3x3 grid's at scale 1
    constexpr std::array<Tier, kTiers> kTierDefs{ {
        { "Dirt pad", 435.0f, 0.0f, 0, 0.85f },
        { "Raised stone foundation, small", 697.0f, kLift, 2, 1.0f },
        { "Raised stone foundation", 1000.0f, kLift, 3, 1000.0f / 1209.0f },
        { "Raised stone foundation, great", 1400.0f, kLift, 3, 1400.0f / 1209.0f },
    } };
    inline int ClampTier(int a_t) { return a_t < 0 ? 0 : (a_t >= kTiers ? kTiers - 1 : a_t); }

    // the pieces of a tier, in the camp's frame (z: the piece's origin above the camp's ground; the platform pieces have their top at z 0)
    inline std::vector<Part> Parts(int a_tier)
    {
        const auto&       t = kTierDefs[static_cast<std::size_t>(ClampTier(a_tier))];
        std::vector<Part> v;
        if (t.grid == 0) {
            v.push_back({ kDirtPad, 0.0f, -20.0f, -4.0f, 90.0f, t.scale });  // turned across the camp: the patch's long side runs left to right
            return v;
        }
        const float s = t.scale, top = t.lift;
        const float c = (t.grid == 2 ? 512.0f : 1024.0f) * s;  // a corner piece's origin from the centre
        // corners: rims outward (yaw 0 has its rim on -x and -y: south-west; each 90 degrees clockwise turns it on)
        v.push_back({ kCorOut, -c, -c, top, 0.0f, s });
        v.push_back({ kCorOut, -c, c, top, 90.0f, s });
        v.push_back({ kCorOut, c, c, top, 180.0f, s });
        v.push_back({ kCorOut, c, -c, top, 270.0f, s });
        if (t.grid == 3) {
            const float w = 1024.0f * s;
            v.push_back({ kWall, 0.0f, -w, top, 0.0f, s });   // front
            v.push_back({ kWall, -w, 0.0f, top, 90.0f, s });  // left
            v.push_back({ kWall, 0.0f, w, top, 180.0f, s });  // back
            v.push_back({ kWall, w, 0.0f, top, 270.0f, s });  // right
            v.push_back({ kMid, 0.0f, 0.0f, top, 0.0f, s });
        }
        // the stairs: their top lip on the front rim, going down and out toward -y
        const float frontRim = t.grid == 2 ? t.half : 1245.0f * s;  // a wall's rim stands 36 units (scaled) out past the corners'
        const float ss = kStairScale, sy = -frontRim;
        v.push_back({ kStairMid, 0.0f, sy, top, 0.0f, ss });
        v.push_back({ kStairCapL, -512.0f * ss, sy, top, 0.0f, ss });
        v.push_back({ kStairCapR, 512.0f * ss, sy, top, 0.0f, ss });
        return v;
    }
    // the walking surface under a point of the camp's frame: true and its height above the ground on the platform
    // (a margin in from the rim), false off it or on the dirt pad (pieces stand on the ground there)
    inline bool TopAt(int a_tier, float a_x, float a_y, float& a_z, float a_margin = 12.0f)
    {
        const auto& t = kTierDefs[static_cast<std::size_t>(ClampTier(a_tier))];
        if (t.lift <= 0.0f || std::abs(a_x) > t.half - a_margin || std::abs(a_y) > t.half - a_margin) {
            return false;
        }
        a_z = t.lift;
        return true;
    }
    // how far out from the front rim the stairs meet the ground
    inline float StairFoot(int a_tier)
    {
        const auto& t = kTierDefs[static_cast<std::size_t>(ClampTier(a_tier))];
        return t.lift <= 0.0f ? 0.0f : t.lift / (kStairDrop * kStairScale) * (kStairRun * kStairScale);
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

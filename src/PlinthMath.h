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
// 0.44.0: every camp foundation is Hearthward's own round raised foundation (tools/art/foundation.py, one Hearthward.esp
// STAT per size and floor): a fieldstone drum under one closed timber ring, the floor flush with the ring's top, and a flight
// of stairs built into the same mesh (ten 20-unit steps, 32 deep, a smooth collision ramp at 32 degrees under them). The
// drum and the stairs reach kDepth below the top, so no underside shows. The top stands kRise over the highest ground under
// it; the stairs face the camp's open front unless the ground there is too low for them (then the side nearest it that
// works). The ground is levelled past the stairs' foot, so their lower steps stand in it.
// Pure (no game types): tests/test_plinth.cpp checks it on the host and tools/plinth_preview renders its plans.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Plinth
{
    constexpr float kPi = 3.14159265f;
    // the mesh (tools/art/foundation.py: keep these the same)
    constexpr float kBandOut = 4.0f;     // the timber ring stands this far proud of the stone
    constexpr float kBandIn = 24.0f;     // the ring's top inside the stone face (the floor's radius is R - kBandIn)
    constexpr std::array<float, 3> kDepth{ { 420.0f, 560.0f, 760.0f } };    // the drum's foot below the top, by size
    constexpr std::array<float, 3> kStairHalfW{ { 88.0f, 104.0f, 120.0f } };
    constexpr float kCheekW = 26.0f;
    constexpr float kLanding = 20.0f;
    constexpr int   kSteps = 10;
    constexpr float kStepRise = 20.0f, kStepRun = 32.0f;
    constexpr float kStairDrop = kStepRise * kSteps;  // 200: the last tread below the top
    inline float StairRun() { return kLanding + kStepRun * static_cast<float>(kSteps); }  // from the ring's outer face to the foot

    constexpr float kRise = 86.0f;            // the walking top above the highest ground (the 4th tread 6 over level ground)
    constexpr float kRiseMin = 64.0f, kRiseMax = 128.0f;
    constexpr float kSkirtMargin = 48.0f;     // the drum's foot at least this far under the lowest ground round it
    constexpr float kFootDropMax = 96.0f;     // the ground at the stairs' foot may lie this far under the last tread
    constexpr float kLevelMargin = 380.0f;    // the camp's ground is levelled this far past the wall (the stairs' foot stands on it)
    constexpr float kClearMargin = 40.0f;     // clutter is cleared this far past the wall (plus fObjectClearMarginUnits)
    constexpr float kStaticRiseMax = 48.0f;   // a kept static (a road) higher than this over the ground raises the top no more

    inline int   SizeIndex(float a_radius) { return a_radius < 560.0f ? 0 : (a_radius < 870.0f ? 1 : 2); }
    inline float Depth(float a_radius) { return kDepth[static_cast<std::size_t>(SizeIndex(a_radius))]; }
    inline float StairHalfW(float a_radius) { return kStairHalfW[static_cast<std::size_t>(SizeIndex(a_radius))]; }
    inline float InnerRadius(float a_radius) { return a_radius - kBandIn; }   // the floor's edge
    inline float OuterRadius(float a_radius) { return a_radius + kBandOut; }  // the ring's outer face
    inline float FootDist(float a_radius) { return OuterRadius(a_radius) + StairRun(); }

    struct Piece
    {
        std::uint32_t form;      // Hearthward.esp local id (own) or Skyrim.esm
        bool          own;
        float         x, y, z, yawDeg, scale;  // camp frame (z above the camp's ground)
    };
    // camp-frame rotation, the same as FoundationMath::ToWorld (yaw clockwise from +y)
    inline void Rot(float a_yawDeg, float a_x, float a_y, float& a_ox, float& a_oy)
    {
        const float a = a_yawDeg * kPi / 180.0f, c = std::cos(a), s = std::sin(a);
        a_ox = a_x * c + a_y * s;
        a_oy = -a_x * s + a_y * c;
    }
    // the camp-frame direction a yaw faces: (sin, cos)
    inline void Dir(float a_yawDeg, float& a_dx, float& a_dy) { Rot(a_yawDeg, 0.0f, 1.0f, a_dx, a_dy); }

    // what the ground looks like: heights relative to the camp's ground, in the camp frame
    struct Ground
    {
        std::function<float(float, float)> at;  // the ground at (x, y) as it will be once the camp stands (levelled or not)
        float hi{ 0.0f };      // the highest ground (and low kept static) under the footprint
        float lo{ 0.0f };      // the lowest ground round the wall (and under it)
    };
    enum class Fail : std::uint8_t
    {
        kNone,
        kTooSteep,   // the ground round the wall falls below the drum's foot
        kNoStairs    // on every side the ground at the stairs' foot lies too far under the last step
    };
    struct Plan
    {
        float              top{ 0.0f };      // the floor above the camp's ground (where pieces and people stand)
        float              rimTop{ 0.0f };   // (the ring is flush with the floor)
        float              bottom{ 0.0f };   // the drum's foot
        int                rings{ 1 };
        float              stairYaw{ 0.0f }; // the stairs face this way, down and out (camp frame)
        int                flights{ 1 };
        float              stairScale{ 1.0f };
        float              stairFootDist{ 0.0f };   // the foot, from the centre
        float              stairFootGround{ 0.0f }; // the ground there
        std::vector<Piece> pieces;
        Fail               fail{ Fail::kNone };
        int                sidesDropped{ 0 };
        // the stairs' corridor (camp frame x, y and a radius): cleared of clutter and mowed with the footprint
        struct Disc
        {
            float x, y, r;
        };
        std::vector<Disc> clear;
    };

    // the walking top over the highest ground, kRise up (clamped into 3-6 ft)
    inline float TopFor(float a_hi, float a_rise = kRise) { return a_hi + std::clamp(a_rise, kRiseMin, kRiseMax); }

    // hi and lo from a polar probe of a_at: hi over the footprint (the wall's outer face included), lo over the wall's ring
    // and a little outside it (where the ground meets the stone)
    inline Ground Probe(const std::function<float(float, float)>& a_at, float a_radius)
    {
        Ground g;
        g.at = a_at;
        g.hi = -1.0e9f, g.lo = 1.0e9f;
        const float rs[] = { 0.0f, 0.35f, 0.7f, 0.9f, 1.0f };
        for (const float f : rs) {
            const int n = f == 0.0f ? 1 : 48;
            for (int i = 0; i < n; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n);
                const float h = a_at(f * a_radius * std::sin(a), f * a_radius * std::cos(a));
                g.hi = std::max(g.hi, h);
                g.lo = std::min(g.lo, h);
            }
        }
        for (const float out : { 24.0f, 64.0f }) {  // just outside the wall: the ground the stone goes into
            for (int i = 0; i < 48; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) / 48.0f;
                g.lo = std::min(g.lo, a_at((a_radius + out) * std::sin(a), (a_radius + out) * std::cos(a)));
            }
        }
        return g;
    }
    // the ground under the stairs' foot on a side (the lowest of the middle and both cheeks)
    inline float FootGround(const std::function<float(float, float)>& a_at, float a_radius, float a_yawDeg)
    {
        const float d = FootDist(a_radius) - 12.0f, hw = StairHalfW(a_radius) + kCheekW;
        float       lo = 1.0e9f;
        for (const float x : { -hw, 0.0f, hw }) {
            float ox = 0.0f, oy = 0.0f;
            Rot(a_yawDeg, x, d, ox, oy);
            lo = std::min(lo, a_at(ox, oy));
        }
        return lo;
    }
    // the side the stairs go: the camp's open front (a_prefer) when the ground at their foot is high enough there, else
    // the working side nearest it; if no side works, the side whose foot ground is highest under the last step
    inline float StairYaw(const std::function<float(float, float)>& a_at, float a_radius, float a_top, float a_prefer = 180.0f)
    {
        float best = a_prefer, bestOff = 1.0e9f, fallback = a_prefer, fallbackG = -1.0e9f;
        for (int i = 0; i < 36; ++i) {
            const float yaw = std::fmod(a_prefer + 10.0f * static_cast<float>(i), 360.0f);
            const float g = FootGround(a_at, a_radius, yaw);
            float       off = std::fmod(std::abs(yaw - a_prefer), 360.0f);
            off = std::min(off, 360.0f - off);
            if (g >= a_top - kStairDrop - kFootDropMax && off < bestOff) {
                bestOff = off, best = yaw;
            }
            if (g > fallbackG) {
                fallbackG = g, fallback = yaw;
            }
        }
        return bestOff < 1.0e8f ? best : fallback;
    }

    // a_mesh: the foundation STAT (Hearthward.esp) for the tier's floor and size
    inline Plan Make(float a_radius, const Ground& a_g, float a_stairYaw, std::uint32_t a_mesh, float a_rise = kRise)
    {
        Plan p;
        p.top = TopFor(a_g.hi, a_rise);
        p.rimTop = p.top;
        p.bottom = p.top - Depth(a_radius);
        if (a_g.lo < p.bottom + kSkirtMargin) {
            p.fail = Fail::kTooSteep;
        }
        p.stairYaw = a_stairYaw;
        p.pieces.push_back({ a_mesh, true, 0.0f, 0.0f, p.top, a_stairYaw, 1.0f });
        p.stairFootDist = FootDist(a_radius);
        p.stairFootGround = a_g.at ? FootGround(a_g.at, a_radius, a_stairYaw) : 0.0f;
        if (p.stairFootGround < p.top - kStairDrop - kFootDropMax && p.fail == Fail::kNone) {
            p.fail = Fail::kNoStairs;
        }
        // the stairs' corridor: cleared and mowed
        float       dx = 0.0f, dy = 0.0f;
        Dir(a_stairYaw, dx, dy);
        const float half = 0.5f * (p.stairFootDist - a_radius);
        const float mid = a_radius + half;
        p.clear.push_back({ dx * mid, dy * mid, std::max(half, StairHalfW(a_radius) + kCheekW) + 64.0f });
        return p;
    }

    inline const char* FailText(Fail a_f)
    {
        switch (a_f) {
        case Fail::kTooSteep:
            return "the ground falls away too steeply round it";
        case Fail::kNoStairs:
            return "on every side the ground falls away too far below the stairs";
        default:
            return "";
        }
    }
}

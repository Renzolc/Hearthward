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

// 0.43.0: every camp foundation is a raised round plinth: the HearthFires tower base (HearthFires.esm 003766,
// BYOHWRtowerBASEK01: a Whiterun stone wall, a wooden rim and a dirt top) laid twice, back to back, so its open back
// is closed into a full circle, scaled to the foundation's radius. The top stands kRise (3-6 ft) above the highest
// ground under it; the stone wall reaches kSkirtMargin below the lowest ground round it (more rings stacked under it
// on a slope), so no edge floats and no underside shows from any side. Stairs (Skyrim.esm 0B39D5, MrkTreasuryStairs01)
// run down from the rim on the lowest side to the ground there; a second flight follows when one is not enough.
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
    // the tower base, unscaled, in its own frame (measured from byohbyohwrtowerbasek01.nif: render and collision)
    constexpr std::uint32_t kBaseForm = 0x003766;   // HearthFires.esm STAT BYOHBYOHWRtowerBASEK01
    constexpr float kBaseCy = 901.2f;               // the wall's circle centre is (0, kBaseCy) from the origin
    constexpr float kBaseOuter = 245.0f;            // the stone wall's outer radius (the end tabs reach 269)
    constexpr float kBaseInner = 215.0f;            // the wooden rim's inner edge
    constexpr float kBaseDirt = -1.5f;              // the dirt top
    constexpr float kBaseRim = 8.0f;                // the rim's top
    constexpr float kBaseBottom = -192.0f;          // the wall's foot
    constexpr float kBaseStack = 184.0f;            // one ring under the other overlaps 8 units
    constexpr float kPairScale = 1.012f;            // the second half a little wider (its wall covers the first's: no flicker)
    constexpr float kPairLift = 0.6f;               // and its dirt a little higher
    constexpr float kPairTurn = 232.0f;             // the second half's turn from the first
    constexpr std::array<float, 3> kFlightYaws{ { 0.0f, 128.0f, 232.0f } };  // the three tabs, from the main stairs' side
    // the stairs, unscaled (MrkTreasuryStairs01: the flat landing at the top from y 75 to 190, the foot step at y -130)
    constexpr std::uint32_t kStairForm = 0x0B39D5;  // Skyrim.esm STAT MrkTreasuryStairs01
    constexpr float kStairTop = 150.0f;
    constexpr float kStairLandingNear = 75.0f;      // where the landing meets the top step
    constexpr float kStairFootY = -130.0f;
    constexpr float kStairFootZ = -40.0f;
    constexpr float kStairBottom = -59.0f;
    constexpr float kStairHalfW = 145.0f;
    constexpr float kStairRise = kStairTop - kStairFootZ;  // 190
    constexpr float kStairMaxScale = 2.8f;

    constexpr float kRise = 80.0f;            // the walking top above the highest ground (3.75 ft; Alex: 3-6 ft = 64-128)
    constexpr float kRiseMin = 64.0f, kRiseMax = 128.0f;
    constexpr float kSkirtMargin = 48.0f;     // the wall's foot this far under the lowest ground round it
    constexpr int   kMaxRings = 5;
    constexpr int   kMaxFlights = 2;
    constexpr float kLevelMargin = 256.0f;    // the camp's ground is levelled this far past the wall (the stairs' feet stand on it)
    constexpr float kClearMargin = 40.0f;     // clutter is cleared this far past the wall (plus fObjectClearMarginUnits)
    constexpr float kStaticRiseMax = 48.0f;   // a kept static (a road) higher than this over the ground blocks the camp

    inline float Scale(float a_radius) { return a_radius / kBaseOuter; }
    inline float InnerRadius(float a_radius) { return kBaseInner * Scale(a_radius); }
    inline float RimLip(float a_radius) { return (kBaseRim - kBaseDirt) * Scale(a_radius); }

    struct Piece
    {
        std::uint32_t form;
        bool          hearthfires;   // HearthFires.esm (else Skyrim.esm)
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
        kTooSteep,   // more rings than kMaxRings would be needed
        kNoStairs    // two flights at the largest scale do not reach the ground
    };
    struct Plan
    {
        float              top{ 0.0f };      // the dirt top above the camp's ground (where pieces and people stand)
        float              rimTop{ 0.0f };
        float              bottom{ 0.0f };   // the lowest wall foot
        int                rings{ 0 };
        float              stairYaw{ 0.0f }; // the stairs face this way, down and out (camp frame)
        int                flights{ 0 };
        float              stairScale{ 1.0f };
        float              stairFootDist{ 0.0f };  // the last flight's foot, from the centre
        float              stairFootGround{ 0.0f };
        std::vector<Piece> pieces;
        Fail               fail{ Fail::kNone };
        int                sidesDropped{ 0 };  // side flights left out (they could not reach the ground: no floating stairs)
        // the stair corridors (camp frame x, y and a radius): cleared of clutter and mowed with the footprint
        struct Disc
        {
            float x, y, r;
        };
        std::vector<Disc> clear;
    };

    // the walking top over the highest ground, kRise up (clamped into 3-6 ft)
    inline float TopFor(float a_hi, float a_rise = kRise) { return a_hi + std::clamp(a_rise, kRiseMin, kRiseMax); }

    // how many rings (each kBaseStack * scale tall) put the wall's foot kSkirtMargin under a_lo
    inline int RingsFor(float a_radius, float a_top, float a_lo)
    {
        const float s = Scale(a_radius);
        const float origin = a_top - kBaseDirt * s;
        const float foot1 = origin + kBaseBottom * s;
        const float need = a_lo - kSkirtMargin;
        if (foot1 <= need) {
            return 1;
        }
        return 1 + static_cast<int>(std::ceil((foot1 - need) / (kBaseStack * s)));
    }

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
        for (const float out : { 24.0f, 64.0f, 112.0f }) {  // just outside the wall: the ground the stone goes into
            for (int i = 0; i < 48; ++i) {
                const float a = 2.0f * kPi * static_cast<float>(i) / 48.0f;
                g.lo = std::min(g.lo, a_at((a_radius + out) * std::sin(a), (a_radius + out) * std::cos(a)));
            }
        }
        return g;
    }
    // the side the stairs go: the lowest ground a stair's length out; within a_tie of the lowest, the one nearest a_prefer
    // (the camp's open front)
    inline float StairYaw(const std::function<float(float, float)>& a_at, float a_radius, float a_prefer = 180.0f, float a_tie = 12.0f)
    {
        std::array<float, 36> h{};
        float                 lo = 1.0e9f;
        for (int i = 0; i < 36; ++i) {
            const float yaw = 10.0f * static_cast<float>(i);
            float       dx = 0.0f, dy = 0.0f;
            Dir(yaw, dx, dy);
            const float d = a_radius + 160.0f;
            h[static_cast<std::size_t>(i)] = std::min(a_at(dx * d, dy * d), a_at(dx * (d + 100.0f), dy * (d + 100.0f)));
            lo = std::min(lo, h[static_cast<std::size_t>(i)]);
        }
        float best = a_prefer, bestOff = 1.0e9f;
        for (int i = 0; i < 36; ++i) {
            if (h[static_cast<std::size_t>(i)] > lo + a_tie) {
                continue;
            }
            const float yaw = 10.0f * static_cast<float>(i);
            float       off = std::fmod(std::abs(yaw - a_prefer), 360.0f);
            off = std::min(off, 360.0f - off);
            if (off < bestOff) {
                bestOff = off, best = yaw;
            }
        }
        return best;
    }

    // a_stairYaw: the direction (camp frame, degrees) of the lowest ground round the plinth
    inline Plan Make(float a_radius, const Ground& a_g, float a_stairYaw, float a_rise = kRise)
    {
        Plan        p;
        const float s = Scale(a_radius);
        p.top = TopFor(a_g.hi, a_rise);
        p.rimTop = p.top + RimLip(a_radius);
        p.rings = RingsFor(a_radius, p.top, a_g.lo);
        if (p.rings > kMaxRings) {
            p.fail = Fail::kTooSteep;
            p.rings = kMaxRings;
        }
        // the two halves: each is a circle's wall with an open back (its own -y, 122 degrees wide) and the wall's straight
        // end tabs at +-116 degrees from its +y, 24 units proud of the circle (at scale 1). The second half turned 232 degrees
        // closes the first's back and puts one of its tabs on one of the first's: three tabs in all, at the main stairs' side
        // and kOtherFlights from it. A flight of stairs stands over each, so no tab shows (and the camp has three ways up).
        const float pairYaw = a_stairYaw - 116.0f;
        const float origin = p.top - kBaseDirt * s;
        for (int k = 0; k < p.rings; ++k) {
            const float dz = -static_cast<float>(k) * kBaseStack * s;
            for (int h = 0; h < 2; ++h) {
                const float yaw = pairYaw + (h ? kPairTurn : 0.0f);
                const float sc = s * (h ? kPairScale : 1.0f);
                float       ox = 0.0f, oy = 0.0f;
                Rot(yaw, 0.0f, -kBaseCy * sc, ox, oy);  // the circle centre lands on the camp's centre
                p.pieces.push_back({ kBaseForm, true, ox, oy, origin + dz + (h ? kPairLift : 0.0f) - kBaseDirt * (sc - s), yaw, sc });
            }
        }
        p.bottom = origin - static_cast<float>(p.rings - 1) * kBaseStack * s + kBaseBottom * s;

        // the stairs: the landing's inner edge (y kStairLandingNear) on the wall's outer face, down and out from the plinth.
        // The stairs' own +y points up the flight (toward the plinth): their yaw is the side's yaw + 180.
        p.stairYaw = a_stairYaw;
        for (std::size_t side = 0; side < kFlightYaws.size(); ++side) {
            const float sideYaw = a_stairYaw + kFlightYaws[side];
            float       dx = 0.0f, dy = 0.0f;
            Dir(sideYaw, dx, dy);
            float topZ = p.rimTop, startDist = a_radius, ss = 1.0f, dist = a_radius, g = 0.0f;
            int   flights = 0;
            const std::size_t first = p.pieces.size();
            bool  reached = false;
            for (int f = 0; f < kMaxFlights; ++f) {
                // the ground under a point of the run (a fraction a_t from the landing's near edge to the foot): the lowest of
                // the middle and both sides
                const auto groundAt = [&](float a_ss, float a_t) {
                    const float d = startDist + (kStairLandingNear - kStairFootY) * a_ss * a_t;
                    float       lo = 1.0e9f;
                    for (const float k : { -1.0f, 0.0f, 1.0f }) {
                        lo = std::min(lo, a_g.at(dx * d + dy * k * kStairHalfW * a_ss, dy * d - dx * k * kStairHalfW * a_ss));
                    }
                    return lo;
                };
                // does the flight meet the ground: its flat underside under the ground from the plinth to the first step at
                // or under the ground, and every step past that one under the ground too (none sticks out of a slope below)
                const auto meets = [&](float a_ss, float& a_tMeet) {
                    const float bottom = topZ - (kStairTop - kStairBottom) * a_ss;
                    bool        met = false;
                    for (int i = 0; i <= 16; ++i) {
                        const float t = static_cast<float>(i) / 16.0f;
                        const float gr = groundAt(a_ss, t);
                        const float step = topZ - kStairRise * a_ss * t;
                        if (!met) {
                            if (gr < bottom) {
                                return false;  // daylight under the stairs before they reach the ground
                            }
                            if (gr >= step - 1.0f) {
                                met = true;
                                a_tMeet = t;
                            }
                        } else if (gr < step - 12.0f) {
                            return false;  // past the meeting step the slope falls away faster than the stairs
                        }
                    }
                    return met;
                };
                float tMeet = 1.0f;
                ss = 1.0f;
                bool ok = meets(ss, tMeet);
                for (float tryS = 1.2f; !ok && tryS <= kStairMaxScale + 0.01f; tryS += 0.2f) {  // a bigger flight
                    ss = tryS;
                    ok = meets(ss, tMeet);
                }
                if (!ok) {  // none fits all the way: the full-size flight that at least reaches lowest, and a second flight below
                    ss = 1.0f;
                    tMeet = 1.0f;
                }
                dist = startDist + (kStairLandingNear - kStairFootY) * ss * (ok ? tMeet : 1.0f);
                g = groundAt(ss, ok ? tMeet : 1.0f);
                // the origin lies kStairLandingNear * ss outward of the landing's near edge
                const float od = startDist + kStairLandingNear * ss;
                p.pieces.push_back({ kStairForm, false, dx * od, dy * od, topZ - kStairTop * ss, sideYaw + 180.0f, ss });
                ++flights;
                const float footTop = topZ - kStairRise * ss;
                if (ok) {
                    reached = true;
                    break;
                }
                topZ = footTop;  // the next flight starts at this one's foot
                startDist = startDist + (kStairLandingNear - kStairFootY) * ss;
            }
            if (side == 0) {
                p.flights = flights;
                p.stairScale = ss;
                p.stairFootDist = dist;
                p.stairFootGround = g;
                if (!reached && p.fail == Fail::kNone) {
                    p.fail = Fail::kNoStairs;
                }
            } else if (!reached) {  // a side way up that would hang in the air is left out (the wall's tab there shows instead)
                p.pieces.resize(first);
                ++p.sidesDropped;
                continue;
            }
            const float mid = 0.5f * (a_radius + dist);
            p.clear.push_back({ dx * mid, dy * mid, 0.5f * (dist - a_radius) + kStairHalfW * ss + 48.0f });
        }
        return p;
    }

    inline const char* FailText(Fail a_f)
    {
        switch (a_f) {
        case Fail::kTooSteep:
            return "the ground falls away too steeply round it";
        case Fail::kNoStairs:
            return "the stairs cannot reach the ground on any side";
        default:
            return "";
        }
    }
}

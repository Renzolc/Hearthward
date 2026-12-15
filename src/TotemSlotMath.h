// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.53.0: the Hunter's Totem's own spot round the camp foundation (host-testable; tests/test_totem_slot.cpp and
// tests/test_esp_0530.py's overlap check use the same rule). Like the camp well and the hitching post it stands on the ground
// outside the foundation and follows it (pitched, moved, the stairs turned), never inside the camp.
//
// The camp frame: +y is the back of the camp, the stairs run out to the front (local yaw 180 when they fit there). An angle is
// measured from +y toward +x (the frame's yaw), so a point at angle a and distance d is (d sin a, d cos a).
// The totem (tools/art/totempole.py, HuntersTotem.nif) is 152 wide (x -75..76) and 104 deep (y -54..50, the stone ring's ellipse
// 64 x 38 and the stones round it); its front (-y, the pelt and the Ledger) faces the camp, so its yaw is its angle and its
// origin stands kWallGap + kFrontY past the foundation's outer wall.
#include <algorithm>
#include <cmath>
#include <vector>

namespace HW::TotemSlot
{
    constexpr float kFrontY = 54.0f;           // the footprint's reach toward the camp (the stones in front of the pole)
    constexpr float kBackY = 50.0f;            // and away from it (0.52.0's rack reached 77: the old ring was 48 deeper)
    constexpr float kHalfX = 76.0f;
    constexpr float kFootR = 80.0f;            // a circle round the footprint, for the overlap check
    constexpr float kFootOff = (kBackY - kFrontY) * 0.5f;  // that circle's centre past the origin, outward
    // 0.53.3 (Renzo: "move the totem here", out in the grass in front of the foundation, beside the steps): a few metres out from the wall
    // on every size (0.53.0 left the medium and large camps' totem 60 and 30 from the wall, against it)
    constexpr float kWallGap[3] = { 240.0f, 220.0f, 220.0f };  // past the outer wall, by foundation size
    constexpr float kPreferDeg = 142.0f;       // front right: 38 degrees round from the stairs (yaw 180), on the hitching post's side
    constexpr float kFromStairs = -38.0f;      // the same angle, kept when the stairs had to turn
    constexpr float kMinClear = 30.0f;         // between the footprint and any other piece's circle
    constexpr float kStep = 4.0f;              // the search round the camp when the preferred angle is taken
    constexpr float kOuterPad = 4.0f;          // the plinth's outer wall is the radius + 4 (Plinth::OuterRadius)
    constexpr float kPi = 3.14159265358979f;

    struct Circle
    {
        float x{ 0 }, y{ 0 }, r{ 0 };
    };
    struct Pick
    {
        bool  ok{ false };   // found a spot with kMinClear (else: the most open one)
        float deg{ 0 };      // angle round the camp = the totem's yaw in the camp frame (degrees)
        float x{ 0 }, y{ 0 };  // its origin in the camp frame
        float clear{ 0 };    // the smallest clearance to another piece, the stairs or the stair pieces
    };

    inline int SizeOf(float a_radius) { return a_radius < 560.0f ? 0 : (a_radius < 870.0f ? 1 : 2); }
    inline float Dist(float a_radius) { return a_radius + kOuterPad + kFrontY + kWallGap[SizeOf(a_radius)]; }

    // the stairs' corridor from the wall to past its foot: half-width a_half (stair + cheeks), run from 0 to a_foot along a_deg
    inline float StairClear(float a_cx, float a_cy, float a_r, float a_deg, float a_half, float a_foot)
    {
        const float a = a_deg * kPi / 180.0f, ux = std::sin(a), uy = std::cos(a);
        const float lat = std::abs(a_cx * uy - a_cy * ux);
        const float dl = std::max(0.0f, lat - a_half);
        const float da = std::max(0.0f, (a_cx * ux + a_cy * uy) - (a_foot + 40.0f));
        return std::hypot(dl, da) - a_r;
    }
    // the camp well (left) and the hitching post (right) at the stairs' foot, as Foundation.inl StairPieceTarget sets them
    inline std::vector<Circle> StairPieces(float a_deg, float a_side, float a_foot, float a_wellHalf = 181.5f, float a_hitchHalf = 45.0f)
    {
        const float a = a_deg * kPi / 180.0f, s = std::sin(a), c = std::cos(a);
        const float fx = s * a_foot, fy = c * a_foot, back = 40.0f;
        std::vector<Circle> v;
        for (int kind = 1; kind <= 2; ++kind) {
            const float sign = kind == 1 ? 1.0f : -1.0f, half = kind == 1 ? a_wellHalf : a_hitchHalf;
            const float lat = a_side + half + (kind == 1 ? 6.0f : 40.0f);
            v.push_back({ fx + sign * c * lat - s * back, fy - sign * s * lat - c * back, half * (kind == 1 ? 1.0824f : 1.0f) });  // the octagon's corners
        }
        return v;
    }
    // a_stairDeg: the stairs' yaw in the camp frame (NaN: no raised foundation, no stairs); a_side: Plinth::StairHalfW + kCheekW;
    // a_foot: Plinth::FootDist; a_pieces: the other pieces round the camp (their spots, camp frame)
    inline Pick Choose(float a_radius, float a_stairDeg, float a_side, float a_foot, const std::vector<Circle>& a_pieces)
    {
        const bool  stairs = std::isfinite(a_stairDeg);
        const float prefer = stairs ? std::fmod(a_stairDeg + kFromStairs + 720.0f, 360.0f) : kPreferDeg;
        std::vector<Circle> all = a_pieces;
        if (stairs) {
            for (const auto& c : StairPieces(a_stairDeg, a_side, a_foot)) {
                all.push_back(c);
            }
        }
        const float d = Dist(a_radius);
        Pick        best;
        best.clear = -1.0e9f;
        for (int i = 0; i <= static_cast<int>(180.0f / kStep) * 2; ++i) {
            const float off = kStep * static_cast<float>((i + 1) / 2) * (i % 2 ? 1.0f : -1.0f);
            const float deg = std::fmod(prefer + off + 720.0f, 360.0f), a = deg * kPi / 180.0f;
            const float cx = (d + kFootOff) * std::sin(a), cy = (d + kFootOff) * std::cos(a);
            float       clear = 1.0e9f;
            for (const auto& p : all) {
                clear = std::min(clear, std::hypot(cx - p.x, cy - p.y) - kFootR - p.r);
            }
            if (stairs) {
                clear = std::min(clear, StairClear(cx, cy, kFootR, a_stairDeg, a_side, a_foot));
            }
            if (clear >= kMinClear) {
                return { true, deg, d * std::sin(a), d * std::cos(a), clear };
            }
            if (clear > best.clear) {
                best = { false, deg, d * std::sin(a), d * std::cos(a), clear };
            }
        }
        return best;
    }
    // the totem's base height: the footing (the pole's foot, r 32) on the LOWEST ground under it, so it never hangs in the air; the
    // stones then sit no more than kStoneFloat over their own lowest ground (the base goes down to them), and the high side goes at
    // most kMaxEmbed into a slope
    constexpr float kStoneFloat = 2.0f;
    constexpr float kMaxEmbed = 40.0f;
    inline float BaseZ(float a_footLo, float a_footHi, float a_stoneLo)
    {
        if (!std::isfinite(a_footLo)) {
            return a_footHi;
        }
        float z = a_footLo;
        if (std::isfinite(a_stoneLo)) {
            z = std::min(z, a_stoneLo + kStoneFloat);
        }
        if (std::isfinite(a_footHi)) {
            z = std::max(z, a_footHi - kMaxEmbed);
        }
        return z;
    }
}

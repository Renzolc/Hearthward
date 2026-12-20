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
    constexpr float kWallGap[3] = { 240.0f, 220.0f, 175.0f };  // past the outer wall, by foundation size
    constexpr float kPreferDeg = 332.0f;       // 0.54.0 north totem arc (NW 332°, flanking Runic Ward at 0° and Wayfarer at 28°)
    constexpr float kFromStairs = 152.0f;      // 332 - 180: stays on the north totem arc when stairs rotate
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
    // 0.53.5 (Renzo, 5:32 PM: the totem "at the north end of the camp foundation facing towards it", the Missive Board "on the left
    // side facing the camp"): both stand on the foundation itself, at its edge. North is straight across from the stairs (the stairs
    // run out at 180 in the camp frame, so north is 0 and west, on your left as you face the totem from the centre, is 270); when the
    // stairs had to turn, north turns with them so the totem still faces you as you come up the steps.
    // The totem stands on a stone plinth (Skyrim.esm RuinsAltar at 0.62: 175 x 120, 56 high) dressed with a horned deer skull, a deer
    // skull, two clusters of glazed candles and a candle's glow (Foundation.inl kTotemDress); the group is 274 wide.
    constexpr float kPlinthHalfY = 97.0f * 0.62f;  // 60.1: the plinth's reach toward the edge
    constexpr float kEdgeGap = 8.0f;               // between the plinth's back and the floor's edge
    constexpr float kDressR = 150.0f;              // a circle round the whole group, kept clear of the other pieces (0.53.10: the dais, 142.5, and 7.5 more)
    constexpr float kBoardR = 42.0f;
    // 0.53.6 (Renzo, 7:09 PM: "its not connected its floating, also not on the foundation, just north of it"): the plinth's whole
    // footprint (RuinsAltar x +-142, y +-97.4 at 0.62: 88 x 60.4) stands inside the floor with kEdgeMargin to spare. 0.53.5 put the
    // plinth's back at the floor's edge less 8, but its corners (+-88 across) reached 1.5 past the floor's radius, on the timber ring.
    constexpr float kPlinthHalfX = 142.0f * 0.62f;  // 88.0: the plinth's reach along the edge
    constexpr float kEdgeMargin = 36.0f;            // the footprint's farthest corner stays this far in from the floor's edge
    constexpr float kBoardEdgeMargin = 100.0f;      // 0.55.2: keep the Missive Board comfortably inward on the flat pad, well inside the curb
    constexpr float kBoardHalfLen = 36.0f;          // custom compact Missive Board reach along the edge (68 wide vs old 192)
    constexpr float kBoardBack = 14.0f;             // and behind its origin toward the edge
    inline float NorthDeg(float a_stairDeg) { return std::isfinite(a_stairDeg) ? std::fmod(a_stairDeg + 180.0f + 720.0f, 360.0f) : 0.0f; }
    inline float WestDeg(float a_stairDeg) { return std::fmod(NorthDeg(a_stairDeg) + 270.0f, 360.0f); }
    // how far from the centre a piece's origin stands so that its farthest corner (a_halfAlong across the edge, a_reach out toward it)
    // is still kEdgeMargin inside the floor of radius a_floorR
    inline float InwardD(float a_floorR, float a_halfAlong, float a_reach, float a_margin = kEdgeMargin)
    {
        const float rr = a_floorR - a_margin;
        return std::sqrt(std::max(rr * rr - a_halfAlong * a_halfAlong, 0.0f)) - a_reach;
    }
    // a_floorR: the foundation floor's radius (Plinth::InnerRadius)
    inline Pick EdgeTotem(float a_floorR, float a_stairDeg)
    {
        const float deg = NorthDeg(a_stairDeg), a = deg * kPi / 180.0f, d = InwardD(a_floorR, kPlinthHalfX, kPlinthHalfY);
        return { true, deg, d * std::sin(a), d * std::cos(a), 0.0f };
    }
    inline Pick EdgeBoard(float a_floorR, float a_stairDeg)
    {
        const float deg = WestDeg(a_stairDeg), a = deg * kPi / 180.0f, d = InwardD(a_floorR, kBoardHalfLen, kBoardBack, kBoardEdgeMargin);
        return { true, deg, d * std::sin(a), d * std::cos(a), 0.0f };
    }
    // 0.53.10 (Renzo, Dec 16, 10:36 AM: "Once again I don't want it on the foundation. I want it just north of the foundation"; his Dec 15,
    // 7:09 PM message already said so: "its not connected its floating, also not on the foundation, just north of it"). 0.53.6 read that
    // the wrong way round and put the group on the floor's north edge (EdgeTotem, kept above for the record and the tests). The group now
    // stands on the GROUND just north of the foundation, fully outside its wall, still facing the camp centre. And (10:35 AM: "Redesign the
    // totem stand it looks terrible", "Particularly the bottom half") the RuinsAltar slab is gone: the stand is a stepped round Nordic dais
    // of Skyrim.esm RuinsPuzzlePillarBase (STAT 0x017179, Clutter\Ruins\RuinsPuzzlePillarBase01.nif, the carved disc the rotating puzzle
    // pillars stand on: 190 across, 19.5 high, its own vanilla collision). Three of them: the footing step at 1.5 (285 across, 29.3 high)
    // on the ground, its ledge carrying the skulls and candles; the upper step at 1.0 on it, the totem's footing on its top; and a skirt
    // disc at 1.5 under the footing, buried on level ground, that fills the low side on a slope.
    constexpr float kDaisModelR = 95.0f, kDaisModelH = 19.5f;     // the NIF's measured bounds (x/y +-95.1, z 0..19.5)
    constexpr float kDaisFootScale = 1.5f, kDaisTopScale = 1.0f;
    constexpr float kDaisR = kDaisModelR * kDaisFootScale;        // 142.5: the footing's radius (the group's footprint)
    constexpr float kDaisTopR = kDaisModelR * kDaisTopScale;      // 95: the upper step's radius (the totem's 152 x 104 reaches 93)
    constexpr float kDaisFootH = kDaisModelH * kDaisFootScale;    // 29.25
    constexpr float kDaisTopH = kDaisModelH * kDaisTopScale;      // 19.5
    constexpr float kDaisSink = 4.0f;       // the footing's bottom this far under the ground reference (no hairline gap at its foot)
    constexpr float kDaisMaxBury = 24.0f;   // and at most this far under the highest ground under it (its ledge stays 5 over that)
    constexpr float kDaisOverlap = 0.5f;    // each disc sits this far into the one under it (no seam, no gap)
    constexpr float kNorthGap = 16.0f;      // the footing's edge past the foundation's outer wall (the timber ring's face, R + 4)
    constexpr float DaisFootZ() { return -kDaisSink; }                                  // over the ground reference
    constexpr float DaisSkirtZ() { return DaisFootZ() - kDaisFootH + kDaisOverlap; }   // -32.75: the skirt's bottom
    constexpr float DaisLedgeZ() { return DaisFootZ() + kDaisFootH; }                   // 25.25: the footing's top (the dressing)
    constexpr float DaisUpperZ() { return DaisLedgeZ() - kDaisOverlap; }                // 24.75: the upper step's bottom
    constexpr float DaisTopZ() { return DaisUpperZ() + kDaisTopH; }                     // 44.25: the totem's footing (its NIF z 0)
    // the group's centre from the camp centre: its footing's edge kNorthGap past the outer wall
    inline float NorthDist(float a_radius) { return a_radius + kOuterPad + kNorthGap + kDaisR; }
    // a_radius: the foundation's radius (FoundationMath kRadius); north as NorthDeg (across from the stairs); yaw = angle (front to the centre)
    inline Pick NorthTotem(float a_radius, float a_stairDeg)
    {
        const float deg = NorthDeg(a_stairDeg), a = deg * kPi / 180.0f, d = NorthDist(a_radius);
        return { true, deg, d * std::sin(a), d * std::cos(a), 0.0f };
    }
    // the ground reference the dais stands on, from the lowest (a_lo) and the highest (a_hi) ground under its footing: the footing's bottom
    // kDaisSink under the lowest ground (it never hangs), unless that buries it more than kDaisMaxBury on the high side; then the skirt
    // (kDaisFootH more under it) covers the low side. NaN-safe: either one alone is used as it is.
    inline float DaisGround(float a_lo, float a_hi)
    {
        if (!std::isfinite(a_lo)) {
            return a_hi;
        }
        if (!std::isfinite(a_hi)) {
            return a_lo;
        }
        return std::max(a_lo, a_hi - kDaisMaxBury + kDaisSink);
    }
    // another piece's spot (camp frame, its circle a_r) pushed straight out of the totem's and the board's circles
    inline bool PushClear(float& a_x, float& a_y, float a_r, const std::vector<Circle>& a_keep)
    {
        bool moved = false;
        for (int pass = 0; pass < 3; ++pass) {
            for (const auto& c : a_keep) {
                const float dx = a_x - c.x, dy = a_y - c.y, dd = std::hypot(dx, dy), need = c.r + a_r;
                if (dd < need) {
                    const float ux = dd > 0.5f ? dx / dd : -c.x / std::max(1.0f, std::hypot(c.x, c.y)), uy = dd > 0.5f ? dy / dd : -c.y / std::max(1.0f, std::hypot(c.x, c.y));
                    a_x = c.x + ux * need, a_y = c.y + uy * need;
                    moved = true;
                }
            }
        }
        return moved;
    }
}

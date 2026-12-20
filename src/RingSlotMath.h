// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.53.3 the camp's outer ring (Renzo, 3:54 PM: "you can place items in a circular pattern around the foundation that dont belong on
// the foundation, such as wood chopping block etc"). Pieces that belong on the ground, not on the platform (the work stations, the
// chopping block and the firewood, the racks, the training gear, the Missive Board) each have a fixed angle on a ring a few metres
// outside the foundation's wall, in the camp frame (so the ring turns with the camp and grows with the foundation). Host-testable
// (tests/test_ring_slot.cpp; tools/ring_diagram.py draws it).
//
// The frame is TotemSlotMath.h's: +y the back of the camp, the stairs out to the front (180 when they fit there); an angle runs from
// +y toward +x, a point at angle a and distance d is (d sin a, d cos a). An entry's angle is given for stairs at 180 and turns with
// them. Its centre stands kGap + its half-width past the wall, so every piece's nearest point is kGap from the foundation.
// Rules: no slot within kStairClearDeg of the stairs' line (the approach stays open), every slot kMinClear from the stairs' corridor,
// the well and the hitching post at the stairs' foot, the Hunter's Totem, every fixed spot round the camp and the slots before it.
// A slot that cannot keep that at its own angle moves round (kStep at a time, up to kSwing either way), then a row farther out.
#include "TotemSlotMath.h"
#include <cmath>
#include <string_view>
#include <vector>

namespace HW::RingSlot
{
    using TotemSlot::Circle;
    constexpr float kGap = 140.0f;          // from the foundation's outer wall to the piece's nearest point (2 m)
    constexpr float kStairClearDeg = 32.0f; // the stairs' approach: no slot centre within this of their line (Renzo asked for 25 at least)
    constexpr float kMinClear = 30.0f;
    constexpr float kStep = 2.0f;
    constexpr float kSwing = 50.0f;
    constexpr float kRowGap = 60.0f;        // a second row stands this far past the first row's pieces

    struct Entry
    {
        const char* group;  // the Slots.inl group name
        float       deg;    // its angle with the stairs at 180
        float       half;   // its footprint's radius (for the spacing)
    };
    // in this order: earlier entries keep their angle first
    // 0.53.4 (Renzo, after the 0.53.3 diagram: "no not everything, just things that dont belong on the foundation: drying rack, wood chopping
    // block etc."): only the outdoor ground pieces stand on the ring, spaced evenly round it (the totem at 142, the stairs' approach clear).
    // The anvil, smithing workbench, grindstone, weapon rack, bow rack, fletching bench, Missive board and blood chalice are back on their
    // own spots, as in 0.53.2.
    inline constexpr Entry kEntries[] = {
        // North Totem Arc (Hunting Totem at 332° via TotemSlotMath.h; Runic Ward at 0°; Wayfarer at 28°)
        { "ward totem", 0.0f, 52.0f },          // due N centerpiece: Runic Ward Totem
        { "wayfarer totem", 28.0f, 52.0f },     // NE north-arc: Wayfarer Totem
        // East outer ring (54°..134°; Builder Workbench sits at 100° via BundleLayouts.h)
        { "tanning rack", 54.0f, 80.0f },       // ENE
        { "drying rack", 76.0f, 70.0f },        // 0.55.5 (Renzo: "yes the need to be on the outer ring"): ENE, between the tanning rack and the bench
        { "training dummy", 118.0f, 55.0f },    // ESE
        { "missive board", 134.0f, 55.0f },     // SE
        // West outer ring (234°..306°; Well at 208° SSW & Hitching Post at 152° SSE)
        { "wayshrine", 234.0f, 75.0f },         // SW
        { "chopping block", 258.0f, 60.0f },    // 0.55.5: W, beside the firewood
        { "woodpile", 284.0f, 55.0f },          // WNW
        { "smelter", 306.0f, 60.0f },           // 0.55.5: NW, between the firewood and the Hunter's Totem
    };
    // the groups 0.53.3 put on the ring that are on their own spots again (FoundReseat brings an existing camp's back)
    inline constexpr const char* kRetired[] = { "anvil", "blood chalice", "smithing workbench", "grindstone", "weapon rack", "bow rack", "fletching bench" };
    inline bool WasOnRing(std::string_view a_group)
    {
        for (const auto* g : kRetired) {
            if (a_group == g) {
                return true;
            }
        }
        return false;
    }

    inline const Entry* Find(std::string_view a_group)
    {
        for (const auto& e : kEntries) {
            if (a_group == e.group) {
                return &e;
            }
        }
        return nullptr;
    }
    struct Pick
    {
        bool  ok{ false };
        int   row{ 0 };
        float deg{ 0 }, x{ 0 }, y{ 0 }, d{ 0 }, half{ 0 }, clear{ 0 };
    };
    inline float AngDiff(float a, float b) { return std::abs(std::remainder(a - b, 360.0f)); }

    // a_radius: the foundation's (FoundationMath kRadius); a_stairDeg: the stairs' angle in the camp frame (NaN: no stairs, a flat
    // camp: the ring keeps its angles and the front stays open at 180); a_side / a_foot: Plinth::StairHalfW + kCheekW, Plinth::FootDist;
    // a_fixed: every other piece's circle round the camp (fixed spots, the totem)
    inline std::vector<Pick> Layout(float a_radius, float a_stairDeg, float a_side, float a_foot, const std::vector<Circle>& a_fixed)
    {
        const bool  stairs = std::isfinite(a_stairDeg);
        const float front = stairs ? a_stairDeg : 180.0f;
        std::vector<Circle> all = a_fixed;
        if (stairs) {
            for (const auto& c : TotemSlot::StairPieces(a_stairDeg, a_side, a_foot)) {
                all.push_back(c);
            }
        }
        std::vector<Pick> out;
        for (const auto& e : kEntries) {
            Pick best;
            best.clear = -1.0e9f;
            bool done = false;
            for (int row = 0; row < 3 && !done; ++row) {
                const float d = a_radius + TotemSlot::kOuterPad + kGap + e.half + static_cast<float>(row) * (2.0f * e.half + kRowGap);
                for (int i = 0; i <= static_cast<int>(kSwing / kStep) * 2; ++i) {
                    const float off = kStep * static_cast<float>((i + 1) / 2) * (i % 2 ? 1.0f : -1.0f);
                    const float deg = std::fmod(e.deg + (front - 180.0f) + off + 720.0f, 360.0f);
                    if (AngDiff(deg, front) < kStairClearDeg) {
                        continue;
                    }
                    const float a = deg * TotemSlot::kPi / 180.0f, cx = d * std::sin(a), cy = d * std::cos(a);
                    float       clear = 1.0e9f;
                    for (const auto& p : all) {
                        clear = std::min(clear, std::hypot(cx - p.x, cy - p.y) - e.half - p.r);
                    }
                    for (const auto& p : out) {
                        clear = std::min(clear, std::hypot(cx - p.x, cy - p.y) - e.half - p.half);
                    }
                    if (stairs && (cx * std::sin(a_stairDeg * TotemSlot::kPi / 180.0f) + cy * std::cos(a_stairDeg * TotemSlot::kPi / 180.0f)) > 0.0f) {
                        // the stairs' corridor runs from the wall out to their foot: only the camp's front half can reach it
                        // (TotemSlot::StairClear does not end the corridor at the camp's centre, which barred the line straight behind it)
                        clear = std::min(clear, TotemSlot::StairClear(cx, cy, e.half, a_stairDeg, a_side, a_foot));
                    }
                    if (clear >= kMinClear) {
                        best = { true, row, deg, cx, cy, d, e.half, clear };
                        done = true;
                        break;
                    }
                    if (clear > best.clear) {
                        best = { false, row, deg, cx, cy, d, e.half, clear };
                    }
                }
            }
            out.push_back(best);
        }
        return out;
    }
}

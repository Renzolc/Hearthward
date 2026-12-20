// Hearthward 0.53.0: the Hunter's Totem's spot round the camp foundation (src/TotemSlotMath.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/PlinthMath.h"
#include "../src/TotemSlotMath.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace HW;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
// the slot spots nearest the front right (src/Slots.inl; radii as Foundation.inl TotemPieceR)
static const std::vector<TotemSlot::Circle> kNear{
    { 250, -590, 60 },   // chopping block
    { 700, -420, 110 },  // weapon rack
    { 560, -160, 110 },  // smithing workbench
    { 860, -280, 170 },  // planters
    { 480, -330, 70 },   // decor
    { 330, -300, 40 },   // lights
    { -420, -720, 60 },  // training dummy
    { 0, -420, 110 },    // long bench
};
static void Ring(std::vector<TotemSlot::Circle>& v, float r, int n, float off, bool skipFront)
{
    for (int k = 0; k < n; ++k) {
        const float deg = off + 360.0f * k / n;
        if (skipFront && std::abs(std::remainder(deg - 180.0f, 360.0f)) < 1.0f) continue;
        const float a = deg * TotemSlot::kPi / 180.0f;
        v.push_back({ r * std::sin(a), r * std::cos(a), 110.0f });
    }
}
int main()
{
    auto pieces = kNear;
    Ring(pieces, 1500.0f, 12, 0.0f, true);  // the fence
    const float radii[3] = { 435.0f, 696.0f, 1044.0f };
    for (int s = 0; s < 3; ++s) {
        const float R = radii[s];
        const auto  pk = TotemSlot::Choose(R, 180.0f, Plinth::StairHalfW(R) + Plinth::kCheekW, Plinth::FootDist(R), pieces);
        std::printf("size %d: %.0f deg, (%.0f, %.0f), %.0f from the centre, clearance %.0f%s\n", s, pk.deg, pk.x, pk.y, std::hypot(pk.x, pk.y), pk.clear, pk.ok ? "" : " NOT OK");
        CHECK(pk.ok);
        CHECK(std::abs(pk.deg - 332.0f) <= 6.0f);  // the preferred spot is free at every size
        CHECK(pk.clear >= TotemSlot::kMinClear);
        // outside the foundation's wall: the footprint's inner edge past the outer face
        CHECK(std::hypot(pk.x, pk.y) - TotemSlot::kFrontY >= Plinth::OuterRadius(R) + 29.0f);
        // its front faces the camp (the totem's -y points at the centre)
        const float a = pk.deg * TotemSlot::kPi / 180.0f;
        CHECK(std::abs(-std::sin(a) * pk.x - std::cos(a) * pk.y + std::hypot(pk.x, pk.y)) < 0.5f);
        // the stair pieces are clear of it
        for (const auto& c : TotemSlot::StairPieces(180.0f, Plinth::StairHalfW(R) + Plinth::kCheekW, Plinth::FootDist(R))) {
            CHECK(std::hypot(pk.x - c.x, pk.y - c.y) - TotemSlot::kFootR - c.r >= TotemSlot::kMinClear);
        }
        // the stairs turned (they could not reach the ground at the front): the totem keeps its place relative to them
        const auto turned = TotemSlot::Choose(R, 90.0f, Plinth::StairHalfW(R) + Plinth::kCheekW, Plinth::FootDist(R), {});
        CHECK(turned.ok && std::abs(turned.deg - 242.0f) <= 6.0f);
        // a spot taken by a piece: the search moves on to a free angle
        std::vector<TotemSlot::Circle> blocked = pieces;
        blocked.push_back({ pk.x, pk.y, 100.0f });
        const auto moved = TotemSlot::Choose(R, 180.0f, Plinth::StairHalfW(R) + Plinth::kCheekW, Plinth::FootDist(R), blocked);
        CHECK(moved.ok && std::abs(std::remainder(moved.deg - pk.deg, 360.0f)) >= 4.0f && moved.clear >= TotemSlot::kMinClear);
        // never across the stairs
        CHECK(TotemSlot::StairClear(pk.x, pk.y, TotemSlot::kFootR, 180.0f, Plinth::StairHalfW(R) + Plinth::kCheekW, Plinth::FootDist(R)) > 100.0f);
    }
    // no raised foundation (the dirt pad): the preferred angle, the small camp's gap
    const auto pad = TotemSlot::Choose(435.0f, NAN, 0.0f, 0.0f, pieces);
    CHECK(pad.ok && std::abs(pad.deg - 332.0f) <= 6.0f);
    // the ground: the footing on the lowest ground under it; stones never more than 2 over theirs; the high side at most 40 in
    CHECK(std::abs(TotemSlot::BaseZ(100.0f, 104.0f, 101.0f) - 100.0f) < 1e-3f);
    CHECK(std::abs(TotemSlot::BaseZ(100.0f, 104.0f, 90.0f) - 92.0f) < 1e-3f);
    CHECK(std::abs(TotemSlot::BaseZ(100.0f, 160.0f, 40.0f) - 120.0f) < 1e-3f);
    CHECK(std::abs(TotemSlot::BaseZ(NAN, 50.0f, NAN) - 50.0f) < 1e-3f);
    if (fails) { return EXIT_FAILURE; }
    std::printf("test_totem_slot: all passed\n");
    return 0;
}

// Hearthward 0.53.10: the Hunter's Totem's stepped dais just north of the foundation (src/TotemSlotMath.h NorthTotem, DaisGround).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/PlinthMath.h"
#include "../src/TotemSlotMath.h"
#include <cmath>
#include <cstdio>
#include <limits>
using namespace HW;
static int fails = 0, n = 0;
#define CHECK(c) do { ++n; if (!(c)) { ++fails; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
int main()
{
    // the steps stack flush: skirt -> footing -> upper step -> the totem's footing, each 0.5 into the one under it
    CHECK(std::abs(TotemSlot::DaisSkirtZ() + TotemSlot::kDaisFootH - TotemSlot::DaisFootZ() - TotemSlot::kDaisOverlap) < 1e-4f);
    CHECK(std::abs(TotemSlot::DaisUpperZ() - (TotemSlot::DaisLedgeZ() - 0.5f)) < 1e-4f);
    CHECK(std::abs(TotemSlot::DaisTopZ() - 44.25f) < 1e-3f && std::abs(TotemSlot::DaisLedgeZ() - 25.25f) < 1e-3f);
    CHECK(TotemSlot::kDaisTopR >= std::hypot(76.0f, 54.0f));  // the totem's 152 x 104 footprint fits the upper step
    CHECK(TotemSlot::kDressR >= TotemSlot::kDaisR);
    for (const float R : { 435.0f, 696.0f, 1044.0f }) {
        for (const float stairs : { 180.0f, 90.0f, 250.0f, std::numeric_limits<float>::quiet_NaN() }) {
            const auto  p = TotemSlot::NorthTotem(R, stairs);
            const float d = std::hypot(p.x, p.y);
            // fully outside the foundation's outer wall (the timber ring's face) and close to it
            CHECK(d - TotemSlot::kDaisR >= Plinth::OuterRadius(R) + 15.9f);
            CHECK(d - TotemSlot::kDaisR <= Plinth::OuterRadius(R) + 24.0f);
            CHECK(d - TotemSlot::kDaisR > Plinth::InnerRadius(R));  // never on the floor (0.53.6-0.53.9)
            // north: straight across from the stairs; its yaw is its angle, so its front faces the camp centre
            const float want = std::isfinite(stairs) ? std::fmod(stairs + 180.0f, 360.0f) : 0.0f;
            CHECK(std::abs(std::remainder(p.deg - want, 360.0f)) < 0.01f);
            const float a = p.deg * TotemSlot::kPi / 180.0f;
            CHECK(std::abs(p.x - d * std::sin(a)) < 0.01f && std::abs(p.y - d * std::cos(a)) < 0.01f);
            if (std::isfinite(stairs)) {
                const float side = Plinth::StairHalfW(R) + Plinth::kCheekW, foot = Plinth::FootDist(R);
                // straight behind the camp from the stairs (TotemSlot::StairClear runs the corridor through the centre, so it is not used here)
                const float sa = stairs * TotemSlot::kPi / 180.0f;
                CHECK(p.x * std::sin(sa) + p.y * std::cos(sa) < -(Plinth::OuterRadius(R) + TotemSlot::kNorthGap));
                for (const auto& c : TotemSlot::StairPieces(stairs, side, foot)) {
                    CHECK(std::hypot(c.x - p.x, c.y - p.y) - c.r - TotemSlot::kDressR > 100.0f);
                }
            }
            // the Missive Board (west edge, on the floor) is far from it
            const auto b = TotemSlot::EdgeBoard(Plinth::InnerRadius(R), stairs);
            CHECK(std::hypot(b.x - p.x, b.y - p.y) > TotemSlot::kDressR + TotemSlot::kBoardR);
        }
    }
    // the ground: never hangs on the lowest ground, buried at most kDaisMaxBury on the high side, the skirt covers the low side
    for (float lo = -50.0f; lo <= 50.0f; lo += 5.0f) {
        for (float rise = 0.0f; rise <= 49.0f; rise += 0.5f) {
            const float hi = lo + rise, g = TotemSlot::DaisGround(lo, hi);
            const float bottom = g + TotemSlot::DaisFootZ(), skirt = g + TotemSlot::DaisSkirtZ();
            CHECK(bottom <= lo + 1e-3f || skirt <= lo + 1e-3f);          // the stand reaches the lowest ground: never floats
            CHECK(hi - bottom <= TotemSlot::kDaisMaxBury + 1e-3f || rise <= 20.0f + 1e-3f);
            CHECK(g + TotemSlot::DaisLedgeZ() >= hi + 1.0f);             // the ledge (and its skulls and candles) above the highest ground
            CHECK(bottom <= lo - TotemSlot::kDaisSink + 1e-3f || rise > 20.0f);  // on level-ish ground the footing is set 4 in, no hairline gap
        }
    }
    CHECK(TotemSlot::DaisGround(std::numeric_limits<float>::quiet_NaN(), 12.0f) == 12.0f);
    CHECK(TotemSlot::DaisGround(7.0f, std::numeric_limits<float>::quiet_NaN()) == 7.0f);
    std::printf("test_totem_dais: %d check(s), %s\n", n, fails ? "FAILED" : "all checks passed");
    return fails ? 1 : 0;
}


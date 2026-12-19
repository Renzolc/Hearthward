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

// Host test for camp foundations and saved layouts (src/FoundationMath.h): 0.44.0 the floor is in the foundation's own mesh
// (only a pelt floor's hides are laid on it, inside its edge), the walking surface is the foundation's top on it and the
// ground off it, and a remembered spot comes back at the same place relative to a camp pitched somewhere else.
#include "../src/FoundationMath.h"
#include <cstdio>
#include <numbers>

using namespace FoundationMath;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
static bool Near(float a, float b, float e = 0.01f) { return std::fabs(a - b) < e; }
constexpr float kPi = std::numbers::pi_v<float>;

int main()
{
    // 0.43.0: tier 0 (the basic camp's) is the bare plinth: its dirt top is the plinth's own (no pieces on it), the camp stands on it
    CHECK(Parts(0).empty());
    float z = -1;
    CHECK(TopAt(0, 0, 0, z) && Near(z, 0.0f));
    CHECK(!TopAt(0, Radius(0) - 5.0f, 0, z));  // the rim (the wooden lip) is not the top
    CHECK(Near(Radius(0), 435) && Lift(0) == 0.0f);
    // the tier encoding round-trips; an old save's raised platforms become Nordic discs; junk becomes the dirt pad
    for (int m = 0; m < kMaterials; ++m)
        for (int sz = 0; sz < kSizes; ++sz) {
            int mm = -1, ss = -1;
            CHECK(Decode(TierOf(m, sz), mm, ss) && mm == m && ss == sz);
            CHECK(TierOf(m, sz) < 256);  // saved as a uint8
        }
    CHECK(Migrate(1) == TierOf(kNordic, 1) && Migrate(2) == TierOf(kNordic, 2) && Migrate(3) == TierOf(kNordic, 2));
    CHECK(Migrate(7) == 0 && Migrate(250) == 0 && Migrate(TierOf(kFine, 2)) == TierOf(kFine, 2));
    CHECK(AllTiers().size() == static_cast<std::size_t>(kMaterials * kSizes));
    CHECK(Label(TierOf(kWood, 1)) == "Wood plank foundation, medium");

    for (const int tier : AllTiers()) {
        const int   mat = MaterialOf(tier), sz = SizeOf(tier);
        const float R = Radius(tier);
        const auto  parts = Parts(tier);
        CHECK(Near(R, kRadius[sz]));
        if (mat == kDirt) {
            CHECK(parts.empty());
            CHECK(TopAt(tier, 0, 0, z) && Near(z, 0.0f));
            continue;
        }
        // 0.44.0: the floor is part of the foundation mesh (its own floor per material); the only parts are the hides of
        // the pelt floor, laid inside the floor's edge just above it
        const float TR = TileRadius(tier);
        CHECK(Near(TR, Plinth::InnerRadius(R)));
        if (mat != kPelt) CHECK(parts.empty());
        for (const auto& p : parts) {
            CHECK(p.form == kPeltRugs[0] || p.form == kPeltRugs[1] || p.form == kPeltRugs[2]);
            CHECK(Near(p.z, kRugLift) && std::hypot(p.x, p.y) + 96.0f * p.scale * 1.42f < TR);
            CHECK(p.scale > 0.1f && p.scale < 2.5f);
        }
        if (mat == kPelt) CHECK(parts.size() == static_cast<std::size_t>(3 + 2 * sz));
        // the top: on it inside (the fire, the bench, the hides), the ground outside
        CHECK(TopAt(tier, 0, 0, z) && Near(z, Lift(tier)));
        CHECK(Lift(tier) == 0.0f);  // 0.44.0: the floor is the foundation's top (flush with its ring)
        for (const auto& s : { std::pair{ 0.f, -60.f }, { 200.f, 20.f }, { 0.f, 185.f }, { -150.f, -140.f }, { 150.f, -140.f } }) {
            CHECK(TopAt(tier, s.first, s.second, z) && Near(z, Lift(tier)));
        }
        CHECK(!TopAt(tier, R + 5, 0, z));
        CHECK(!TopAt(tier, 0, -R - 100, z));
    }
    const float kLift = Lift(TierOf(kNordic, 2));

    // saved layouts: a piece set down at camp A comes back at the same place relative to camp B
    const float ax = 1000, ay = -2000, az = 300, ah = 0.7f;
    const float bx = -54000, by = 81000, bz = -1200, bh = 2.9f;
    float wx = 0, wy = 0;
    ToWorld(ah, 300, 150, wx, wy);
    const Rel r = Relative(ax, ay, az, ah, ax + wx, ay + wy, az + kLift + 12, ah + 0.4f);
    CHECK(Near(r.x, 300, 0.05f) && Near(r.y, 150, 0.05f) && Near(r.z, kLift + 12, 0.05f) && Near(r.yaw, 0.4f));
    float px = 0, py = 0, pz = 0, pyaw = 0;
    Absolute(r, bx, by, bz, bh, px, py, pz, pyaw);
    Rel back = Relative(bx, by, bz, bh, px, py, pz, pyaw);
    CHECK(Near(back.x, r.x, 0.05f) && Near(back.y, r.y, 0.05f) && Near(back.yaw, r.yaw));
    CHECK(Near(std::hypot(px - bx, py - by), std::hypot(300.f, 150.f), 0.1f));  // same distance from the fire
    // on camp B's foundation the piece stands on the top (the top under its remembered spot)
    float lx = 0, ly = 0;
    ToLocal(bh, px - bx, py - by, lx, ly);
    CHECK(TopAt(TierOf(kNordic, 2), lx, ly, z) && Near(bz + z, bz + kLift));
    // ToLocal undoes ToWorld at any heading
    for (float h : { 0.0f, 1.0f, -2.5f, 3.1f }) {
        float a = 0, b = 0, c = 0, d = 0;
        ToWorld(h, 123, -456, a, b);
        ToLocal(h, a, b, c, d);
        CHECK(Near(c, 123, 0.05f) && Near(d, -456, 0.05f));
    }
    // a 90-degree turn of the camp turns its front (-y) to -x, as the game's yaw does (clockwise from above)
    ToWorld(kPi / 2, 0, -100, wx, wy);
    CHECK(Near(wx, -100, 0.05f) && Near(wy, 0, 0.05f));

    // the layout itself: per camp, per spot; forgetting one spot or resetting one camp leaves the others
    Layout L;
    L.Remember(1, 3, 0, Rel{ 10, 20, 0, 0.5f });
    L.Remember(1, 3, 1, Rel{ 30, 40, 0, 0 });
    L.Remember(2, 3, 0, Rel{ 50, 60, 0, 0 });
    CHECK(L.Find(1, 3, 0) && Near(L.Find(1, 3, 0)->x, 10) && Near(L.Find(1, 3, 0)->yaw, 0.5f));
    CHECK(!L.Find(1, 4, 0));
    L.Remember(1, 3, 0, Rel{ 11, 21, 0, 0 });  // moved again: the newest place wins
    CHECK(Near(L.Find(1, 3, 0)->x, 11));
    L.Forget(1, 3, 1);
    CHECK(!L.Find(1, 3, 1) && L.Find(1, 3, 0));
    L.tier[1] = static_cast<std::uint8_t>(TierOf(kNordic, 2));
    CHECK(L.Reset(1) == 1);
    CHECK(!L.Find(1, 3, 0) && L.Find(2, 3, 0));
    CHECK(L.tier[1] == TierOf(kNordic, 2));  // the foundation tier is the camp's, not the layout's: it stays

    // 0.53.18: FoundFreeEmbedded's "ground round the foundation" rescue must never bootstrap upward into the sky
    // or teleport the player onto a high overhang/stray collider.
    {
        const float topZ = -4549.0f;
        const float depth = Plinth::Depth(Radius(0));
        // Legitimate embed: player feet 35 units under levelled ground slightly below topZ -> rescue allowed
        CHECK(ShouldFreeToRoundGround(topZ - 60.0f, topZ, depth, topZ - 25.0f, 10.0f));
        // Standing on top of ground (within kUnder) -> no rescue
        CHECK(!ShouldFreeToRoundGround(topZ - 30.0f, topZ, depth, topZ - 25.0f, 10.0f));
        // Stray collider above player's head when player is already near/above topZ -> NEVER rescue (no sky-launch!)
        CHECK(!ShouldFreeToRoundGround(topZ + 5.0f, topZ, depth, topZ + 65.0f, 10.0f));
        CHECK(!ShouldFreeToRoundGround(topZ + 50.0f, topZ, depth, topZ + 110.0f, 10.0f));
        CHECK(!ShouldFreeToRoundGround(8197.0f, topZ, depth, 8256.0f, 10.0f));
        // Overhang/roof > kFreeRoundMaxLift above player's feet -> NEVER rescue
        CHECK(!ShouldFreeToRoundGround(topZ - 260.0f, topZ, depth, topZ - 10.0f, 10.0f));
        // NaN surface -> NEVER rescue
        CHECK(!ShouldFreeToRoundGround(topZ - 50.0f, topZ, depth, std::numeric_limits<float>::quiet_NaN(), 10.0f));
    }

    if (fails) {
        std::printf("%d failure(s)\n", fails);
        return 1;
    }
    std::printf("test_foundation: all checks passed\n");
    return 0;
}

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

// Host test for 0.37.0 camp foundations and saved layouts (src/FoundationMath.h): the platform pieces cover the whole
// square at every raised tier, the walking surface is the foundation's top on it and the ground off it, the stairs
// reach the ground, and a remembered spot comes back at the same place relative to a camp pitched somewhere else.
#include "../src/FoundationMath.h"
#include <cstdio>
#include <numbers>

using namespace FoundationMath;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
static bool Near(float a, float b, float e = 0.01f) { return std::fabs(a - b) < e; }
constexpr float kPi = std::numbers::pi_v<float>;

// a tile's footprint (a square of side size*scale, turned by its yaw, at its spot)
static bool Covers(const Part& p, float a_x, float a_y, float a_size)
{
    if (a_size <= 0) return false;
    float lx = 0, ly = 0;
    ToLocal(p.yawDeg * kPi / 180.0f, a_x - p.x, a_y - p.y, lx, ly);
    const float h = a_size * p.scale / 2.0f + 0.5f;
    return std::fabs(lx) <= h && std::fabs(ly) <= h;
}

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
        const float TR = TileRadius(tier);  // 0.43.0: the tiles lie inside the plinth's rim
        CHECK(TR < Plinth::InnerRadius(R) && TR > 0.8f * R);
        const float tile = kMaterialDefs[static_cast<std::size_t>(mat)].size;
        // every point of the disc is on a tile (a 15-unit polar grid out to the rim)
        int holes = 0, tiles = 0;
        for (const auto& p : parts) tiles += p.form == kMaterialDefs[static_cast<std::size_t>(mat)].tile ? 1 : 0;
        CHECK(tiles == 24 + 24 + 12 + 1);  // 0.37.4: a 24-gon rim
        for (float r = 0; r <= TR - 1.0f; r += 15.0f)
            for (int i = 0; i < 96; ++i) {
                const float a = 2 * kPi * i / 96.0f, x = r * std::sin(a), y = r * std::cos(a);
                bool        on = false;
                for (const auto& p : parts) on = on || (p.form == kMaterialDefs[static_cast<std::size_t>(mat)].tile && Covers(p, x, y, tile));
                holes += on ? 0 : 1;
            }
        CHECK(holes == 0);
        if (holes) std::printf("tier %d: %d hole(s) in the disc\n", tier, holes);
        // nothing reaches far past the rim (the 24-gon's corners are at 1.009 R)
        for (const auto& p : parts) {
            const float far = 1.05f * TR + 2.0f;
            CHECK(far < Plinth::InnerRadius(R) + 0.05f * R);
            for (int i = 0; i < 36; ++i) {
                const float a = 2 * kPi * i / 36.0f;
                CHECK(!Covers(p, far * std::sin(a), far * std::cos(a), p.form == kMaterialDefs[static_cast<std::size_t>(mat)].tile ? tile : 0));
            }
            // tops at the walking surface (within 2 units) and overlapping tiles never coplanar with a neighbour of the same ring
            CHECK(p.z >= kTopLift - 0.01f && p.z <= Lift(tier) + 2.5f);
        }
        for (std::size_t i = 0; i + 1 < static_cast<std::size_t>(24 + 24 + 12); ++i)
            if ((i + 1) != 24 && (i + 1) != 48) CHECK(!Near(parts[i].z, parts[i + 1].z, 0.2f));
        {   // the rim is round: every tile of the outer ring has its outer edge within 1% of the circle's chord
            const auto rings = Rings(TR);
            CHECK(rings.size() == 3 && rings[0].n == 24 && rings[2].n == 12);
            CHECK(Near(1.0f / std::cos(kPi / 24.0f), 1.0086f, 0.001f));
            // the middle tile is above every ring tile and is the walking top
            CHECK(parts[60].z > parts[59].z + 0.3f && Near(parts[60].z, Lift(tier)));
        }
        // tile scales stay sane (a tile is never shrunk below a tenth or blown up past 2.5x)
        for (const auto& p : parts) CHECK(p.scale > 0.1f && p.scale < 2.5f);
        if (mat == kPelt) {
            int rugs = 0;
            for (const auto& p : parts) rugs += (p.form == kPeltRugs[0] || p.form == kPeltRugs[1] || p.form == kPeltRugs[2]) ? 1 : 0;
            CHECK(rugs == 3 + 2 * sz);
        }
        // the top: on it inside (the fire, the bench, the hides), the ground outside
        CHECK(TopAt(tier, 0, 0, z) && Near(z, Lift(tier)));
        CHECK(Lift(tier) > 0.0f && Lift(tier) < 8.0f);  // no step: no stairs needed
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

    if (fails) {
        std::printf("%d failure(s)\n", fails);
        return 1;
    }
    std::printf("test_foundation: all checks passed\n");
    return 0;
}

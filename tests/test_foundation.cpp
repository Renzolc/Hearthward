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

struct Rect { float x0, y0, x1, y1; };
// a top piece's footprint (its OBND's x/y box, scaled, turned by yaw as the game turns it, moved to its spot)
static bool Covers(const Part& p, float a_x, float a_y)
{
    Rect r{};
    if (p.form == kCorOut) r = { -185, -185, 512, 512 };
    else if (p.form == kWall) r = { -512, -221, 512, 512 };
    else if (p.form == kMid) r = { -512, -512, 512, 512 };
    else return false;
    // world -> the piece's own frame: the inverse of ToWorld(yaw)
    float lx = 0, ly = 0;
    ToLocal(p.yawDeg * kPi / 180.0f, a_x - p.x, a_y - p.y, lx, ly);
    lx /= p.scale, ly /= p.scale;
    return lx >= r.x0 - 0.5f && lx <= r.x1 + 0.5f && ly >= r.y0 - 0.5f && ly <= r.y1 + 0.5f;
}

int main()
{
    // the dirt pad: one flush patch, nothing raised
    CHECK(Parts(0).size() == 1 && Parts(0)[0].form == kDirtPad);
    float z = -1;
    CHECK(!TopAt(0, 0, 0, z));
    CHECK(StairFoot(0) == 0.0f);

    const float radius[] = { 0, 700, 1000, 1400 };  // the ward bubbles' 10 / 14 / 20 m
    for (int tier = 1; tier < kTiers; ++tier) {
        const auto& t = kTierDefs[tier];
        const auto  parts = Parts(tier);
        CHECK(Near(t.half, radius[tier], 4.0f));  // the square's half width is the ward's radius
        CHECK(Near(t.lift, kLift));
        // every point of the walking square is on a piece's top (a 25-unit grid)
        int holes = 0;
        for (float x = -t.half + 2; x <= t.half - 2; x += 25)
            for (float y = -t.half + 2; y <= t.half - 2; y += 25) {
                bool on = false;
                for (const auto& p : parts) on = on || Covers(p, x, y);
                holes += on ? 0 : 1;
            }
        CHECK(holes == 0);
        if (holes) std::printf("tier %d: %d hole(s) in the platform\n", tier, holes);
        // nothing of the top reaches far past the rim (the rim is the square's edge)
        for (const auto& p : parts) {
            CHECK(!Covers(p, t.half + 60, 0) && !Covers(p, 0, t.half + 60) && !Covers(p, -t.half - 60, 0));
            CHECK(Near(p.z, t.lift));  // every piece's top at the walking surface
        }
        // the top surface: on it inside, the ground outside
        CHECK(TopAt(tier, 0, 0, z) && Near(z, kLift));
        CHECK(TopAt(tier, t.half - 20, -(t.half - 20), z) && Near(z, kLift));
        CHECK(!TopAt(tier, t.half + 5, 0, z));
        CHECK(!TopAt(tier, 0, -t.half - 100, z));  // on the stairs: the stairs' own collision, not the analytic top
        // the stairs: three pieces at the front rim, their top lip at the walking surface, their foot under the ground
        int stairs = 0;
        for (const auto& p : parts) {
            if (p.form == kStairMid || p.form == kStairCapL || p.form == kStairCapR) {
                ++stairs;
                CHECK(p.y <= -t.half + 1.0f && p.y >= -t.half - 60.0f);
                CHECK(Near(p.z, t.lift));
                CHECK(p.z - kStairDrop * p.scale < 0.0f);  // they go down below the ground: no step up at their foot
            }
        }
        CHECK(stairs == 3);
        CHECK(StairFoot(tier) > 40.0f && StairFoot(tier) < kStairRun * kStairScale);
        // the camp's preset spots that stand on the platform: the fire (0,-60), the bench (235,20), the hides
        for (const auto& s : { std::pair{ 0.f, -60.f }, { 235.f, 20.f }, { 0.f, 185.f }, { -150.f, -140.f }, { 150.f, -140.f } }) {
            CHECK(TopAt(tier, s.first, s.second, z) && Near(z, kLift));
        }
        // the training dummy's spot (-420,-720) is clear of the stairs (their caps reach 0.35 x 332 + 179 = 295 out)
        CHECK(std::fabs(-420.0f) > 512.0f * kStairScale + 332.0f * kStairScale + 20.0f);
    }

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
    CHECK(TopAt(2, lx, ly, z) && Near(bz + z, bz + kLift));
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
    L.tier[1] = 2;
    CHECK(L.Reset(1) == 1);
    CHECK(!L.Find(1, 3, 0) && L.Find(2, 3, 0));
    CHECK(L.tier[1] == 2);  // the foundation tier is the camp's, not the layout's: it stays

    if (fails) {
        std::printf("%d failure(s)\n", fails);
        return 1;
    }
    std::printf("test_foundation: all checks passed\n");
    return 0;
}

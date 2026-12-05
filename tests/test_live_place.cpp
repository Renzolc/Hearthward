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

// Host test for 0.32.0 live placement: overlap, stacking, actors, tilt, snap, wheel, verdict, aim point.
#include "../src/LivePlace.h"
#include <cstdio>

using namespace LivePlace;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
static bool Near(float a, float b, float e = 0.01f) { return std::fabs(a - b) < e; }

int main()
{
    const Box chest{ 0, 0, 0, -40, 40, -25, 25, 0, 60 };
    Box       b = chest;
    b.x = 70;  // 70 apart, half widths 40+40: overlap
    CHECK(FootprintsOverlap(chest, b));
    b.x = 85;  // 85 apart: clear
    CHECK(!FootprintsOverlap(chest, b));
    b.x = 85, b.yaw = kPi / 2;  // turned 90: its half width along x is now 25: clear by more
    CHECK(!FootprintsOverlap(chest, b));
    b.x = 60, b.y = 0, b.yaw = kPi / 4;  // turned 45 degrees: corner reaches back to 60 - 46 = 14 < 40
    CHECK(FootprintsOverlap(chest, b));
    b = chest, b.x = 78.5f;  // touching within the 2-unit give each side
    CHECK(!FootprintsOverlap(chest, b));
    // stacking and thin pieces
    Box top = chest;
    top.zLo = 58, top.zHi = 90;  // stands on the chest's lid
    CHECK(!Blocks(top, chest));
    Box rug{ 0, 0, 0.3f, -80, 80, -60, 60, 0, 3 };
    CHECK(!Blocks(chest, rug));
    Box beside = chest;
    beside.x = 30;
    CHECK(Blocks(beside, chest));
    // actors
    CHECK(ActorInside(chest, 50, 0, 0));    // 28 radius reaches x = 40
    CHECK(!ActorInside(chest, 75, 0, 0));
    CHECK(!ActorInside(chest, 0, 0, 200));  // standing above it
    // slope
    CHECK(Near(SlopeDeg(1.0f), 0.0f));
    CHECK(Near(SlopeDeg(std::cos(40.0f * kPi / 180.0f)), 40.0f, 0.05f));
    // tilt: a slope rising to the north (normal leans south, -y) under a piece facing north leans it forward only;
    // under a piece facing east it leans sideways only; capped
    {
        const float a = 10.0f * kPi / 180.0f;
        const auto  t = TiltFor(0.0f, -std::sin(a), std::cos(a), 0.0f, 20.0f);
        CHECK(Near(std::fabs(t.x), a, 0.001f) && Near(t.y, 0.0f, 0.001f));
        const auto e = TiltFor(0.0f, -std::sin(a), std::cos(a), kPi / 2, 20.0f);
        CHECK(Near(e.x, 0.0f, 0.001f) && Near(std::fabs(e.y), a, 0.001f));
        const float s = 40.0f * kPi / 180.0f;
        const auto  c = TiltFor(std::sin(s), 0.0f, std::cos(s), 0.0f, 20.0f);
        CHECK(Near(std::fabs(c.y), 20.0f * kPi / 180.0f, 0.001f));
        const auto f = TiltFor(0.0f, -std::sin(a), std::cos(a), 0.0f, 20.0f, -1.0f, 1.0f);
        CHECK(Near(f.x, -t.x, 0.0001f));
        CHECK(Near(TiltFor(0, 0, 1, 1.0f, 20).x, 0.0f) && Near(TiltFor(0, 0, 1, 1.0f, 20).y, 0.0f));
    }
    // snap
    CHECK(Near(SnapGrid(47.0f, 32.0f), 32.0f) && Near(SnapGrid(49.0f, 32.0f), 64.0f) && Near(SnapGrid(49.0f, 0.0f), 49.0f));
    CHECK(Near(SnapAngle(0.30f, 15.0f), 15.0f * kPi / 180.0f, 0.0001f) && Near(SnapAngle(0.30f, 0.0f), 0.30f));
    // wheel
    CHECK(WheelMode(false, false, false) == Wheel::kTurn && WheelMode(true, false, false) == Wheel::kTurnFine && WheelMode(true, true, false) == Wheel::kDistance &&
          WheelMode(false, false, true) == Wheel::kHeight);
    {
        HeldState s;
        ApplyWheel(s, Wheel::kTurn, 1, 15, 1);
        CHECK(Near(s.yawOff, 15.0f * kPi / 180.0f, 0.0001f));
        ApplyWheel(s, Wheel::kTurnFine, -1, 15, 1);
        CHECK(Near(s.yawOff, 14.0f * kPi / 180.0f, 0.0001f));
        for (int i = 0; i < 100; ++i) {
            ApplyWheel(s, Wheel::kDistance, 1, 15, 1);
            ApplyWheel(s, Wheel::kHeight, -1, 15, 1);
        }
        CHECK(Near(s.dist, 800.0f) && Near(s.raise, 0.0f));
    }
    // verdict priority
    {
        FitInput in;
        CHECK(Judge(in) == Fit::kOk);
        in.overlap = true;
        CHECK(Judge(in) == Fit::kOverlap);
        in.actor = true;
        CHECK(Judge(in) == Fit::kActor);
        in.slopeDeg = 50;
        CHECK(Judge(in) == Fit::kSlope);
        in.raised = true;
        CHECK(Judge(in) == Fit::kActor);
        in.hasWater = true, in.waterZ = 10, in.bottomZ = 0;
        CHECK(Judge(in) == Fit::kWater);
        in.inReach = false;
        CHECK(Judge(in) == Fit::kTooFar);
        in.surface = false;
        CHECK(Judge(in) == Fit::kNoSurface);
    }
    // aim: camera 200 behind the player looking north and slightly down; reach 180 in front of the player
    {
        const float dz = -0.2f, dy = std::sqrt(1 - dz * dz);
        const auto  far = AimPoint(0, -200, 150, 0, dy, dz, 0, 0, 180, false, 0);
        CHECK(Near(far.x, 0.0f, 0.01f) && Near(far.y, 180.0f, 0.5f) && !far.onHit);
        const auto hit = AimPoint(0, -200, 150, 0, dy, dz, 0, 0, 180, true, 300.0f);  // the ground at t 300: y = -200 + 294 = 94
        CHECK(hit.onHit && Near(hit.y, -200.0f + 300.0f * dy, 0.01f));
        const auto close = AimPoint(0, -200, 150, 0, dy, dz, 0, 0, 180, true, 150.0f);  // hit 53 behind... pushed out to 60 in front
        CHECK(!close.onHit && Near(close.x, 0.0f, 0.01f) && Near(close.y, 60.0f, 0.01f));
    }
    // 0.32.1 hold: floats 200 in front of the camera; a floor hit at 150 takes it; a wall at 150 pulls it back 30
    {
        const auto fl = HoldPoint(0, 0, 100, 0, 1, 0, 200, false, 0, 0, 30);
        CHECK(!fl.onHit && Near(fl.y, 200.0f) && Near(fl.z, 100.0f));
        const auto fh = HoldPoint(0, 0, 100, 0, 1, 0, 200, true, 150, 1.0f, 30);
        CHECK(fh.onHit && !fh.wall && Near(fh.y, 150.0f));
        const auto fw = HoldPoint(0, 0, 100, 0, 1, 0, 200, true, 150, 0.0f, 30);
        CHECK(fw.onHit && fw.wall && Near(fw.y, 120.0f));
        const auto past = HoldPoint(0, 0, 100, 0, 1, 0, 200, true, 250, 1.0f, 30);  // the hit is beyond the hold distance
        CHECK(!past.onHit && Near(past.y, 200.0f));
        CHECK(Drops(130, 0, 150) && !Drops(160, 0, 150) && Drops(-5, 0, 150));
        CHECK(Near(SmoothFactor(0, 18), 0.0f) && SmoothFactor(1.0f / 60, 18) > 0.2f && SmoothFactor(1.0f / 60, 18) < 0.3f && Near(SmoothFactor(0.5f, 0), 1.0f));
        // two 120 fps frames come out where one 60 fps frame does
        const float a = SmoothFactor(1.0f / 120, 18), two = 1 - (1 - a) * (1 - a);
        CHECK(Near(two, SmoothFactor(1.0f / 60, 18), 1e-4f));
        CHECK(Near(LerpAngle(3.0f, -3.0f, 0.5f), 3.0f + (2 * kPi - 6.0f) * 0.5f, 1e-3f));  // the short way round
        CHECK(Near(WrapPi(3 * kPi), kPi, 1e-3f) || Near(WrapPi(3 * kPi), -kPi, 1e-3f));
    }
    // 0.32.1 edge snap: a crate 6 units right of a chest, turned 5 degrees, slides flush and squares up
    {
        const Box chestB{ 0, 0, 0, -40, 40, -25, 25, 0, 60 };
        Box       crate{ 86, 3, 5.0f * kPi / 180.0f, -40, 40, -25, 25, 0, 60 };
        const auto e = EdgeSnap(crate, chestB, 12, 10);
        CHECK(e.ok && Near(e.yaw, 0.0f, 1e-4f) && Near(e.x, 80.0f, 0.01f) && Near(e.y, 0.0f, 0.01f));  // side edge lined up too
        crate.yaw = 30.0f * kPi / 180.0f;  // too far off square
        CHECK(!EdgeSnap(crate, chestB, 12, 10).ok);
        crate.yaw = 0, crate.x = 120;  // too far away
        CHECK(!EdgeSnap(crate, chestB, 12, 10).ok);
        crate.x = 76, crate.y = 15;  // overlapping 4: pushed out; side 15 off: not lined up
        const auto o = EdgeSnap(crate, chestB, 12, 10);
        CHECK(o.ok && Near(o.x, 80.0f, 0.01f) && Near(o.y, 15.0f, 0.01f));
        crate = { 0, 70, kPi / 2 + 0.05f, -40, 40, -25, 25, 0, 60 };  // turned 90: its 40 half width now runs along y
        const auto t = EdgeSnap(crate, chestB, 12, 10);
        CHECK(t.ok && Near(t.y, 65.0f, 0.01f) && Near(t.yaw, kPi / 2, 1e-4f));
    }
    // 0.32.2 free placement: overlap, people, slope, water, floating are all fine; only reach is refused
    {
        FitInput in;
        in.free = true;
        in.overlap = true, in.actor = true, in.surface = false, in.slopeDeg = 80, in.hasWater = true, in.waterZ = 100, in.bottomZ = 0;
        CHECK(Judge(in) == Fit::kOk);
        in.inReach = false;
        CHECK(Judge(in) == Fit::kTooFar);
        HeldState hs{ 0, 180, 0 };
        for (int i = 0; i < 100; ++i) {
            ApplyWheel(hs, Wheel::kHeight, -1, 15, 1, 20, 4, -300);
        }
        CHECK(Near(hs.raise, -300.0f));  // sinks down to the limit
        HeldState h0{ 0, 180, 0 };
        ApplyWheel(h0, Wheel::kHeight, -1, 15, 1);
        CHECK(Near(h0.raise, 0.0f));  // without free placement it stops at the surface
    }
    if (fails == 0) {
        std::printf("live place: all checks passed\n");
    }
    return fails ? 1 : 0;
}

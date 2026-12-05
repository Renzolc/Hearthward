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

// Host test for 0.31.6: footprint/rotation, model-path classes (a swapped base keeps its model), key dedupe, kit hand-back.
#include "../src/PlacementMath.h"
#include <cstdio>

using namespace PlacementMath;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main()
{
    const float kPi = 3.14159265f;
    // yaw round trip: world offset -> local -> back
    for (float yaw : { 0.0f, 0.5f, 1.0978f, 2.5f, -1.2f, kPi }) {
        const auto w = ToWorldOffset(yaw, 120.0f, -45.0f);
        const auto l = ToLocalFrame(yaw, w.x, w.y);
        CHECK(std::fabs(l.x - 120.0f) < 0.01f && std::fabs(l.y + 45.0f) < 0.01f);
    }
    // Skyrim: yaw 90 degrees turns local +y (forward) toward world +x (east)
    { const auto w = ToWorldOffset(kPi / 2, 0.0f, 100.0f); CHECK(std::fabs(w.x - 100.0f) < 0.01f && std::fabs(w.y) < 0.01f); }

    // The rock slab (RockShelf01 bounds -393,-519,-36 .. 333,583,18; yaw 62.9 deg, origin 11218,1329) against the camp
    // disks of Dec 4 and Dec 5: both touch it
    const float yaw = 62.9f * kPi / 180.0f;
    CHECK(FootprintTouchesDisk(11218, 1329, yaw, -393, 333, -519, 583, 11249, 1434, 300));
    CHECK(FootprintTouchesDisk(11218, 1329, yaw, -393, 333, -519, 583, 11583, 1460, 300));
    // a long thin slab turned 90 degrees: the old (forward) turn put its footprint on the wrong side
    // slab 1000 long on its local y axis at the origin, turned east: it lies along world +x
    CHECK(FootprintTouchesDisk(0, 0, kPi / 2, -50, 50, 0, 1000, 800, 0, 100));
    CHECK(!FootprintTouchesDisk(0, 0, kPi / 2, -50, 50, 0, 1000, -800, 0, 100));
    CHECK(!FootprintTouchesDisk(0, 0, kPi / 2, -50, 50, 0, 1000, 0, 800, 100));
    // centre outside the radius but bounds overlapping the disk: still touches
    CHECK(FootprintTouchesDisk(0, 0, 0, -400, 400, -400, 400, 500, 0, 150));
    CHECK(!FootprintTouchesDisk(0, 0, 0, -400, 400, -400, 400, 700, 0, 150));

    // models
    CHECK(IsRockLike("Landscape\\Rocks\\RockShelf01.nif"));
    CHECK(IsRockLike("landscape\\rocks\\boulder02.nif"));
    CHECK(IsRockLike("Landscape\\Plants\\Fern01.nif"));
    CHECK(!IsRockLike("Architecture\\Whiterun\\WRWall01.nif"));
    CHECK(!IsRockLike("Dungeons\\Caves\\CaveFloor01.nif"));
    CHECK(!IsRockLike("Landscape\\Mountains\\MountainSlab01.nif"));
    CHECK(!IsRockLike("Landscape\\Cliffs\\Cliff01.nif"));
    CHECK(!IsLandscapeScale("Landscape\\Rocks\\RockShelf01.nif"));
    CHECK(IsLandscapeScale("Landscape\\Mountains\\MountainSlab01.nif"));
    CHECK(IsLandscapeScale("landscape\\roads\\road01.nif"));
    CHECK(IsLandscapeScale("Landscape\\Glacier\\Glacier02.nif"));
    CHECK(IsMarkerOrFx("Markers\\XMarker.nif"));
    CHECK(IsMarkerOrFx("Effects\\FXFireSmall.nif"));
    CHECK(!IsMarkerOrFx("Landscape\\Rocks\\RockShelf01.nif"));
    // the same model whatever base FormID the ref has been swapped to: the decision depends on the path only
    for (unsigned base : { 0x3554Eu, 0xFE08287Au, 0x12345u }) { (void)base; CHECK(IsRockLike("Landscape\\Rocks\\RockShelf01.nif")); }

    // keys
    CHECK(WindowsScanCode(0x22) == 0x22);
    CHECK(WindowsScanCode(0xC9) == 0xE049);
    CHECK(WindowsScanCode(0xD3) == 0xE053);
    {
        KeyDedupe d;
        // sink only: always accepted
        CHECK(d.SinkAccept(0x22, 1000));
        CHECK(d.SinkAccept(0x22, 1100));          // a quick second press by the sink is a real press
        CHECK(!d.PollAccept(0x22, 1010));         // the poll edge of the same press: no second action
        // poll only (the sink never gets the key)
        CHECK(d.PollAccept(0x22, 5000));
        CHECK(!d.SinkAccept(0x22, 5100));         // a late sink event for a press the poll already sent
        CHECK(d.SinkAccept(0x22, 5600));          // the next press, 600 ms on
        CHECK(d.PollAccept(0x34, 7000));          // other keys are independent
        CHECK(d.PollAccept(0x22, 9000));
    }
    // kits
    {
        std::unordered_set<std::uint32_t> handled{ 0xFF000FD9 };
        std::vector<KitRef> c{ { 0xFF000FD9, 30.0f }, { 0xFF00099E, 90.0f }, { 0xFF0025CD, 200.0f } };
        const int pick = PickFreshKit(c, handled);
        CHECK(pick == 1);                                          // the nearest kit not handled before
        handled.insert(0xFF00099E);
        handled.insert(0xFF0025CD);
        CHECK(PickFreshKit(c, handled) == -1);                     // a second event: nothing new lies there
        CHECK(PickFreshKit({ { 0xFF000001, 700.0f } }, {}) == -1); // an old kit far away is not a drop
        CHECK(PickFreshKit({}, {}) == -1);
        CHECK(KitsToHandBack(true, true, 1) == 1);
        CHECK(KitsToHandBack(true, false, 1) == 0);                // a stale kit: no hand-back
        CHECK(KitsToHandBack(false, true, 1) == 0);                // the camp took the kit
        CHECK(KitsToHandBack(true, true, 3) == 3);
    }
    if (fails == 0) std::printf("placement math: all checks passed\n");
    return fails ? 1 : 0;
}

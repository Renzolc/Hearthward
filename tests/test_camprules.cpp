// Hearthward 0.42.0: where and when a camp can be pitched (src/CampRules.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/CampRules.h"
#include <cstdio>
using namespace HW::CampRules;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
static ActorView A(bool dead, bool ally, bool hostile, bool detects, bool fighting, float dist) { return ActorView{ dead, ally, hostile, detects, fighting, dist }; }
int main()
{
    const float r = kDefaultHostileRadius;
    CHECK(r >= 1000.0f && r <= 1500.0f);
    // the player fighting always blocks
    CHECK(EnemyBlock(true, {}, r) == Enemy::kPlayerInCombat);
    // nobody around
    CHECK(EnemyBlock(false, {}, r) == Enemy::kNone);
    // an aware hostile close by blocks; the nearest distance is reported
    float n = 0.0f;
    CHECK(EnemyBlock(false, { A(false, false, true, true, false, 900.0f), A(false, false, true, false, true, 600.0f) }, r, &n) == Enemy::kHostileNear);
    CHECK(n == 600.0f);
    // a fighting hostile that has not seen you still blocks (it is fighting someone right here)
    CHECK(EnemyBlock(false, { A(false, false, true, false, true, 500.0f) }, r) == Enemy::kHostileNear);
    // dead, unaware, distant, friendly or allied actors never block
    CHECK(EnemyBlock(false, { A(true, false, true, true, true, 100.0f) }, r) == Enemy::kNone);         // dead
    CHECK(EnemyBlock(false, { A(false, false, true, false, false, 100.0f) }, r) == Enemy::kNone);      // asleep / unaware draugr
    CHECK(EnemyBlock(false, { A(false, false, true, true, true, r + 1.0f) }, r) == Enemy::kNone);      // past the radius
    CHECK(EnemyBlock(false, { A(false, false, true, true, true, 2000.0f) }, r) == Enemy::kNone);      // the old 2000 rule's edge
    CHECK(EnemyBlock(false, { A(false, false, false, true, true, 100.0f) }, r) == Enemy::kNone);      // not hostile (a guard in a fight)
    CHECK(EnemyBlock(false, { A(false, true, true, true, true, 100.0f) }, r) == Enemy::kNone);        // your follower / summon
    CHECK(EnemyBlock(false, { A(false, false, true, true, true, r) }, r) == Enemy::kHostileNear);     // on the edge counts
    CHECK(EnemyBlock(false, { A(false, false, true, true, true, 10.0f) }, 0.0f) == Enemy::kNone);     // radius 0: only combat blocks
    CHECK(ClampRadius(-5.0f) == 0.0f && ClampRadius(99999.0f) == kMaxHostileRadius && ClampRadius(1300.0f) == 1300.0f);

    // interiors
    PlaceView cave{ true, false, 0, false, false };
    CHECK(PlaceBlock(cave) == Place::kOk);
    for (const std::uint32_t l : { kLocCity, kLocTown, kLocSettlement, kLocInn, kLocHouse, kLocPlayerHouse, kLocStore, kLocCastle, kLocHabitation, kLocDwelling }) {
        PlaceView p{ true, false, l, false, false };
        CHECK(PlaceBlock(p) == Place::kTownInterior);
    }
    PlaceView pub{ true, true, 0, false, false };
    CHECK(PlaceBlock(pub) == Place::kPublicInterior);
    PlaceView inn{ true, true, kLocInn | kLocTown, false, false };
    CHECK(PlaceBlock(inn) == Place::kTownInterior);
    // bBlockInSettlements never lets a town interior through, and never blocks a cave
    PlaceView caveOff{ true, false, 0, false, true };
    CHECK(PlaceBlock(caveOff) == Place::kOk);
    // outdoors: the old rules, unchanged
    PlaceView wild{ false, false, 0, false, false };
    CHECK(PlaceBlock(wild) == Place::kOk);
    PlaceView streets{ false, false, kLocCity, true, false };
    CHECK(PlaceBlock(streets) == Place::kCityStreets);
    PlaceView outsideWalls{ false, false, kLocCity, false, false };   // Whiterun's farms in Tamriel: allowed as before
    CHECK(PlaceBlock(outsideWalls) == Place::kOk);
    PlaceView village{ false, false, kLocTown, false, false };         // Riverwood with bBlockInSettlements=0: allowed as before
    CHECK(PlaceBlock(village) == Place::kOk);
    PlaceView villageOn{ false, false, kLocTown, false, true };
    CHECK(PlaceBlock(villageOn) == Place::kSettlement);
    PlaceView innOut{ false, false, kLocInn, false, true };            // only the old four keywords outdoors
    CHECK(PlaceBlock(innOut) == Place::kOk);

    // interior fit
    FitProbe ok{ true, 4.0f, true, 300.0f, false };
    CHECK(PieceFit(ok, 150.0f) == Fit::kOk);
    FitProbe low{ true, 0.0f, true, 120.0f, false };
    CHECK(PieceFit(low, 150.0f) == Fit::kLowCeiling);
    CHECK(PieceFit(low, 40.0f) == Fit::kOk);  // a rug still fits under a low ceiling
    FitProbe open{ true, 0.0f, false, 0.0f, false };
    CHECK(PieceFit(open, 900.0f) == Fit::kOk);
    FitProbe drop{ false, 0.0f, false, 0.0f, false };
    CHECK(PieceFit(drop, 10.0f) == Fit::kNoFloor);
    FitProbe ledge{ true, 120.0f, false, 0.0f, false };
    CHECK(PieceFit(ledge, 10.0f) == Fit::kNoFloor);
    FitProbe pit{ true, -100.0f, false, 0.0f, false };
    CHECK(PieceFit(pit, 10.0f) == Fit::kNoFloor);
    FitProbe wall{ true, 0.0f, false, 0.0f, true };
    CHECK(PieceFit(wall, 10.0f) == Fit::kBehindWall);
    CHECK(CentreFits(true, false, 0.0f));
    CHECK(CentreFits(true, true, 250.0f));
    CHECK(!CentreFits(true, true, 150.0f));
    CHECK(!CentreFits(false, false, 0.0f));
    std::printf("test_camprules: %s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}

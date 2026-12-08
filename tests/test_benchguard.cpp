// Renzo-Hearthward 0.40.2: the bench exit guard and the diagnostic limiter (src/BenchGuardMath.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/BenchGuardMath.h"
#include <cstdio>
using namespace HW::BenchGuard;
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)
int main()
{
    State s;
    CHECK(Step(s, 0, false, true) == Act::kNone);             // not armed: nothing
    Arm(s, 10.0, false);
    CHECK(Step(s, 10.1, true, true) == Act::kNone);           // menu still open: waits
    CHECK(Step(s, 20.0, true, true) == Act::kNone);           // open for long: never acts, never times out
    CHECK(Step(s, 21.0, false, true) == Act::kNone);          // menu just gone: grace starts
    CHECK(Step(s, 23.9, false, true) == Act::kNone);
    CHECK(Step(s, 24.1, false, true) == Act::kExit);          // 3 s later still in the bench: ask once
    CHECK(Step(s, 25.0, false, true) == Act::kNone);          // not again for 2 s
    CHECK(Step(s, 26.2, false, true) == Act::kExit);          // second and last ask
    CHECK(Step(s, 27.0, false, true) == Act::kNone);
    CHECK(Step(s, 28.3, false, true) == Act::kGiveUp);        // never a third
    CHECK(!s.armed && Step(s, 30.0, false, true) == Act::kNone);
    // the game's own exit works: no ask
    Arm(s, 100.0, false);
    CHECK(Step(s, 100.5, false, true) == Act::kNone);
    CHECK(Step(s, 101.5, false, false) == Act::kClear);       // out of the bench: disarmed, nothing asked
    CHECK(Step(s, 110.0, false, true) == Act::kNone);
    // arming twice keeps the first clock; a no-grace arm acts at once
    Arm(s, 200.0, false);
    CHECK(Step(s, 201.0, false, true) == Act::kNone);
    Arm(s, 202.0, false);
    CHECK(s.armedAt == 200.0);
    Arm(s, 203.0, true);
    CHECK(Step(s, 203.0, false, true) == Act::kExit);
    CHECK(Step(s, 203.5, false, false) == Act::kClear);
    // armed, menu never open, player never in a bench: it ends quietly
    Arm(s, 300.0, false);
    CHECK(Step(s, 300.1, false, false) == Act::kClear);
    // a stale arm that has been idle for 40 s while the menu is closed and no ask was made: dropped even in a bench
    Arm(s, 400.0, false);
    CHECK(Step(s, 400.0, true, true) == Act::kNone);          // armedAt follows the open menu
    CHECK(Step(s, 401.0, false, true) == Act::kNone);
    CHECK(Step(s, 404.1, false, true) == Act::kExit);
    // limiter
    Limiter l;
    CHECK(l.Allow(1.0));
    CHECK(!l.Allow(10.0));
    CHECK(l.Allow(16.1));
    int n = 2;
    for (double t = 40; n < 100; t += 20, ++n) l.Allow(t);
    CHECK(l.n == Limiter::kMax);
    CHECK(!l.Allow(1e6));
    std::printf("test_benchguard: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail ? 1 : 0;
}

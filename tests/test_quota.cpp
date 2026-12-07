// Renzo-Hearthward 0.40.0: the real-time use limit (src/QuotaMath.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/QuotaMath.h"
#include <cstdio>
#include <cstdlib>
using namespace HW::QuotaMath;
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)
int main()
{
    Window w;
    const std::int64_t t0 = 1'800'000'000, cd = 30 * 60;
    CHECK(Remaining(w, 5, t0) == 5);
    for (int i = 0; i < 4; ++i) CHECK(Use(w, 5, cd, t0 + i));
    CHECK(Remaining(w, 5, t0 + 4) == 1 && w.until == 0);
    CHECK(Use(w, 5, cd, t0 + 10));                 // the fifth starts the cooldown
    CHECK(w.until == t0 + 10 + cd);
    CHECK(Remaining(w, 5, t0 + 11) == 0);
    CHECK(!Use(w, 5, cd, t0 + 12));
    CHECK(Left(w, t0 + 10 + cd - 60) == 60);
    CHECK(LeftText(60) == "1 min" && LeftText(61) == "1 min 1 s" && LeftText(5) == "5 s");
    CHECK(Remaining(w, 5, t0 + 10 + cd) == 5 && w.used == 0 && w.until == 0);  // over: a fresh window
    // reloading an older save keeps a running cooldown of this session
    Window loaded{ 2, 0 }, session{ 5, t0 + 100 };
    CHECK(Merge(loaded, session, t0).until == t0 + 100);
    CHECK(Merge(loaded, session, t0 + 200).used == 2);
    // no limit / no cooldown
    Window u;
    for (int i = 0; i < 50; ++i) CHECK(Use(u, 0, cd, t0));
    Window z;
    for (int i = 0; i < 12; ++i) CHECK(Use(z, 5, 0, t0));
    CHECK(Remaining(z, 5, t0) >= 1);
    // a lowered cap below a window with no cooldown running does not lock it for good
    Window c{ 4, 0 };
    CHECK(Remaining(c, 3, t0) == 3);
    std::printf("test_quota: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail ? 1 : 0;
}

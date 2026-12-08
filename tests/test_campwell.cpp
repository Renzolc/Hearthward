// Renzo-Hearthward 0.41.0: the camp well's water path (src/CampWellMath.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/CampWellMath.h"
#include <cstdio>
#include <cstdlib>
using namespace HW::CampWellMath;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
int main()
{
    CHECK(Pick(true, true) == Mode::kTearsOfKyne);
    CHECK(Pick(true, false) == Mode::kTearsOfKyne);
    CHECK(Pick(false, true) == Mode::kCacoJug);
    CHECK(Pick(false, false) == Mode::kPlain);
    CHECK(!HearthwardAnswers(Mode::kTearsOfKyne));
    CHECK(HearthwardAnswers(Mode::kCacoJug));
    CHECK(HearthwardAnswers(Mode::kPlain));
    CHECK(JugReady(10.0, -1.0, 2.0));
    CHECK(!JugReady(10.0, 9.0, 2.0));
    CHECK(JugReady(11.0, 9.0, 2.0));
    static_assert(Pick(true, false) == Mode::kTearsOfKyne);
    if (fails) { return EXIT_FAILURE; }
    std::printf("test_campwell: all passed\n");
    return 0;
}

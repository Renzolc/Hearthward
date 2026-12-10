// 0.49.1: where the camp well's footing goes (src/WellMath.h)
#include "../src/WellMath.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace HW::WellMath;
static bool near(float a, float b, float e = 1e-3f) { return std::abs(a - b) <= e; }
int main()
{
    // flat ground: on it
    assert(near(BaseGround(100, 100, 1), 100));
    // a gentle slope (hi - lo under the cap): the plinth goes on the lowest ground, the high side sinks into the slope
    assert(near(BaseGround(100, 120, 1), 100));
    assert(near(BaseGround(100, 128, 1), 100));
    // a steep one: never more than 28 into the high side (the well's walls start 17 over the plinth's bottom), the low side hangs and the skirt covers it
    assert(near(BaseGround(100, 200, 1), 172));
    assert(near(Hang(172, 100), 72) && Hang(172, 100) < kSkirtDepth);
    // the high side is always at most kMaxEmbed under the plinth's bottom, the plinth's bottom never under the lowest ground
    for (float lo = -50; lo <= 50; lo += 7)
        for (float d = 0; d <= 300; d += 5) {
            const float b = BaseGround(lo, lo + d, 1.0f);
            assert(b >= lo - 1e-4f && lo + d - b <= kMaxEmbed + 1e-3f && b <= lo + d + 1e-3f);
            // and the rim of the well (plinth top = bottom + 51.1) stays over the highest ground by at least 23
            assert(b + kPlinthH - (lo + d) >= kPlinthH - kMaxEmbed - 1e-3f);
        }
    // a scaled well scales the cap
    assert(near(BaseGround(0, 100, 2.0f), 100 - 56.0f));
    // missing readings: the one that exists; swapped (hi < lo) is treated as flat
    const float nan = std::numeric_limits<float>::quiet_NaN();
    assert(near(BaseGround(nan, 40, 1), 40) && near(BaseGround(40, nan, 1), 40));
    assert(near(BaseGround(100, 90, 1), 100));
    static_assert(kSkirtDepth > kMaxEmbed * 3);
    std::puts("well math OK");
    return 0;
}

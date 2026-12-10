// 0.49.0: the ward's numbers (src/WardMath.h)
#include "../src/WardMath.h"
#include <cassert>
#include <cstdio>
using namespace HW::WardMath;
static bool near(float a, float b, float e = 1e-3f) { return std::abs(a - b) <= e; }
int main()
{
    // the ripple: nothing before the hit or after a second; flares within 60 ms; opens 3 -> 1; fades monotonically after the peak
    const Colour c{ 0.35f, 0.65f, 1.0f };
    assert(RippleCurve(-0.01f, c).alpha == 0.0f);
    assert(RippleCurve(1.0f, c).alpha == 0.0f && RippleCurve(1.5f, c).alpha == 0.0f);
    assert(near(RippleCurve(0.0f, c).alpha, 0.0f));
    assert(RippleCurve(0.06f, c).alpha > 0.85f);
    assert(near(RippleCurve(0.0f, c).uvScale, 3.0f) && near(RippleCurve(0.35f, c).uvScale, 1.0f) && near(RippleCurve(0.8f, c).uvScale, 1.0f));
    float prev = 2.0f;
    for (float t = 0.06f; t < 1.0f; t += 0.01f) {
        const float a = RippleCurve(t, c).alpha;
        assert(a <= prev + 1e-5f);
        prev = a;
    }
    assert(RippleCurve(0.97f, c).alpha < 0.01f);  // gone by the end: no pop when it is hidden
    assert(RippleCurve(0.1f, c).colour.r > c.r && near(RippleCurve(0.3f, c).colour.r, c.r));
    // pale: a third of the way to white, white stays white
    assert(near(Pale(c).r, 0.35f + 0.65f * kPale) && near(Pale({ 1, 1, 1 }).g, 1.0f));
    // basis: orthonormal, first column = d, for directions all round (and straight up / down)
    const float dirs[][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0.6f, 0.0f, 0.8f }, { -0.48f, 0.6f, 0.64f }, { 0.3f, -0.1f, 0.9487f } };
    for (const auto& d : dirs) {
        const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        const auto  m = Basis(d[0] / l, d[1] / l, d[2] / l);
        for (int i = 0; i < 3; ++i) {
            assert(near(m[i * 3 + 0], d[i] / l));
            for (int j = 0; j < 3; ++j) {
                const float dot = m[0 * 3 + i] * m[0 * 3 + j] + m[1 * 3 + i] * m[1 * 3 + j] + m[2 * 3 + i] * m[2 * 3 + j];
                assert(near(dot, i == j ? 1.0f : 0.0f));
            }
        }
        const float det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
        assert(near(det, 1.0f));  // a rotation, not a mirror (the cap's front faces stay outward)
    }
    // base: on flat ground 86 under the centre at scale 2.55 (medium + margin), lifted 3, the ring meets the shell
    {
        const auto b = BasePlacement(-86.0f, 2.554f, 296.0f);
        assert(near(b.z, -83.0f / 2.554f, 0.01f));
        assert(near(b.scale, std::sqrt(1.0f - (b.z / 296.0f) * (b.z / 296.0f))));
        assert(BasePlacement(-5000.0f, 1.0f, 296.0f).z >= -0.30f * 296.0f - 1e-3f);  // a cliff: clamped
        assert(BasePlacement(500.0f, 1.0f, 296.0f).z <= 0.05f * 296.0f + 1e-3f);
    }
    // segment vs sphere: crossing in and out, missing, staying outside / inside
    {
        float hx, hy, hz;
        assert(SegmentCrossesSphere(-1000, 0, 100, -500, 0, 100, 756, hx, hy, hz));
        assert(near(std::sqrt(hx * hx + hy * hy + hz * hz), 756.0f, 0.5f) && hx < 0.0f);
        assert(SegmentCrossesSphere(0, 0, 100, 0, 900, 100, 756, hx, hy, hz) && hy > 0.0f);
        assert(!SegmentCrossesSphere(-2000, 0, 0, -1000, 0, 0, 756, hx, hy, hz));
        assert(!SegmentCrossesSphere(0, 0, 0, 100, 100, 0, 756, hx, hy, hz));
        assert(!SegmentCrossesSphere(5, 5, 5, 5, 5, 5, 756, hx, hy, hz));
    }
    static_assert(kRipples == 4 && kWardMargin == 60.0f);
    std::puts("ward math OK");
    return 0;
}

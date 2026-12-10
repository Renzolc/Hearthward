// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.49.1: where the camp well's footing goes (host-testable; tests/test_well_math.cpp, tools/art/well_preview.py uses the same rule).
// The well's plinth is a flat-bottomed octagon 181.5 across the flats (Skyking's farm well; the vanilla one is a square of 192)
// whose bottom is 2.2 under the record bound's bottom. It is set on the LOWEST ground under its footprint, so the high side is sunk
// into the slope instead of the low side hanging in the air, but never more than kMaxEmbed on the high side (the plinth is 51 tall and
// its top is where the well's own walls start), and the octagonal skirt (WellSkirt.nif, 106 under the plinth) fills what is left under
// the low side.
#include <algorithm>
#include <cmath>

namespace HW::WellMath
{
    constexpr float kMaxEmbed = 28.0f;      // the high side goes at most this far (unscaled units) into the ground
    constexpr float kSkirtDepth = 106.0f;   // the skirt's reach under the plinth's bottom (tools/art/wellskirt.py)
    constexpr float kPlinthH = 51.1f;       // -34.2 .. +16.9

    // lo, hi: the lowest and highest ground under the footprint (world z); a_scale the reference's scale.
    // Returns the height the plinth's bound bottom is set on.
    inline float BaseGround(float a_lo, float a_hi, float a_scale)
    {
        if (!std::isfinite(a_lo) || !std::isfinite(a_hi)) {
            return std::isfinite(a_hi) ? a_hi : a_lo;
        }
        const float hi = std::max(a_lo, a_hi);
        return std::max(a_lo, hi - kMaxEmbed * a_scale);
    }
    // how far the low side's plinth bottom hangs over the lowest ground (the skirt covers up to kSkirtDepth of it)
    inline float Hang(float a_base, float a_lo) { return std::max(0.0f, a_base - a_lo); }
}

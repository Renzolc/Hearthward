// Hearthward 0.55.7: host unit tests for Campfire state persistence math (src/CampfireStateMath.h).
#include "../src/CampfireStateMath.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
    using namespace HW::CampfireState;
    auto near = [](float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; };

    // Fresh crackling fire: 6h burn_duration -> remaining_time = 6 + 28 = 34h, lit at day 10.0.
    // After 1.5 game hours (day 10 + 1.5/24): 4.5h remain.
    const float tLit = 10.0f;
    const float tBreak = tLit + 1.5f / 24.0f;
    const float rem = RemainingBurnHours(34.0f, tLit, 6.0f, tBreak);
    assert(near(rem, 4.5f));

    const float endDays = BurnEndDays(rem, tBreak);
    assert(near(endDays, tLit + 6.0f / 24.0f));

    // Set up camp 2 game hours later -> 2.5h still remaining (active -> restore).
    const float tSetupSoon = tBreak + 2.0f / 24.0f;
    assert(IsStillActive(endDays, tSetupSoon));
    assert(near(RemainingAtSetup(endDays, tSetupSoon), 2.5f));

    // Set up camp 5 game hours after breakdown (past the 4.5h left) -> burned out (do not restore).
    const float tSetupLate = tBreak + 5.0f / 24.0f;
    assert(!IsStillActive(endDays, tSetupLate));

    // Set up camp 3 days later -> burned out.
    assert(!IsStillActive(endDays, tBreak + 3.0f));

    // Resourceful perk compensation in SetFuel(aiBurnDuration):
    // Rank 0 (1.0x): 4.5h -> 5h; 2.4h -> 2h; 0.2h -> min 1h.
    assert(SetFuelHours(4.5f, 0) == 5);
    assert(SetFuelHours(2.4f, 0) == 2);
    assert(SetFuelHours(0.2f, 0) == 1);
    // Rank 2 (1.5x): 6.0h -> 4h (4 * 1.5 = 6.0h).
    assert(SetFuelHours(6.0f, 2) == 4);
    // Rank 4 (2.0x): 8.0h -> 4h (4 * 2.0 = 8.0h).
    assert(SetFuelHours(8.0f, 4) == 4);

    // Fallback when remaining_time == 0 but burn_duration is populated.
    assert(near(RemainingBurnHours(0.0f, 5.0f, 3.0f, 5.0f + 1.0f / 24.0f), 2.0f));

    // Size clamping.
    assert(ClampSize(0) == 1 && ClampSize(1) == 1 && ClampSize(4) == 4 && ClampSize(9) == 4);

    std::puts("test_campfire_state: all checks passed");
    return 0;
}

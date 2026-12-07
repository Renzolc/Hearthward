// Host test for src/FurnTiers.h (0.37.2): the bed tiers and the sleep bonuses are as the Guide book states them.
#include "../src/FurnTiers.h"
#include <cstdio>

#define CHECK(c) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

int main()
{
    using namespace FurnTiers;
    CHECK(BedTier(0x036ED3) == 0 && BedTier(0x030091) == 1 && BedTier(0x021377) == 2 && BedTier(0x06B36B) == 3);
    CHECK(BedTier(0x012345) == -1);
    CHECK(!RestFor(0).any);                                   // Rough: nothing
    CHECK(RestFor(1).any && !RestFor(1).well && RestFor(1).hours == 8.0f && !RestFor(1).restore);  // Common: Rested
    CHECK(RestFor(2).well && RestFor(2).hours == 8.0f && !RestFor(2).restore);                      // Fine: Well Rested
    CHECK(RestFor(3).well && RestFor(3).hours == 12.0f && RestFor(3).restore);                      // Noble: a little extra
    CHECK(RestFor(3).hours > RestFor(2).hours && RestFor(2).hours >= RestFor(1).hours);
    CHECK(!RestFor(-1).any && !RestFor(9).any);
    for (std::size_t i = 0; i < kHouseKeys.size(); ++i) {
        for (std::size_t j = i + 1; j < kHouseKeys.size(); ++j) {
            CHECK(kHouseKeys[i] != kHouseKeys[j]);
        }
    }
    std::printf("furntiers: ok\n");
    return 0;
}

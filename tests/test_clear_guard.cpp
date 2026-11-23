// Host test for the 0.6.0 hard rule: zero lair-owned refs may ever be in the cleared list.
// Build/run: tests/run_tests.sh
#include "../src/ClearGuard.h"
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace ClearGuard;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main()
{
    // Owned: the dome, the chest, every piece, the shrine and the campfire of several lairs, plus plugin refs.
    std::unordered_set<Id> owned{ 0xFF000801, 0xFF000802, 0xFF0009AA, 0x7E000805 /* chest (ESL) */, 0xFE123805 };
    std::mt19937 rng(1234);
    for (int i = 0; i < 400; ++i) owned.insert(0xFF000000 | (rng() & 0xFFFFFF));

    // A clearing pass over a mixed neighbourhood: world refs, owned refs, other run-time refs.
    std::vector<Id> candidates;
    for (int i = 0; i < 2000; ++i) candidates.push_back(rng() % 2 ? (0x00010000 + (rng() & 0xFFFF)) : (rng() % 3 ? 0x3B130000 + (rng() & 0xFFFF) : 0xFF000000 | (rng() & 0xFFFFFF)));
    for (Id id : owned) candidates.push_back(id);
    std::vector<Id> cleared;
    for (Id id : candidates) if (MayClear(id, &owned)) cleared.push_back(id);
    CHECK(CountOwned(cleared, owned) == 0);
    for (Id id : cleared) { CHECK(!owned.contains(id)); CHECK(!IsRuntime(id)); }

    // Save/load and re-summon: an older list (or a co-save written by 0.5.x) that holds owned ids gets stripped.
    std::vector<Id> loaded = cleared;
    loaded.push_back(0xFF000801); loaded.push_back(0x7E000805); loaded.push_back(0xFE123805);
    const auto bad = StripOwned(loaded, owned);
    CHECK(bad.size() == 3);
    CHECK(CountOwned(loaded, owned) == 0);
    CHECK(loaded == cleared);

    // Re-summon with a larger owned set (new pieces): nothing previously cleared may be owned now.
    auto owned2 = owned; owned2.insert(cleared.front());
    auto again = cleared; StripOwned(again, owned2);
    CHECK(CountOwned(again, owned2) == 0);

    // Null owned set still never clears run-time refs.
    CHECK(!MayClear(0xFF001234, nullptr));
    CHECK(MayClear(0x00012345, nullptr));

    std::printf("%s: %d failure(s); %zu cleared, 0 lair-owned\n", fails ? "FAILED" : "PASSED", fails, cleared.size());
    return fails ? EXIT_FAILURE : EXIT_SUCCESS;
}

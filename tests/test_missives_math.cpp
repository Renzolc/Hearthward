// host test: camp Missive Board job classification (0.53.16)
#include "../src/MissivesMath.h"
#include <cstdio>
#include <cstdlib>
using namespace HW::MissivesMath;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
int main()
{
    // the Dec 18 new-game case: never started, stage 0, no board alias -> free (was "out on another board")
    CHECK(Classify({ .enabled = false }) == Job::kFree);
    CHECK(!Live(false, false, false));
    CHECK(Live(true, false, false));
    CHECK(!Live(true, false, true));
    // stopping / starting are left alone
    CHECK(Classify({ .enabled = false, .stopping = true }) == Job::kUnderway);
    CHECK(Classify({ .enabled = false, .starting = true }) == Job::kUnderway);
    CHECK(Classify({ .enabled = true, .promoting = true }) == Job::kUnderway);
    // taken by the player
    CHECK(Classify({ .enabled = true, .stage = 10, .hasNote = true }) == Job::kUnderway);
    // unclaimed on a town board with its note: adopt
    CHECK(Classify({ .enabled = true, .hasNote = true }) == Job::kElsewhere);
    // unclaimed, note handle gone (town board unloaded): restart
    CHECK(Classify({ .enabled = true, .hasNote = false }) == Job::kStale);
    CHECK(Classify({ .enabled = true, .onThisBoard = true, .hasNote = false }) == Job::kStale);
    CHECK(Classify({ .enabled = true, .onThisBoard = true, .hasNote = true }) == Job::kOnThis);
    if (fails) return EXIT_FAILURE;
    std::printf("missives_math: all tests passed\n");
    return 0;
}

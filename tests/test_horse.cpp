#include "HorseMath.h"
#include <cstdio>
using namespace HorseMath;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
static Cand C(std::uint32_t id, float d) { Cand c; c.id = id; c.dist = d; return c; }
int main()
{
    // 1. the engine's horse wins over everything
    { auto r = Pick(C(1, 900), C(2, 10), { C(3, 5) }); CHECK(r.source == Source::Engine && r.id == 1); }
    // dead / hostile / wild engine horse falls to the remembered one
    { auto e = C(1, 9); e.alive = false; auto r = Pick(e, C(2, 400), {}); CHECK(r.source == Source::Remembered && r.id == 2); }
    { auto e = C(1, 9); e.hostile = true; auto r = Pick(e, std::nullopt, {}); CHECK(r.source == Source::None); }
    // no engine, no memory: the nearest player-owned horse, owned beats nearer strangers
    {
        auto a = C(10, 300); auto b = C(11, 900); b.playerOwned = true; auto c = C(12, 500); c.playerOwned = true;
        auto r = Pick(std::nullopt, std::nullopt, { a, b, c });
        CHECK(r.source == Source::Owned && r.id == 12);
    }
    // a wild horse in a horse mod's wild faction is never taken, even if it is the only one
    { auto w = C(20, 100); w.wild = true; CHECK(Pick(std::nullopt, std::nullopt, { w }).source == Source::None); }
    // A Horse's Life: your tamed horse is in AHLCurrentHorsesFaction AND AHLWildHorseFaction: still yours
    { auto w = C(21, 120); w.wild = true; w.playerOwned = true; CHECK(Pick(w, w, { w }).source != Source::None); CHECK(Pick(std::nullopt, std::nullopt, { w }).source != Source::None); }
    // fallback: nearest tame, not someone else's, not hostile, not being ridden, in range
    {
        auto a = C(30, 200); a.ownedByOther = true;
        auto b = C(31, 300); b.hostile = true;
        auto c = C(32, 400); c.beingRidden = true;
        auto d = C(33, kNearestRange + 1);
        auto e = C(34, 1200);
        auto f = C(35, 800); f.mountable = false;
        auto r = Pick(std::nullopt, std::nullopt, { a, b, c, d, e, f });
        CHECK(r.source == Source::Nearest && r.id == 34);
    }
    CHECK(Pick(std::nullopt, std::nullopt, {}).source == Source::None);
    // list parsing
    {
        auto v = ParseList(" A Horse.esp|0x0D62 , Other.esl|801;bad;|12;x.esp|zz;Big.esp|0x0F000123");
        CHECK(v.size() == 3);
        CHECK(v[0].plugin == "A Horse.esp" && v[0].id == 0xD62);
        CHECK(v[1].plugin == "Other.esl" && v[1].id == 0x801);
        CHECK(v[2].plugin == "Big.esp" && v[2].id == 0x123);  // the load-order byte is dropped
        CHECK(ParseList("").empty());
    }
    if (!fails) std::printf("test_horse: all passed\n");
    return fails ? 1 : 0;
}

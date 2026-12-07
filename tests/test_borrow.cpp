// Host test for 0.37.3 crafting from storage (src/BorrowLedger.h): a simulated camp with two storage containers and a
// player. Menu open lends plain materials, crafting consumes them, menu close settles; a save in the middle of the menu and
// a reload settle the same way. Items are never created or lost, storage is used before the player's own, and nothing
// that was not lent ever leaves the player.
#include "../src/BorrowLedger.h"
#include <cstdio>
#include <map>

using namespace BorrowLedger;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

using Inv = std::map<std::uint32_t, int>;
struct World
{
    std::map<std::uint32_t, Inv> boxes;  // container ref -> inventory (0 = the player)
    int                          consumed = 0, produced = 0;
    int Total(std::uint32_t item) const
    {
        int n = 0;
        for (const auto& [id, inv] : boxes) {
            if (const auto it = inv.find(item); it != inv.end()) n += it->second;
        }
        return n;
    }
};
constexpr std::uint32_t kPlayer = 0, kHold = 0xFF000100, kChest = 0xFF000200;
constexpr std::uint32_t kIngot = 0x05ACE4, kFirewood = 0x06F993, kLeather = 0x0DB5D2;

// menu open: lend everything plain from the chest first, then the hold
static void Open(World& w, Ledger& L)
{
    L.owner = 0x4334;
    for (const auto src : { kChest, kHold }) {
        for (auto& [item, n] : w.boxes[src]) {
            if (n <= 0) continue;
            L.Lend(item, src, n, w.boxes[kPlayer][item]);
            w.boxes[kPlayer][item] += n;
            n = 0;
        }
    }
}
static bool Craft(World& w, std::uint32_t item, int n)
{
    if (w.boxes[kPlayer][item] < n) return false;
    w.boxes[kPlayer][item] -= n;
    w.consumed += n;
    return true;
}
static void Close(World& w, Ledger& L)
{
    for (const auto& m : L.Settle([&](std::uint32_t i) { return w.boxes[kPlayer][i]; })) {
        CHECK(m.n > 0 && w.boxes[kPlayer][m.item] >= m.n);
        w.boxes[kPlayer][m.item] -= m.n;
        w.boxes[m.source][m.item] += m.n;
    }
}

int main()
{
    // 1. open, craft a little, close: storage pays first, the player keeps their own, the rest goes back where it came from
    {
        World w;
        w.boxes[kPlayer] = { { kIngot, 3 }, { kFirewood, 0 } };
        w.boxes[kChest] = { { kIngot, 5 } };
        w.boxes[kHold] = { { kIngot, 4 }, { kFirewood, 10 } };
        const int t0 = w.Total(kIngot), f0 = w.Total(kFirewood);
        Ledger L;
        Open(w, L);
        CHECK(L.Open() && L.Lent(kIngot) == 9 && L.Lent(kFirewood) == 10 && L.own[kIngot] == 3);
        CHECK(w.boxes[kPlayer][kIngot] == 12 && w.boxes[kChest][kIngot] == 0);
        CHECK(Craft(w, kIngot, 6) && Craft(w, kFirewood, 4));
        Close(w, L);
        CHECK(!L.Open());
        CHECK(w.boxes[kPlayer][kIngot] == 3);           // the player's own three are untouched
        CHECK(w.boxes[kChest][kIngot] + w.boxes[kHold][kIngot] == 3);  // 9 lent - 6 used
        CHECK(w.boxes[kHold][kIngot] == 3 && w.boxes[kChest][kIngot] == 0);  // the hold (lent last) is refilled first
        CHECK(w.boxes[kPlayer][kFirewood] == 0 && w.boxes[kHold][kFirewood] == 6);
        CHECK(w.Total(kIngot) + 6 == t0 && w.Total(kFirewood) + 4 == f0);  // nothing made or lost
    }
    // 2. crafting more than storage held: the player's own pay the rest; nothing goes back
    {
        World w;
        w.boxes[kPlayer] = { { kLeather, 4 } };
        w.boxes[kHold] = { { kLeather, 2 } };
        Ledger L;
        Open(w, L);
        CHECK(Craft(w, kLeather, 5));
        Close(w, L);
        CHECK(w.boxes[kPlayer][kLeather] == 1 && w.boxes[kHold][kLeather] == 0);
    }
    // 3. open and close without crafting: everything back, exactly
    {
        World w;
        w.boxes[kPlayer] = { { kIngot, 1 } };
        w.boxes[kChest] = { { kIngot, 2 }, { kLeather, 7 } };
        w.boxes[kHold] = { { kIngot, 3 } };
        const auto before = w.boxes;
        Ledger L;
        Open(w, L);
        Close(w, L);
        CHECK(w.boxes[kPlayer] == before.at(kPlayer) || (w.boxes[kPlayer][kIngot] == 1 && w.boxes[kPlayer][kLeather] == 0));
        CHECK(w.boxes[kChest][kIngot] == 2 && w.boxes[kChest][kLeather] == 7 && w.boxes[kHold][kIngot] == 3);
    }
    // 4. a save in the middle of the menu, then a reload: the saved ledger and the saved inventories settle together
    {
        World w;
        w.boxes[kPlayer] = { { kFirewood, 2 } };
        w.boxes[kHold] = { { kFirewood, 8 } };
        Ledger L;
        Open(w, L);
        CHECK(Craft(w, kFirewood, 3));
        const auto words = L.Words();  // the co-save
        const World saved = w;
        // ... the game runs on and the menu closes normally in that session (irrelevant to the save)
        Close(w, L);
        // reload: a fresh ledger read from the co-save, the inventories as saved
        World r = saved;
        Ledger R;
        CHECK(R.FromWords(words) && R.Open() && R.owner == 0x4334 && R.Lent(kFirewood) == 8 && R.own[kFirewood] == 2);
        Close(r, R);
        CHECK(r.boxes[kPlayer][kFirewood] == 2 && r.boxes[kHold][kFirewood] == 5);
        CHECK(r.Total(kFirewood) + 3 == 10);
        // a second load of the same save settles the same way (the ledger is in the save, not in memory)
        World r2 = saved;
        Ledger R2;
        CHECK(R2.FromWords(words));
        Close(r2, R2);
        CHECK(r2.boxes[kPlayer][kFirewood] == 2 && r2.boxes[kHold][kFirewood] == 5);
    }
    // 5. a crash without a save: the last save was made before the menu opened; its ledger is closed and nothing moves
    {
        Ledger L;
        CHECK(L.FromWords(Ledger{}.Words()) && !L.Open());
        World w;
        w.boxes[kPlayer] = { { kIngot, 2 } };
        Close(w, L);
        CHECK(w.boxes[kPlayer][kIngot] == 2);
    }
    // 6. the player gains the same item while the menu is open (a smelter makes ingots): only what was lent can go back
    {
        World w;
        w.boxes[kPlayer] = { { kIngot, 0 } };
        w.boxes[kHold] = { { kIngot, 2 } };
        Ledger L;
        Open(w, L);
        w.boxes[kPlayer][kIngot] += 5;  // made five
        Close(w, L);
        CHECK(w.boxes[kHold][kIngot] == 2 && w.boxes[kPlayer][kIngot] == 5);
    }
    // 7. a damaged co-save record is refused whole (nothing half-read)
    {
        Ledger L;
        CHECK(!L.FromWords({ 1, 2, kIngot }) && !L.Open() && L.own.empty());
        CHECK(!L.FromWords({ 1, 99999 }) && !L.Open());
    }
    if (fails) {
        std::printf("%d failure(s)\n", fails);
        return 1;
    }
    std::printf("test_borrow: all checks passed\n");
    return 0;
}

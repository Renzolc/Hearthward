// 0.53.17: debug free crafting must make the twin-less recipes (Wintersun shrines, prayer mat) free and give their materials back when off
#include "../src/FreeCraftMath.h"
#include <cassert>
#include <cstdio>
using HW::FreeCraft::Apply; using HW::FreeCraft::Slot;
int main()
{
    std::uint32_t mat = 2, shrine = 3, twinned = 4;  // prayer mat: 2 Linen Wrap + Leather Strips; a shrine; a recipe with a free twin
    Slot s[] = { { &mat, 2, false }, { &shrine, 3, false }, { &twinned, 4, true } };
    for (auto& x : s) Apply(x, true);
    assert(mat == 0 && shrine == 0 && twinned == 4);
    assert(!Apply(s[0], true));  // idempotent
    for (auto& x : s) Apply(x, false);
    assert(mat == 2 && shrine == 3 && twinned == 4);
    Slot none{};
    assert(!Apply(none, true));
    std::puts("freecraft: ok");
}

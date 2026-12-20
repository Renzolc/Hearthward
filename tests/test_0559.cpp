// Host test for 0.55.9 WolfNameMath::Normalize
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstdio>
#include "../src/WolfNameMath.h"

int main()
{
    assert(WolfNameMath::Normalize("ghost") == "Ghost");
    assert(WolfNameMath::Normalize("  ghost  ") == "Ghost");
    assert(WolfNameMath::Normalize("dire wolf") == "Dire Wolf");
    assert(WolfNameMath::Normalize("red-fang") == "Red-Fang");
    assert(WolfNameMath::Normalize("mcTavish") == "McTavish");
    assert(WolfNameMath::Normalize("GHOST") == "GHOST");
    assert(WolfNameMath::Normalize("   ") == "");
    assert(WolfNameMath::Normalize("wolf\x01name\x7F") == "Wolfname");
    assert(WolfNameMath::Normalize("a very long wolf name exceeding thirty two characters").size() <= 32);
    std::printf("test_0559_cpp: all checks passed\n");
    return 0;
}

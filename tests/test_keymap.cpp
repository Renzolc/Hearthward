// SPDX-License-Identifier: GPL-3.0-or-later
// 0.37.2: the rebindable move keys (src/KeyMap.h)
#include "../src/KeyMap.h"
#include <cstdio>
#include <set>
using namespace HW::KeyMap;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
int main()
{
    // ImGuiKey values the framework header fixes
    CHECK(FromImGui(512) == 0x0F);   // Tab
    CHECK(FromImGui(546) == 0x1E);   // A
    CHECK(FromImGui(571) == 0x2C);   // Z
    CHECK(FromImGui(570) == 0x15);   // Y
    CHECK(FromImGui(542) == 0x07);   // 6
    CHECK(FromImGui(536) == 0x0B);   // 0
    CHECK(FromImGui(572) == 0x3B);   // F1
    CHECK(FromImGui(583) == 0x58);   // F12
    CHECK(FromImGui(517) == 0xC9);   // Page Up
    CHECK(FromImGui(522) == 0xD3);   // Delete
    CHECK(FromImGui(523) == 0x0E);   // Backspace
    CHECK(FromImGui(612) == 0x52);   // Num 0
    CHECK(FromImGui(9999) == 0);
    // the defaults all have names that round-trip
    for (const int d : { 0x25, 0x0E, 0xD3, 0x2C, 0x2D, 0xC9, 0xD1, 0xC7, 0xCF, 0x30, 0x31 }) {
        CHECK(Name(d).rfind("key ", 0) != 0);
    }
    CHECK(Name(0x25) == "K" && Name(0x0E) == "Backspace" && Name(0) == "Off" && Name(0x7E) == "key 7E");
    // no scan code and no ImGui key twice
    std::set<int> a, b;
    for (const auto& r : kRows) {
        CHECK(a.insert(r.dik).second);
        CHECK(b.insert(r.imgui).second);
    }
    // conflicts
    const int codes[] = { 0x25, 0x0E, 0xD3 };
    CHECK(Conflict(codes, 3, 2, 0x25) == 0);
    CHECK(Conflict(codes, 3, 0, 0x25) == -1);  // the same control keeps its own key
    CHECK(Conflict(codes, 3, 1, 0x30) == -1);
    CHECK(Conflict(codes, 3, 1, 0) == -1);      // off never conflicts
    // reserved
    CHECK(Reserved(0x2A, true) && Reserved(0x1D, false) && Reserved(0x38, false) && Reserved(0x01, false));
    CHECK(Reserved(0x12, true) && !Reserved(0x12, false));
    CHECK(Reserved(0x0F, true) && !Reserved(0x0F, false));
    CHECK(!Reserved(0x25, true));
    if (!fails) std::printf("keymap: ok\n");
    return fails ? 1 : 0;
}

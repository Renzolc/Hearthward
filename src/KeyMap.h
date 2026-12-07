// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.37.2: the keys of the move mode are rebindable in the menu. This header (no CommonLib, no ImGui; host-tested) holds the key table:
// the SKSE Menu Framework's ImGuiKey values (fixed numbers), the DirectInput scan codes the move mode reads, and the names shown.
#include <cstddef>
#include <format>
#include <string>

namespace HW::KeyMap
{
    struct Row
    {
        int         imgui;  // ImGuiKey value
        int         dik;    // DirectInput scan code (the value stored in the INI)
        const char* name;
    };
    inline constexpr Row kRows[] = {
    { 512, 0x0F, "Tab" },
    { 513, 0xCB, "Left" },
    { 514, 0xCD, "Right" },
    { 515, 0xC8, "Up" },
    { 516, 0xD0, "Down" },
    { 517, 0xC9, "PgUp" },
    { 518, 0xD1, "PgDn" },
    { 519, 0xC7, "Home" },
    { 520, 0xCF, "End" },
    { 521, 0xD2, "Insert" },
    { 522, 0xD3, "Delete" },
    { 523, 0x0E, "Backspace" },
    { 524, 0x39, "Space" },
    { 525, 0x1C, "Enter" },
    { 526, 0x01, "Esc" },
    { 536, 0x0B, "0" },
    { 537, 0x02, "1" },
    { 538, 0x03, "2" },
    { 539, 0x04, "3" },
    { 540, 0x05, "4" },
    { 541, 0x06, "5" },
    { 542, 0x07, "6" },
    { 543, 0x08, "7" },
    { 544, 0x09, "8" },
    { 545, 0x0A, "9" },
    { 546, 0x1E, "A" },
    { 547, 0x30, "B" },
    { 548, 0x2E, "C" },
    { 549, 0x20, "D" },
    { 550, 0x12, "E" },
    { 551, 0x21, "F" },
    { 552, 0x22, "G" },
    { 553, 0x23, "H" },
    { 554, 0x17, "I" },
    { 555, 0x24, "J" },
    { 556, 0x25, "K" },
    { 557, 0x26, "L" },
    { 558, 0x32, "M" },
    { 559, 0x31, "N" },
    { 560, 0x18, "O" },
    { 561, 0x19, "P" },
    { 562, 0x10, "Q" },
    { 563, 0x13, "R" },
    { 564, 0x1F, "S" },
    { 565, 0x14, "T" },
    { 566, 0x16, "U" },
    { 567, 0x2F, "V" },
    { 568, 0x11, "W" },
    { 569, 0x2D, "X" },
    { 570, 0x15, "Y" },
    { 571, 0x2C, "Z" },
    { 572, 0x3B, "F1" },
    { 573, 0x3C, "F2" },
    { 574, 0x3D, "F3" },
    { 575, 0x3E, "F4" },
    { 576, 0x3F, "F5" },
    { 577, 0x40, "F6" },
    { 578, 0x41, "F7" },
    { 579, 0x42, "F8" },
    { 580, 0x43, "F9" },
    { 581, 0x44, "F10" },
    { 582, 0x57, "F11" },
    { 583, 0x58, "F12" },
    { 596, 0x28, "'" },
    { 597, 0x33, "," },
    { 598, 0x0C, "-" },
    { 599, 0x34, "." },
    { 600, 0x35, "/" },
    { 601, 0x27, ";" },
    { 602, 0x0D, "=" },
    { 603, 0x1A, "[" },
    { 604, 0x2B, "\\" },
    { 605, 0x1B, "]" },
    { 606, 0x29, "`" },
    { 607, 0x3A, "Caps Lock" },
    { 608, 0x46, "Scroll Lock" },
    { 609, 0x45, "Num Lock" },
    { 610, 0xB7, "Print Screen" },
    { 611, 0xC5, "Pause" },
    { 612, 0x52, "Num 0" },
    { 613, 0x4F, "Num 1" },
    { 614, 0x50, "Num 2" },
    { 615, 0x51, "Num 3" },
    { 616, 0x4B, "Num 4" },
    { 617, 0x4C, "Num 5" },
    { 618, 0x4D, "Num 6" },
    { 619, 0x47, "Num 7" },
    { 620, 0x48, "Num 8" },
    { 621, 0x49, "Num 9" },
    { 622, 0x53, "Num ." },
    { 623, 0xB5, "Num /" },
    { 624, 0x37, "Num *" },
    { 625, 0x4A, "Num -" },
    { 626, 0x4E, "Num +" },
    { 627, 0x9C, "Num Enter" },
    };
    inline int FromImGui(int a_imguiKey)
    {
        for (const auto& r : kRows) {
            if (r.imgui == a_imguiKey) {
                return r.dik;
            }
        }
        return 0;
    }
    inline std::string Name(int a_dik)
    {
        if (a_dik == 0) {
            return "Off";
        }
        for (const auto& r : kRows) {
            if (r.dik == a_dik) {
                return r.name;
            }
        }
        return std::format("key {:02X}", a_dik);
    }
    // a key that cannot be given to a control: the modifiers (Shift, Ctrl and Alt change what the wheel does) and Esc (it always puts the piece back)
    inline const char* Reserved(int a_dik, bool a_activatePlace)
    {
        switch (a_dik) {
        case 0x2A: case 0x36: return "Shift is the fine-adjust key";
        case 0x1D: case 0x9D: case 0x38: case 0xB8: return "Ctrl and Alt change what the mouse wheel does";
        case 0x01: return "Esc always puts the piece back";
        case 0x12: return a_activatePlace ? "E also sets the piece down (switch that off below to use it)" : nullptr;
        case 0x0F: return a_activatePlace ? "Tab also puts the piece back (switch that off below to use it)" : nullptr;
        default: return nullptr;
        }
    }
    // the index of another control that already uses a_dik, or -1 (a_codes[a_self] is the control being changed; 0 = unbound never conflicts)
    inline int Conflict(const int* a_codes, std::size_t a_n, std::size_t a_self, int a_dik)
    {
        if (a_dik == 0) {
            return -1;
        }
        for (std::size_t i = 0; i < a_n; ++i) {
            if (i != a_self && a_codes[i] == a_dik) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
}

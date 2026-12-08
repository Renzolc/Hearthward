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
// 0.41.0 the camp well: which water path a use takes (host-testable, no game types). tests/test_campwell.cpp
#include <cstdint>

namespace HW::CampWellMath
{
    enum class Mode : std::uint8_t
    {
        kTearsOfKyne = 0,  // Tears of Kyne's own refill path: its IvyRefillActivator keyword on the well's base (its DLL fills on activate)
        kCacoJug = 1,      // no Tears of Kyne: a CACO Jug of Water, as CACO's own wells give
        kPlain = 2,        // neither mod: a drink of cold water (a message only)
    };
    // a_tokKeyword: Tears of Kyne's keyword was found and is on the well's base; a_cacoJug: CACO's Jug of Water resolved
    constexpr Mode Pick(bool a_tokKeyword, bool a_cacoJug)
    {
        return a_tokKeyword ? Mode::kTearsOfKyne : a_cacoJug ? Mode::kCacoJug : Mode::kPlain;
    }
    // the DLL acts on a use only when Tears of Kyne is not the one answering it (never two refills for one press)
    constexpr bool HearthwardAnswers(Mode a_m) { return a_m != Mode::kTearsOfKyne; }
    constexpr const char* Name(Mode a_m)
    {
        return a_m == Mode::kTearsOfKyne ? "Tears of Kyne" : a_m == Mode::kCacoJug ? "CACO jug" : "plain";
    }
    // a CACO jug a use, at most one every a_cooldownS real seconds (an activate held down or spammed gives one jug, not ten)
    constexpr bool JugReady(double a_nowS, double a_lastS, double a_cooldownS) { return a_lastS < 0.0 || a_nowS - a_lastS >= a_cooldownS; }
}

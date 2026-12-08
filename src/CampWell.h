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
// 0.41.0 the camp well (HW_CampWell, Renzo-Hearthward.esp ACTI 0xE78, the vanilla farm well mesh by path).
// With Tears of Kyne it is one of that mod's refill points: Tears of Kyne's DLL refills on any activation of an ACTI whose base has its
// IvyRefillActivator keyword (its well buckets and drinking-water stands carry it), so at kDataLoaded the keyword is added to the
// well's base in memory and Tears of Kyne answers the press itself. Without Tears of Kyne the well gives a CACO Jug of Water (as CACO's
// wells do) or, with neither mod, only a drink of cold water. No master on either mod: both are found at run time.
#include "CampWellMath.h"
#include <array>
#include <string>
#include <vector>

namespace HW::CampWell
{
    constexpr std::uint32_t kWellId = 0xE78;  // ACTI HW_CampWell (Renzo-Hearthward.esp)
    void                    Install();        // kDataLoaded (Bundles::Install): find the well, Tears of Kyne's keyword, CACO's jug
    bool                    IsWell(const RE::TESBoundObject* a_base);
    void                    Use(RE::FormID a_ref);  // main thread: the player activated a camp well
    CampWellMath::Mode      ModeNow();
    std::string             StatusLine();           // "Tears of Kyne refills waterskins" / ...
    std::vector<std::array<std::string, 3>> Tests();  // test mode, main thread: status, name, detail
}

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
// Hearthward's own files are also available under the MIT license (LICENSE-MIT).

#pragma once
// 0.7.0 camp bundles: piece layouts. Camp-local units (70 = 1 m): +Y points away from where you stood
// when you dropped the bundle (the camp's back), +X to your right, z above the levelled ground.
// Campfire.esm pieces are preferred; an entry with alt=true is placed only when the entry before it did
// not resolve (Campfire not installed). verify_ids.py checks every vanilla/DLC/Campfire piece here.
#include "Layouts.h"

namespace HW::BundleLayouts
{
    using Layouts::Item;
    using Layouts::Opt;
    using Layouts::Role;

    struct Piece
    {
        Item it;
        bool alt;  // fallback for the entry before it
    };

    // Hearthward's own records (Renzo-Hearthward.esp, ESL block 0xE00-0xE7F; see esp/build_esp.py).
    inline constexpr RE::FormID kKitHunter = 0xE10;
    inline constexpr RE::FormID kDryingRack = 0xE14;

    // Hunter's Camp (about 6 x 5 m): lean-to at the back opening toward the fire, fur bedroll inside it,
    // fire with a cook pot over it in front, tanning rack on the left, drying rack on the right, the camp
    // kit by the entrance, follower bedrolls beside the lean-to (Opt::kBed1/kBed2, iFollowerBedrolls).
    inline constexpr Piece kHunter[] = {
        { { "Campfire.esm", 0x000A91, 0.0f, 200.0f, 0.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_SmallHideStatic" }, false },
        { { "Skyrim.esm", 0x054623, 0.0f, 200.0f, 90.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeLeanTo01" }, true },
        { { "Skyrim.esm", 0x0B8371, 0.0f, 230.0f, 2.0f, 180.0f, 1.000f, Role::kBed, Opt::kCore, false, "BedrollGround" }, false },
        { { "Skyrim.esm", 0x035F4C, 0.0f, -130.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -130.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        // the pot's bounds run y -10..64: set back 27 so the pot hangs over the middle of the fire
        { { "Skyrim.esm", 0x1010B3, 0.0f, -157.0f, 0.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false },
        { { "Skyrim.esm", 0x0727A1, -290.0f, -20.0f, 0.0f, 90.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingTanningRackMarker" }, false },
        { { "Renzo-Hearthward.esp", kDryingRack, 290.0f, -20.0f, 0.0f, 270.0f, 1.300f, Role::kStation, Opt::kCore, false, "HW_DryingRack" }, false },
        { { "Renzo-Hearthward.esp", kKitHunter, 150.0f, -330.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Hunter" }, false },
        { { "Skyrim.esm", 0x0B8371, -300.0f, 260.0f, 2.0f, 180.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "BedrollGround" }, false },
        { { "Skyrim.esm", 0x0B8371, 300.0f, 260.0f, 2.0f, 180.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "BedrollGround" }, false },
    };
}

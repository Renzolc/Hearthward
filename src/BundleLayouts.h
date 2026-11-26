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
    inline constexpr RE::FormID kKitWar = 0xE11;
    inline constexpr RE::FormID kWarRack = 0xE1B;  // CONT: the War Camp weapon rack (stores gear; the first three are laid out)
    inline constexpr RE::FormID kKitRoost = 0xE12;
    inline constexpr RE::FormID kChalice = 0xE15;   // ACTI: the Night Roost blood chalice
    inline constexpr RE::FormID kRoostLight = 0xE51; // LIGH: dim red
    inline constexpr RE::FormID kKitCaravan = 0xE13;
    inline constexpr RE::FormID kCaravanTrunk = 0xE18;  // CONT base; the one persistent trunk REFR (0xE19) is moved in and out
    inline constexpr RE::FormID kHitchPost = 0xE1C;     // ACTI: the caravan hitching post (Travel)
    inline constexpr RE::FormID kCaravanLight = 0xE52;  // LIGH: warm lantern glow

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

    // Warrior's War Camp (about 9 x 8 m): a large tent at the back (Imperial, its snow version in snowy weather, or
    // Nord with iWarTentStyle=1; exactly one is placed) with the cot inside it (a hay bedroll on a low plank
    // pallet), anvil, grindstone and armour workbench in a row on the left, the weapon rack and arms crate by the
    // tent's front, the fire in the middle, the training dummy out on the open right side, follower bedrolls by the
    // fire and the camp kit near where you stood.
    inline constexpr Piece kWar[] = {
        { { "Skyrim.esm", 0x0800D9, 0.0f, 200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLarge" }, false },
        { { "Skyrim.esm", 0x0BE2A3, 0.0f, 200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLargeSnow" }, false },
        { { "Skyrim.esm", 0x0800DE, 0.0f, 200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "NorTentLarge" }, false },
        { { "Skyrim.esm", 0x0F6307, 0.0f, 260.0f, 10.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeScaffoldTop0Sided01Planks" }, false },  // the cot's low frame
        { { "Skyrim.esm", 0x0189AD, 0.0f, 260.0f, 32.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, false, "BedrollHay01F" }, false },
        { { "Skyrim.esm", 0x01A2AD, -360.0f, -40.0f, 0.0f, 90.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingBlacksmithAnvil" }, false },
        { { "Skyrim.esm", 0x06E9C2, -360.0f, 110.0f, 0.0f, 90.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingBlacksmithSharpeningWheel" }, false },
        { { "Skyrim.esm", 0x0D932F, -360.0f, 260.0f, 0.0f, 90.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingBlacksmithArmorWorkbench" }, false },
        { { "Renzo-Hearthward.esp", kWarRack, 110.0f, -150.0f, 0.0f, 0.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_WarRack" }, false },
        { { "Skyrim.esm", 0x0DAE80, 230.0f, -150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate01" }, false },  // the arms crate
        { { "Skyrim.esm", 0x035F4C, 0.0f, -300.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -300.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        { { "Skyrim.esm", 0x0DB894, 420.0f, -300.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "CombatDummy01" }, false },
        { { "Renzo-Hearthward.esp", kKitWar, -170.0f, -470.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_War" }, false },
        { { "Skyrim.esm", 0x0B8371, -260.0f, -330.0f, 2.0f, 60.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "BedrollGround" }, false },
        { { "Skyrim.esm", 0x0B8371, 190.0f, -450.0f, 2.0f, 300.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "BedrollGround" }, false },
    };

    // Vampire's Night Roost (about 6 x 8 m): Campfire's closed large leather tent (vanilla Imperial tent without
    // Campfire) with two dark hangings at its mouth, the coffin at the back, the blood chalice on a small altar on the
    // left, the alchemy table on the right, one dim red light and no fire. Follower bedrolls outside the tent's sides,
    // the camp kit outside the mouth.
    inline constexpr Piece kRoost[] = {
        { { "Campfire.esm", 0x000ADE, 0.0f, 150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_LargeLeatherStatic" }, false },
        { { "Skyrim.esm", 0x0800D9, 0.0f, 150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLarge" }, true },
        { { "Skyrim.esm", 0x0E9D70, -150.0f, -135.0f, 270.0f, 90.0f, 0.240f, Role::kDecor, Opt::kCore, false, "SOVTapestry01" }, false },
        { { "Skyrim.esm", 0x0E9D70, 150.0f, -135.0f, 270.0f, 90.0f, 0.240f, Role::kDecor, Opt::kCore, false, "SOVTapestry01" }, false },
        { { "Dawnguard.esm", 0x00CCF0, 0.0f, 340.0f, 0.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, true, "DLC1VampireCoffinHoriz01" }, false },
        { { "Skyrim.esm", 0x0EAB24, 0.0f, 340.0f, 0.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, false, "VampireCoffin01" }, true },
        { { "Skyrim.esm", 0x0289DA, -120.0f, 170.0f, 30.0f, 90.0f, 0.600f, Role::kDecor, Opt::kCore, false, "RuinsAltar" }, false },
        { { "Renzo-Hearthward.esp", kChalice, -120.0f, 170.0f, 55.0f, 0.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_BloodChalice" }, false },
        { { "Skyrim.esm", 0x0BAD0C, 130.0f, 170.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingAlchemyWorkbench" }, false },
        { { "Renzo-Hearthward.esp", kRoostLight, 0.0f, 200.0f, 200.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_RoostLight" }, false },
        { { "Renzo-Hearthward.esp", kKitRoost, 150.0f, -330.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Roost" }, false },
        { { "Skyrim.esm", 0x0B8371, -330.0f, 150.0f, 2.0f, 0.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "BedrollGround" }, false },
        { { "Skyrim.esm", 0x0B8371, 330.0f, 150.0f, 2.0f, 0.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "BedrollGround" }, false },
    };

    // Nomad's Caravan (about 10 x 7 m): a vendor cart along the back right, a hide lean-to off its left with the
    // bedroll inside, the trunk (one persistent chest that keeps its contents between camps) between them, a small
    // fire with a cook pot in front, a lantern by the cart, the hitching post 4 m out to the right (use it to travel),
    // the camp kit near where you stood and follower bedrolls by the fire.
    inline constexpr Piece kCaravan[] = {
        { { "Campfire.esm", 0x000A91, -250.0f, 200.0f, 0.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_SmallHideStatic" }, false },
        { { "Skyrim.esm", 0x054623, -250.0f, 200.0f, 90.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeLeanTo01" }, true },
        { { "Skyrim.esm", 0x0B8371, -250.0f, 230.0f, 2.0f, 180.0f, 1.000f, Role::kBed, Opt::kCore, false, "BedrollGround" }, false },
        { { "Skyrim.esm", 0x0C18E2, 260.0f, 240.0f, 40.0f, 90.0f, 1.000f, Role::kDecor, Opt::kCore, false, "VendorCartStatic01" }, false },
        { { "Renzo-Hearthward.esp", kCaravanTrunk, 40.0f, 320.0f, 0.0f, 0.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_CaravanTrunk" }, false },
        { { "Skyrim.esm", 0x09151C, 150.0f, 110.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Lantern" }, false },
        { { "Renzo-Hearthward.esp", kCaravanLight, 150.0f, 110.0f, 60.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_CaravanLight" }, false },
        { { "Skyrim.esm", 0x035F4C, 0.0f, -120.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -120.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        { { "Skyrim.esm", 0x1010B3, 0.0f, -147.0f, 0.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false },
        { { "Renzo-Hearthward.esp", kHitchPost, 500.0f, -60.0f, 0.0f, 0.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_HitchPost" }, false },
        { { "Renzo-Hearthward.esp", kKitCaravan, 300.0f, -360.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Caravan" }, false },
        { { "Skyrim.esm", 0x0B8371, -300.0f, -250.0f, 2.0f, 60.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "BedrollGround" }, false },
        { { "Skyrim.esm", 0x0B8371, -80.0f, -390.0f, 2.0f, 0.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "BedrollGround" }, false },
    };
}

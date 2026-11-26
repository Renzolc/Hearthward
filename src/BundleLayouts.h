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
    // War Camp arms crate centre (camp-local); keep in step with its kWar row. The rack's weapons are laid out on it.
    inline constexpr float kArmsCrateX = 200.0f;
    inline constexpr float kArmsCrateY = -150.0f;
    inline constexpr RE::FormID kKitWar = 0xE11;
    inline constexpr RE::FormID kWarRack = 0xE1B;  // CONT: the War Camp weapon rack (stores gear; the first three are laid out)
    inline constexpr RE::FormID kKitRoost = 0xE12;
    inline constexpr RE::FormID kChalice = 0xE15;   // ACTI: the Night Roost blood chalice
    inline constexpr RE::FormID kRoostLight = 0xE51; // LIGH: dim red
    inline constexpr RE::FormID kKitCaravan = 0xE13;
    inline constexpr RE::FormID kCaravanTrunk = 0xE18;  // CONT base; the one persistent trunk REFR (0xE19) is moved in and out
    inline constexpr RE::FormID kHitchPost = 0xE1C;     // ACTI: the caravan hitching post (Travel)
    inline constexpr RE::FormID kCaravanLight = 0xE52;  // LIGH: warm lantern glow

    // Hunter's Camp (about 7 x 6 m), 0.7.0 redesign: a hide lean-to at the back, turned a little off square so the
    // camp doesn't look stamped out, with a fur bedroll on a bear pelt inside; the fire a step right of centre with
    // the cook pot over it and a low stump to sit on; the tanning rack on the left angled toward the fire with a
    // small woodpile beside it; the meat-drying rack (a pole frame with a pelt hung on it) on the right; firewood
    // and a chopping block behind the drying rack, a horned deer skull by the lean-to and an archery target at the
    // back right. The camp kit is by where you stood, follower bedrolls either side of the fire facing it.
    // (0.7.0: BedrollGround is only an editor marker with no visible mesh; every camp now uses Bedroll01.)
    inline constexpr Piece kHunter[] = {
        { { "Campfire.esm", 0x000A91, 0.0f, 210.0f, 0.0f, 172.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_SmallHideStatic" }, false },
        { { "Skyrim.esm", 0x054623, 0.0f, 210.0f, 90.0f, 172.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeLeanTo01" }, true },
        { { "Skyrim.esm", 0x05C016, 0.0f, 245.0f, 1.0f, 172.0f, 0.750f, Role::kDecor, Opt::kCore, false, "PeltFloor02" }, false },
        { { "Skyrim.esm", 0x036ED3, 0.0f, 250.0f, 3.0f, 172.0f, 1.000f, Role::kBed, Opt::kCore, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x035F4C, 20.0f, -110.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 20.0f, -110.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        // the pot's mesh sits at y 13..64 and z 42..94 of its origin: set back 38 and down 4 so it hangs from the spit
        { { "Skyrim.esm", 0x1010B3, 20.0f, -148.0f, -4.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false },
        { { "Skyrim.esm", 0x1018E3, 20.0f, -110.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CookingSpitSm01" }, false },  // the pot hangs from it
        { { "Skyrim.esm", 0x0B7889, 150.0f, -205.0f, 0.0f, 30.0f, 0.500f, Role::kDecor, Opt::kCore, false, "TreePineForestCutStump02" }, false },  // a seat by the fire
        { { "Skyrim.esm", 0x0727A1, -290.0f, 10.0f, 0.0f, 65.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingTanningRackMarker" }, false },
        { { "Skyrim.esm", 0x0185B6, -330.0f, -95.0f, 0.0f, 120.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FirewoodPileSmall01" }, false },
        { { "Renzo-Hearthward.esp", kDryingRack, 265.0f, 25.0f, -12.0f, 290.0f, 0.750f, Role::kStation, Opt::kCore, false, "HW_DryingRack" }, false },
        { { "Skyrim.esm", 0x05C035, 265.0f, 25.0f, 78.0f, 20.0f, 0.550f, Role::kDecor, Opt::kCore, false, "PeltHanging01" }, false },  // drying on the rack
        { { "Skyrim.esm", 0x0185B5, 205.0f, 245.0f, 0.0f, 195.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FirewoodPileMedium01" }, false },
        { { "Skyrim.esm", 0x02F590, 170.0f, 145.0f, 0.0f, 25.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ChoppingBlock01" }, false },
        { { "Skyrim.esm", 0x073CC2, -205.0f, 175.0f, 0.0f, 35.0f, 1.000f, Role::kDecor, Opt::kCore, false, "BoneDeerSkullHornedStatic" }, false },
        { { "Skyrim.esm", 0x066AF4, 345.0f, 235.0f, 0.0f, 245.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTargetTripod" }, false },
        { { "Skyrim.esm", 0x066AF6, 345.0f, 235.0f, 0.0f, 245.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTarget" }, false },
        { { "Renzo-Hearthward.esp", kKitHunter, -130.0f, -330.0f, 0.0f, 340.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Hunter" }, false },
        { { "Skyrim.esm", 0x036ED3, -270.0f, -225.0f, 3.0f, 60.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x036ED3, 275.0f, -205.0f, 3.0f, 300.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false },
    };

    // War Camp (about 10 x 9 m), 0.7.0 redesign: a working field camp. The large tent at the back (Imperial, its snow
    // version in snowy weather, or Nord with iWarTentStyle=1; exactly one is placed) with the cot inside on its plank
    // pallet. The smithy on the left as a little yard: armour workbench by the tent, grindstone, then the anvil angled
    // toward the fire, with a barrel, crates and a small woodpile around them. The weapon rack stands against the
    // tent's front with the arms crate in front of it (weapons laid out on it). The fire has a bench and the follower
    // bedrolls around it; the training yard is the open right side with the dummy; stores (barrels, a crate) by the tent.
    inline constexpr Piece kWar[] = {
        { { "Skyrim.esm", 0x0800D9, 0.0f, 200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLarge" }, false },
        { { "Skyrim.esm", 0x0BE2A3, 0.0f, 200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLargeSnow" }, false },
        { { "Skyrim.esm", 0x0800DE, 0.0f, 200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "NorTentLarge" }, false },
        { { "Skyrim.esm", 0x0F6307, 0.0f, 260.0f, 10.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeScaffoldTop0Sided01Planks" }, false },  // the cot's low frame
        { { "Skyrim.esm", 0x0189AD, 0.0f, 260.0f, 32.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, false, "BedrollHay01F" }, false },
        { { "Skyrim.esm", 0x0D932F, -340.0f, 270.0f, 0.0f, 80.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingBlacksmithArmorWorkbench" }, false },
        { { "Skyrim.esm", 0x06E9C2, -390.0f, 110.0f, 0.0f, 100.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingBlacksmithSharpeningWheel" }, false },
        { { "Skyrim.esm", 0x01A2AD, -320.0f, -70.0f, 0.0f, 60.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingBlacksmithAnvil" }, false },
        { { "Skyrim.esm", 0x10C0E3, -450.0f, -10.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x0DAE82, -455.0f, 215.0f, 0.0f, 95.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },
        { { "Skyrim.esm", 0x0DAE82, -455.0f, 215.0f, 31.0f, 80.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },  // stacked
        { { "Skyrim.esm", 0x0185B6, -430.0f, -150.0f, 0.0f, 20.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FirewoodPileSmall01" }, false },
        { { "Renzo-Hearthward.esp", kWarRack, 200.0f, -95.0f, 0.0f, 180.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_WarRack" }, false },  // backed against the tent front
        { { "Skyrim.esm", 0x0DAE80, 200.0f, -150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate01" }, false },  // the arms crate (kArmsCrateX/Y)
        { { "Skyrim.esm", 0x035F4C, -20.0f, -300.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, -20.0f, -300.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        { { "Skyrim.esm", 0x02E6CF, -200.0f, -250.0f, 0.0f, 250.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonBench01" }, false },  // a bench by the fire, facing it
        { { "Skyrim.esm", 0x0DB894, 410.0f, -230.0f, 0.0f, 240.0f, 1.000f, Role::kStation, Opt::kCore, false, "CombatDummy01" }, false },
        { { "Skyrim.esm", 0x10C0E3, 290.0f, 250.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x10C0E3, 330.0f, 190.0f, 0.0f, 40.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x0DAE82, 300.0f, 320.0f, 0.0f, 350.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },
        { { "Renzo-Hearthward.esp", kKitWar, -110.0f, -500.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_War" }, false },
        { { "Skyrim.esm", 0x036ED3, -250.0f, -430.0f, 2.0f, 40.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x036ED3, 170.0f, -430.0f, 2.0f, 320.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false },
    };

    // Night Roost (about 9 x 9 m), 0.7.0 redesign: Campfire's closed large leather tent (vanilla Imperial tent
    // without Campfire) with a dark runner from the mouth to the coffin, the blood chalice on a low altar with a skull
    // and a blood bowl beside it, the alchemy table across from it on a fur, and horn candles flanking the mouth.
    // Dark hangings at the mouth, a dim red light, no fire. Follower bedrolls on furs against the tent's sides; the
    // camp kit by where you stood.
    inline constexpr Piece kRoost[] = {
        { { "Campfire.esm", 0x000ADE, 0.0f, 150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_LargeLeatherStatic" }, false },
        { { "Skyrim.esm", 0x0800D9, 0.0f, 150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLarge" }, true },
        { { "Skyrim.esm", 0x0E9D70, -150.0f, -135.0f, 270.0f, 90.0f, 0.240f, Role::kDecor, Opt::kCore, false, "SOVTapestry01" }, false },
        { { "Skyrim.esm", 0x0E9D70, 150.0f, -135.0f, 270.0f, 90.0f, 0.240f, Role::kDecor, Opt::kCore, false, "SOVTapestry01" }, false },
        { { "Skyrim.esm", 0x0B7E3E, 0.0f, 170.0f, 1.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Rug09" }, false },  // runner from the mouth to the coffin
        { { "Dawnguard.esm", 0x00CCF0, 0.0f, 350.0f, 0.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, true, "DLC1VampireCoffinHoriz01" }, false },
        { { "Skyrim.esm", 0x0EAB24, 0.0f, 350.0f, 0.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, false, "VampireCoffin01" }, true },
        { { "Skyrim.esm", 0x0289DA, -140.0f, 200.0f, 30.0f, 90.0f, 0.600f, Role::kDecor, Opt::kCore, false, "RuinsAltar" }, false },
        { { "Renzo-Hearthward.esp", kChalice, -140.0f, 185.0f, 55.0f, 0.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_BloodChalice" }, false },
        { { "Skyrim.esm", 0x0C49EF, -133.0f, 235.0f, 59.0f, 200.0f, 1.000f, Role::kDecor, Opt::kCore, false, "BoneHumanSkullFullStatic" }, false },
        { { "Skyrim.esm", 0x0ACAFC, -145.0f, 135.0f, 55.0f, 0.0f, 0.800f, Role::kDecor, Opt::kCore, false, "HagravenBloodbowl01" }, false },
        { { "Skyrim.esm", 0x05C015, 150.0f, 175.0f, 1.0f, 90.0f, 0.800f, Role::kDecor, Opt::kCore, false, "PeltFloor01" }, false },
        { { "Skyrim.esm", 0x0BAD0C, 200.0f, 190.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingAlchemyWorkbench" }, false },
        { { "Skyrim.esm", 0x01F249, -190.0f, -175.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CandleHornFloor01" }, false },
        { { "Skyrim.esm", 0x01F249, 190.0f, -175.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CandleHornFloor01" }, false },
        { { "Skyrim.esm", 0x0C842B, 95.0f, 330.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "GlazedCandlesStatic02" }, false },  // by the coffin
        { { "Renzo-Hearthward.esp", kRoostLight, 0.0f, 200.0f, 200.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_RoostLight" }, false },
        { { "Renzo-Hearthward.esp", kKitRoost, 150.0f, -330.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Roost" }, false },
        { { "Skyrim.esm", 0x05C017, -310.0f, 110.0f, 1.0f, 10.0f, 0.800f, Role::kDecor, Opt::kBed1, false, "PeltFloor03" }, false },
        { { "Skyrim.esm", 0x036ED3, -310.0f, 110.0f, 3.0f, 10.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x05C017, 310.0f, 110.0f, 1.0f, 350.0f, 0.800f, Role::kDecor, Opt::kBed2, false, "PeltFloor03" }, false },
        { { "Skyrim.esm", 0x036ED3, 310.0f, 110.0f, 3.0f, 350.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false },
    };

    // Nomad's Caravan (about 10 x 9 m), 0.7.0 redesign: the vendor cart at the back right, angled as if just pulled
    // off the road, with barrels and crates unloaded beside it; the hitching post in front of the cart with a hay
    // mound for the horse. The hide lean-to at the back left with its bedroll and the travelling trunk at its foot.
    // A small table with the lantern on it between the two, the fire in the middle with the pot hung from a spit and
    // a bench beside it; follower bedrolls around the fire, the camp kit by where you stood.
    inline constexpr Piece kCaravan[] = {
        { { "Campfire.esm", 0x000A91, -250.0f, 200.0f, 0.0f, 165.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_SmallHideStatic" }, false },
        { { "Skyrim.esm", 0x054623, -250.0f, 200.0f, 90.0f, 165.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeLeanTo01" }, true },
        { { "Skyrim.esm", 0x036ED3, -250.0f, 230.0f, 2.0f, 165.0f, 1.000f, Role::kBed, Opt::kCore, false, "Bedroll01" }, false },
        { { "Renzo-Hearthward.esp", kCaravanTrunk, -120.0f, 90.0f, 0.0f, 250.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_CaravanTrunk" }, false },
        { { "Skyrim.esm", 0x0C18E2, 300.0f, 200.0f, 40.0f, 60.0f, 1.000f, Role::kDecor, Opt::kCore, false, "VendorCartStatic01" }, false },
        { { "Skyrim.esm", 0x10C0E3, 150.0f, 330.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x10C0E3, 95.0f, 360.0f, 0.0f, 30.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x0DAE82, 180.0f, 250.0f, 0.0f, 20.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },
        { { "Skyrim.esm", 0x0DAE82, 180.0f, 250.0f, 31.0f, 35.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },  // stacked
        { { "Skyrim.esm", 0x02F239, 60.0f, 120.0f, 0.0f, 15.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonTableSquare01" }, false },
        { { "Skyrim.esm", 0x09151C, 60.0f, 120.0f, 63.0f, 15.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Lantern" }, false },  // on the table
        { { "Renzo-Hearthward.esp", kCaravanLight, 60.0f, 120.0f, 110.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_CaravanLight" }, false },
        { { "Skyrim.esm", 0x035F4C, 0.0f, -140.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -140.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        // the pot's mesh sits at y 13..64 and z 42..94 of its origin: set back 38 and down 4 so it hangs from the spit
        { { "Skyrim.esm", 0x1010B3, 0.0f, -178.0f, -4.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false },
        { { "Skyrim.esm", 0x1018E3, 0.0f, -140.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CookingSpitSm01" }, false },  // the pot hangs from it
        { { "Skyrim.esm", 0x02E6CF, 170.0f, -200.0f, 0.0f, 290.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonBench01" }, false },  // a bench by the fire, facing it
        { { "Renzo-Hearthward.esp", kHitchPost, 470.0f, -80.0f, 0.0f, 0.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_HitchPost" }, false },
        { { "Skyrim.esm", 0x019B13, 500.0f, -190.0f, 0.0f, 30.0f, 0.800f, Role::kDecor, Opt::kCore, false, "HayMound01" }, false },  // feed for the horse
        { { "Renzo-Hearthward.esp", kKitCaravan, -60.0f, -500.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Caravan" }, false },
        { { "Skyrim.esm", 0x036ED3, -300.0f, -230.0f, 2.0f, 60.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x036ED3, -150.0f, -390.0f, 2.0f, 15.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false },
    };
}

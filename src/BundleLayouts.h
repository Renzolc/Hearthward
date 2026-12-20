// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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
#include <cstdint>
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
        bool alt;               // fallback for the entry before it
        std::int8_t up{ -1 };   // 0.8.0: Hunter upgrade bit required to place this piece; -1 = no requirement
        std::int8_t hideIf{ -1 };  // hide this piece when that upgrade bit is built (lean-to vs lodge, single target vs range)
    };

    // 0.8.0 Hunter upgrade bits (HWK1 mask). Must stay in step with docs/plans/camp_layout.json.
    enum Up : std::int8_t
    {
        kUpBoard = 0,
        kUpChest = 1,
        kUpArrows = 2,
        kUpLights = 3,
        kUpDen = 4,
        kUpFletch = 5,
        kUpSmoke = 6,
        kUpTan2 = 7,
        kUpLodge = 8,
        kUpRange = 9,
        kUpSpit = 10,
        kUpLookout = 11,
        kUpBowRack = 12,
        kUpPlaque = 13,
        kUpKennel = 14,
        kUpWall = 15,
        kUpCot = 16,
        kUpCrown = 17,
        kUpCount = 18
    };

    // Hearthward's own records (Hearthward.esp, ESL block 0xE00-0xE7F; see esp/build_esp.py).
    inline constexpr RE::FormID kKitHunter = 0xE10;
    inline constexpr RE::FormID kDryingRack = 0xE14;
    // 0.8.0 Hunter camp upgrades and the Set up Camp power (esp/build_esp.py).
    inline constexpr RE::FormID kSetUpCampPower = 0xE60;
    inline constexpr RE::FormID kSetUpCampEffect = 0xE61;
    inline constexpr RE::FormID kBreakDownCampPower = 0xE84;
    inline constexpr RE::FormID kBreakDownCampEffect = 0xE85;
    inline constexpr RE::FormID kLearnedCamp = 0xE62;
    inline constexpr RE::FormID kTrophyBoard = 0xE64;
    inline constexpr RE::FormID kTrophyRack = 0xF0F;  // 0.52.0
    inline constexpr RE::FormID kHunterChest = 0xE66;
    inline constexpr RE::FormID kFletchingBench = 0xE67;
    inline constexpr RE::FormID kHunterBowRack = 0xE69;
    inline constexpr RE::FormID kHunterRankGlob = 0xE6A;
    inline constexpr RE::FormID kBuffSkinnersRest = 0xE70;  // rank 0..5 are 0xE70..0xE75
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
    // 0.19.0 neutral starter camp (esp/sites_data.INST_BLOCK)
    inline constexpr RE::FormID kKitNeutral = 0xCA2;
    inline constexpr RE::FormID kNeutralChest = 0xCA4;
    inline constexpr RE::FormID kBuilderCamp = 0x874;  // FURN: the camp builder workbench
    // 0.20.0 Arcane Camp
    inline constexpr RE::FormID kKitArcane = 0xCCE;
    inline constexpr RE::FormID kArcaneLight = 0xCD3;  // LIGH: pale violet

    // Hunter's Camp (0.8.0 compact layout). Origins span about 6.1 x 5.8 m (visual about 7.5 x 7.4 m);
    // later upgrade tiers grow only modestly, mostly upward or against the shelter, staying under 10 x 9 m.
    // Coordinates come from docs/plans/camp_layout.json (compact Hunter layout).
    // (0.7.0: BedrollGround is only an editor marker with no visible mesh; every camp now uses Bedroll01.)
    inline constexpr Piece kHunter[] = {
        { { "Campfire.esm", 0x000A91, 0.0f, 185.0f, 0.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "_Camp_Tent_SmallHideStatic" }, false, -1, 8 },
        { { "Skyrim.esm", 0x054623, 0.0f, 185.0f, 90.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeLeanTo01" }, true, -1, 8 },
        { { "Skyrim.esm", 0x05C016, 0.0f, 200.0f, 1.0f, 180.0f, 0.750f, Role::kDecor, Opt::kCore, false, "PeltFloor02" }, false, -1, -1 },
        { { "Skyrim.esm", 0x036ED3, 0.0f, 205.0f, 3.0f, 180.0f, 1.000f, Role::kBed, Opt::kCore, false, "Bedroll01" }, false, -1, -1 },
        { { "Skyrim.esm", 0x035F4C, 10.0f, -70.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false, -1, -1 },
        { { "Skyrim.esm", 0x0CD824, 10.0f, -70.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, true, -1, -1 },
        { { "Skyrim.esm", 0x1010B3, 10.0f, -108.0f, -4.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false, -1, -1 },
        { { "Skyrim.esm", 0x1018E3, 10.0f, -70.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CookingSpitSm01" }, false, -1, -1 },
        { { "Skyrim.esm", 0x0B7889, 120.0f, -140.0f, 0.0f, 30.0f, 0.500f, Role::kDecor, Opt::kCore, false, "TreePineForestCutStump02" }, false, -1, -1 },
        { { "Skyrim.esm", 0x0727A1, -200.0f, 30.0f, 0.0f, 70.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingTanningRackMarker" }, false, -1, -1 },
        { { "Skyrim.esm", 0x0185B6, -210.0f, -80.0f, 0.0f, 120.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FirewoodPileSmall01" }, false, -1, -1 },
        { { "Hearthward.esp", kDryingRack, 200.0f, 20.0f, -12.0f, 270.0f, 0.650f, Role::kStation, Opt::kCore, false, "HW_DryingRack" }, false, -1, -1 },
        { { "Skyrim.esm", 0x05C035, 200.0f, 20.0f, 70.0f, 0.0f, 0.500f, Role::kDecor, Opt::kCore, false, "PeltHanging01" }, false, -1, -1 },
        { { "Skyrim.esm", 0x0185B5, 175.0f, 150.0f, 0.0f, 195.0f, 0.850f, Role::kDecor, Opt::kCore, false, "FirewoodPileMedium01" }, false, -1, -1 },
        { { "Skyrim.esm", 0x02F590, 145.0f, 105.0f, 0.0f, 25.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ChoppingBlock01" }, false, -1, -1 },
        { { "Skyrim.esm", 0x073CC2, -145.0f, 145.0f, 0.0f, 35.0f, 1.000f, Role::kDecor, Opt::kCore, false, "BoneDeerSkullHornedStatic" }, false, -1, -1 },
        { { "Skyrim.esm", 0x066AF4, 215.0f, 170.0f, 0.0f, 240.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTargetTripod" }, false, -1, 9 },
        { { "Skyrim.esm", 0x066AF6, 215.0f, 170.0f, 0.0f, 240.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTarget" }, false, -1, 9 },
        { { "Hearthward.esp", kKitHunter, -70.0f, -195.0f, 0.0f, 340.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Hunter" }, false, -1, -1 },
        { { "Skyrim.esm", 0x036ED3, -195.0f, -155.0f, 3.0f, 50.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false, -1, -1 },
        { { "Skyrim.esm", 0x036ED3, 195.0f, -155.0f, 3.0f, 310.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false, -1, -1 },
        { { "Hearthward.esp", kTrophyBoard, -300.0f, 40.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_TrophyBoard" }, false, 0, -1 },
        { { "Hearthward.esp", kHunterChest, -150.0f, -200.0f, 0.0f, 10.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_HunterChest" }, false, 1, -1 },
        { { "Skyrim.esm", 0x10C0E3, 95.0f, -200.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false, 2, -1 },
        { { "Skyrim.esm", 0x07A603, 125.0f, -200.0f, 0.0f, 15.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CrateSmall01" }, false, 2, -1 },
        { { "Skyrim.esm", 0x09151C, -55.0f, 155.0f, 90.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Lantern" }, false, 3, -1 },
        { { "Skyrim.esm", 0x09151C, 55.0f, -95.0f, 55.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Lantern" }, false, 3, -1 },
        { { "Skyrim.esm", 0x019B13, -120.0f, 200.0f, 0.0f, 20.0f, 0.800f, Role::kDecor, Opt::kCore, false, "HayMound01" }, false, 4, -1 },
        { { "Skyrim.esm", 0x05C015, -120.0f, 200.0f, 1.0f, 20.0f, 0.700f, Role::kDecor, Opt::kCore, false, "PeltFloor01" }, false, 4, -1 },
        { { "Hearthward.esp", kFletchingBench, -200.0f, -45.0f, 0.0f, 70.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_FletchingBench" }, false, 5, -1 },
        { { "Skyrim.esm", 0x0A56FD, 205.0f, 95.0f, -8.0f, 270.0f, 0.600f, Role::kStation, Opt::kCore, false, "FishRack02" }, false, 6, -1 },
        { { "Skyrim.esm", 0x0727A1, -200.0f, 115.0f, 0.0f, 80.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingTanningRackMarker" }, false, 7, -1 },
        { { "Campfire.esm", 0x000AF3, 0.0f, 180.0f, 0.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "_Camp_Tent_LargeHideStatic" }, false, 8, -1 },
        { { "Skyrim.esm", 0x0800DE, 0.0f, 180.0f, 0.0f, 180.0f, 0.850f, Role::kDecor, Opt::kCore, false, "NorTentLarge" }, true, 8, -1 },
        { { "Skyrim.esm", 0x036ED3, 90.0f, 215.0f, 3.0f, 200.0f, 1.000f, Role::kFollowerBed, Opt::kCore, false, "Bedroll01" }, false, 8, -1 },
        { { "Skyrim.esm", 0x066AF4, 250.0f, 40.0f, 0.0f, 270.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTargetTripod" }, false, 9, -1 },
        { { "Skyrim.esm", 0x066AF6, 250.0f, 40.0f, 0.0f, 270.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTarget" }, false, 9, -1 },
        { { "Skyrim.esm", 0x066AF4, 250.0f, 110.0f, 0.0f, 270.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTargetTripod" }, false, 9, -1 },
        { { "Skyrim.esm", 0x066AF6, 250.0f, 110.0f, 0.0f, 270.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTarget" }, false, 9, -1 },
        { { "Skyrim.esm", 0x066AF4, 250.0f, 180.0f, 0.0f, 270.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTargetTripod" }, false, 9, -1 },
        { { "Skyrim.esm", 0x066AF6, 250.0f, 180.0f, 0.0f, 270.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ArcheryTarget" }, false, 9, -1 },
        { { "Skyrim.esm", 0x02FDB2, 10.0f, -70.0f, 0.0f, 0.0f, 0.550f, Role::kDecor, Opt::kCore, false, "HHFirePit01" }, false, 10, -1 },
        { { "Skyrim.esm", 0x1083D7, 215.0f, 215.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FarmBannerPost01" }, false, 11, -1 },
        { { "Skyrim.esm", 0x1083D7, 250.0f, 215.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FarmBannerPost01" }, false, 11, -1 },
        { { "Skyrim.esm", 0x1083D7, 215.0f, 245.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FarmBannerPost01" }, false, 11, -1 },
        { { "Skyrim.esm", 0x1083D7, 250.0f, 245.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FarmBannerPost01" }, false, 11, -1 },
        { { "Skyrim.esm", 0x0F6307, 232.0f, 230.0f, 140.0f, 0.0f, 0.550f, Role::kDecor, Opt::kCore, false, "StockadeScaffoldTop0Sided01Planks" }, false, 11, -1 },
        { { "Hearthward.esp", kHunterBowRack, 80.0f, 145.0f, 0.0f, 180.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_HunterBowRack" }, false, 12, -1 },
        { { "Skyrim.esm", 0x0D928D, 55.0f, 155.0f, 90.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "WallMountedSabreCat01" }, false, 13, -1 },
        { { "Skyrim.esm", 0x05B198, 200.0f, 215.0f, 0.0f, 30.0f, 0.700f, Role::kDecor, Opt::kCore, false, "HayBale01" }, false, 14, -1 },
        { { "Skyrim.esm", 0x0D9288, -70.0f, 155.0f, 100.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "WallMountedWolf01" }, false, 15, -1 },
        { { "Skyrim.esm", 0x0D9282, 0.0f, 155.0f, 115.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "WallMountedBear01" }, false, 15, -1 },
        { { "Skyrim.esm", 0x0DD9E0, 70.0f, 155.0f, 100.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "WallMountedElkMale02" }, false, 15, -1 },
        // 0.9.0 quest trophies (bits 18/19, set by the Hunter's Ledger; shown only with the Great trophy wall, bit 15)
        { { "Skyrim.esm", 0x0D9289, -130.0f, 155.0f, 95.0f, 180.0f, 1.350f, Role::kDecor, Opt::kCore, false, "WallMountedWolf02" }, false, 18, -1 },
        { { "Skyrim.esm", 0x0DD9E1, 130.0f, 155.0f, 95.0f, 180.0f, 1.100f, Role::kDecor, Opt::kCore, false, "WallMountedElkFemale02" }, false, 19, -1 },
        { { "Skyrim.esm", 0x036ED3, -155.0f, 215.0f, 3.0f, 200.0f, 1.000f, Role::kFollowerBed, Opt::kCore, false, "Bedroll01" }, false, 16, -1 },
        { { "Skyrim.esm", 0x073CC2, 0.0f, 180.0f, 200.0f, 0.0f, 1.150f, Role::kDecor, Opt::kCore, false, "BoneDeerSkullHornedStatic" }, false, 17, -1 },
        { { "Skyrim.esm", 0x1083D7, -40.0f, 155.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "FarmBannerPost01" }, false, 17, -1 },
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
        { { "Hearthward.esp", kWarRack, 200.0f, -95.0f, 0.0f, 180.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_WarRack" }, false },  // backed against the tent front
        { { "Skyrim.esm", 0x0DAE80, 200.0f, -150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate01" }, false },  // the arms crate (kArmsCrateX/Y)
        { { "Skyrim.esm", 0x035F4C, -20.0f, -300.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, -20.0f, -300.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        { { "Skyrim.esm", 0x02E6CF, -200.0f, -250.0f, 0.0f, 250.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonBench01" }, false },  // a bench by the fire, facing it
        { { "Skyrim.esm", 0x0DB894, 410.0f, -230.0f, 0.0f, 240.0f, 1.000f, Role::kStation, Opt::kCore, false, "CombatDummy01" }, false },
        { { "Skyrim.esm", 0x10C0E3, 290.0f, 250.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x10C0E3, 330.0f, 190.0f, 0.0f, 40.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x0DAE82, 300.0f, 320.0f, 0.0f, 350.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },
        { { "Hearthward.esp", kKitWar, -110.0f, -500.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_War" }, false },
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
        { { "Hearthward.esp", kChalice, -140.0f, 185.0f, 55.0f, 0.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_BloodChalice" }, false },
        { { "Skyrim.esm", 0x0C49EF, -133.0f, 235.0f, 59.0f, 200.0f, 1.000f, Role::kDecor, Opt::kCore, false, "BoneHumanSkullFullStatic" }, false },
        { { "Skyrim.esm", 0x0ACAFC, -145.0f, 135.0f, 55.0f, 0.0f, 0.800f, Role::kDecor, Opt::kCore, false, "HagravenBloodbowl01" }, false },
        { { "Skyrim.esm", 0x05C015, 150.0f, 175.0f, 1.0f, 90.0f, 0.800f, Role::kDecor, Opt::kCore, false, "PeltFloor01" }, false },
        { { "Skyrim.esm", 0x0BAD0C, 200.0f, 190.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingAlchemyWorkbench" }, false },
        { { "Skyrim.esm", 0x01F249, -190.0f, -175.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CandleHornFloor01" }, false },
        { { "Skyrim.esm", 0x01F249, 190.0f, -175.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CandleHornFloor01" }, false },
        { { "Skyrim.esm", 0x0C842B, 95.0f, 330.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "GlazedCandlesStatic02" }, false },  // by the coffin
        { { "Hearthward.esp", kRoostLight, 0.0f, 200.0f, 200.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_RoostLight" }, false },
        { { "Hearthward.esp", kKitRoost, 150.0f, -330.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Roost" }, false },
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
        { { "Hearthward.esp", kCaravanTrunk, -120.0f, 90.0f, 0.0f, 250.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_CaravanTrunk" }, false },
        { { "Skyrim.esm", 0x0C18E2, 300.0f, 200.0f, 40.0f, 60.0f, 1.000f, Role::kDecor, Opt::kCore, false, "VendorCartStatic01" }, false },
        { { "Skyrim.esm", 0x10C0E3, 150.0f, 330.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x10C0E3, 95.0f, 360.0f, 0.0f, 30.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Barrel02Static" }, false },
        { { "Skyrim.esm", 0x0DAE82, 180.0f, 250.0f, 0.0f, 20.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },
        { { "Skyrim.esm", 0x0DAE82, 180.0f, 250.0f, 31.0f, 35.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonCrate02" }, false },  // stacked
        { { "Skyrim.esm", 0x02F239, 60.0f, 120.0f, 0.0f, 15.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonTableSquare01" }, false },
        { { "Skyrim.esm", 0x09151C, 60.0f, 120.0f, 63.0f, 15.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Lantern" }, false },  // on the table
        { { "Hearthward.esp", kCaravanLight, 60.0f, 120.0f, 110.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_CaravanLight" }, false },
        { { "Skyrim.esm", 0x035F4C, 0.0f, -140.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -140.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        // the pot's mesh sits at y 13..64 and z 42..94 of its origin: set back 38 and down 4 so it hangs from the spit
        { { "Skyrim.esm", 0x1010B3, 0.0f, -178.0f, -4.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false },
        { { "Skyrim.esm", 0x1018E3, 0.0f, -140.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CookingSpitSm01" }, false },  // the pot hangs from it
        { { "Skyrim.esm", 0x02E6CF, 170.0f, -200.0f, 0.0f, 290.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonBench01" }, false },  // a bench by the fire, facing it
        { { "Hearthward.esp", kHitchPost, 470.0f, -80.0f, 0.0f, 0.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_HitchPost" }, false },
        { { "Skyrim.esm", 0x019B13, 500.0f, -190.0f, 0.0f, 30.0f, 0.800f, Role::kDecor, Opt::kCore, false, "HayMound01" }, false },  // feed for the horse
        { { "Hearthward.esp", kKitCaravan, -60.0f, -500.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Caravan" }, false },
        { { "Skyrim.esm", 0x036ED3, -300.0f, -230.0f, 2.0f, 60.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x036ED3, -150.0f, -390.0f, 2.0f, 15.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false },
    };

    // 0.19.0 neutral starter camp (about 6 x 6 m): every site starts here. A bedroll on a pelt under a hide lean-to,
    // the fire, a chest (emptied into your pack when you pack up) and the builder workbench, where the camp is
    // dedicated to a style once that style's unlock quest is done. No after-sleep buff, no ability.
    inline constexpr Piece kNeutral[] = {
        { { "Campfire.esm", 0x000A91, 0.0f, 170.0f, 0.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_SmallHideStatic" }, false },
        { { "Skyrim.esm", 0x054623, 0.0f, 170.0f, 90.0f, 180.0f, 1.000f, Role::kDecor, Opt::kCore, false, "StockadeLeanTo01" }, true },
        { { "Skyrim.esm", 0x05C016, 0.0f, 185.0f, 1.0f, 180.0f, 0.750f, Role::kDecor, Opt::kCore, false, "PeltFloor02" }, false },
        { { "Skyrim.esm", 0x036ED3, 0.0f, 190.0f, 3.0f, 180.0f, 1.000f, Role::kBed, Opt::kCore, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x035F4C, 0.0f, -60.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -60.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        { { "Hearthward.esp", kNeutralChest, -190.0f, 110.0f, 0.0f, 90.0f, 1.000f, Role::kChest, Opt::kCore, false, "HW_NeutralChest" }, false },
        { { "Hearthward.esp", kBuilderCamp, 788.0f, -139.0f, 0.0f, 280.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_BuilderCamp" }, false },
        { { "Skyrim.esm", 0x02E6CF, 150.0f, -150.0f, 0.0f, 290.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CommonBench01" }, false },  // by the fire, facing it
        { { "Hearthward.esp", kKitNeutral, -80.0f, -280.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Neutral" }, false },  // 0.36.2: not placed (the power handles the camp)
        // 0.36.2 the basic camp's other floors: a hide each side of the fire (the third, PeltFloor02, lies under the shelter spot)
        { { "Skyrim.esm", 0x05C015, -150.0f, -140.0f, 1.0f, 20.0f, 0.750f, Role::kDecor, Opt::kCore, false, "PeltFloor01" }, false },
        { { "Skyrim.esm", 0x05C017, 150.0f, -140.0f, 1.0f, 340.0f, 0.750f, Role::kDecor, Opt::kCore, false, "PeltFloor03" }, false },
        // 0.52.0 the Trophy Rack (Hunter's Ledger): at the edge of camp, facing the fire. Appended: saved camps index this list.
        { { "Hearthward.esp", kTrophyRack, -310.0f, -60.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "HW_TrophyRack" }, false },
    };

    // 0.20.0 Arcane Camp: a large leather tent with the bedroll at the back and an arcane enchanter inside, ward
    // candles at the mouth, a cooking fire in front (site recipes) and two follower bedrolls. The camp builder
    // workbench (BENCH_AT) and the ledger pieces are placed by Sites. At rank III a lair heart crafted at its workbench
    // turns it into a lair of the chosen school (src/SiteInstances.inl Convert).
    inline constexpr Piece kArcane[] = {
        { { "Campfire.esm", 0x000ADE, 0.0f, 150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, true, "_Camp_Tent_LargeLeatherStatic" }, false },
        { { "Skyrim.esm", 0x0800D9, 0.0f, 150.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "ImperialTentLarge" }, true },
        { { "Skyrim.esm", 0x0B7E3E, 0.0f, 170.0f, 1.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "Rug09" }, false },
        { { "Skyrim.esm", 0x05C015, 0.0f, 330.0f, 1.0f, 0.0f, 0.800f, Role::kDecor, Opt::kCore, false, "PeltFloor01" }, false },
        { { "Skyrim.esm", 0x036ED3, 0.0f, 330.0f, 3.0f, 0.0f, 1.000f, Role::kBed, Opt::kCore, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x0BAD0D, 200.0f, 190.0f, 0.0f, 270.0f, 1.000f, Role::kStation, Opt::kCore, false, "CraftingEnchantingWorkbench" }, false },
        { { "Skyrim.esm", 0x0289DA, -140.0f, 200.0f, 30.0f, 90.0f, 0.600f, Role::kDecor, Opt::kCore, false, "RuinsAltar" }, false },
        { { "Skyrim.esm", 0x0C842B, -140.0f, 200.0f, 55.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "GlazedCandlesStatic02" }, false },  // on the altar
        { { "Skyrim.esm", 0x01F249, -190.0f, -175.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CandleHornFloor01" }, false },
        { { "Skyrim.esm", 0x01F249, 190.0f, -175.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CandleHornFloor01" }, false },
        { { "Hearthward.esp", kArcaneLight, 0.0f, 200.0f, 200.0f, 0.0f, 1.000f, Role::kLight, Opt::kCore, false, "HW_ArcaneLight" }, false },
        { { "Skyrim.esm", 0x035F4C, 0.0f, -260.0f, 0.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "Campfire01Off" }, false },
        { { "Skyrim.esm", 0x0CD824, 0.0f, -260.0f, 10.0f, 0.0f, 0.600f, Role::kDecor, Opt::kCore, false, "FXfireWithEmbers01_Cheap" }, false },  // without Campfire only
        { { "Skyrim.esm", 0x1010B3, 0.0f, -298.0f, -4.0f, 0.0f, 1.000f, Role::kCook, Opt::kCore, false, "CraftingCookingPotSm" }, false },
        { { "Skyrim.esm", 0x1018E3, 0.0f, -260.0f, 0.0f, 0.0f, 1.000f, Role::kDecor, Opt::kCore, false, "CookingSpitSm01" }, false },  // the pot hangs from it
        { { "Hearthward.esp", kKitArcane, 170.0f, -380.0f, 0.0f, 20.0f, 1.000f, Role::kBuilder, Opt::kCore, false, "HW_CampKit_Arcane" }, false },
        { { "Skyrim.esm", 0x05C017, -310.0f, 110.0f, 1.0f, 10.0f, 0.800f, Role::kDecor, Opt::kBed1, false, "PeltFloor03" }, false },
        { { "Skyrim.esm", 0x036ED3, -310.0f, 110.0f, 3.0f, 10.0f, 1.000f, Role::kFollowerBed, Opt::kBed1, false, "Bedroll01" }, false },
        { { "Skyrim.esm", 0x05C017, 310.0f, 110.0f, 1.0f, 350.0f, 0.800f, Role::kDecor, Opt::kBed2, false, "PeltFloor03" }, false },
        { { "Skyrim.esm", 0x036ED3, 310.0f, 110.0f, 3.0f, 350.0f, 1.000f, Role::kFollowerBed, Opt::kBed2, false, "Bedroll01" }, false },
    };
}

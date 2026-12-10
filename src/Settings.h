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
#include <array>

namespace HW
{
    // Clearing margin of one lair. Since 0.2.0 the dome and footprint are fixed by each lair's floor and
    // dome mesh (compiled in from tools/layouts.py); only the margin can still be overridden per lair.
    struct LairSize
    {
        float domeRadiusMeters{ 7.0f };       // barrier dome covering the shelter
        float footprintRadiusMeters{ 3.5f };  // floor, bed, hearth, stations
        float footprintMarginMeters{ 0.5f };  // extra clearing around the footprint
    };

    // 0.37.2: what is shelved for now. The camp, its building, its buffs and perks are the core; these systems stay in the code and in the
    // co-save (old saves load and nothing is lost) but are switched off whatever the INI says, and hidden from the menus. Set this to false and
    // rebuild to bring them back: pets, raids on sites and at home, the War Camp bounty board, hired staff, companions, wanderers, portal stones,
    // site upkeep, permanent bases (founding and stages), the kill/place/night objectives that gate site ranks, and the Hearthward Road.
    inline constexpr bool kShelved = true;
    // Settings from Data/SKSE/Plugins/Hearthward.ini. 1 metre is about 70 game units.
    struct Settings
    {
        static Settings& Get()
        {
            static Settings s;
            return s;
        }
        void Load();
        bool Save() const;  // 0.7.0: write the current values back into the INI (in place, comments kept)
        static std::filesystem::path IniPath();  // 0.42.0: Hearthward.ini, else the old Renzo-Hearthward.ini (kLegacyIni)

        bool  giveTestPowers{ false };       // give all four lair powers on load (testing only; 0.4.0 powers are earned)
        bool  relockUnearnedPowers{ true };  // once per save: take back lair powers this save holds without having earned them
        bool  unlockDwemerWithoutDawnguard{ false };
        float tomeDropChance{ 3.0f };        // percent per slain necromancer
        float tomeVendorSkill{ 50.0f };      // Conjuration needed before court wizards and Phinis stock the tome
        std::unordered_set<std::string> forceUnlock;  // lowercase lair ids from bForceUnlock<Lair>=1
        bool  testMode{ false };             // skips the lair re-summon cooldown and allows the retired lairs (the built-in test run sets it itself)
        bool  blockInSettlements{ false };   // 0.5.1: off by default ("There's no room to raise a lair here")
        bool  refuseUnevenGround{ false };   // 0.5.1: off by default; the ground is levelled, so lairs always place
        float resummonCooldownHours{ 1.0f }; // game hours after a dismiss
        float sleepMinHours{ 6.0f };
        float buffDurationHours{ 24.0f };
        bool  upkeep{ true };
        float upkeepPercentPerHour{ 2.0f };
        float upkeepFloorPercent{ 25.0f };
        float holdOutsideMeters{ 3.0f };
        bool  projectileShield{ true };
        bool  sanctuaryPact{ true };
        float brokenCooldownSeconds{ 180.0f };
        bool  clearFlora{ true };
        bool  clearObjects{ true };
        bool  domeBlocksWeather{ true };        // 0.6.0: hide rain and snow while the player is inside a standing dome (visual only)
        bool  gateShrinesByBlessing{ true };    // 0.6.0: a deity's shrine recipe shows only once its blessing has been received
        bool  clearLooseItems{ true };          // 0.5.2: also hide pre-placed loose world items (books, misc, ingredients...) inside the dome              // 0.5.1: disable every placed object that would intersect the lair (restored on pack-up)
        float campMaxSlopeDeg{ 12.0f };          // 0.31.5: fCampMaxSlopeDegrees: a camp is nudged to flatter ground nearby, or refused, above this slope (0 = off)
    float objectClearMarginUnits{ 64.0f };   // 0.5.1: extra radius beyond the footprint + margin for that
        float maxClearObjectUnits{ 2048.0f };    // 0.5.1: leave objects larger than this (half-size) alone: cliffs, mountains, roads
        bool  prepareUninstall{ false };         // 0.5.1: pack up a standing lair on load and refuse new ones (then save and uninstall)
        bool  clearGrass{ true };
        bool  autoLightCampfire{ false };       // 0.45.0: bAutoLightCampfire: Hearthward lights a new camp fire itself (and relights one that burned out); 0 = a new camp's fire is laid cold and Campfire lights it
        bool  suppliesChestMenu{ true };        // 0.46.0: bSuppliesChestMenu: activating a Supplies Chest asks Open / Store all supplies (0 = it just opens)
        bool  loanCarryLimit{ false };          // 0.46.0: bLoanCarryLimit: a crafting loan from camp storage stops at what you can carry (0 = no limit while the menu is open)
        bool  respectCampfireLegality{ false }; // 0.45.0: bRespectCampfireLegality: warn (never refuse) when Campfire says camping here is not allowed
        bool  instantWarmth{ true };
        bool  campingXP{ true };             // 0.7.1: Campfire Camping XP for sleeping in a lair or camp (once per game day)
        float warmthTopUpSeconds{ 5.0f };
        float coldRestoreAmount{ 10000.0f };
        bool  campWarmth{ true };            // 0.47.0 bCampWarmth: inside a camp (its ward bubble, foundation or levelled ground) or near its fire you are never cold
        float campWarmthPerSecond{ 6.0f };   // fCampWarmthPerSecond: how fast the cold eases there (Survival cold need per real second; ~2.5 min from freezing)
        bool  verboseLog{ true };
        float maxUnevenUnits{ 120.0f };      // without terrain shaping: refuse where the floor edge would stand higher than this above the ground
        bool  shapeTerrain{ true };          // 0.3.0: cut/fill the ground under the floor and blend a ramp around it (restored on pack-up)
        float maxEarthworkUnits{ 450.0f };   // with terrain shaping: refuse where more than this much ground would have to be cut or filled
        float terrainRampUnits{ 384.0f };    // width of the blended ring around the floor
        bool  lockObjects{ true };
        bool  lairNavmesh{ true };           // 0.16.4: generate real navmesh for a summoned lair (SkyBuild runtime navmesh port)
        bool  lairFollowerAssist{ true };    // 0.16.3: bring followers stuck on the ground below a raised lair floor up to the top of its stairs           // keyframe every placed piece so nothing can be pushed, knocked over or picked up

        // [Bundles]: the Camp Kit is crafted at any tanning rack; the Set up Camp power pitches and packs the camp (0.36.2: no dropping a bundle)
        float bundleRampUnits{ 192.0f };     // width of the blended ground ring around a camp
        int   followerBedrolls{ 2 };         // extra bedrolls for followers (0-2)
        float campRadiusMeters{ 8.0f };      // "in camp" radius for camp effects and the after-sleep buff
        float pitchHostileRadius{ 1200.0f };  // 0.42.0 fPitchHostileRadius: a living hostile that detects you or is fighting within this many units stops Set up Camp (0 = only your own combat)
        bool  interiorCamps{ true };          // 0.42.0 bInteriorCamps: camps in caves, dungeons, mines, ruins and forts (never in a town, inn, house, store or castle)
        float hunterSkinTimeMult{ 0.5f };    // legacy INI; 0.8.0 uses fHunterSkinTime0..5 on the rested buff instead
        bool  hunterQuests{ true };          // 0.9.0: the Hunter's Ledger quests (Q1-Q5); 0 = off (no new quest steps, rewards already earned stay)
        bool  wolfFollow{ false };           // 0.8.0: 1 = the Hunter's Camp wolf may be told to follow you (teammate); 0 = decorative, stays at its den
        bool  siteLedgers{ true };           // 0.10.0: Site Ledgers (boards, quests) at the lairs and camps; 0 = no boards or new steps (earned rewards stay)
        bool  siteCompanionsFollow{ false }; // 0.10.0: 1 = a site companion can be asked to walk with you (board menu); 0 = it stays at the site
        bool  siteStudyScaled{ true };       // 0.17.0: study stations give a share of the next skill level (rank, level, comfort); 0 = the old flat 250 XP
        bool  siteBounties{ true };          // 0.17.0: War Camp bounty board (nearby bandit camps, forts, Forsworn camps; pays when cleared)
        bool  siteUpkeep{ true };            // 0.17.0: site comfort drops when a site is neglected (provisions wait, study XP lower); tend it at the board
        bool  siteDayNight{ true };          // 0.17.0: brighter dome and Hearthward lights at night; Night Roost buffs stronger after dark
        bool  siteCosmetics{ true };         // 0.17.0: banner, rug and dome colour chosen at each board (cosmetic only)
        bool  siteRaids{ true };             // 0.18.0: themed raids on established sites while you are there
        float siteRaidChance{ 0.25f };       //         chance per arrival (at most one raid per site every 5 days)
        bool  siteCompanionLife{ true };     // 0.18.0: site companions use beds and stations, talk, and have a follow-up entry
        bool  siteTrophies{ true };          // 0.18.0: trophies from named foes, dragons and giants mounted at a site
        bool  siteDreams{ true };            // 0.18.0: dreams when you sleep at a site, some with a cache nearby
        bool  siteSeasons{ true };           // 0.18.1: one seasonal rested effect (Seasons of Skyrim month map, else the calendar); winter warmth, summer yields
        bool  siteRecipes{ true };           // 0.18.1: each site's own recipe at its cooking fire (rank II+)
        bool  siteInstances{ true };         // 0.19.0: site instances, slots from Renown, the neutral camp, unlock quests, the builder workbench
        int   maxSites{ 7 };                 // 0.19.0: cap on site slots (1-20)
        int   maxLairs{ 5 };                 // 0.19.0: cap on lair slots (0-20)
        bool  permanentBases{ true };        // 0.21.0: found a permanent base (rank III), compound stages, residents
        int   maxPermanent{ 3 };             // 0.21.0: permanent bases at most (0-3: three player-house locations in the plugin)
        bool  baseLocations{ true };         // 0.21.0: a permanent base's cell becomes its player-house location while you own it
        float baseTickMeters{ 300.0f };      // 0.21.0: only the base you are within this far of runs its ticks (100-1000)
        bool  portalStones{ true };          // 0.22.0 #6: rank V sites get a portal stone; linked stones teleport between each other
        float portalCooldownHours{ 24.0f };  // 0.22.0 #6: game hours the stones rest after a trip (0-168)
        bool  linearProgression{ true };     // 0.24.0: one guided main quest line (The Hearthward Road); off = the old open mode
        bool  siteStaff{ true };             // 0.23.0 #10: hire a cook, a guard and a smith (the Caravan Factor, rank III+)
        bool  sitePets{ true };              // 0.23.0 #13: a lair pet at the lairs, the Night Roost and the Arcane Camp
        bool  horseRest{ true };             // 0.23.0 #13: sleep at a camp with your horse close: Horse's Rest (stamina)
        bool  siteWanderers{ true };         // 0.23.0 #14: themed wanderers stop by your sites (small trades, rumors)
        float wandererDays{ 2.0f };          // 0.23.0 #14: game days between wanderers at a site (1-14)
        // 0.25.0 objectives instead of gold (src/Objectives.inl, docs/plans/objectives.md)
        bool  goldCosts{ false };            // bGoldCosts: 1 = the old gold prices instead of the slay objectives (materials stay)
        float grindMultiplier{ 1.0f };       // fGrindMultiplier: every kill, location and night count x this (0.25-4)
        bool  progressionGates{ true };      // bProgressionGates: ranks II-V also need the tier's level, kills, places and nights
        bool  petsEarned{ true };            // bPetsEarned: a pet kind must be earned (its objective) before a site can keep it
        // 0.26.0 the building bench, cross-path elements, the sleep-buff stack, placement snapping
        bool  siteDecor{ true };             // bSiteDecor: decor and cross-path elements from the builder workbench
        int   sleepBuffStack{ 3 };           // iSleepBuffStack: rested blessings from different sites kept at once (1 = the old one-at-a-time, max 6)
        bool  snapPieces{ true };            // bSnapPieces: after a site is built, lower pieces that float a little above the floor or ground
        // 0.27.0 arrange mode ([Arrange]): DirectInput scan codes
        bool  arrange{ true };               // bArrange: pick up, move, turn and set down your camp's pieces
        bool  arrangeKeyPoll{ true };        // 0.31.6 bArrangeKeyPoll: also read the arrange keys straight from the keyboard (another mod may swallow the input event)
        // 0.36.0: nothing below is read from the INI (camp crafting builds into fixed spots, src/Slots.inl), except (0.37.0)
        // the move key, [Camp] iMoveKey, also set in the MCM. The others stay as internal defaults for the move mode.
        int   arrangeKey{ 0x25 };            // 0.37.0 [Camp] iMoveKey (K; was G, which Wayfarer and RideAlong use): pick up the piece you look at / set it down; 0 = off
        int   arrangeTurnLeft{ 0x2C };       // iArrangeTurnLeft (Z; 0.32.0, was [ which Relationships now uses)
        int   arrangeTurnRight{ 0x2D };      // iArrangeTurnRight (X; 0.32.0, was ])
        int   arrangeRaise{ 0xC9 };          // iArrangeRaise (Page Up)
        int   arrangeLower{ 0xD1 };          // iArrangeLower (Page Down)
        int   arrangeNearer{ 0xC7 };         // iArrangeNearer (Home)
        int   arrangeFarther{ 0xCF };        // iArrangeFarther (End)
        int   arrangeCancel{ 0xD2 };         // iMoveCancelKey (0.47.0: Insert; was Backspace): put it back where you picked it up (Esc also does)
        int   arrangeReset{ 0x35 };          // iMoveOwnSpotKey (0.47.0: /; was Delete): back to its layout spot, forget the arrangement
        bool  arrangeDeleteKeys{ true };     // bMoveDeleteKeys (0.47.0): Delete or Backspace while holding a built piece deletes it (materials and contents back)
        float arrangeTurnStep{ 15.0f };      // fArrangeTurnStep: degrees per turn press
        float arrangeMaxMeters{ 40.0f };     // fArrangeMaxMeters: how far from its site a piece may be set down
        // 0.32.0 live placement (Fallout 4 workshop style)
        bool  arrangeLive{ true };           // bArrangeLive: the held piece follows the crosshair onto the surface you look at (0 = 0.31 follow in front of you)
        bool  arrangeInputHook{ true };      // bArrangeInputHook: read the wheel and mouse buttons and block attack/zoom while holding (input dispatch hook)
        bool  arrangeAlign{ true };          // bArrangeAlignSurface: small props lean with the surface under them (furniture stays upright)
        float arrangeMaxTilt{ 20.0f };       // fArrangeMaxTilt: degrees a prop may lean
        float arrangeAlignSize{ 60.0f };     // fArrangeAlignMaxSize: props up to this half width (units) lean with the surface
        bool  arrangeTint{ true };           // bArrangeTint: green when it fits, red when it does not
        float arrangeMaxSlope{ 35.0f };      // fArrangeMaxSlope: steeper ground is refused (degrees)
        float arrangeFineStep{ 1.0f };       // fArrangeFineStep: degrees per notch with Shift held
        bool  arrangeNoCollision{ true };    // bArrangeNoCollision: the held piece has no collision until set down
        int   arrangeSnap{ 0x30 };           // iArrangeSnap (B): grid and angle snap on/off
        int   arrangeAlignKey{ 0x31 };       // iArrangeAlignKey (N): lean with the surface on/off
        float arrangeGrid{ 32.0f };          // fArrangeGrid: snap grid (units)
        float arrangeSnapAngle{ 15.0f };     // fArrangeSnapAngle: snap angle (degrees)
        bool  arrangeHint{ true };           // bArrangeHint: the controls on screen when you pick a piece up
        // 0.32.1: the Fallout 4 workshop hold
        float arrangeDrop{ 150.0f };         // fArrangeDrop: a floating piece drops onto the surface under it when its bottom is this close (units)
        float arrangeSmooth{ 18.0f };        // fArrangeSmooth: how fast the piece glides to the crosshair (per second; 0 = no smoothing)
        bool  arrangeEdgeSnap{ true };       // bArrangeEdgeSnap: slide flush and square against a nearby piece's edge
        float arrangeEdgeGap{ 12.0f };       // fArrangeEdgeGap: how close an edge must be to snap (units)
        float arrangeEdgeTol{ 10.0f };       // fArrangeEdgeTol: how square the two must already be (degrees)
        int   arrangeShaderOk{ 0x073321 };   // iArrangeShaderOk: Skyrim.esm effect shader on a piece that fits (IllusionPositiveFXS, green edge glow; 0 = none)
        int   arrangeShaderBad{ 0x0B93D8 };  // iArrangeShaderBad: Skyrim.esm effect shader on a piece that does not fit (DamageHealthFXS, red edge glow; 0 = none)
        // 0.32.2
        bool  arrangeFreePlace{ true };      // bArrangeFreePlace: place anywhere (Fallout 4 place-anywhere): overlapping pieces, inside the ground or a rock, in the air, in water, on steep ground and through people are all fine; only too far from the site is refused. 0 = the 0.32.0 checks
        float arrangeMaxSink{ 300.0f };      // fArrangeMaxSink: how far Alt+wheel / Page Down may lower a piece into the surface with free placement (units)
        bool  arrangeWorkbenchMenu{ true };  // bArrangeWorkbenchMenu: activating (E) a Hearthward builder workbench opens the building menu (build, place, the bench's own recipes); G only picks pieces up
        bool  arrangeBuildPlace{ true };     // bArrangeBuildPlace: a piece built at the workbench goes straight into your hands to be placed
        bool  arrangeActivatePlace{ true };  // bArrangeActivatePlace: while holding, Activate (E) sets the piece down and Tab puts it back, as in Fallout 4
        int   wardBubbleColour{ 0 };         // iWardBubbleColour: the ward bubble's default colour (0.37.0: chosen at the Builder Workbench per save; this is the default), 0-7 (Slots.inl kWardColours: Azure, Sun gold, Emerald, Crimson, Violet, Frost, Ember, Dusk); 0.36.3
        bool  campBasicOnly{ true };         // bCampBasicOnly: a new neutral camp is only the fire, three hide floors and the builder bench (0.36.2); everything else is crafted (0 = the full layout as before 0.32.2)
        bool  campStorage{ true };           // bCampStorage (0.37.3): a camp's or lair's storage chests keep their contents in a hidden holding container through pack-up, take-down and re-summon (0 = into your pack, as before)
        bool  craftFromStorage{ true };      // bCraftFromStorage (0.37.3): crafting at a camp or lair borrows materials from its storage while the menu is open and puts back what is left (0 = off: the kill switch)
        bool  alchemyTotem{ true };          // bAlchemyTotem (0.38.0): potions and poisons brewed at a camp's alchemy lab while an Alchemy totem stands there are worth more (0 = off: the kill switch)
        float alchemyTotemBonus{ 1.0f };     // fAlchemyTotemBonus (0.38.0): legacy; 0.40.0 adds gold instead (iAlchemyTotemGoldMin/Max). Still used for 0.38/0.39 camp brews already in a save
        int   alchemyTotemGoldMin{ 200 };    // iAlchemyTotemGoldMin (0.40.0): the least gold a boosted brew gains, 0-5000
        int   alchemyTotemGoldMax{ 500 };    // iAlchemyTotemGoldMax (0.40.0): the most gold a boosted brew gains (each brew rolls between, in steps of 10), 0-5000
        float alchemyTotemXPMult{ 1.0f };    // fAlchemyTotemXPMult (0.40.0): Alchemy experience for the bonus, 1.0 = as if the potion had been worth that much more, 0-5
        int   alchemyTotemXPMinPct{ 100 };   // iAlchemyTotemXPMinPct (0.43.0): Alchemy experience bonus of the lowest-tier boosted brew, % of its own, 0-1000
        int   alchemyTotemXPMaxPct{ 500 };   // iAlchemyTotemXPMaxPct (0.43.0): of the highest tier (the most gold), 0-1000
        int   alchemyTotemPotions{ 5 };      // iAlchemyTotemPotions (0.40.0): boosted brews per window (0 = no limit), 0-100
        float alchemyTotemCooldownMinutes{ 30.0f };  // fAlchemyTotemCooldownMinutes (0.40.0): real minutes the totem rests after the last boosted brew of a window, 0-1440
        float planterHours{ 12.0f };         // fPlanterHours (0.38.0): game hours a planted ingredient takes to give a yield (and to grow again after a harvest), 1-240
        int   planterYield{ 3 };             // iPlanterYield (0.38.0): how many of the planted ingredient one plot gives at each harvest, 1-20
        bool  campSounds{ true };            // 0.33.1 bCampSounds: play a short sound for camp actions (set up, pack, place, store, scrap, craft, menus, ranks)
        float campSoundVolume{ 0.80f };      // fCampSoundVolume: 0-1, multiplied by each cue's own level
        bool  legacySites{ false };          // 0.29.0 [CampToBase] bLegacySites: 1 = the old prebuilt lairs and styled camps (no camp-to-base migration)
        // 0.31.0 [HomeDefense]: raids on your camp (rank III+) and on bases where your spouse or children live (HomeRaid.inl)
        bool  homeRaids{ true };              // bHomeRaids: 0 = no home raids at all (a raid in progress scatters)
        float homeRaidDays{ 7.0f };           // fHomeRaidDays: game days between raid rolls (1-60)
        float homeRaidChance{ 0.35f };        // fHomeRaidChance: chance per roll before threat and defenses (0-1)
        float homeRaidCooldownHours{ 72.0f }; // fHomeRaidCooldownHours: no new raid this soon after the last one ended (game hours, 24-720)
        float homeRaidWarnHours{ 24.0f };     // fHomeRaidWarnHours: how long you have to get home after the warning (game hours, 2-72)
        float homeRaidSafeMeters{ 150.0f };   // fHomeRaidSafeMeters: no raids on a home this close to a city or town (0 = off)
        bool  homeRaidConsequences{ true };   // bHomeRaidConsequences: an ignored or lost raid wrecks 1-3 placed pieces (repairable; never items)
        int   spouseRaidMode{ 0 };            // iSpouseRaidMode: 0 = your spouse takes cover with the children, 1 = fights (protected)
        bool  spouseCanDie{ false };          // bSpouseCanDie: 1 = a fighting spouse is not protected (children always are)
        std::string residentIgnore{ "Inigo,Serana" };  // 0.21.0: followers never offered for "Send a follower to live here" (name contains, comma list)
        bool  devAutoShots{ false };         // 0.8.0 DEV ONLY: auto-load the latest save, set up the Hunter's Camp, step tiers 0-V and ask the host to capture each (see DevShots.cpp). Must be 0 when shipped.
        // 0.24.2 [Test]: the built-in test mode (src/TestMode.cpp). Off and completely inert unless bAutoTest=1.
        bool        autoTest{ false };             // bAutoTest: from the main menu load a save, run the in-save checks, write PASS/FAIL lines to Hearthward-Test.log
        std::string autoTestSave;                  // sAutoTestSave: a save name (no extension); empty = the newest save
        int         autoTestSettleSeconds{ 20 };   // iAutoTestSettleSeconds: wait this long after the save loads before the checks (5-300)
        bool        autoTestReapply{ true };       // bAutoTestReapply: also rebuild each standing site (re-applies its Customize choices) and compare the placed refs
        bool        autoTestRoundTrip{ false };    // bAutoTestRoundTrip: save "HWTest-roundtrip", load it back and compare every Customize choice
        bool        autoTestSpawnSite{ false };    // bAutoTestSpawnSite: when no site stands near the player, spawn temporary ones (in memory; the run NEVER saves, quits at the end)
        bool        autoTestQuit{ false };         // bAutoTestQuit: quit the game cleanly to the desktop when the checks are done
        bool        autoTestCamp{ false };         // 0.31.6 bAutoTestCamp: pack the standing camp and pitch it again where you stand, check clearing, ground placement and kits; never saves, quits at the end
        bool        autoTestFlatSite{ false };     // 0.31.3 bAutoTestFlatSite: before the base build check, move the test camp to a spot where a base may be founded
        float       autoTestFlatX{ 0.0f };         // fAutoTestFlatX/Y: that spot (world units, the player's worldspace); 0,0 = search around the camp
        float       autoTestFlatY{ 0.0f };
        int   hunterRankPoints[6]{ 0, 5, 15, 30, 50, 80 };
        float hunterSkinTime[6]{ 0.75f, 0.70f, 0.65f, 0.60f, 0.55f, 0.50f };
        float hunterExtraHide[6]{ 0.10f, 0.12f, 0.15f, 0.18f, 0.22f, 0.25f };
        float hunterBowDmg[6]{ 0.f, 5.f, 8.f, 12.f, 15.f, 20.f };
        float hunterStamina[6]{ 0.f, 10.f, 10.f, 15.f, 15.f, 20.f };
        float hunterDraw[6]{ 0.f, 0.f, 8.f, 12.f, 15.f, 20.f };
        float jerkyHours{ 8.0f };            // game hours for raw meat on the drying rack to become jerky
        int   dryingRackCapacity{ 10 };      // pieces of meat the rack holds
        float bundleCampBuffHours{ 24.0f };  // after-sleep camp buff duration (game hours)
        float hunterLeanToYaw{ 0.0f };       // extra turn (degrees) for the Hunter's lean-to if it faces the wrong way
        int   warTentStyle{ 0 };             // War Camp tent: 0 = Imperial (snow version in snowy weather), 1 = Nord
        float warTentYaw{ 0.0f };            // extra turn (degrees) for the War Camp tent if its door faces the wrong way
        float roostTentYaw{ 0.0f };          // extra turn (degrees) for the Night Roost tent (and everything inside it)
        bool  roostSunShelter{ true };       // inside the Night Roost tent the sun can't hurt a vampire
        float caravanTentYaw{ 0.0f };        // extra turn (degrees) for the Nomad's Caravan lean-to (and the bedroll in it)
        float cellsPerFeed{ 6.0f };          // caravan: one horse feed per this many exterior cells travelled
        bool  anyFoodAsFeed{ false };        // caravan: any raw vegetable/fruit counts as feed (not just wheat, carrots, apples)
        std::string horseFactions;           // 0.37.4 sHorseFactions: "Plugin.esp|0xFormID, ..." extra player-horse factions of a horse mod (looked up softly)
        bool  summonHorseToPost{ false };    // caravan: your horse comes to the hitching post if it's loaded but out of reach
        float travelFatigue{ 0.5f };         // caravan: Survival exhaustion per hour on the road (Road-Weary instead without Survival)
        float horseCooldownHours{ 24.0f };   // caravan: rest a horse this many game hours between trips
        float roadWearyHours{ 4.0f };        // caravan: how long Road-Weary lasts (Survival Mode off)
        bool  warRackDisplay{ true };        // lay the first weapons in the War Camp rack out on the arms crate
        float dummyXP{ 1.5f };               // skill experience per rewarded training-dummy hit
        int   dummyMaxSkill{ 50 };           // the dummy teaches nothing above this skill level
        int   dummyHitsPerHour{ 40 };        // rewarded dummy hits per game hour (0.40.0: 0 = no hourly limit)
        int   dummyLevelUps{ 5 };            // iDummyLevelUps (0.40.0): skill level-ups the dummy grants per window (0 = no limit), 0-100
        float dummyCooldownMinutes{ 30.0f }; // fDummyCooldownMinutes (0.40.0): real minutes the dummy teaches nothing after the last level-up of a window, 0-1440
        // 0.40.0 Route Planning Table
        bool  pvCastFix{ true };             // bPredatorVisionCastFix (0.48.0): a Predator Vision power that changed nothing is done for it
        bool  routeTable{ true };            // bRouteTable: the Route Planning Table opens the map for a horse trip (fast travel, Survival Mode too)
        float routeCellsPerFeed{ 6.0f };     // fRouteCellsPerFeed: 0.48.0 a trip eats one horse feed per this many cells (at least one)
        // 0.50.0 [Integrations] (the Mod Support page, src/Integrations.h): bMod<Key> per supported mod (1 = use it when installed, 0 = act
        // as if it were not installed), indexed by Integrations::Mod
        std::array<bool, 32> integration = [] {
            std::array<bool, 32> a{};
            a.fill(true);
            return a;
        }();
        bool  wintersunShrines{ true };      // bWintersunCampShrines: praying at a shrine unlocks that deity's camp shrine
        bool  wintersunMat{ true };          // bWintersunPrayerMat: the prayer mat (unlock and favor boost)
        float wintersunMatMult{ 10.0f };     // fWintersunMatFavorMult: a prayer said on the prayer mat earns this many times the favor (1-50)
        // 0.51.0 the camp Missive Board (src/Missives.cpp)
        int   missiveChance{ 60 };           // iMissiveBountyChance: each of the hold's free bounty jobs is posted with this chance (0-100) at a refresh
        int   missiveMax{ 4 };               // iMissiveBoardMax: at most this many bounties on the camp board at once (1-12)
        float missiveRefreshDays{ 1.0f };    // fMissiveBoardRefreshDays: game days between two refreshes of a camp board (0.1-14)

        LairSize                                  defaults;
        std::unordered_map<std::string, LairSize> lairs;  // key: lowercase lair id

        const LairSize& Size(std::string_view a_lairId) const
        {
            std::string k(a_lairId);
            std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const auto it = lairs.find(k);
            return it != lairs.end() ? it->second : defaults;
        }

        static constexpr float kUnitsPerMeter = 70.0f;
        static float Units(float a_meters) { return a_meters * kUnitsPerMeter; }
    };
}

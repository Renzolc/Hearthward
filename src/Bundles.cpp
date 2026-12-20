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

#include "Bundles.h"
#include "Menu.h"  // 0.53.12 the naming window for the camp wolf
#include "Arrange.h"
#include "ThreeTotems.h"
#include "Sounds.h"
#include <set>
#include <atomic>
#include <mutex>
#include <cstdlib>
#include "BundleLayouts.h"
#include <map>
#include "CampingXP.h"
#include "Quota.h"
#include "CampWell.h"
#include "FurnTiers.h"
#include "ClearGuard.h"
#include "PlacementMath.h"
#include "Ground.h"
#include "CampfireStateMath.h"
#include "WolfNameMath.h"
#include "HorseMath.h"
#include "Lair.h"
#include "Settings.h"
#include "Sites.h"
#include "SleepEvent.h"
#include "Sites.h"
#include "Warmth.h"
#include "CampRules.h"
#include "PlaceId.h"
#include "terrain/TerrainTool.h"  // SkyBuild terrain port (GPL-3.0-or-later)

namespace HW::Bundles
{
    namespace
    {
        using clock = std::chrono::steady_clock;
        using BundleLayouts::Piece;
        using Layouts::Role;

        constexpr std::string_view kPlugin = "Hearthward.esp"sv;

        // ---- Hearthward records (esp/build_esp.py, block 0xE00-0xE7F) ----
        constexpr RE::FormID kJerky = 0xE16;

        // ---- run-time lookups (no extra masters) ----
        constexpr RE::FormID kCampfireBase = 0x0009F2;  // Campfire.esm _Camp_Campfire
        constexpr auto       kCampfirePlugin = "Campfire.esm";
        constexpr auto       kSHO = "Simple Hunting Overhaul.esp";
        constexpr RE::FormID kSHOFirst = 0xBF6, kSHOLast = 0xC02;  // _MaxSkinningTime .. _SkinningTimeRabbit (0xBF7 _MinSkinningTime kept)
        constexpr RE::FormID kSHOMin = 0xBF7;
        constexpr auto       kSurvival = "ccqdrsse001-survivalmode.esl";
        constexpr RE::FormID kSurvivalRawMeat = 0x8B0;     // Survival_FoodRawMeat (FLST)
        constexpr RE::FormID kHungerMedium = 0x2EE3;       // Update.esm Survival_FoodRestoreHungerMedium
        constexpr RE::FormID kVanillaRawMeat[] = { 0x0EDB2E, 0x0669A4, 0x0669A2, 0x065C9F, 0x065C9E, 0x065C9D, 0x065C9C, 0x065C9B, 0x065C9A, 0x065C99 };
        constexpr RE::FormID kCombatDummy = 0x0DB894;  // Skyrim.esm CombatDummy01 (War Camp training dummy)
        constexpr std::size_t kRackShown = 3;          // weapons laid out on the War Camp's arms crate
        constexpr float      kTentShelter = 230.0f;   // War Camp: "inside the tent" radius for the shelter warmth
        // Night Roost
        constexpr RE::FormID kVampireKw = 0x0A82BB;       // Skyrim.esm Vampire (race keyword)
        constexpr auto       kDawnguard = "Dawnguard.esm";
        constexpr RE::FormID kBloodPotion = 0x018EF3;     // Dawnguard DLC1BloodPotion (Vial of Blood)
        constexpr RE::FormID kEclipseGlobal = 0x00A26E;   // Dawnguard DLC1EclipseActive: every vanilla/BV sun-weakness effect needs it at 0
        constexpr auto       kBV = "Better Vampires.esp";
        constexpr RE::FormID kBVBurn[] = { 0x012059, 0x01205A, 0x01205C, 0x01205E, 0x012060, 0x01712C, 0x01712D, 0x01712F, 0x017131, 0x017133 };  // VampireBurnInSun01-10
        // Nomad's Caravan
        constexpr RE::FormID kTrunkRef = 0xE19;            // persistent HW_CaravanTrunkRef (lives in HW_HoldingCell between camps)
        constexpr RE::FormID kHoldMarker = 0x806;          // HW_HoldingMarker (shared with the Lair Storage chest)
        constexpr RE::FormID kRoadWeary = 0xE23;
        constexpr RE::FormID kCaravanHorseGlob = 0xE44;    // 1 while you own a living horse (the bundle recipe's condition)
        constexpr RE::FormID kPlayerHorseFaction = 0x068D78;
        constexpr RE::FormID kWerewolfRace = 0x0CDD84;     // WerewolfBeastRace
        constexpr RE::FormID kVampireLordRace = 0x00283A;  // Dawnguard DLC1VampireBeastRace
        constexpr RE::FormID kFeed[] = { 0x04B0BA, 0x064B40, 0x064B2E, 0x064B2F };  // Wheat, Carrot, Red Apple, Green Apple (used in this order)
        constexpr RE::FormID kFoodRawKw = 0x0A0E56;        // VendorItemFoodRaw (bAnyFoodAsFeed: raw vegetables and fruit, not meat)
        constexpr RE::FormID kSurvExhaustion = 0x816, kSurvExhaustionMax = 0x84A, kSurvEnabled = 0x826;  // Survival Mode globals
        constexpr float      kPostReach = 2800.0f;         // your horse must be within 40 m of the hitching post
        constexpr float      kCallReach = 8000.0f;         // bSummonHorseToPost: a loaded horse this close walks over
        constexpr float      kCell = 4096.0f;
        struct Stop
        {
            const char* name;
            RE::FormID  ref;  // the carriage system's own destination markers (DialogueCarriageSystem properties)
        };
        constexpr Stop kStops[] = { { "Whiterun", 0x108D8D }, { "Solitude", 0x0B09FF }, { "Windhelm", 0x0B0EF6 }, { "Riften", 0x0B0A00 }, { "Markarth", 0x0B09FE },
            { "Falkreath", 0x017760 }, { "Morthal", 0x0177B0 }, { "Dawnstar", 0x01773A }, { "Winterhold", 0x0177EF } };

        enum Kind : std::int32_t
        {
            kHunter = 0,
            kWar = 1,
            kRoost = 2,
            kCaravan = 3,
            kNeutral = 4,  // 0.19.0: the neutral starter camp
            kArcane = 5,   // 0.20.0: the Arcane Camp
            kKinds
        };

        struct KindDef
        {
            const char*  id;
            const char*  name;
            RE::FormID   bundle;      // MISC
            RE::FormID   kit;         // ACTI (pack up)
            RE::FormID   glob;        // GLOB: 1 while standing (recipe condition)
            RE::FormID   buff;        // SPEL: after-sleep ability
            const char*  buffName;
            const Piece* pieces;
            std::size_t  count;
            float        flatRadius;   // levelled disk
            float        clearRadius;  // objects, flora and grass
            float        front;        // camp centre this far in front of you
            float        tentX;        // tent centre (camp-local x)
            float        tentY;        // tent centre (camp-local y); the tent turn setting rotates what's inside around it
            float        tentHX, tentHY;  // tent half extents (camp-local)
        };
        constexpr float   kStairRun = 4.0f + 20.0f + 320.0f;  // 0.47.0: a foundation's stairs reach this far past its radius (esp/build_menu_records.py yend)
        constexpr KindDef kDefs[kKinds] = {
            { "Hunter", "Hunter's Camp", 0xE00, BundleLayouts::kKitHunter, 0xE40, 0xE20, "Hunter's Rest", BundleLayouts::kHunter, std::size(BundleLayouts::kHunter), 400.0f,
                470.0f, 220.0f, 0.0f, 200.0f, 200.0f, 260.0f },
            { "War", "War Camp", 0xE01, BundleLayouts::kKitWar, 0xE41, 0xE21, "Drilled", BundleLayouts::kWar, std::size(BundleLayouts::kWar), 540.0f, 620.0f, 620.0f, 0.0f, 200.0f, 215.0f, 300.0f },
            { "Roost", "Night Roost", 0xE02, BundleLayouts::kKitRoost, 0xE42, 0xE22, "Night's Repose", BundleLayouts::kRoost, std::size(BundleLayouts::kRoost), 500.0f, 580.0f, 580.0f,
                0.0f, 150.0f, 215.0f, 300.0f },
            { "Caravan", "Nomad's Caravan", 0xE03, BundleLayouts::kKitCaravan, 0xE43, 0xFB0, "Wayfarer's Rest", BundleLayouts::kCaravan, std::size(BundleLayouts::kCaravan), 560.0f, 640.0f,
                640.0f, -250.0f, 200.0f, 200.0f, 260.0f },
            // 0.19.0: no after-sleep buff (rested buffs come with a dedicated style)
            { "Neutral", "Camp", 0xCA0, BundleLayouts::kKitNeutral, 0xCA3, 0, "", BundleLayouts::kNeutral, std::size(BundleLayouts::kNeutral), 330.0f, 400.0f, 330.0f, 0.0f,
                170.0f, 135.0f, 130.0f },
            { "Arcane", "Arcane Camp", 0xCCC, BundleLayouts::kKitArcane, 0xCCF, 0xCD0, "Arcane Rest", BundleLayouts::kArcane, std::size(BundleLayouts::kArcane), 540.0f, 620.0f,
                540.0f, 0.0f, 150.0f, 215.0f, 300.0f },
        };
        // 0.19.0 site instances: Sites' type number of a camp kind (0 Neutral, 1 Hunter, 2 War, 3 Roost, 4 Caravan, 11 Arcane)
        constexpr std::int32_t TypeOfKind(std::int32_t a_kind) { return a_kind == kNeutral ? 0 : a_kind == kArcane ? 11 : a_kind + 1; }
        bool g_claimed{ false };  // SetUp resumed after the site choice: don't ask again
        bool g_noReturn{ false }; // PackUp keeps the bundle (the neutral camp was dedicated)

        struct Camp
        {
            bool                       active{ false };
            RE::FormID                 worldspace{ 0 };
            RE::NiPoint3               center{};
            float                      heading{ 0.0f };
            float                      groundZ{ 0.0f };
            std::uint64_t              stroke{ 0 };
            std::vector<RE::FormID>    objects;
            std::vector<std::uint32_t> items;  // piece index of each object
            std::vector<RE::FormID>    flora;  // cleared world refs (re-enabled on pack-up)
            std::vector<RE::FormID>    display;  // War Camp: weapons laid out on the arms crate (run-time refs, activation blocked)
            // not saved
            RE::FormID                                      campfireRef{ 0 };
            bool                                            ageOut{ false };
            std::unordered_map<RE::FormID, RE::NiAVObject*> locked;
            std::int32_t                                    tidyPass{ 0 };  // 0.31.5: clean placement passes done (ground re-check, duplicates, overlaps)
            clock::time_point                               tidyAt{};
        };
        std::array<Camp, kKinds> g_camps{};

        struct Persist
        {
            std::vector<std::pair<RE::FormID, std::int32_t>> drying;  // meat on the Hunter's rack
            float                                            dryingSince{ 0.0f };
            bool                                             dryingAnnounced{ false };
            RE::FormID                                       buffSpell{ 0 };
            float                                            buffExpires{ 0.0f };
            bool                                             skinApplied{ false };
            std::vector<std::pair<RE::FormID, float>>        skinOrig;  // SHO globals as they were before the camp sped them up
            std::vector<RE::FormID>                          pending;   // cleared refs to re-enable once their cell loads
            // sleep (not saved)
            std::int32_t sleepKind{ -1 };
            float        sleepStart{ 0.0f };
            // War Camp (not saved)
            std::int32_t      dummyHour{ -1 };
            std::int32_t      dummyHits{ 0 };
            bool              dummyCapTold{ false };
            clock::time_point dummyRestToldAt{};                                        // 0.40.0
            std::map<RE::ActorValue, std::pair<float, std::int32_t>> dummyLevelSeen;  // 0.40.0 level-ups counted
            RE::ActorValue    dummyLastSkill{ RE::ActorValue::kNone };
            clock::time_point dummyLastHit{};
            bool              inTent{ false };
            clock::time_point lastTentWarm{};
            // Night Roost sun shelter (saved: the save holds the switched-off state, so load puts it back)
            bool                    shelterOn{ false };
            float                   eclipseOrig{ 0.0f };
            std::vector<RE::FormID> burnRemoved;
            // Nomad's Caravan (saved): per-horse rest and the Road-Weary timer
            std::vector<std::pair<RE::FormID, float>> horseReady;  // horse ref -> game hour it may travel again
            float                                     roadWearyExpires{ 0.0f };
        };
        Persist gp;
        // 0.8.0 Hunter camp upgrades, Hunt Points and the Set up Camp power. Saved as 'HWK1'.
        struct HunterState
        {
            std::uint32_t mask{ 0 };
            std::int32_t  points{ 0 };     // 0.53.0: frozen (pelts were the only source); still counts toward the rank on older saves
            std::int32_t  wolfPelts{ 0 };  // 0.53.0: unused, kept for the co-save layout
            std::int32_t  wolfStage{ 0 };  // 0 none, 1 pup waiting, 2 den, 3 following growth, 4 grown
            RE::FormID    wolfRef{ 0 };
            std::uint8_t  wolfFollow{ 0 };  // 1 = follows the player
            float         retiredPackedAt{ 0.0f };  // 0.36.2: the pack-up wait is gone; the co-save still carries this float
            bool          learned{ false };
            bool          extraSuppress{ false };
            std::string   wolfName;  // 0.53.12: the name you gave the camp wolf (co-save 'HWWN'); empty = "Camp Wolf"
        };
        HunterState g_hunter;

        // 0.53.0: the hanging hides of the retired Trophy Board, read from an older co-save ('HWT1') and taken down once
        std::vector<RE::FormID> g_oldHides;

        constexpr RE::FormID kGold = 0x00000F;
        constexpr RE::FormID kHideKw = 0x0914EA;
        constexpr RE::FormID kEncWolf = 0x023ABE;
        constexpr RE::FormID kArcheryTarget = 0x066AF6;
        constexpr RE::FormID kLeather = 0x0DB5D2, kStrips = 0x0800E4, kFirewood = 0x06F993, kIron = 0x05ACE4, kSteel = 0x05ACE5;
        constexpr RE::FormID kWolfPelt = 0x03AD74, kIceWolfPelt = 0x03AD75, kFoxPelt = 0x0D4B35, kSnowFoxPelt = 0x0D4BE7;
        constexpr RE::FormID kBearPelt = 0x03AD52, kCaveBearPelt = 0x03AD53, kSnowBearPelt = 0x03AD54;
        constexpr RE::FormID kSabrePelt = 0x03AD6D, kSnowySabrePelt = 0x03AD6E;

        // vanilla pelts, for the hide bonuses (Skinner's Rest, the apprentice's skinning lesson). 0.53.0: pelts are no longer offered
        // anywhere and earn nothing; Hunt Points and the pelt counts are gone.
        constexpr RE::FormID kHides[] = { kWolfPelt, kIceWolfPelt, kFoxPelt, kSnowFoxPelt, kBearPelt, kCaveBearPelt, kSnowBearPelt, kSabrePelt, kSnowySabrePelt };

        struct Cost { RE::FormID id; std::int32_t n; };
        struct UpgradeDef
        {
            std::int8_t  bit;
            std::int8_t  rank;
            const char*  name;
            const char*  brief;
            const Cost*  costs;
            std::int32_t nCosts;
        };
        constexpr Cost kCChest[] = { { kFirewood, 8 }, { kIron, 2 }, { kLeather, 2 } };
        constexpr Cost kCArrows[] = { { kFirewood, 4 }, { kStrips, 2 } };
        constexpr Cost kCLights[] = { { kIron, 1 }, { kFirewood, 2 } };
        constexpr Cost kCDen[] = { { kFirewood, 2 }, { kLeather, 2 } };  // 0.53.0: no wolf pelt
        constexpr Cost kCFletch[] = { { kFirewood, 10 }, { kIron, 4 }, { kStrips, 6 }, { kSteel, 1 } };
        constexpr Cost kCSmoke[] = { { kFirewood, 8 }, { kLeather, 3 }, { kIron, 2 } };
        constexpr Cost kCTan2[] = { { kStrips, 8 }, { kFirewood, 6 } };
        constexpr Cost kCLodge[] = { { kLeather, 10 }, { kStrips, 12 }, { kFirewood, 10 }, { kIron, 4 } };  // 0.53.0: no bear pelts
        constexpr Cost kCRange[] = { { kFirewood, 8 }, { kStrips, 6 }, { kLeather, 2 } };
        constexpr Cost kCSpit[] = { { kIron, 2 }, { kFirewood, 4 } };
        constexpr Cost kCLook[] = { { kFirewood, 16 }, { kStrips, 12 }, { kIron, 6 }, { kSteel, 2 } };
        constexpr Cost kCRack[] = { { kIron, 4 }, { kSteel, 2 }, { kLeather, 4 }, { kFirewood, 4 } };
        constexpr Cost kCPlaque[] = { { kStrips, 4 }, { kIron, 1 } };  // 0.53.0: no sabre-cat pelts
        constexpr Cost kCKennel[] = { { kFirewood, 6 }, { kLeather, 2 } };
        constexpr Cost kCWall[] = { { kFirewood, 12 }, { kLeather, 10 }, { kIron, 4 } };
        constexpr Cost kCCot[] = { { kLeather, 8 }, { kFirewood, 6 } };  // 0.25.0: the 200 gold is now the rank V kill objective
        constexpr Cost kCCrown[] = { { kFirewood, 4 }, { kStrips, 6 } };
        constexpr UpgradeDef kUpgrades[] = {
            // 0.53.0: bit 0, the Trophy Board, is retired (the Hunter's Totem holds the Ledger; rank comes from its tiers)
            { 1, 1, "Hunter's Chest", "persistent camp storage", kCChest, 3 },
            { 2, 1, "Arrow barrel", "a barrel and crate by the entrance", kCArrows, 2 },
            { 3, 1, "Lanterns", "two hanging lanterns", kCLights, 2 },
            { 4, 1, "Wolf den", "a hay bed for a wolf companion", kCDen, 2 },
            { 5, 2, "Fletching bench", "a work table for arrows", kCFletch, 4 },
            { 6, 2, "Smoking rack", "a second rack for smoked jerky (later)", kCSmoke, 3 },
            { 7, 2, "Second tanning rack", "another tanning frame in the left yard", kCTan2, 2 },
            { 8, 3, "Lodge tent", "replaces the lean-to with a larger hide lodge", kCLodge, 4 },
            { 9, 3, "Archery range", "three targets; hits teach a little Archery", kCRange, 3 },
            { 10, 3, "Roasting spit", "a stone ring around the fire", kCSpit, 2 },
            { 11, 4, "Lookout platform", "a raised perch in the back-right corner", kCLook, 4 },
            { 12, 4, "Bow rack", "stores bows, returned when you pack up", kCRack, 4 },
            { 13, 4, "Sabre-cat plaque", "mount the sabre-cat pair", kCPlaque, 2 },
            { 14, 4, "Kennel", "hay under the lookout", kCKennel, 2 },
            { 15, 5, "Great trophy wall", "mounted heads on the lodge facade", kCWall, 3 },
            { 16, 5, "Apprentice cot", "a bed for the apprentice (quest later)", kCCot, 2 },
            { 17, 5, "Antler ridge", "antlers and a banner on the lodge", kCCrown, 2 },
        };

        // Saves written by 0.7.0 pass 6/7 (co-save version 5, ALCH bundles) get a one-time bundle cleanup on load.
        bool g_migrateAlchBundles{ false };

        std::mutex  g_statusLock;
        std::string g_ledgerCache;  // 0.52.0 the Hunter's Ledger for the Quests page (under g_statusLock)
        std::vector<std::string> g_questActCache;  // 0.53.3 the wolf's actions for the Quests page (under g_statusLock)
        bool        g_elsaInstalled = false;  // 0.52.0 Hearthward - Quests.esp is loaded (under g_statusLock)
        bool        g_wolfNameable = false;   // 0.53.12 the camp wolf is your companion and can be named (under g_statusLock)
        std::string g_wolfNameCache;          // 0.53.12 its name (under g_statusLock)
        std::string g_status;

        struct Forms
        {
            std::array<RE::TESBoundObject*, kKinds> bundle{};
            std::array<RE::TESBoundObject*, kKinds> kit{};
            std::array<RE::TESGlobal*, kKinds>      glob{};
            std::array<RE::SpellItem*, kKinds>      buff{};
            RE::TESBoundObject*                     rack{ nullptr };
            RE::TESBoundObject*                     warRack{ nullptr };
            RE::TESBoundObject*                     dummy{ nullptr };
            RE::TESBoundObject*                     chalice{ nullptr };
            RE::AlchemyItem*                        bloodPotion{ nullptr };
            RE::BGSKeyword*                         vampireKw{ nullptr };
            RE::TESGlobal*                          eclipse{ nullptr };
            std::vector<RE::SpellItem*>             bvBurn;
            RE::AlchemyItem*                        jerky{ nullptr };
            std::unordered_set<RE::FormID>          rawMeat;
            std::vector<RE::TESGlobal*>             sho;  // skinning times SHO scales (not the minimum)
            RE::TESBoundObject*                     trunk{ nullptr };
            RE::TESBoundObject*                     hitch{ nullptr };
            RE::SpellItem*                          roadWeary{ nullptr };
            RE::TESGlobal*                          horseGlob{ nullptr };
            RE::TESFaction*                         horseFaction{ nullptr };
            RE::TESRace*                            werewolf{ nullptr };
            RE::TESRace*                            vampireLord{ nullptr };
            std::vector<RE::TESBoundObject*>        feed;
            RE::BGSKeyword*                         foodRaw{ nullptr };
            RE::TESGlobal*                          survExh{ nullptr };
            RE::TESGlobal*                          survExhMax{ nullptr };
            RE::TESGlobal*                          survOn{ nullptr };
            // 0.8.0 Hunter upgrades / Set up Camp
            RE::SpellItem*                          setupPower{ nullptr };
            RE::EffectSetting*                      setupEffect{ nullptr };
            RE::SpellItem*                          breakDownPower{ nullptr };
            RE::EffectSetting*                      breakDownEffect{ nullptr };
            RE::TESGlobal*                          learnedCamp{ nullptr };
            RE::TESBoundObject*                     trophyBoard{ nullptr };
            RE::TESBoundObject*                     trophyRack{ nullptr };  // 0.52.0
        RE::TESBoundObject*                     runicTotemActi{ nullptr };     // 0.55.0
        RE::TESBoundObject*                     wayfarerTotemActi{ nullptr };  // 0.55.0
            RE::TESBoundObject*                     hunterChest{ nullptr };
            RE::TESBoundObject*                     fletch{ nullptr };
            RE::TESBoundObject*                     hunterBowRack{ nullptr };
            RE::TESGlobal*                          hunterRankGlob{ nullptr };
            std::array<RE::SpellItem*, 6>           hunterBuff{};
            RE::TESBoundObject*                     gold{ nullptr };
            RE::BGSKeyword*                         animalHideKw{ nullptr };
            RE::TESNPC*                             encWolf{ nullptr };
            RE::TESBoundObject*                     archeryTarget{ nullptr };
            RE::TESBoundObject*                     neutralChest{ nullptr };  // 0.19.0
            RE::TESBoundObject*                     routeTable{ nullptr };    // 0.40.0 HW_RouteTable
            RE::TESBoundObject*                     routeMap{ nullptr };      // 0.40.0 HW_RouteTableMap (the map on the table)
        };
        Forms f;
        bool  g_ok = false;

        std::mutex                         g_queueLock;
        std::vector<std::function<void()>> g_queue;
        void QueueMain(std::function<void()> a_fn)
        {
            std::scoped_lock l(g_queueLock);
            g_queue.push_back(std::move(a_fn));
        }
        void DrainQueue()
        {
            std::vector<std::function<void()>> work;
            {
                std::scoped_lock l(g_queueLock);
                work.swap(g_queue);
            }
            for (auto& fn : work) {
                fn();
            }
        }

        void Notify(const std::string& a_msg)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str());
            logger::info("HUD: {}", a_msg);
        }
        float HoursNow()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetHoursPassed() : 0.0f;
        }

        // 0.37.2 furniture tiers: sleeping in a Hearthward bed at camp or base gives the vanilla Rested or Well Rested ability for a while (FurnTiers.h
        // RestFor: Rough none, Common Rested 8 h, Fine Well Rested 8 h, Noble Well Rested 12 h and a full restore). The expiry is saved ('HWR1'); a new
        // sleep refreshes it. Only a rest this mod added is ever removed here; a Rested the game gave is left to the game.
        struct BedRestState
        {
            RE::FormID spell{ 0 };       // the ability this mod added (0: none)
            float      expires{ 0.0f };  // game hours
        } g_bedRest;
        int g_sleepBedTier{ -1 };  // the bed the player lay down in (FurnTiers::kBeds), -1 none
        int BedTierUnder(RE::PlayerCharacter* a_p)
        {
            if (!a_p) {
                return -1;
            }
            auto ref = a_p->GetOccupiedFurniture().get();
            auto* base = ref ? ref->GetBaseObject() : nullptr;
            return base ? FurnTiers::BedTier(base->GetFormID()) : -1;
        }
        void ClearBedRest(RE::PlayerCharacter* a_p)
        {
            if (g_bedRest.spell) {
                if (a_p) {
                    if (auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(g_bedRest.spell); sp && a_p->HasSpell(sp)) {
                        a_p->RemoveSpell(sp);
                    }
                }
                logger::info("Bed rest {:08X} ended", g_bedRest.spell);
            }
            g_bedRest = BedRestState{};
        }
        void ApplyBedRest(RE::PlayerCharacter* a_p, int a_tier)
        {
            const auto rest = FurnTiers::RestFor(a_tier);
            if (!a_p || !rest.any) {
                return;
            }
            auto* want = RE::TESForm::LookupByID<RE::SpellItem>(rest.well ? FurnTiers::kWellRested : FurnTiers::kRested);
            auto* rested = RE::TESForm::LookupByID<RE::SpellItem>(FurnTiers::kRested);
            auto* well = RE::TESForm::LookupByID<RE::SpellItem>(FurnTiers::kWellRested);
            if (!want || !rested || !well) {
                return;
            }
            if (g_bedRest.spell && g_bedRest.spell != want->GetFormID()) {
                ClearBedRest(a_p);  // our earlier rest was the other kind
            }
            if (!g_bedRest.spell) {
                if (a_p->HasSpell(well)) {
                    return;  // the game's own Well Rested is as good; it is not ours to time
                }
                if (a_p->HasSpell(rested)) {
                    if (!rest.well) {
                        return;  // the game's own Rested: leave it to the game
                    }
                    a_p->RemoveSpell(rested);  // this bed gives Well Rested: swap it
                }
            }
            if (!a_p->HasSpell(want)) {
                a_p->AddSpell(want);
            }
            g_bedRest.spell = want->GetFormID();
            g_bedRest.expires = HoursNow() + rest.hours;
            std::string msg = std::format("{} for {} hours.", rest.well ? "Well Rested" : "Rested", static_cast<int>(rest.hours));
            if (rest.restore) {
                auto* av = a_p->AsActorValueOwner();
                for (const auto bar : { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina }) {
                    av->RestoreActorValue(bar, 100000.0f);
                }
                msg += " Health, magicka and stamina restored.";
            }
            Notify(msg);
            logger::info("Bed rest: tier {} {:08X} until {:.1f}", a_tier, g_bedRest.spell, g_bedRest.expires);
        }
        RE::TESObjectREFR* Ref(RE::FormID a_id) { return a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr; }
        float              Dist2D(const RE::NiPoint3& a, const RE::NiPoint3& b)
        {
            const float dx = a.x - b.x, dy = a.y - b.y;
            return std::sqrt(dx * dx + dy * dy);
        }
        RE::NiPoint3 Local(const RE::NiPoint3& a_center, float a_heading, float a_x, float a_y)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            return { a_center.x + a_x * c + a_y * s, a_center.y - a_x * s + a_y * c, a_center.z };
        }
        RE::TESBoundObject* Bound(RE::FormID a_id, std::string_view a_plugin)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* form = dh ? ::HW::Integrations::LookupForm(dh, a_id, a_plugin) : nullptr;
            return (form && form->IsBoundObject()) ? static_cast<RE::TESBoundObject*>(form) : nullptr;
        }
        void SetGlob(std::int32_t a_kind, float a_v)
        {
            if (auto* g = f.glob[a_kind]) {
                g->value = a_v;
            }
        }

        bool InSettlement(RE::PlayerCharacter* a_player)
        {
            auto* loc = a_player->GetCurrentLocation();
            for (int depth = 0; loc && depth < 4; ++depth, loc = loc->parentLoc) {
                for (const RE::FormID kw : { 0x13168u, 0x13166u, 0x130DCu, 0xFC1A3u }) {  // City, Town, Dwelling, PlayerHouse
                    if (auto* k = RE::TESForm::LookupByID<RE::BGSKeyword>(kw); k && loc->HasKeyword(k)) {
                        return true;
                    }
                }
            }
            return false;
        }
        // 0.36.1: a walled city's own location (LocTypeCity)
        bool InCity(RE::PlayerCharacter* a_player)
        {
            auto* k = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13168u);
            int depth = 0;
            for (auto* loc = a_player->GetCurrentLocation(); loc && k && depth < 8; loc = loc->parentLoc, ++depth) {
                if (loc->HasKeyword(k)) {
                    return true;
                }
            }
            return false;
        }
        bool HostileNear(RE::PlayerCharacter* a_player, float a_r)
        {
            bool found = false;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && a != a_player && !a->IsDead() && !a->IsPlayerTeammate() && a->IsHostileToActor(a_player) &&
                        Dist2D(a->GetPosition(), a_player->GetPosition()) < a_r) {
                        found = true;
                        return RE::BSContainer::ForEachResult::kStop;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            return found;
        }

        // ---- 0.42.0 the pitch rules (CampRules.h) read from the game ----
        // Enemies: your own fight, or a living hostile within fPitchHostileRadius that detects you or is fighting. Dead,
        // unaware (a sleeping draugr), friendly, allied and distant actors never stop a camp.
        CampRules::Enemy PitchEnemy(RE::PlayerCharacter* a_player, float& a_nearest, std::string& a_who)
        {
            a_nearest = 0.0f;
            a_who.clear();
            const bool  fight = a_player->IsInCombat();
            const float r = CampRules::ClampRadius(Settings::Get().pitchHostileRadius);
            std::vector<CampRules::ActorView> seen;
            std::vector<RE::Actor*>           who;
            if (auto* pl = RE::ProcessLists::GetSingleton(); pl && !fight && r > 0.0f) {
                const auto me = a_player->GetPosition();
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (!a || a == a_player) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    const float dist = a->GetPosition().GetDistance(me);
                    if (dist > r) {
                        return RE::BSContainer::ForEachResult::kContinue;  // only actors inside the radius are looked at closely
                    }
                    CampRules::ActorView v;
                    v.dist = dist;
                    v.dead = a->IsDead();
                    bool mine = false;
                    if (a->IsCommandedActor()) {
                        mine = a->GetCommandingActor().get() == a_player;
                    }
                    auto*      pc = a_player->GetParentCell();
                    const bool otherCell = pc && pc->IsInteriorCell() && a->GetParentCell() != pc;  // indoors: only this cell counts
                    v.ally = mine || a->IsPlayerTeammate() || a->IsDisabled() || !a->Is3DLoaded() || otherCell;
                    v.hostile = !v.dead && !v.ally && a->IsHostileToActor(a_player);
                    v.fighting = v.hostile && a->IsInCombat();
                    v.detects = v.hostile && !v.fighting && a->RequestDetectionLevel(a_player) > 0;
                    seen.push_back(v);
                    who.push_back(a);
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            const auto why = CampRules::EnemyBlock(fight, seen, r, &a_nearest);
            if (why == CampRules::Enemy::kHostileNear) {
                for (std::size_t i = 0; i < seen.size(); ++i) {
                    const auto& v = seen[i];
                    if (!v.dead && !v.ally && v.hostile && (v.detects || v.fighting) && v.dist == a_nearest) {
                        const char* nm = who[i]->GetName();
                        a_who = nm && *nm ? nm : "an enemy";
                        logger::info("Set up Camp: refused, {:08X} '{}' hostile at {:.0f} units ({}), radius {:.0f}", who[i]->GetFormID(), a_who, v.dist,
                            v.fighting ? "in combat" : "detects you", r);
                        break;
                    }
                }
            } else if (why == CampRules::Enemy::kPlayerInCombat) {
                logger::info("Set up Camp: refused, the player is in combat");
            }
            return why;
        }
        // Location types over the current location, its parents and (indoors) the cell's own location
        std::uint32_t LocBits(RE::PlayerCharacter* a_player, RE::TESObjectCELL* a_cell, bool a_indoors)
        {
            struct Key
            {
                const char*   edid;
                RE::FormID    fallback;
                std::uint32_t bit;
            };
            static constexpr Key kKeys[] = {
                { "LocTypeCity", 0x13168u, CampRules::kLocCity },
                { "LocTypeTown", 0x13166u, CampRules::kLocTown },
                { "LocTypeSettlement", 0u, CampRules::kLocSettlement },
                { "LocTypeInn", 0u, CampRules::kLocInn },
                { "LocTypeHouse", 0u, CampRules::kLocHouse },
                { "LocTypePlayerHouse", 0xFC1A3u, CampRules::kLocPlayerHouse },
                { "LocTypeStore", 0u, CampRules::kLocStore },
                { "LocTypeCastle", 0u, CampRules::kLocCastle },
                { "LocTypeHabitation", 0u, CampRules::kLocHabitation },
                { "LocTypeDwelling", 0x130DCu, CampRules::kLocDwelling },
            };
            static std::vector<std::pair<RE::BGSKeyword*, std::uint32_t>> keys;
            static bool                                                   init = false;
            if (!init) {
                init = true;
                for (const auto& k : kKeys) {
                    auto* kw = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(k.edid);
                    if (!kw && k.fallback) {
                        kw = RE::TESForm::LookupByID<RE::BGSKeyword>(k.fallback);
                    }
                    if (kw) {
                        keys.emplace_back(kw, k.bit);
                    } else {
                        logger::warn("Set up Camp: keyword {} not found", k.edid);
                    }
                }
                logger::info("Set up Camp: {} of {} location keywords found", keys.size(), std::size(kKeys));
            }
            std::uint32_t bits = 0;
            auto          walk = [&](RE::BGSLocation* a_loc) {
                for (int depth = 0; a_loc && depth < 8; ++depth, a_loc = a_loc->parentLoc) {
                    for (const auto& [kw, bit] : keys) {
                        if (a_loc->HasKeyword(kw)) {
                            bits |= bit;
                        }
                    }
                }
            };
            walk(a_player->GetCurrentLocation());
            if (a_indoors && a_cell) {
                walk(a_cell->GetLocation());
            }
            return bits;
        }

        // ---- Campfire's interactive fire (same path as the lair hearth) ----
        RE::TESBoundObject* CampfireBase()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* fm = dh ? ::HW::Integrations::LookupForm(dh, kCampfireBase, kCampfirePlugin) : nullptr;
            return fm && fm->GetFormType() == RE::FormType::Furniture ? static_cast<RE::TESBoundObject*>(fm) : nullptr;
        }
        bool         IsHearth(const Layouts::Item& a_it) { return a_it.editorID && std::string_view(a_it.editorID) == "Campfire01Off"; }
        // 0.36.2: the basic camp's floors, three hides (PeltFloor01-03) around the fire and under the shelter spot, and its
        // simple builder bench (BundleLayouts::kNeutral)
        bool IsStarterFloor(const Layouts::Item& a_it) { return a_it.editorID && std::string_view(a_it.editorID).starts_with("PeltFloor"); }
        bool IsCampBench(const Layouts::Item& a_it) { return a_it.editorID && std::string_view(a_it.editorID) == "HW_BuilderCamp"; }
        RE::VMHandle HandleOf(RE::TESObjectREFR* a_ref)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            return policy ? policy->GetHandleForObject(a_ref->GetFormType(), a_ref) : 0;
        }
        bool DisableCampfireAgeOut(RE::TESObjectREFR* a_ref)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = vm ? HandleOf(a_ref) : 0;
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!handle || !vm->FindBoundObject(handle, "CampCampfire", obj) || !obj) {
                return false;
            }
            auto* var = obj->GetVariable("::Setting_DisableAgeOut_var");
            if (!var) {
                return false;
            }
            var->SetBool(true);
            return true;
        }
        bool CampfireTakeDown(RE::TESObjectREFR* a_ref)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = vm ? HandleOf(a_ref) : 0;
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto*                                                    args = RE::MakeFunctionArguments();
            return vm->DispatchMethodCall(handle, "CampCampfire", "TakeDown", args, cb);
        }
        // 0.37.1: lighting Campfire's fire. Campfire's shipped source (Scripts/Source/CampCampfire.psc) declares
        //   SetFuel(Activator akFuelLit, Activator akFuelUnlit, Light akLight, int aiBurnDuration, bool abFuelRefresh = false)
        //   LightFire(bool abFuelRefresh = false)
        // Papyrus fills a default only in compiled callers, so a call from here must pass every argument. LightFire alone on a
        // fire nobody has fuelled would only enable absent refs and register a burn of 0 hours, so the fire is fuelled first
        // with Campfire's own crackling firewood fuel (_Camp_Fuel_Crackling_FirewoodLit/Unlit, _Camp_Campfire_Light_3) for 30
        // game days, then lit; campfire_size is set to 3 (crackling) so the cooking spot and menu treat it as a built fire.
        RE::BSScript::Object* CampfireObject(RE::TESObjectREFR* a_ref)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = vm && a_ref ? HandleOf(a_ref) : 0;
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!handle || !vm->FindBoundObject(handle, "CampCampfire", obj) || !obj) {
                return nullptr;
            }
            return obj.get();  // the VM keeps the bound object alive while the ref exists
        }
        // Campfire's campfire_stage: 0 empty or ash, 1 embers, 2 burning, 3 unlit fuel, 4 fuel and tinder, 5 being lit; -1 unknown
        std::int32_t CampfireStage(RE::TESObjectREFR* a_ref)
        {
            auto* obj = CampfireObject(a_ref);
            auto* var = obj ? obj->GetVariable("::campfire_stage_var") : nullptr;
            return var && var->IsInt() ? var->GetSInt() : -1;
        }
        bool CampfireLight(RE::TESObjectREFR* a_ref)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = vm ? HandleOf(a_ref) : 0;
            auto*      dh = RE::TESDataHandler::GetSingleton();
            if (!handle || !dh) {
                return false;
            }
            auto* lit = (::HW::Integrations::LookupForm(dh, 0x000A21, kCampfirePlugin) ? ::HW::Integrations::LookupForm(dh, 0x000A21, kCampfirePlugin)->As<RE::TESObjectACTI>() : nullptr);
            auto* unlit = (::HW::Integrations::LookupForm(dh, 0x000A22, kCampfirePlugin) ? ::HW::Integrations::LookupForm(dh, 0x000A22, kCampfirePlugin)->As<RE::TESObjectACTI>() : nullptr);
            auto* light = (::HW::Integrations::LookupForm(dh, 0x000841, kCampfirePlugin) ? ::HW::Integrations::LookupForm(dh, 0x000841, kCampfirePlugin)->As<RE::TESObjectLIGH>() : nullptr);
            if (!lit || !unlit || !light) {
                logger::warn("Campfire: the crackling fuel or light forms were not found; the fire stays as Campfire left it");
                return false;
            }
            if (auto* obj = CampfireObject(a_ref)) {
                if (auto* sz = obj->GetVariable("::campfire_size_var"); sz && sz->IsInt()) {
                    sz->SetSInt(3);
                }
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* fuel = RE::MakeFunctionArguments(static_cast<RE::TESObjectACTI*>(lit), static_cast<RE::TESObjectACTI*>(unlit), static_cast<RE::TESObjectLIGH*>(light),
                static_cast<std::int32_t>(24 * 30), false);
            const bool a = vm->DispatchMethodCall(handle, "CampCampfire", "SetFuel", fuel, cb);  // stage 3: fuel laid; SetFuel lights it itself if it was already burning
            auto*      args = RE::MakeFunctionArguments(false);
            const bool b = a && vm->DispatchMethodCall(handle, "CampCampfire", "LightFire", args, cb);
            return b;
        }
        std::unordered_map<RE::FormID, clock::time_point> g_fireSeen;  // fire ref -> when it was first seen (lit once, 2.5 s later)
        std::unordered_set<RE::FormID>                    g_fireLit;
        std::unordered_set<std::int32_t>                  g_fireRelight;  // 0.45.0: camp kinds whose fire was burning when it was taken down to be laid again
        // 0.55.7: preserve active Campfire state across camp breakdown & setup (co-save record 'HWCF')
        struct SavedFire
        {
            bool         active{ false };
            std::int32_t size{ 3 };            // 1=fragile, 2=flickering, 3=crackling, 4=roaring
            float        burnEndDays{ 0.0f };  // game days passed when this fire burns down to embers
            RE::FormID   litForm{ 0 };         // base TESObjectACTI of myFuelLit
            RE::FormID   unlitForm{ 0 };       // base TESObjectACTI of myFuelUnlit
            RE::FormID   lightForm{ 0 };       // base TESObjectLIGH of myLight
            std::int32_t branches{ 0 };
            std::int32_t kindling{ 0 };
            std::int32_t books{ 0 };
            std::int32_t deadwood{ 0 };
            std::int32_t firewood{ 0 };
        };
        std::array<SavedFire, kKinds>                     g_savedFire{};
        std::unordered_map<RE::FormID, clock::time_point> g_fireRestoreUntil;

        float CampfireNowDays()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetDaysPassed() : 0.0f;
        }
        RE::FormID CampfireRefBase(RE::BSScript::Object* a_obj, const char* a_varName)
        {
            auto* v = a_obj ? a_obj->GetVariable(a_varName) : nullptr;
            if (!v || !v->IsObject() || v->IsNoneObject()) {
                return 0;
            }
            auto* r = v->Unpack<RE::TESObjectREFR*>();
            auto* b = r ? r->GetBaseObject() : nullptr;
            return b ? b->GetFormID() : 0;
        }
        std::int32_t CampfireIntVar(RE::BSScript::Object* a_obj, const char* a_varName, std::int32_t a_def = 0)
        {
            auto* v = a_obj ? a_obj->GetVariable(a_varName) : nullptr;
            return v && v->IsInt() ? v->GetSInt() : a_def;
        }
        float CampfireFloatVar(RE::BSScript::Object* a_obj, const char* a_varName, float a_def = 0.0f)
        {
            auto* v = a_obj ? a_obj->GetVariable(a_varName) : nullptr;
            return v && v->IsFloat() ? v->GetFloat() : a_def;
        }
        void SnapshotCampfire(std::int32_t a_kind, RE::TESObjectREFR* a_fire)
        {
            if (a_kind < 0 || a_kind >= kKinds || !a_fire || a_fire->IsDeleted() || a_fire->IsDisabled()) {
                return;
            }
            auto* obj = CampfireObject(a_fire);
            if (!obj) {
                return;  // script not bound / cell unloading: keep last good snapshot
            }
            const auto stage = CampfireIntVar(obj, "::campfire_stage_var", -1);
            if (stage != 2) {
                if (const auto it = g_fireRestoreUntil.find(a_fire->GetFormID()); it != g_fireRestoreUntil.end() && clock::now() < it->second) {
                    return;  // Papyrus VM is still executing SetFuel/LightFire from a restore
                }
                if (stage >= 0) {
                    g_savedFire[a_kind] = SavedFire{};
                }
                return;
            }
            const float nowDays = CampfireNowDays();
            const float remTime = CampfireFloatVar(obj, "remaining_time", 0.0f);
            const float lastReg = CampfireFloatVar(obj, "last_update_registration_time", nowDays);
            const float burnDur = CampfireFloatVar(obj, "burn_duration", 0.0f);
            const float remHours = CampfireState::RemainingBurnHours(remTime, lastReg, burnDur, nowDays);
            if (remHours <= CampfireState::kMinActiveHours) {
                g_savedFire[a_kind] = SavedFire{};
                return;
            }
            SavedFire s{};
            s.active = true;
            s.size = CampfireState::ClampSize(CampfireIntVar(obj, "::campfire_size_var", 3));
            s.burnEndDays = CampfireState::BurnEndDays(remHours, nowDays);
            s.litForm = CampfireRefBase(obj, "::myFuelLit_var");
            s.unlitForm = CampfireRefBase(obj, "::myFuelUnlit_var");
            s.lightForm = CampfireRefBase(obj, "::myLight_var");
            s.branches = std::max<std::int32_t>(0, CampfireIntVar(obj, "::supplied_branches_var", 0));
            s.kindling = std::max<std::int32_t>(0, CampfireIntVar(obj, "::supplied_kindling_var", 0));
            s.books = std::max<std::int32_t>(0, CampfireIntVar(obj, "::supplied_books_var", 0));
            s.deadwood = std::max<std::int32_t>(0, CampfireIntVar(obj, "::supplied_deadwood_var", 0));
            s.firewood = std::max<std::int32_t>(0, CampfireIntVar(obj, "::supplied_firewood_var", 0));
            g_savedFire[a_kind] = s;
        }
        bool CampfireRestore(RE::TESObjectREFR* a_ref, const SavedFire& a_s, float a_remHours)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = vm && a_ref ? HandleOf(a_ref) : 0;
            auto*      dh = RE::TESDataHandler::GetSingleton();
            if (!handle || !dh) {
                return false;
            }
            auto* lit = a_s.litForm ? RE::TESForm::LookupByID<RE::TESObjectACTI>(a_s.litForm) : nullptr;
            auto* unlit = a_s.unlitForm ? RE::TESForm::LookupByID<RE::TESObjectACTI>(a_s.unlitForm) : nullptr;
            auto* light = a_s.lightForm ? RE::TESForm::LookupByID<RE::TESObjectLIGH>(a_s.lightForm) : nullptr;
            if (!lit) {
                auto* f = ::HW::Integrations::LookupForm(dh, 0x000A21, kCampfirePlugin);
                lit = f ? f->As<RE::TESObjectACTI>() : nullptr;
            }
            if (!unlit) {
                auto* f = ::HW::Integrations::LookupForm(dh, 0x000A22, kCampfirePlugin);
                unlit = f ? f->As<RE::TESObjectACTI>() : nullptr;
            }
            if (!light) {
                auto* f = ::HW::Integrations::LookupForm(dh, 0x000841, kCampfirePlugin);
                light = f ? f->As<RE::TESObjectLIGH>() : nullptr;
            }
            if (!lit || !unlit || !light) {
                return false;
            }
            std::int32_t resourceful = 0;
            if (auto* obj = CampfireObject(a_ref)) {
                auto setInt = [&](const char* a_name, std::int32_t a_val) {
                    if (auto* v = obj->GetVariable(a_name); v && v->IsInt()) {
                        v->SetSInt(a_val);
                    }
                };
                setInt("::campfire_size_var", CampfireState::ClampSize(a_s.size));
                setInt("::supplied_branches_var", a_s.branches);
                setInt("::supplied_kindling_var", a_s.kindling);
                setInt("::supplied_books_var", a_s.books);
                setInt("::supplied_deadwood_var", a_s.deadwood);
                setInt("::supplied_firewood_var", a_s.firewood);
                if (auto* v = obj->GetVariable("::_Camp_PerkRank_Resourceful_var"); v && v->IsObject() && !v->IsNoneObject()) {
                    if (auto* g = v->Unpack<RE::TESGlobal*>()) {
                        resourceful = static_cast<std::int32_t>(g->value);
                    }
                }
            }
            const auto baseHours = CampfireState::SetFuelHours(a_remHours, resourceful);
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* fuel = RE::MakeFunctionArguments(static_cast<RE::TESObjectACTI*>(lit), static_cast<RE::TESObjectACTI*>(unlit),
                static_cast<RE::TESObjectLIGH*>(light), static_cast<std::int32_t>(baseHours), true);
            const bool a = vm->DispatchMethodCall(handle, "CampCampfire", "SetFuel", fuel, cb);
            auto*      args = RE::MakeFunctionArguments(true);
            const bool b = a && vm->DispatchMethodCall(handle, "CampCampfire", "LightFire", args, cb);
            if (b) {
                g_fireRestoreUntil[a_ref->GetFormID()] = clock::now() + 5s;
            }
            return b;
        }
        // 0.45.0: bRespectCampfireLegality (default 0). Campfire's CampUtil.LegalToCampHere(abIgnoreSetting = true): the legality of the
        // player's spot whatever Campfire's own "camping illegal in settled areas" setting says. Only API 1 functions; the answer comes
        // back on the VM's thread, the warning is shown from the main thread. Without Campfire nothing happens.
        class LegalityCallback : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            void operator()(RE::BSScript::Variable a_result) override
            {
                if (a_result.IsBool() && !a_result.GetBool()) {
                    QueueMain([] {
                        logger::info("Campfire legality: camping is not allowed here (warning only)");
                        Notify("Campfire: camping is not allowed in settled areas. Your camp stands, but guards and owners may not like it.");
                    });
                } else {
                    logger::info("Campfire legality: camping is allowed here");
                }
            }
            bool CanSave() const override { return false; }
            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
        };
        void WarnIfCampingIllegal()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!dh || !vm || !::HW::Integrations::LookupModByName(dh, kCampfirePlugin)) {
                return;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new LegalityCallback());
            auto* args = RE::MakeFunctionArguments(true);
            if (!vm->DispatchStaticCall("CampUtil", "LegalToCampHere", args, cb)) {
                logger::info("Campfire legality: CampUtil.LegalToCampHere could not be called; no warning");
            }
        }
        // 0.45.0: remember a burning fire before Hearthward takes it down to lay it again (a move, a new foundation height)
        void NoteBurning(std::int32_t a_kind, RE::TESObjectREFR* a_fire)
        {
            SnapshotCampfire(a_kind, a_fire);
            if (a_fire && CampfireStage(a_fire) == 2) {
                g_fireRelight.insert(a_kind);
            }
        }
        std::int32_t g_sleepXpCamp{ -1 };  // camp the player went to sleep in (any kind), for Campfire Camping XP
        struct PendingDelete
        {
            RE::FormID        id;
            clock::time_point at;
        };
        std::vector<PendingDelete> g_fireCleanup;

        std::int32_t HunterRank();  // defined with the 0.8.0 upgrade helpers
        // 0.9.0 Hunter's Ledger (HunterLedger.inl, included after the wolf helpers)
        void         LedgerCheck();
        void         LedgerOnSetUp();
        void         LedgerOnPackUp();
        void         LedgerOnSleep(float a_slept);
        void         LedgerOnRangeHit();
        void         LedgerOnDeath(RE::TESObjectREFR* a_dead, bool a_byPlayer);
        void         LedgerOnSkinned(RE::FormID a_corpse);
        bool         LedgerOnActivate(RE::TESObjectREFR* a_ref);
        void         LedgerTick(RE::PlayerCharacter* a_player);
        void         GuardPup(RE::Actor* a_pup, bool a_scan);  // 0.53.6 (HunterLedger.inl)
        RE::TESNPC*  CampWolfBase();                             // 0.53.11 (HunterLedger.inl): HW_CampWolf, else EncWolf
        bool         IsWolfMate(RE::Actor* a_wolf);              // 0.53.12 (HunterLedger.inl): the talkable companion wolf (Hearthward - Quests.esp)
        void         WolfTopicEnd(RE::FormID a_info, RE::Actor* a_speaker);  // 0.53.12
        bool         WolfNameable();                             // 0.53.12
        void         ApplyWolfName(std::string a_name);          // 0.53.12 (main thread)
        void         UseTotem();         // 0.53.0 the Hunter's Totem
        void         OpenQuestActions();
        std::uint8_t TotemLevel();
        void         ElsaTopicEnd(RE::FormID a_info, RE::Actor* a_speaker);
        std::string  LedgerText();
        bool         IsRawMeat(const RE::TESBoundObject* a_obj);  // 0.53.3
        bool         QuestsOn();
        void         SaveRack(SKSE::SerializationInterface* a_intfc);
        void         LoadRack(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
        void         SaveTotemPath(SKSE::SerializationInterface* a_intfc);                          // 0.53.14 ('HWK4')
        void         LoadTotemPath(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
        bool         TotemUnlocked();                                                               // 0.53.14 the Hunter's Path
        void         TotemUnlock(const char* a_why);
        void         FeedWolf();
        bool         LoreOn();
        std::uint16_t QuestStage(std::int32_t a_q);
        std::vector<float> g_skinSet;  // 0.9.0: the values we wrote to SHO's globals (not saved: empty after a load)
        // ---- Simple Hunting Overhaul: faster skinning while you are in a Hunter's Camp ----
        void SkinSpeed(bool a_on)
        {
            if (f.sho.empty()) {
                return;
            }
            // 0.9.0 SHO compat: Simple Hunting Overhaul's MCM writes these globals itself (on load and when you change a
            // setting). If one no longer holds the value we set, SHO rewrote it: take that as the new original and
            // apply our multiplier again, and on restore leave alone any global that isn't ours any more.
            if (a_on && gp.skinApplied && g_skinSet.size() == f.sho.size() && gp.skinOrig.size() == f.sho.size()) {
                const float mult = Settings::Get().hunterSkinTime[std::clamp(HunterRank(), 0, 5)];
                for (std::size_t i = 0; i < f.sho.size(); ++i) {
                    if (std::abs(f.sho[i]->value - g_skinSet[i]) > 1e-4f) {
                        logger::info("Hunter's Camp: SHO global {:08X} changed to {:.3f} by SHO; re-applying x{:.2f}", f.sho[i]->GetFormID(), f.sho[i]->value, mult);
                        gp.skinOrig[i].second = f.sho[i]->value;
                        f.sho[i]->value *= mult;
                        g_skinSet[i] = f.sho[i]->value;
                    }
                }
                return;
            }
            if (a_on == gp.skinApplied) {
                return;
            }
            const auto  r = std::clamp(HunterRank(), 0, 5);
            const float mult = Settings::Get().hunterSkinTime[r];
            if (a_on) {
                gp.skinOrig.clear();
                for (auto* g : f.sho) {
                    gp.skinOrig.emplace_back(g->GetFormID(), g->value);
                    g->value *= mult;
                }
                g_skinSet.clear();
                for (auto* g : f.sho) {
                    g_skinSet.push_back(g->value);
                }
                gp.skinApplied = true;
                Notify(std::format("Skinner's Rest: you skin and butcher {:.0f}% faster.", (1.0f / mult - 1.0f) * 100.0f));
            } else {
                for (std::size_t i = 0; i < gp.skinOrig.size(); ++i) {
                    const auto& [id, v] = gp.skinOrig[i];
                    auto* g = RE::TESForm::LookupByID<RE::TESGlobal>(id);
                    if (!g) {
                        continue;
                    }
                    if (i < g_skinSet.size() && std::abs(g->value - g_skinSet[i]) > 1e-4f) {
                        logger::info("Hunter's Camp: SHO global {:08X} was changed by SHO ({:.3f}); left as it is", id, g->value);
                        continue;
                    }
                    g->value = v;
                }
                gp.skinOrig.clear();
                g_skinSet.clear();
                gp.skinApplied = false;
            }
            logger::info("Hunter's Camp: SHO skinning times {} (x{:.2f}, {} globals)", a_on ? "sped up" : "restored", mult, f.sho.size());
        }

        // ---- pieces ----
        // War Camp tent: exactly one of the three tent entries is placed (chosen at set-up).
        std::string_view g_warTent = "ImperialTentLarge"sv;
        bool             IsWarTent(const Layouts::Item& a_it)
        {
            if (!a_it.editorID) {
                return false;
            }
            const std::string_view e = a_it.editorID;
            return e == "ImperialTentLarge" || e == "ImperialTentLargeSnow" || e == "NorTentLarge";
        }
        bool SnowyWeather()
        {
            auto* sky = RE::Sky::GetSingleton();
            auto* w = sky ? sky->currentWeather : nullptr;
            return w && w->data.flags.any(RE::TESWeather::WeatherDataFlag::kSnow);
        }
        std::string_view PickWarTent()
        {
            if (Settings::Get().warTentStyle == 1) {
                return "NorTentLarge"sv;
            }
            return SnowyWeather() ? "ImperialTentLargeSnow"sv : "ImperialTentLarge"sv;
        }

        float TentTurn(std::int32_t a_kind)
        {
            const auto& s = Settings::Get();
            switch (a_kind) {
            case kHunter:
                return s.hunterLeanToYaw;
            case kWar:
                return s.warTentYaw;
            case kRoost:
                return s.roostTentYaw;
            case kCaravan:
                return s.caravanTentYaw;
            default:
                return 0.0f;
            }
        }
        // Is a world point inside the camp's tent (the oriented box from the tent bounds, turn included)?
        bool InTent(std::int32_t a_kind, const RE::NiPoint3& a_p, float a_margin)
        {
            const auto& c = g_camps[a_kind];
            const auto& d = kDefs[a_kind];
            if (!c.active || std::abs(a_p.z - c.groundZ) > 400.0f) {
                return false;
            }
            const float dx = a_p.x - c.center.x, dy = a_p.y - c.center.y;
            const float ch = std::cos(c.heading), sh = std::sin(c.heading);
            const float lx = dx * ch - dy * sh - d.tentX, ly = dx * sh + dy * ch - d.tentY;
            const float a = TentTurn(a_kind) * std::numbers::pi_v<float> / 180.0f;
            const float tx = lx * std::cos(a) - ly * std::sin(a), ty = lx * std::sin(a) + ly * std::cos(a);
            return std::abs(tx) < d.tentHX - a_margin && std::abs(ty) < d.tentHY - a_margin;
        }

        std::int32_t HunterRankFromPoints(std::int32_t a_pts)
        {
            const auto& s = Settings::Get();
            std::int32_t r = 0;
            for (std::int32_t i = 5; i >= 1; --i) {
                if (a_pts >= s.hunterRankPoints[i]) {
                    r = i;
                    break;
                }
            }
            return r;
        }
        // 0.25.0: the tier gates. 0.53.0: the rank is the Hunter's Totem's height (one tier per Ledger quest, in order); an older save
        // keeps the rank its Hunt Points had reached, so nobody goes down.
        std::int32_t HunterRank() { return Sites::HuntRankCap(std::max<std::int32_t>(TotemLevel(), HunterRankFromPoints(g_hunter.points))); }
        bool         HunterBit(std::int8_t a_bit) { return a_bit >= 0 && (g_hunter.mask & (1u << a_bit)) != 0; }
        void         PublishHunter()
        {
            if (f.hunterRankGlob) {
                f.hunterRankGlob->value = static_cast<float>(HunterRank());
            }
            if (f.learnedCamp) {
                f.learnedCamp->value = g_hunter.learned ? 1.0f : 0.0f;
            }
        }
        RE::SpellItem* HunterBuffSpell()
        {
            const auto r = HunterRank();
            return (r >= 0 && r <= 5) ? f.hunterBuff[static_cast<std::size_t>(r)] : nullptr;
        }

        // 0.46.0: without Campfire the basic camp's fire is laid cold: its flames (FXfireWithEmbers01_Cheap) are left out at set-up
        // and placed when you light it (LightVanillaFire). bAutoLightCampfire=1 keeps the old lit fire.
        bool g_coldLay{ false };
        bool IsFlameFx(const Layouts::Item& a_it) { return a_it.editorID && std::string_view(a_it.editorID) == "FXfireWithEmbers01_Cheap"; }
        bool Wanted(std::int32_t a_kind, const Piece& a_p)
        {
            if (g_coldLay && a_kind == kNeutral && IsFlameFx(a_p.it)) {
                return false;
            }
            if (a_kind == kHunter && a_p.up >= 18 && !HunterBit(BundleLayouts::kUpWall)) {
                return false;  // 0.9.0 quest trophies (Greymantle, White Stag) hang on the Great trophy wall
            }
            const auto& a_it = a_p.it;
            using O = Layouts::Opt;
            if (IsWarTent(a_it)) {
                return g_warTent == a_it.editorID;
            }
            if (a_it.editorID && std::string_view(a_it.editorID) == "FXfireWithEmbers01_Cheap" && CampfireBase()) {
                return false;  // Campfire's fire makes its own flames once lit
            }
            // 0.32.2: the basic camp is only what the power pitches; everything else is crafted at the workbench.
            // 0.36.2: a normal campfire, three hide floors and the simple builder bench (no Camp Kit bag: the Set up Camp
            // power handles the camp). The layout keeps its entries (saved camps index them).
            if (a_kind == kNeutral && a_it.role == Layouts::Role::kBuilder) {
                return false;
            }
            if (a_kind == kNeutral && IsStarterFloor(a_it)) {
                return false;  // 0.37.1: no hides lie around a new camp; fur rugs and rugs are crafted at the bench
            }
            if (a_kind == kNeutral && a_it.id == BundleLayouts::kTrophyRack && std::string_view(a_it.plugin) == "Hearthward.esp") {
                return Settings::Get().hunterQuests && TotemUnlocked();  // 0.52.0: every camp has the Trophy Rack (when the Ledger quests are on); 0.53.14: once 5 animals are hunted
            }
            if (a_kind == kNeutral && Settings::Get().campBasicOnly && !IsHearth(a_it) && !IsStarterFloor(a_it) && !IsCampBench(a_it) &&
                !(a_it.editorID && std::string_view(a_it.editorID) == "FXfireWithEmbers01_Cheap")) {
                return false;
            }
            const int beds = Settings::Get().followerBedrolls;
            if (a_it.opt == O::kBed1) {
                return beds >= 1;
            }
            if (a_it.opt == O::kBed2) {
                return beds >= 2;
            }
            if (a_kind == kHunter) {
                if (a_p.hideIf >= 0 && HunterBit(a_p.hideIf)) {
                    return false;
                }
                if (a_p.up >= 0 && !HunterBit(a_p.up)) {
                    return false;
                }
            }
            return true;
        }

        RE::FormID PieceRef(std::int32_t a_kind, RE::FormID a_base);
        // 0.42.0 interior camps: what is around a spot (heights relative to the camp's floor)
        std::vector<std::string> g_leftOut;  // pieces the last indoor set-up could not fit
        CampRules::FitProbe      ProbeIndoors(const Camp& a_c, const RE::NiPoint3& a_at, float a_h, float a_hx, float a_hy, float a_yaw)
        {
            CampRules::FitProbe pr;
            const auto          hits = Ground::CastDown(RE::NiPoint3{ a_at.x, a_at.y, a_c.groundZ + 120.0f }, 420.0f, 1);
            if (!hits.empty()) {
                pr.floorFound = true;
                pr.floorDz = hits.front().z - a_c.groundZ;
            }
            const float floor = a_c.groundZ + pr.floorDz;
            float       fr = 1.0f;
            // a wall between the fire and the spot (knee height)
            if (Ground::CastSegment(RE::NiPoint3{ a_c.center.x, a_c.center.y, a_c.groundZ + 48.0f }, RE::NiPoint3{ a_at.x, a_at.y, floor + 48.0f }, fr) && fr < 0.98f) {
                pr.wallBetween = true;
            }
            // the footprint's corners, from the spot itself, a little above the floor
            const float mid = std::clamp(a_h * 0.5f, 24.0f, 48.0f);
            for (int i = 0; i < 4 && !pr.wallBetween; ++i) {
                const float sx = (i & 1) ? 0.9f : -0.9f, sy = (i & 2) ? 0.9f : -0.9f;
                auto        q = Local(a_at, a_yaw, sx * a_hx, sy * a_hy);
                if (Ground::CastSegment(RE::NiPoint3{ a_at.x, a_at.y, floor + mid }, RE::NiPoint3{ q.x, q.y, floor + mid }, fr) && fr < 0.98f) {
                    pr.wallBetween = true;
                }
            }
            // headroom
            const float reach = a_h + CampRules::kHeadMargin + 64.0f;
            if (Ground::CastSegment(RE::NiPoint3{ a_at.x, a_at.y, floor + 4.0f }, RE::NiPoint3{ a_at.x, a_at.y, floor + 4.0f + reach }, fr)) {
                pr.ceilingHit = true;
                pr.headroom = 4.0f + reach * fr;
            }
            return pr;
        }
        bool FitsIndoors(const Camp& a_c, RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_at)
        {
            auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
            auto* bound = base ? base->As<RE::TESBoundObject>() : nullptr;
            if (!bound) {
                return true;
            }
            const auto& bd = bound->boundData;
            const float sc = a_ref->GetScale();
            const float h = std::max(0.0f, static_cast<float>(bd.boundMax.z - bd.boundMin.z) * sc);
            const float hx = std::max(std::abs(static_cast<float>(bd.boundMin.x)), std::abs(static_cast<float>(bd.boundMax.x))) * sc;
            const float hy = std::max(std::abs(static_cast<float>(bd.boundMin.y)), std::abs(static_cast<float>(bd.boundMax.y))) * sc;
            return CampRules::PieceFit(ProbeIndoors(a_c, a_at, h, hx, hy, a_ref->GetAngle().z), h) == CampRules::Fit::kOk;
        }

        RE::FormID PlacePiece(std::int32_t a_kind, std::uint32_t a_index, bool& a_resolved)
        {
            auto&       c = g_camps[a_kind];
            const auto& it = kDefs[a_kind].pieces[a_index].it;
            auto*       player = RE::PlayerCharacter::GetSingleton();
            auto*       base = Bound(it.id, it.plugin);
            const bool  fire = IsHearth(it) && CampfireBase();
            if (fire) {
                base = CampfireBase();
            }
            a_resolved = base != nullptr;
            if (!base || !player) {
                if (!it.optional) {
                    logger::warn("{}: {} {:06X} ({}) not found; skipped", kDefs[a_kind].id, it.plugin, it.id, it.editorID);
                }
                return 0;
            }
            // The tent turn setting rotates the tent and everything inside its footprint around the tent centre.
            const auto& d = kDefs[a_kind];
            float       x = it.x, y = it.y, yaw = it.yaw;
            const float turn = TentTurn(a_kind);
            if (turn != 0.0f && std::abs(it.x - d.tentX) <= d.tentHX && std::abs(it.y - d.tentY) <= d.tentHY) {
                const float a = turn * std::numbers::pi_v<float> / 180.0f;
                const float rx = it.x - d.tentX, ry = it.y - d.tentY;
                x = d.tentX + rx * std::cos(a) + ry * std::sin(a);
                y = d.tentY - rx * std::sin(a) + ry * std::cos(a);
                yaw += turn;
            }
            if (fire) {  // 0.44.0: where you moved it with the move key (kept through packing up and pitching again)
                float fx = 0.0f, fy = 0.0f;
                if (Arrange::CampfireSpot(Arrange::OwnerId('C', std::to_string(a_kind)), fx, fy)) {
                    x = fx, y = fy;
                }
            }
            auto pos = Local(c.center, c.heading, x, y);
            pos.z = c.groundZ + it.z;
            if (a_kind == kNeutral) {  // 0.37.0: the basic camp stands on its foundation's top (0 on the dirt pad)
                pos.z += Arrange::FoundationLift(Arrange::OwnerId('C', "4"));
            }
            RE::NiPoint3 angle{ 0.0f, 0.0f, c.heading + yaw * std::numbers::pi_v<float> / 180.0f };
            if (float turn = 0.0f; fire && Arrange::CampfireTurn(Arrange::OwnerId('C', std::to_string(a_kind)), turn)) {
                angle.z = c.heading + turn;  // 0.48.0 (GGMA-197 #3): turned as you set it down
            }
            const bool         indoors = IsInteriorPlace(c.worldspace);
            if (indoors && !fire) {
                // 0.42.0: indoors each piece must fit: a floor under it near the camp's level, headroom over it, and no wall
                // between it and the fire. One that doesn't fit at its spot is pulled in toward the fire; one that fits
                // nowhere is left out (and named once the camp is up), never the whole camp.
                const float      sc = it.scale != 1.0f ? it.scale : 1.0f;
                const auto&      bd = base->boundData;
                const float      h = std::max(0.0f, static_cast<float>(bd.boundMax.z - bd.boundMin.z) * sc);
                const float      hx = std::max(std::abs(static_cast<float>(bd.boundMin.x)), std::abs(static_cast<float>(bd.boundMax.x))) * sc;
                const float      hy = std::max(std::abs(static_cast<float>(bd.boundMin.y)), std::abs(static_cast<float>(bd.boundMax.y))) * sc;
                CampRules::Fit   last = CampRules::Fit::kOk;
                bool             fits = false;
                for (const float k : { 1.0f, 0.8f, 0.6f, 0.45f, 0.3f }) {
                    auto       at = Local(c.center, c.heading, x * k, y * k);
                    const auto pr = ProbeIndoors(c, at, h, hx, hy, angle.z);
                    last = CampRules::PieceFit(pr, h);
                    if (last == CampRules::Fit::kOk) {
                        if (k < 1.0f) {
                            logger::info("Placement (indoors): {} pulled in to {:.0f}% of its spot", it.editorID ? it.editorID : "piece", k * 100.0f);
                        }
                        pos = RE::NiPoint3{ at.x, at.y, pos.z + pr.floorDz };
                        fits = true;
                        break;
                    }
                }
                if (!fits) {
                    const char* why = last == CampRules::Fit::kLowCeiling ? "the ceiling is too low" : last == CampRules::Fit::kBehindWall ? "no room by the walls" : "no level floor";
                    logger::info("Placement (indoors): {} ({}) left out: {}", it.editorID ? it.editorID : "piece", base->GetName(), why);
                    const char* nm = base->GetName();
                    g_leftOut.push_back(std::format("{} ({})", nm && *nm ? nm : (it.editorID ? it.editorID : "a piece"), why));
                    return 0;
                }
            }
            if (f.trunk && base == f.trunk) {
                // The caravan trunk is one persistent chest that keeps its contents: moved in, never placed or deleted.
                auto* dh = RE::TESDataHandler::GetSingleton();
                auto* trunk = Ref(::HW::Integrations::LookupFormID(dh, kTrunkRef, kPlugin));
                if (!trunk) {
                    logger::warn("Caravan: trunk ref not found");
                    return 0;
                }
                trunk->MoveTo(player);
                trunk->SetPosition(pos);
                trunk->SetAngle(angle);
                trunk->Disable();
                trunk->Enable(false);
                logger::info("Caravan: trunk moved in at ({:.0f},{:.0f},{:.0f})", pos.x, pos.y, pos.z);
                return trunk->GetFormID();
            }
            if (a_kind == kNeutral) {  // 0.31.5: exactly one of each piece, however often this runs
                if (const auto have = PieceRef(a_kind, base->GetFormID())) {
                    logger::info("Placement: {} {:08X} already stands; not placed again", it.editorID ? it.editorID : "piece", have);
                    return have;
                }
            }
            // 0.42.0: indoors the pieces are persistent: an interior cell that resets while you are away would otherwise take them
            auto ref = player->PlaceObjectAtMe(base, indoors || it.role == Layouts::Role::kChest);  // 0.53.5: a chest stays in memory (remote break-down returns its contents)
            if (!ref) {
                return 0;
            }
            ref->SetPosition(pos);
            ref->SetAngle(angle);
            if (it.scale != 1.0f && !fire) {
                ref->SetScale(it.scale);
            }
            const auto id = ref->GetFormID();
            if (fire) {
                c.campfireRef = id;
                c.ageOut = false;
            }
            c.objects.push_back(id);
            c.items.push_back(a_index);
            return id;
        }

        void RemovePlaced(const std::vector<RE::FormID>& a_objects)
        {
            auto* camp = CampfireBase();
            for (const auto id : a_objects) {
                if (auto* ref = Ref(id)) {
                    if (camp && ref->GetBaseObject() == camp && !ref->IsDisabled()) {
                        if (CampfireTakeDown(ref)) {
                            g_fireCleanup.push_back({ id, clock::now() + 5s });
                            continue;
                        }
                    }
                    ref->Disable();
                    ref->SetDelete(true);
                }
            }
        }

        RE::FormID PieceRef(std::int32_t a_kind, RE::FormID a_base)
        {
            auto& c = g_camps[a_kind];
            for (const auto id : c.objects) {
                if (auto* r = Ref(id); r && r->GetBaseObject() && r->GetBaseObject()->GetFormID() == a_base) {
                    return id;
                }
            }
            return 0;
        }


        // ---- 0.31.5 clean placement ----
        // A camp used to place every piece at one flat height (the median of a probe grid) and rely on the queued terrain
        // levelling to make the ground match. Where the levelling had not happened (yet), the chest and the workbench
        // stood inside the ground. Now each piece's footprint is sampled (corners, edge middles, centre), the piece is
        // raised until its bottom clears the highest sample, and the check repeats after the cells and the levelling
        // have settled and again after every load. The neutral camp also never keeps two pieces on the same spot.
        struct Foot
        {
            std::array<RE::NiPoint3, 9> pts{};  // corners, edge middles, centre (world x, y)
            float                       minZ{ 0.0f };  // bottom of the bound relative to the origin (scaled)
            float                       x0{ 0 }, y0{ 0 }, x1{ 0 }, y1{ 0 };
            bool                        ok{ false };
        };
        Foot FootOf(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, float a_yaw)
        {
            Foot  ft;
            auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
            auto* bo = base ? base->As<RE::TESBoundObject>() : nullptr;
            if (!bo) {
                return ft;
            }
            const float s = a_ref->GetScale();
            const float ax = static_cast<float>(bo->boundData.boundMin.x) * s, bx = static_cast<float>(bo->boundData.boundMax.x) * s;
            const float ay = static_cast<float>(bo->boundData.boundMin.y) * s, by = static_cast<float>(bo->boundData.boundMax.y) * s;
            ft.minZ = Arrange::MeshMinZ(base) * s;
            const float mx = 0.5f * (ax + bx), my = 0.5f * (ay + by);
            const float lx[9] = { ax, bx, ax, bx, mx, mx, ax, bx, mx };
            const float ly[9] = { ay, ay, by, by, ay, by, my, my, my };
            ft.x0 = ft.y0 = 1e9f;
            ft.x1 = ft.y1 = -1e9f;
            for (int i = 0; i < 9; ++i) {
                ft.pts[static_cast<std::size_t>(i)] = Local(a_pos, a_yaw, lx[i], ly[i]);
                if (i < 4) {
                    ft.x0 = std::min(ft.x0, ft.pts[static_cast<std::size_t>(i)].x);
                    ft.x1 = std::max(ft.x1, ft.pts[static_cast<std::size_t>(i)].x);
                    ft.y0 = std::min(ft.y0, ft.pts[static_cast<std::size_t>(i)].y);
                    ft.y1 = std::max(ft.y1, ft.pts[static_cast<std::size_t>(i)].y);
                }
            }
            ft.ok = true;
            return ft;
        }
        // the highest land under the footprint (false while the land is not loaded)
        bool GroundUnder(const Foot& a_ft, float a_nearZ, float& a_max)
        {
            auto* tes = RE::TES::GetSingleton();
            bool  any = false;
            a_max = -1e9f;
            if (!tes || !a_ft.ok) {
                return false;
            }
            for (const auto& p : a_ft.pts) {
                float h = 0.0f;
                if (tes->GetLandHeight(RE::NiPoint3{ p.x, p.y, a_nearZ + 1500.0f }, h) && std::abs(h - a_nearZ) < 250.0f) {
                    h = Ground::SurfaceAbove(p.x, p.y, h);  // 0.31.6: a rock slab or plank the land lies under is the ground to stand on
                    a_max = std::max(a_max, h);
                    any = true;
                }
            }
            return any;
        }
        bool IsCampfirePlugin(const Layouts::Item& a_it) { return a_it.plugin && std::string_view(a_it.plugin) == "Campfire.esm"; }
        bool IsTentLike(const Layouts::Item& a_it)
        {
            const std::string_view e = a_it.editorID ? a_it.editorID : "";
            return IsCampfirePlugin(a_it) || e.find("Tent") != std::string_view::npos || e.find("LeanTo") != std::string_view::npos;
        }
        bool IsFxLike(const Layouts::Item& a_it)
        {
            const std::string_view e = a_it.editorID ? a_it.editorID : "";
            return e.starts_with("FX") || IsHearth(a_it);
        }

        // Raise (or, on the neutral camp, lower) each piece until its bottom meets the highest ground under its footprint.
        // Returns how many pieces had their ground sampled (0: nothing loaded yet) and sets a_fixed to how many moved.
        std::int32_t SnapCamp(std::int32_t a_kind, int& a_fixed)
        {
            auto&        c = g_camps[a_kind];
            const auto&  d = kDefs[a_kind];
            std::int32_t seen = 0;
            a_fixed = 0;
            std::size_t  reSeatFireAt = c.objects.size();
            for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
                const auto id = c.objects[k];
                auto*      r = Ref(id);
                if (!r || r->IsDeleted() || r->IsDisabled() || !r->GetParentCell() || (f.trunk && r->GetBaseObject() == f.trunk) || Arrange::IsArranged(id) ||
                    (f.trophyRack && r->GetBaseObject() == f.trophyRack)) {  // 0.53.0: the totem is set by Arrange::SettleTotem
                    continue;
                }
                if (id == c.campfireRef) {
                    if (a_kind == kNeutral) {
                        const auto fp = r->GetPosition();
                        auto       fa = r->GetAngle();
                        float      top = 0.0f;
                        if (Arrange::FoundationTopAt(fp.x, fp.y, top)) {
                            ++seen;
                            const bool  tilted = std::abs(fa.x) > 0.005f || std::abs(fa.y) > 0.005f;
                            const float dz = fp.z - top;
                            if ((std::abs(dz) > 2.0f && std::abs(dz) < 200.0f) || tilted) {
                                if (auto* cb = CampfireBase(); cb && r->GetBaseObject() == cb) {
                                    reSeatFireAt = k;  // re-lay after loop so Campfire flames/embers move with it
                                } else {
                                    r->SetPosition(RE::NiPoint3{ fp.x, fp.y, top });
                                    fa.x = 0.0f;
                                    fa.y = 0.0f;
                                    r->SetAngle(fa);
                                    logger::info("Placement: campfire {:08X} re-seated onto foundation (was {:.0f}, now {:.0f})", id, fp.z, top);
                                    ++a_fixed;
                                }
                            }
                        }
                    }
                    continue;
                }
                const auto& it = d.pieces[c.items[k]].it;
                if (IsCampfirePlugin(it)) {
                    continue;  // Campfire's own tents and fires place themselves
                }
                auto        pos = r->GetPosition();
                auto        ang = r->GetAngle();
                if (std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f) {
                    ang.x = 0.0f;
                    ang.y = 0.0f;
                    r->SetAngle(ang);
                    ++a_fixed;
                }
                const auto  ft = FootOf(r, pos, ang.z);
                float       gmax = 0.0f;
                const bool  onFound = (a_kind == kNeutral) && Arrange::FoundationTopAt(pos.x, pos.y, gmax);
                if (!onFound && !GroundUnder(ft, c.groundZ, gmax)) {
                    continue;
                }
                ++seen;
                const float bottom = pos.z + ft.minZ;
                float       want = pos.z;
                if (onFound && it.z <= 20.0f) {
                    const float target = gmax + it.z - ft.minZ;
                    if (std::abs(pos.z - target) > 1.0f && std::abs(pos.z - target) < 200.0f) {
                        want = target;
                    }
                } else if (bottom < gmax - 1.5f) {
                    want = pos.z + (gmax + 1.0f - bottom);  // under the ground: up
                } else if (a_kind == kNeutral && it.z <= 20.0f && bottom > gmax + it.z + 12.0f && bottom < gmax + it.z + 150.0f) {
                    want = pos.z - (bottom - gmax - it.z - 1.0f);  // floating over a dip: down
                }
                if (std::abs(want - pos.z) < 0.5f || std::abs(want - pos.z) > 200.0f) {
                    continue;
                }
                logger::info("Placement: {} {:08X} {:.0f} units {} (bottom {:.0f}, highest ground under it {:.0f})", it.editorID ? it.editorID : "piece", id, std::abs(want - pos.z),
                    want > pos.z ? "up out of the ground" : "down onto the ground", bottom, gmax);
                pos.z = want;
                r->SetPosition(pos);
                ++a_fixed;
            }
            if (reSeatFireAt < c.objects.size() && reSeatFireAt < c.items.size()) {
                const auto id = c.objects[reSeatFireAt];
                const auto item = c.items[reSeatFireAt];
                if (auto* fire = Ref(id)) {
                    logger::info("Placement: campfire {:08X} re-laid onto foundation (was z {:.0f})", id, fire->GetPosition().z);
                    NoteBurning(kNeutral, fire);
                    if (CampfireTakeDown(fire)) {
                        g_fireCleanup.push_back({ id, clock::now() + 5s });
                    } else {
                        fire->Disable();
                        fire->SetDelete(true);
                    }
                }
                c.objects.erase(c.objects.begin() + static_cast<std::ptrdiff_t>(reSeatFireAt));
                c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(reSeatFireAt));
                c.campfireRef = 0;
                bool resolved = false;
                if (PlacePiece(kNeutral, item, resolved)) {
                    ++a_fixed;
                }
            }
            return seen;
        }

        struct Prop
        {
            std::size_t        k{ 0 };
            RE::TESObjectREFR* r{ nullptr };
            int                prio{ 1 };
            bool               tent{ false };
            Foot               ft;
        };
        // a footprint box shrunk a little, so pieces that merely touch don't count
        bool BoxHit(const Foot& a, const Foot& b, float a_dx = 0.0f, float a_dy = 0.0f)
        {
            const auto sh = [](float lo, float hi) { return 0.08f * (hi - lo); };
            const float ax0 = a.x0 + a_dx + sh(a.x0, a.x1), ax1 = a.x1 + a_dx - sh(a.x0, a.x1), ay0 = a.y0 + a_dy + sh(a.y0, a.y1), ay1 = a.y1 + a_dy - sh(a.y0, a.y1);
            const float bx0 = b.x0 + sh(b.x0, b.x1), bx1 = b.x1 - sh(b.x0, b.x1), by0 = b.y0 + sh(b.y0, b.y1), by1 = b.y1 - sh(b.y0, b.y1);
            return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
        }
        std::vector<Prop> CampProps(std::int32_t a_kind)
        {
            std::vector<Prop> out;
            auto&             c = g_camps[a_kind];
            const auto&       d = kDefs[a_kind];
            for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
                auto* r = Ref(c.objects[k]);
                if (!r || r->IsDeleted() || r->IsDisabled() || c.objects[k] == c.campfireRef || (f.trunk && r->GetBaseObject() == f.trunk) ||
                    (f.trophyRack && r->GetBaseObject() == f.trophyRack)) {  // 0.53.0: outside the foundation, on its own spot
                    continue;
                }
                const auto& it = d.pieces[c.items[k]].it;
                if (IsFxLike(it)) {
                    continue;
                }
                Prop p;
                p.k = k;
                p.r = r;
                p.tent = IsTentLike(it);
                p.prio = (it.role == Layouts::Role::kBed || it.role == Layouts::Role::kChest || it.role == Layouts::Role::kStation || it.role == Layouts::Role::kBuilder) ? 3 : 1;
                p.ft = FootOf(r, r->GetPosition(), r->GetAngle().z);
                if (p.ft.ok) {
                    out.push_back(p);
                }
            }
            return out;
        }
        // Two props of the camp never share a footprint: the lower-priority one (a rug under the bedroll, ...) moves to the
        // nearest free spot inside the levelled disk, outside the tent. Returns how many moved.
        int SeparateProps(std::int32_t a_kind)
        {
            auto&       c = g_camps[a_kind];
            const auto& d = kDefs[a_kind];
            auto        props = CampProps(a_kind);
            int         moved = 0;
            for (std::size_t i = 0; i < props.size(); ++i) {
                for (std::size_t j = i + 1; j < props.size(); ++j) {
                    auto &a = props[i], &b = props[j];
                    if (a.tent || b.tent || !BoxHit(a.ft, b.ft) || Arrange::IsArranged(a.r->GetFormID()) || Arrange::IsArranged(b.r->GetFormID())) {
                        continue;
                    }
                    auto& mv = (a.prio < b.prio) ? a : b;  // the lower priority moves; the later one on a tie
                    const auto old = mv.r->GetPosition();
                    bool       done = false;
                    for (float ring = 70.0f; ring <= 320.0f && !done; ring += 35.0f) {
                        for (int deg = 0; deg < 360 && !done; deg += 20) {
                            const float dx = ring * std::cos(static_cast<float>(deg) * 0.0174533f), dy = ring * std::sin(static_cast<float>(deg) * 0.0174533f);
                            const RE::NiPoint3 np{ old.x + dx, old.y + dy, old.z };
                            if (Dist2D(np, c.center) > d.flatRadius - 60.0f) {
                                continue;
                            }
                            if (IsInteriorPlace(c.worldspace) && !FitsIndoors(c, mv.r, np)) {
                                continue;  // 0.42.0: indoors never into a wall or under a low ceiling
                            }
                            bool free = true;
                            for (const auto& o : props) {
                                if (o.k != mv.k && BoxHit(mv.ft, o.ft, dx, dy)) {
                                    free = false;
                                    break;
                                }
                            }
                            if (!free) {
                                continue;
                            }
                            mv.r->SetPosition(np);
                            mv.ft = FootOf(mv.r, np, mv.r->GetAngle().z);
                            logger::info("Placement: {} {:08X} shared its spot with {:08X}; moved {:.0f} units to its own spot", d.pieces[c.items[mv.k]].it.editorID, mv.r->GetFormID(),
                                (&mv == &a ? b : a).r->GetFormID(), ring);
                            ++moved;
                            done = true;
                        }
                    }
                }
            }
            return moved;
        }
        // The neutral camp holds exactly one of each piece: a second ref of the same base is deleted, and so is a stray
        // run-time copy of a layout prop left within the disk (by an older set-up that was run twice).
        int DedupeCamp(std::int32_t a_kind)
        {
            auto&       c = g_camps[a_kind];
            const auto& d = kDefs[a_kind];
            int         removed = 0;
            std::unordered_set<RE::FormID> seenBase;
            for (std::size_t k = 0; k < c.objects.size() && k < c.items.size();) {
                auto* r = Ref(c.objects[k]);
                auto* b = r ? r->GetBaseObject() : nullptr;
                if (r && b && c.objects[k] != c.campfireRef && !seenBase.insert(b->GetFormID()).second) {
                    logger::info("Placement: a second {} {:08X} in the camp; removed", d.pieces[c.items[k]].it.editorID, c.objects[k]);
                    r->Disable();
                    r->SetDelete(true);
                    c.objects.erase(c.objects.begin() + static_cast<std::ptrdiff_t>(k));
                    c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(k));
                    ++removed;
                    continue;
                }
                ++k;
            }
            RE::TESObjectREFR* anchor = nullptr;
            for (const auto id : c.objects) {
                if (auto* r = Ref(id); r && r->GetParentCell()) {
                    anchor = r;
                    break;
                }
            }
            auto* tes = RE::TES::GetSingleton();
            if (!anchor || !tes) {
                return removed;
            }
            std::unordered_set<RE::FormID> bases, tracked;
            for (std::size_t i = 0; i < d.count; ++i) {
                const auto& it = d.pieces[i].it;
                if (it.role == Layouts::Role::kDecor || it.role == Layouts::Role::kBed) {
                    if (auto* bb = Bound(it.id, it.plugin); bb && !IsFxLike(it)) {
                        bases.insert(bb->GetFormID());
                    }
                }
            }
            for (const auto& cc : g_camps) {
                tracked.insert(cc.objects.begin(), cc.objects.end());
            }
            std::vector<RE::FormID> strays;
            tes->ForEachReferenceInRange(anchor, d.flatRadius + 120.0f, [&](RE::TESObjectREFR* a_ref) {
                auto* b = a_ref ? a_ref->GetBaseObject() : nullptr;
                if (b && bases.contains(b->GetFormID()) && ClearGuard::IsRuntime(a_ref->GetFormID()) && !tracked.contains(a_ref->GetFormID()) && !a_ref->IsDisabled() &&
                    !a_ref->IsDeleted() && !Arrange::IsFree(a_ref->GetFormID())) {
                    strays.push_back(a_ref->GetFormID());
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            for (const auto id : strays) {
                if (auto* r = Ref(id)) {
                    logger::info("Placement: stray {:08X} ({}) inside the camp but not part of it; removed", id, r->GetBaseObject() ? r->GetBaseObject()->GetName() : "?");
                    r->Disable();
                    r->SetDelete(true);
                    ++removed;
                }
            }
            return removed;
        }
        // the passes after a set-up or a load: wait for the cells and the levelling, then snap, dedupe, separate, snap again
        void TidyCamp(std::int32_t a_kind)
        {
            auto&      c = g_camps[a_kind];
            const auto now = clock::now();
            if (c.tidyPass >= 4) {
                return;
            }
            if (c.tidyAt == clock::time_point{}) {
                c.tidyAt = now + 3s;
                return;
            }
            if (now < c.tidyAt) {
                return;
            }
            int        fixed = 0;
            const auto seen = SnapCamp(a_kind, fixed);
            if (seen == 0) {
                c.tidyAt = now + 5s;  // nothing loaded yet: try again without using up a pass
                return;
            }
            if (a_kind == kNeutral && c.tidyPass == 0) {
                Arrange::RetireCraftedBenches();
                const auto n = DedupeCamp(a_kind) + SeparateProps(a_kind);
                if (n > 0) {
                    int again = 0;
                    SnapCamp(a_kind, again);
                    fixed += again;
                }
            }
            static constexpr std::chrono::seconds kGap[] = { 7s, 15s, 35s, 60s };
            c.tidyAt = now + kGap[std::min(c.tidyPass, 3)];
            ++c.tidyPass;
            if (fixed > 0) {
                logger::info("Placement: {} pass {}: {} piece(s) re-seated on the ground", kDefs[a_kind].id, c.tidyPass, fixed);
            }
        }

        // ---- drying rack ----
        std::int32_t DryingCount()
        {
            std::int32_t n = 0;
            for (const auto& [id, cnt] : gp.drying) {
                n += cnt;
            }
            return n;
        }
        bool DryingDone() { return !gp.drying.empty() && HoursNow() - gp.dryingSince >= Settings::Get().jerkyHours; }

        // Packing up or collecting: finished jerky, or the raw meat back if it isn't done.
        void CollectDrying(bool a_packing)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (gp.drying.empty() || !player) {
                return;
            }
            const auto n = DryingCount();
            if (DryingDone() && f.jerky) {
                const auto out = LoreOn() ? (n * 3 + 1) / 2 : n;  // 0.9.0 Lore of the Hunt: the apprentice tends the rack (+50%)
                player->AddObjectToContainer(f.jerky, nullptr, out, nullptr);
                Notify(std::format("You take {} strip{} of Hunter's Jerky from the rack.", out, out == 1 ? "" : "s"));
            } else {
                for (const auto& [id, cnt] : gp.drying) {
                    if (auto* meat = RE::TESForm::LookupByID<RE::TESBoundObject>(id)) {
                        player->AddObjectToContainer(meat, nullptr, cnt, nullptr);
                    }
                }
                if (a_packing) {
                    Notify(std::format("The meat wasn't dry yet: {} piece{} back in your pack.", n, n == 1 ? "" : "s"));
                }
            }
            gp.drying.clear();
            gp.dryingAnnounced = false;
        }

        void UseRack()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            auto& s = Settings::Get();
            if (!gp.drying.empty()) {
                if (DryingDone()) {
                    CollectDrying(false);
                } else {
                    const float left = s.jerkyHours - (HoursNow() - gp.dryingSince);
                    Notify(std::format("{} piece{} of meat drying: about {:.0f} more hour{}.", DryingCount(), DryingCount() == 1 ? "" : "s", std::max(left, 1.0f),
                        left > 1.5f ? "s" : ""));
                }
                return;
            }
            auto inv = player->GetInventory([](RE::TESBoundObject& a_obj) { return IsRawMeat(&a_obj); });
            std::int32_t room = s.dryingRackCapacity, taken = 0;
            for (auto& [obj, data] : inv) {
                if (room <= 0) {
                    break;
                }
                const auto have = data.first;
                if (have <= 0) {
                    continue;
                }
                const auto n = std::min(have, room);
                player->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                gp.drying.emplace_back(obj->GetFormID(), n);
                room -= n;
                taken += n;
            }
            if (taken == 0) {
                Notify("Hang raw meat here to dry it into jerky. You aren't carrying any.");
                return;
            }
            gp.dryingSince = HoursNow();
            gp.dryingAnnounced = false;
            Notify(std::format("You hang {} piece{} of raw meat to dry. Jerky in about {:.0f} hours.", taken, taken == 1 ? "" : "s", s.jerkyHours));
        }

        // ---- War Camp: weapon rack, arms crate display, training dummy, tent shelter ----
        RE::TESObjectREFR* WarRackRef()
        {
            return f.warRack ? Ref(PieceRef(kWar, f.warRack->GetFormID())) : nullptr;
        }

        void ClearDisplay(Camp& a_c)
        {
            for (const auto id : a_c.display) {
                if (auto* r = Ref(id); r && !r->IsDeleted()) {
                    r->Disable();
                    r->SetDelete(true);
                }
            }
            a_c.display.clear();
        }

        // The first kRackShown weapons in the rack (by inventory order), as base forms.
        std::vector<RE::TESBoundObject*> RackWeapons(RE::TESObjectREFR* a_rack)
        {
            std::vector<RE::TESBoundObject*> out;
            auto inv = a_rack->GetInventory([](RE::TESBoundObject& a_obj) { return a_obj.GetFormType() == RE::FormType::Weapon; });
            for (auto& [obj, data] : inv) {
                for (std::int32_t i = 0; i < data.first && out.size() < kRackShown; ++i) {
                    out.push_back(obj);
                }
                if (out.size() >= kRackShown) {
                    break;
                }
            }
            std::ranges::sort(out, {}, [](RE::TESBoundObject* a_o) { return a_o->GetFormID(); });
            return out;
        }

        // Lay the rack's first weapons on the arms crate (dropped just above it so they settle naturally).
        // They are display copies with activation blocked: the real items stay in the rack.
        void RefreshDisplay()
        {
            auto& c = g_camps[kWar];
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* rack = WarRackRef();
            if (!c.active || !player || !rack || !rack->Is3DLoaded()) {
                return;
            }
            std::vector<RE::TESBoundObject*> want;
            if (Settings::Get().warRackDisplay) {
                want = RackWeapons(rack);
            }
            std::vector<RE::TESBoundObject*> have;
            for (const auto id : c.display) {
                if (auto* r = Ref(id); r && !r->IsDeleted()) {
                    have.push_back(r->GetBaseObject());
                }
            }
            std::ranges::sort(have, {}, [](RE::TESBoundObject* a_o) { return a_o ? a_o->GetFormID() : 0; });
            if (have == want && have.size() == c.display.size()) {
                return;
            }
            ClearDisplay(c);
            constexpr float kSlotX[kRackShown] = { BundleLayouts::kArmsCrateX - 40.0f, BundleLayouts::kArmsCrateX, BundleLayouts::kArmsCrateX + 40.0f };  // along the crate (camp-local)
            for (std::size_t i = 0; i < want.size(); ++i) {
                auto ref = player->PlaceObjectAtMe(want[i], false);
                if (!ref) {
                    continue;
                }
                auto pos = Local(c.center, c.heading, kSlotX[i], BundleLayouts::kArmsCrateY);
                pos.z = c.groundZ + 31.0f + 18.0f;  // crate top + a short drop
                ref->SetPosition(pos);
                ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, c.heading + std::numbers::pi_v<float> / 2.0f });
                ref->SetActivationBlocked(true);
                c.display.push_back(ref->GetFormID());
            }
            logger::info("War Camp: arms crate shows {} weapon(s) from the rack", c.display.size());
        }

        // Pack-up: everything in the rack goes back to you, tempering and enchantments included.
        std::int32_t MoveAllItems(RE::TESObjectREFR* rack, RE::TESObjectREFR* player)
        {
            std::int32_t moved = 0;
            if (!rack || !player) {
                return 0;
            }
            auto         inv = rack->GetInventory();
            for (auto& [obj, data] : inv) {
                auto& [count, entry] = data;
                std::int32_t left = count;
                if (left <= 0) {
                    continue;
                }
                if (entry && entry->extraLists) {
                    std::vector<RE::ExtraDataList*> lists(entry->extraLists->begin(), entry->extraLists->end());
                    for (auto* xl : lists) {
                        const auto n = xl ? std::min(xl->GetCount(), left) : 0;
                        if (n <= 0) {
                            continue;
                        }
                        rack->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, player);
                        left -= n;
                        moved += n;
                    }
                }
                if (left > 0) {
                    rack->RemoveItem(obj, left, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, player);
                    moved += left;
                }
            }
            return moved;
        }
        void EmptyRack()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* rack = WarRackRef();
            if (!player || !rack) {
                return;
            }
            const auto moved = MoveAllItems(rack, player);
            if (moved > 0) {
                Notify(std::format("You take {} item{} back from the weapon rack.", moved, moved == 1 ? "" : "s"));
            }
            logger::info("War Camp: {} item(s) from the weapon rack back to the player", moved);
        }

        // 0.40.0: a skill level the dummy's experience brought: counted against iDummyLevelUps once per level
        void DummyLevelCheck(RE::ActorValue a_av, float a_before)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            const float now = player->AsActorValueOwner()->GetBaseActorValue(a_av);
            auto&       seen = gp.dummyLevelSeen[a_av];  // the last hit counted: its level before, and the level counted up to
            const auto  lvl = static_cast<std::int32_t>(now);
            const auto  from = seen.first == a_before ? seen.second : static_cast<std::int32_t>(a_before);
            if (now <= a_before || lvl <= from) {
                return;
            }
            const auto ups = lvl - from;
            seen = { a_before, lvl };
            for (std::int32_t i = 0; i < ups; ++i) {
                Quota::Use(Quota::Kind::kDummy);
            }
            const char* skill = a_av == RE::ActorValue::kBlock ? "Block" : a_av == RE::ActorValue::kOneHanded ? "One-Handed" : "Two-Handed";
            const auto  cap = Quota::Cap(Quota::Kind::kDummy);
            const auto  left = Quota::Remaining(Quota::Kind::kDummy);
            logger::info("Training dummy: {} rose to {} ({} level-up(s)); dummy {}", skill, lvl, ups, Quota::StatusLine(Quota::Kind::kDummy));
            if (cap <= 0) {
                return;
            }
            if (left > 0) {
                Notify(std::format("Training dummy: {} level-up{} left before it rests.", left, left == 1 ? "" : "s"));
            } else {
                Notify(std::format("The training dummy has taught you all it can for now. Come back in {} of real time.",
                    QuotaMath::LeftText(Quota::SecondsLeft(Quota::Kind::kDummy))));
            }
        }

        void DummyHit(RE::FormID a_source, bool a_bash)
        {
            auto&      s = Settings::Get();
            auto*      player = RE::PlayerCharacter::GetSingleton();
            const auto now = clock::now();
            if (!player || s.dummyXP <= 0.0f || now - gp.dummyLastHit < 250ms) {
                return;
            }
            gp.dummyLastHit = now;
            RE::ActorValue av = RE::ActorValue::kNone;
            if (a_bash) {
                av = RE::ActorValue::kBlock;
            } else if (auto* w = RE::TESForm::LookupByID<RE::TESObjectWEAP>(a_source)) {
                if (w->IsOneHandedSword() || w->IsOneHandedDagger() || w->IsOneHandedAxe() || w->IsOneHandedMace()) {
                    av = RE::ActorValue::kOneHanded;
                } else if (w->IsTwoHandedSword() || w->IsTwoHandedAxe()) {
                    av = RE::ActorValue::kTwoHanded;
                }
            }
            if (av == RE::ActorValue::kNone) {
                return;  // fists, bows, staffs and spells teach nothing here
            }
            Sites::OnDummyHit();  // 0.14.0: War Camp quest drills count every weapon hit, even past the XP cap
            const auto hour = static_cast<std::int32_t>(HoursNow());
            if (hour != gp.dummyHour) {
                gp.dummyHour = hour;
                gp.dummyHits = 0;
                gp.dummyCapTold = false;
            }
            const char* skill = av == RE::ActorValue::kBlock ? "Block" : av == RE::ActorValue::kOneHanded ? "One-Handed" : "Two-Handed";
            const float level = player->AsActorValueOwner()->GetBaseActorValue(av);
            if (level >= static_cast<float>(s.dummyMaxSkill)) {
                if (!gp.dummyCapTold || gp.dummyLastSkill != av) {
                    gp.dummyCapTold = true;
                    gp.dummyLastSkill = av;
                    Notify(std::format("The training dummy can't teach you more {} (skill {} or higher).", skill, s.dummyMaxSkill));
                }
                return;
            }
            if (s.dummyHitsPerHour > 0 && gp.dummyHits >= s.dummyHitsPerHour) {
                if (!gp.dummyCapTold) {
                    gp.dummyCapTold = true;
                    Notify("You've drilled enough for this hour. Rest your arms and come back later.");
                }
                return;
            }
            // 0.40.0: iDummyLevelUps skill level-ups, then the dummy rests fDummyCooldownMinutes of real time (Quota.cpp, co-save HWJ1)
            if (Quota::Remaining(Quota::Kind::kDummy) <= 0) {
                if (now >= gp.dummyRestToldAt) {
                    gp.dummyRestToldAt = now + 20s;
                    Notify(std::format("The training dummy has taught you all it can for now ({} of real time left).", QuotaMath::LeftText(Quota::SecondsLeft(Quota::Kind::kDummy))));
                }
                return;
            }
            player->AddSkillExperience(av, s.dummyXP);
            ++gp.dummyHits;
            DummyLevelCheck(av, level);
            QueueMain([av, level] { DummyLevelCheck(av, level); });  // a level the engine settles a frame later counts too (once)
            if (gp.dummyLastSkill != av) {
                gp.dummyLastSkill = av;
                Notify(std::format("Training dummy: practising {}.", skill));
            }
            if (s.verboseLog) {
                logger::info("Dummy hit: {} +{:.1f} xp (skill {:.0f}, {} of {} this hour)", skill, s.dummyXP, level, gp.dummyHits, s.dummyHitsPerHour);
            }
        }

        // The tent keeps the cold out like a lair's shelter (same warmth backend and top-up rules).
        bool NearPlacedTent(RE::PlayerCharacter* a_player);
        bool AtHome(RE::PlayerCharacter* a_player);
        bool AddonStandingOf(RE::TESBoundObject* a_base);
        bool HunterAddonOn();
        bool WarAddonOn();
        bool RoostAddonOn();
        bool CaravanAddonOn();
        bool ArcaneAddonOn();
        RE::SpellItem* SleepAddonSpell(const char*& a_name, float& a_hours);
        void TentShelter(RE::PlayerCharacter* a_player, bool a_inCamp)
        {
            auto&       s = Settings::Get();
            const auto& c = g_camps[kWar];
            bool        inside = false;
            if (a_inCamp && s.instantWarmth) {
                if (c.active) {
                    inside = InTent(kWar, a_player->GetPosition(), 0.0f) && Dist2D(a_player->GetPosition(), Local(c.center, c.heading, 0.0f, kDefs[kWar].tentY)) < kTentShelter + 100.0f;
                }
                if (!inside) {
                    inside = NearPlacedTent(a_player);
                }
            }
            const auto now = clock::now();
            // 0.47.0 (GGMA-196 #18): the warmth comes back gradually (bCampWarmth), as everywhere at camp; bCampWarmth=0 keeps the old instant warmth
            const float step = s.campWarmthPerSecond * std::max(1.0f, s.warmthTopUpSeconds) * Sites::SeasonWarmthMul();
            if (inside && !gp.inTent) {
                if (s.campWarmth) {
                    Warmth::RestoreAmount(step, true);
                } else {
                    Warmth::Restore(true);
                }
                gp.lastTentWarm = now;
                Notify("The tent keeps the cold out.");
            } else if (inside && now - gp.lastTentWarm >= std::chrono::milliseconds(static_cast<std::int64_t>(s.warmthTopUpSeconds * 1000.0f))) {
                if (s.campWarmth) {
                    Warmth::RestoreAmount(step, false);
                } else {
                    Warmth::Restore(false);
                }
                gp.lastTentWarm = now;
            }
            gp.inTent = inside;
        }

        // ---- Night Roost: sun shelter and blood chalice ----
        bool IsVampire(RE::PlayerCharacter* a_player)
        {
            if (!a_player || !f.vampireKw) {
                return false;
            }
            auto* race = a_player->GetRace();
            return (race && race->HasKeyword(f.vampireKw)) || a_player->HasKeyword(f.vampireKw);
        }

        // Every vanilla, Dawnguard and Better Vampires sun-weakness effect is conditioned on DLC1EclipseActive == 0, so
        // holding it at 1 while you're in the tent switches them all off; Better Vampires' burn-in-sun abilities don't
        // check it and are taken off and given back. The original value and the removed spells are in the co-save.
        void SunShelter(bool a_on)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            if (a_on) {
                if (!gp.shelterOn) {
                    gp.shelterOn = true;
                    gp.eclipseOrig = f.eclipse ? f.eclipse->value : 0.0f;
                    if (f.eclipse) {
                        f.eclipse->value = 1.0f;
                    }
                    logger::info("Night Roost: sun shelter on (eclipse global {} -> 1)", gp.eclipseOrig);
                    if (IsVampire(player)) {
                        Notify("The shelter keeps the sun off you.");
                    }
                }
                for (auto* sp : f.bvBurn) {  // every second: Better Vampires may add a burn ability back
                    if (sp && player->HasSpell(sp)) {
                        player->RemoveSpell(sp);
                        if (std::ranges::find(gp.burnRemoved, sp->GetFormID()) == gp.burnRemoved.end()) {
                            gp.burnRemoved.push_back(sp->GetFormID());
                        }
                        logger::info("Night Roost: held off {:08X} while sheltered", sp->GetFormID());
                    }
                }
                return;
            }
            if (!gp.shelterOn) {
                return;
            }
            gp.shelterOn = false;
            if (f.eclipse) {
                f.eclipse->value = gp.eclipseOrig;
            }
            for (const auto id : gp.burnRemoved) {
                if (auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(id); sp && !player->HasSpell(sp)) {
                    player->AddSpell(sp);
                }
            }
            logger::info("Night Roost: sun shelter off (eclipse global back to {}, {} burn abilities back)", gp.eclipseOrig, gp.burnRemoved.size());
            gp.burnRemoved.clear();
        }

        void UseChalice()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            if (!IsVampire(player)) {
                Notify("The chalice is dark and dry. You feel no thirst for what it holds.");
                return;
            }
            std::int32_t have = 0;
            if (f.bloodPotion) {
                auto inv = player->GetInventoryCounts([](RE::TESBoundObject& a_o) { return &a_o == f.bloodPotion; });
                for (const auto& [obj, n] : inv) {
                    have += n;
                }
            }
            if (have <= 0) {
                Notify("The chalice is dry. Bring a Vial of Blood to fill it.");
                return;
            }
            // Drinking the vial runs its own feeding script (vanilla or Better Vampires), so hunger, satiation and
            // rank progress update exactly as they would from the vial.
            auto* em = RE::ActorEquipManager::GetSingleton();
            if (!em) {
                return;
            }
            em->EquipObject(player, f.bloodPotion);
            Notify("You pour a Vial of Blood into the chalice and drink.");
            logger::info("Night Roost: chalice used ({} vial(s) before)", have);
        }

        // ---- set up / pack up ----
        void PackUp(std::int32_t a_kind, bool a_quiet = false);
        float FlatR(std::int32_t a_kind);   // 0.37.3 (below)
        constexpr float kClearRMax = 1044.0f + 100.0f + 192.0f + 320.0f;  // + the clearing margin (below)  // the large foundation's cleared disk (a pack-up restores at least this far)
        float ClearR(std::int32_t a_kind);
        float CampGrassAndClearR(std::int32_t a_kind) { const auto& s = Settings::Get(); return std::max(ClearR(a_kind) + s.objectClearMarginUnits, FlatR(a_kind) + s.bundleRampUnits) + 320.0f; }
        float             g_clearedR = 0.0f;  // 0.37.4: what the basic camp has cleared so far (a disk radius incl. the margin; 0 = not known, as after a load)
        clock::time_point g_keepUntil{}, g_keepNext{};  // GroundKeep (below RefitCamp)
        void StowTrunk(bool a_empty);
        void RebuildHunter();
        void SetUp(std::int32_t a_kind);
        void EmptyHunterContainers();
        void TeachSetUpCamp(const char* a_why);
        void GiveBundle(std::int32_t a_kind)
        {
            if (auto* player = RE::PlayerCharacter::GetSingleton(); player && f.bundle[a_kind]) {
                // 0.36.1: you carry one Camp Kit at most. Set up Camp pitches without taking the kit from your pack, so
                // handing one back at every pack-up added a kit each time (one more per pitch and pack).
                if (a_kind == kNeutral && player->GetItemCount(f.bundle[a_kind]) > 0) {
                    logger::info("Camp Kit: one is in the pack already; none handed back");
                    return;
                }
                player->AddObjectToContainer(f.bundle[a_kind], nullptr, 1, nullptr);
            }
        }

        // 0.42.0: after an indoor set-up a follower standing inside a piece (it would be caught in its collision, and the
        // cell's navmesh knows nothing of the camp) is brought to you, and the pieces that didn't fit are named
        void IndoorsSettled(std::int32_t a_kind)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto& c = g_camps[a_kind];
            if (!player) {
                return;
            }
            std::vector<Foot> feet;
            for (const auto id : c.objects) {
                auto* r = Ref(id);
                if (!r || id == c.campfireRef) {
                    continue;
                }
                if (const auto ft = FootOf(r, r->GetPosition(), r->GetAngle().z); ft.ok) {
                    feet.push_back(ft);
                }
            }
            std::vector<RE::Actor*> stuck;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && a != player && !a->IsDead() && a->IsPlayerTeammate() && a->GetParentCell() == player->GetParentCell()) {
                        const auto p = a->GetPosition();
                        for (const auto& ft : feet) {
                            if (p.x > ft.x0 && p.x < ft.x1 && p.y > ft.y0 && p.y < ft.y1) {
                                stuck.push_back(a);
                                break;
                            }
                        }
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            for (auto* a : stuck) {
                logger::info("Set up Camp (indoors): follower {:08X} '{}' stood inside a camp piece; moved to you", a->GetFormID(), a->GetName());
                a->MoveTo(player);
            }
            if (!g_leftOut.empty()) {
                std::string list;
                for (std::size_t i = 0; i < g_leftOut.size() && i < 4; ++i) {
                    list += (i ? ", " : "") + g_leftOut[i];
                }
                if (g_leftOut.size() > 4) {
                    list += std::format(" and {} more", g_leftOut.size() - 4);
                }
                Notify(std::format("Not everything fits in here. Left out: {}.", list));
            }
            logger::info("Set up Camp (indoors): cell {:08X}, {} pieces up, {} left out, {} follower(s) moved", c.worldspace, c.objects.size(), g_leftOut.size(), stuck.size());
        }

        // 0.36.2: the camp is pitched by the Set up Camp power only (the drop-the-kit path is gone); the kit stays in the pack
        void SetUp(std::int32_t a_kind)
        {
            auto&       s = Settings::Get();
            auto*       player = RE::PlayerCharacter::GetSingleton();
            const auto& d = kDefs[a_kind];
            auto&       c = g_camps[a_kind];
            if (!player) {
                return;
            }
            auto refuse = [&](const std::string& a_msg) {
                Sounds::Play(Sounds::Cue::Fail);
                Notify(a_msg);
            };
            auto*      cell = player->GetParentCell();
            const bool indoors = cell && cell->IsInteriorCell();
            if (!cell || (!indoors && !player->GetWorldspace())) {
                return refuse(std::format("The {} can only be set up outdoors.", d.name));
            }
            if (indoors && (a_kind != kNeutral || !s.interiorCamps)) {  // 0.42.0: the basic camp can go up indoors (bInteriorCamps)
                return refuse(std::format("The {} can only be set up outdoors.", d.name));
            }
            if (s.prepareUninstall) {
                return refuse("Hearthward is preparing to be uninstalled (bPrepareUninstall=1): no new camps.");
            }
            if (!s.legacySites && !s.testMode && a_kind != kNeutral) {  // 0.29.0 camp to base: one camp, built piece by piece (the test mode still spawns the old sites to check them)
                return refuse(std::format("The {} is retired: make camp with Set up Camp and craft its pieces at the workbench instead.", d.name));
            }
            if (c.active) {
                return refuse(a_kind == kNeutral ? std::string("Your camp already stands. Cast Set up Camp at it to break camp first.")
                                                 : std::format("Your {} is already standing. Pack it up at its camp kit first.", d.name));
            }
            {  // 0.42.0: only a fight, or a hostile close by that knows you are here, stops a camp (fPitchHostileRadius)
                float       nearest = 0.0f;
                std::string who;
                switch (PitchEnemy(player, nearest, who)) {
                case CampRules::Enemy::kPlayerInCombat:
                    return refuse("You can't make camp in the middle of a fight.");
                case CampRules::Enemy::kHostileNear:
                    return refuse(std::format("You can't make camp: {} knows you're here, {:.0f} m away. Deal with it or move further off.", who, nearest / Settings::kUnitsPerMeter));
                default:
                    break;
                }
            }
            if (player->AsActorState()->IsSwimming()) {
                return refuse("You can't make camp in the water.");
            }
            if (player->IsOnMount()) {
                return refuse("Dismount first to make camp.");
            }
            {  // 0.42.0 (CampRules::PlaceBlock): indoors anywhere but a town's, a city's or a home's interiors; outdoors as before
                // (0.36.1: never inside a walled city, whatever bBlockInSettlements says; with bBlockInSettlements=1 no settlements)
                CampRules::PlaceView pv;
                pv.interior = indoors;
                pv.publicCell = indoors && cell->cellFlags.any(RE::TESObjectCELL::Flag::kPublicArea);
                pv.loc = LocBits(player, cell, indoors);
                pv.cityWorld = !indoors && a_kind == kNeutral && player->GetWorldspace()->parentWorld;
                pv.blockInSettlements = s.blockInSettlements;
                const auto pb = CampRules::PlaceBlock(pv);
                if (pb != CampRules::Place::kOk) {
                    logger::info("Set up Camp: refused here ({:08X}, indoors {}, public {}, location bits {:03X}, rule {})", cell->GetFormID(), indoors, pv.publicCell, pv.loc,
                        static_cast<int>(pb));
                }
                switch (pb) {
                case CampRules::Place::kTownInterior:
                    return refuse("You can't make camp in here: it's part of a town, an inn, a home or a shop. Caves, mines, ruins and forts are fine.");
                case CampRules::Place::kPublicInterior:
                    return refuse("You can't make camp in a public place. Caves, mines, ruins and forts are fine.");
                case CampRules::Place::kCityStreets:
                    return refuse("The guards would never stand for a campfire in the city streets. Make camp outside the walls.");
                case CampRules::Place::kSettlement:
                    return refuse("There's no room to make camp here. Find open wilderness.");
                default:
                    break;
                }
            }
            const float heading = player->GetAngleZ();
            const auto  ppos = player->GetPosition();
            // 0.47.0 (GGMA-196 #5): the basic camp goes up in front of you, its stairs (the camp's open front, 180 degrees) facing
            // you: the centre stands the foundation's radius plus its stair run (and a step) away, so you are never inside it
            const float front = (a_kind == kNeutral && !indoors) ? std::max(d.front, Arrange::FoundationRadius(Arrange::OwnerId('C', "4")) + kStairRun + 60.0f) : d.front;
            auto        center = Local(ppos, heading, 0.0f, front);
            const auto  ws = PlaceOf(player).id;  // 0.42.0: the cell indoors
            {
                RE::NiPoint3 lc;
                RE::FormID   lws = 0;
                float        lr = 0.0f;
                if (Lair::StandingCenter(lc, lws, lr) && lws == ws && Dist2D(lc, center) < lr + d.clearRadius + 2100.0f) {
                    return refuse("You're too close to your standing lair to make camp here.");
                }
                if (Sites::BaseWithin(ws, center, d.clearRadius + 600.0f)) {  // 0.21.0
                    return refuse("This is one of your permanent bases. Make camp away from its palisade.");
                }
                for (std::int32_t k = 0; k < kKinds; ++k) {
                    if (k != a_kind && g_camps[k].active && g_camps[k].worldspace == ws && Dist2D(g_camps[k].center, center) < kDefs[k].clearRadius + d.clearRadius + 300.0f) {
                        return refuse(std::format("Too close to your {} to make camp here.", kDefs[k].name));
                    }
                }
            }
            // 0.31.5: the slope rule (12 degrees): flatter ground a little way off, or no camp
            if (!indoors && s.campMaxSlopeDeg > 0.0f && !s.autoTest) {
                auto* stes = RE::TES::GetSingleton();
                auto  slopeAt = [&](const RE::NiPoint3& a_c) {  // steepest tilt (degrees) across the levelled disk; -1 when the land is not loaded
                    float worst = 0.0f;
                    int   known = 0;
                    for (const float r : { d.flatRadius * 0.5f, d.flatRadius }) {
                        for (int i = 0; i < 6; ++i) {
                            const float a = static_cast<float>(i) * std::numbers::pi_v<float> / 6.0f;
                            float       h1 = 0.0f, h2 = 0.0f;
                            const bool  o1 = stes && stes->GetLandHeight(RE::NiPoint3{ a_c.x + r * std::cos(a), a_c.y + r * std::sin(a), ppos.z + 1500.0f }, h1);
                            const bool  o2 = stes && stes->GetLandHeight(RE::NiPoint3{ a_c.x - r * std::cos(a), a_c.y - r * std::sin(a), ppos.z + 1500.0f }, h2);
                            if (o1 && o2 && std::abs(h1 - ppos.z) < 1500.0f && std::abs(h2 - ppos.z) < 1500.0f) {
                                ++known;
                                worst = std::max(worst, std::atan2(std::abs(h1 - h2), 2.0f * r) * 57.29578f);
                            }
                        }
                    }
                    return known ? worst : -1.0f;
                };
                const float here = slopeAt(center);
                if (here > s.campMaxSlopeDeg) {
                    bool found = false;
                    for (float ring = 150.0f; ring <= 750.0f && !found; ring += 150.0f) {
                        for (int i = 0; i < 12 && !found; ++i) {
                            const float a = static_cast<float>(i) * std::numbers::pi_v<float> / 6.0f;
                            const RE::NiPoint3 cand{ center.x + ring * std::cos(a), center.y + ring * std::sin(a), center.z };
                            const float        sl = slopeAt(cand);
                            if (sl >= 0.0f && sl <= s.campMaxSlopeDeg) {
                                logger::info("{}: the ground at the front is {:.0f} degrees; moved {:.0f} units to ground at {:.0f} degrees", d.id, here, ring, sl);
                                center = cand;
                                found = true;
                            }
                        }
                    }
                    if (!found) {
                        return refuse(std::format("The ground here is too steep for the {} ({:.0f} degrees; {:.0f} at most). Find flatter ground.", d.name, here, s.campMaxSlopeDeg));
                    }
                    Notify(std::format("The ground here was steep ({:.0f} degrees); the {} is set up on flatter ground a few steps away.", here, d.name));
                }
            }
            // 0.42.0: indoors the camp needs a floor and headroom at its centre (the fire and a person), with no wall between you
            // and it: the spot ahead first, then nearer, your own feet, then a ring around you
            float indoorZ = ppos.z;
            if (indoors) {
                auto probe = [&](const RE::NiPoint3& a_c, float& a_z) {
                    const auto hits = Ground::CastDown(RE::NiPoint3{ a_c.x, a_c.y, ppos.z + 120.0f }, 420.0f, 1);
                    if (hits.empty() || std::abs(hits.front().z - ppos.z) > 160.0f) {
                        return false;
                    }
                    a_z = hits.front().z;
                    float fr = 1.0f;
                    if (Ground::CastSegment(RE::NiPoint3{ ppos.x, ppos.y, ppos.z + 60.0f }, RE::NiPoint3{ a_c.x, a_c.y, a_z + 60.0f }, fr) && fr < 0.98f) {
                        return false;  // a wall in between
                    }
                    const float reach = CampRules::kCentreHeadroom + 64.0f;
                    const bool  hit = Ground::CastSegment(RE::NiPoint3{ a_c.x, a_c.y, a_z + 4.0f }, RE::NiPoint3{ a_c.x, a_c.y, a_z + 4.0f + reach }, fr);
                    return CampRules::CentreFits(true, hit, hit ? 4.0f + reach * fr : 1.0e6f);
                };
                std::vector<RE::NiPoint3> cands{ center, Local(ppos, heading, 0.0f, front * 0.5f), ppos };
                for (float ring = 120.0f; ring <= 480.0f; ring += 120.0f) {
                    for (int i = 0; i < 12; ++i) {
                        const float a = static_cast<float>(i) * std::numbers::pi_v<float> / 6.0f;
                        cands.push_back(RE::NiPoint3{ ppos.x + ring * std::cos(a), ppos.y + ring * std::sin(a), ppos.z });
                    }
                }
                bool found = false;
                for (std::size_t i = 0; i < cands.size() && !found; ++i) {
                    float z = ppos.z;
                    if (probe(cands[i], z)) {
                        if (i > 0) {
                            logger::info("{}: indoors, the spot ahead had no room; candidate {} used ({:.0f} units from you)", d.id, i, Dist2D(cands[i], ppos));
                        }
                        center = cands[i];
                        indoorZ = z;
                        found = true;
                    }
                }
                if (!found) {
                    return refuse("There isn't room to make camp in here: the ceiling is too low or the floor too rough. Find a bigger chamber.");
                }
            }
            // 0.44.0: something that must not be hidden or built over in the foundation's way (a building, a door, a quest object,
            // a cliff over the centre, someone standing there): the camp is nudged up to 550 units off before it is refused
            if (a_kind == kNeutral && !indoors) {
                const auto owner = Arrange::OwnerId('C', "4");
                const RE::NiPoint3 at{ center.x, center.y, ppos.z };
                if (auto what = Arrange::FoundationClearAt(owner, at, heading, ws); !what.empty()) {
                    bool moved = false;
                    for (const float r : { 250.0f, 400.0f, 550.0f }) {
                        for (int i = 0; i < 8 && !moved; ++i) {
                            const float  a = static_cast<float>(i) * std::numbers::pi_v<float> / 4.0f;
                            const RE::NiPoint3 cand{ center.x + r * std::sin(a), center.y + r * std::cos(a), ppos.z };
                            if (Arrange::FoundationClearAt(owner, cand, heading, ws).empty()) {
                                logger::info("{}: {} in the way; the camp is moved {:.0f} units to ({:.0f},{:.0f})", d.id, what, r, cand.x, cand.y);
                                auto cap = what;
                                cap[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(cap[0])));
                                Notify(std::format("{} was in the way; your camp goes up a few steps over.", cap));
                                center.x = cand.x, center.y = cand.y;
                                moved = true;
                            }
                        }
                        if (moved) {
                            break;
                        }
                    }
                    if (!moved) {
                        what[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(what[0])));
                        return refuse(std::format("{} stands where your camp would go, and there is no clear spot near. Pitch a little away from it.", what));
                    }
                }
            }
            // Ground: the median of a probe grid over the levelled disk (cut and fill balance).
            auto*              tes = indoors ? nullptr : RE::TES::GetSingleton();
            std::vector<float> ground;
            for (float r = 0.0f; tes && r <= d.flatRadius + 1.0f; r += d.flatRadius / 3.0f) {
                const int n = r < 1.0f ? 1 : 12;
                for (int i = 0; i < n; ++i) {
                    const float a = static_cast<float>(i) * 2.0f * std::numbers::pi_v<float> / static_cast<float>(n);
                    float       h = 0.0f;
                    if (tes && tes->GetLandHeight(RE::NiPoint3{ center.x + r * std::cos(a), center.y + r * std::sin(a), ppos.z + 1500.0f }, h) && std::abs(h - ppos.z) < 1500.0f) {
                        ground.push_back(h);
                    }
                }
            }
            if (ground.empty()) {
                ground.push_back(indoors ? indoorZ : ppos.z);
            }
            auto sorted = ground;
            std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
            const float groundZ = sorted[sorted.size() / 2];
            float       earth = 0.0f;
            for (const float h : ground) {
                earth = std::max(earth, std::abs(h - groundZ));
            }
            if (s.refuseUnevenGround && earth > s.maxEarthworkUnits) {
                return refuse(std::format("The ground here is too steep for the {}. Find flatter ground.", d.name));
            }
            // 0.36.1: not in water. The swimming check above only sees you; the camp stands a few steps ahead of you, so a
            // lake shore or a stream could put the fire or the floor under water.
            if (a_kind == kNeutral) {
                if (auto* wc = player->GetParentCell(); wc && wc->cellFlags.any(RE::TESObjectCELL::Flag::kHasWater)) {
                    int wet = 0;
                    for (int i = 0; i < 9; ++i) {
                        const float  a = static_cast<float>(i) * std::numbers::pi_v<float> / 4.0f;
                        const float  r = i == 8 ? 0.0f : d.flatRadius * 0.6f;
                        RE::NiPoint3 q{ center.x + r * std::cos(a), center.y + r * std::sin(a), groundZ };
                        float        land = groundZ, wh = 0.0f;
                        if (tes) {
                            tes->GetLandHeight(RE::NiPoint3{ q.x, q.y, ppos.z + 1500.0f }, land);
                        }
                        if (wc->GetWaterHeight(q, wh) && wh > -1.0e6f && wh < 1.0e6f && wh > land + 8.0f) {
                            ++wet;
                        }
                    }
                    if (wet > 0) {
                        logger::info("{}: {} of 9 ground probes under water; refused", d.id, wet);
                        return refuse("The ground here is too wet to make camp. Find drier ground, away from the water.");
                    }
                }
            }
            if (!g_claimed) {  // 0.19.0: which of your sites of this type stands here (slots, unlocks, the choice)
                std::string msg;
                const auto  claim = Sites::ClaimHost(
                    TypeOfKind(a_kind),
                    [a_kind] {
                        g_claimed = true;
                        SetUp(a_kind);
                        g_claimed = false;
                    },
                    [a_kind] {
                        Notify(std::format("You leave the {} packed.", kDefs[a_kind].name));
                    },
                    msg);
                if (claim == Sites::Claim::kRefuse) {
                    return refuse(msg);
                }
                if (claim == Sites::Claim::kAsk) {
                    return;
                }
            }
            c = Camp{};
            c.active = true;
            c.worldspace = ws;
            c.center = RE::NiPoint3{ center.x, center.y, groundZ };
            c.heading = heading;
            c.groundZ = groundZ;
            // Clear first, so the new pieces are never caught by it (run-time refs are never cleared anyway).
            // 0.42.0: indoors nothing is cleared, levelled or mowed (a cave's rocks are its walls)
            if (s.clearObjects && !indoors) {
                c.flora = Ground::ClearObjects(c.center, CampGrassAndClearR(a_kind), groundZ - 900.0f, groundZ + 900.0f, s.maxClearObjectUnits, s.clearLooseItems,
                    nullptr);
            }
            bool leveled = false, grass = false;
            if (!indoors && (s.shapeTerrain || s.clearGrass)) {
                c.stroke = SkyBuild::Terrain::NewStroke();
                if (s.shapeTerrain) {
                    SkyBuild::Terrain::FootprintRequest r;
                    r.world = ws;
                    r.x = center.x;
                    r.y = center.y;
                    r.flatRadius = FlatR(a_kind);
                    r.height = groundZ;
                    r.ramp = s.bundleRampUnits;
                    r.stroke = c.stroke;
                    std::string err;
                    leveled = SkyBuild::Terrain::QueueLevel(r, err);
                    if (!leveled) {
                        logger::warn("{}: ground level not queued: {}", d.id, err);
                    }
                }
                if (s.clearGrass) {
                    grass = SkyBuild::Terrain::PaintGrass(ws, center.x, center.y, CampGrassAndClearR(a_kind), c.stroke, false);  // 0.54.0: full camp + outer ring + ramp + perimeter buffer
                }
            }
            if (a_kind == kNeutral) {
                g_clearedR = CampGrassAndClearR(a_kind);
                g_keepUntil = clock::now() + 150s, g_keepNext = clock::now() + 4s;
            }
            if (a_kind == kNeutral && !indoors) {
                // 0.43.0: can its plinth stand flush here (the clearing has run: what is left in the footprint is kept on purpose)?
                // If not, everything this set-up did is undone and the camp is refused, naming why
                const auto why = Arrange::FoundationCheck(Arrange::OwnerId('C', "4"), c.center, c.heading, ws, leveled);
                if (!why.empty()) {
                    const auto later = Ground::RestoreFlora(c.flora, true);
                    if (c.stroke) {
                        SkyBuild::Terrain::QueueRestore(c.stroke);
                        if (grass) {
                            SkyBuild::Terrain::PaintGrass(ws, center.x, center.y, CampGrassAndClearR(a_kind), c.stroke, true);
                        }
                    }
                    logger::info("{}: refused by the foundation check; {} cleared ref(s) enabled again ({} unloaded), ground and grass restored", d.id, c.flora.size() - later.size(),
                        later.size());
                    c = Camp{};
                    g_clearedR = 0.0f, g_keepUntil = {};
                    return refuse(why);
                }
            }
            if (a_kind == kNeutral) {  // 0.37.0: its foundation (the dirt pad, or the raised one you built) goes down first
                Arrange::FoundationPitched(Arrange::OwnerId('C', "4"), c.center, c.heading, ws, leveled);
                Arrange::TotemForget();  // 0.53.0: the totem goes to its spot round this foundation
            }
            if (a_kind == kWar) {
                g_warTent = PickWarTent();
                logger::info("War Camp: tent {}", g_warTent);
            }
            int  placed = 0, missing = 0;
            bool prevResolved = true;
            g_leftOut.clear();
            g_coldLay = a_kind == kNeutral && !CampfireBase() && !Settings::Get().autoLightCampfire;  // 0.46.0
            for (std::uint32_t i = 0; i < d.count; ++i) {
                const auto& p = d.pieces[i];
                if (p.alt && prevResolved) {
                    continue;  // the preferred piece before it is standing
                }
                if (!Wanted(a_kind, p)) {
                    prevResolved = true;
                    continue;
                }
                bool resolved = false;
                if (PlacePiece(a_kind, i, resolved)) {
                    ++placed;
                } else if (!p.it.optional) {
                    ++missing;
                }
                prevResolved = resolved;
            }
            const bool cold = g_coldLay;
            g_coldLay = false;
            if (cold) {
                logger::info("{}: camp fire laid cold (no Campfire, bAutoLightCampfire=0); lighting it costs 1 Firewood", d.id);
            }
            if (a_kind == kNeutral) {  // 0.31.5: no two pieces on one spot (a rug under the bedroll read as a second bedroll)
                if (const auto n = SeparateProps(a_kind); n > 0) {
                    logger::info("{}: {} piece(s) moved to their own spot", d.id, n);
                }
            }
            if (indoors) {
                IndoorsSettled(a_kind);  // 0.42.0: followers out of the pieces, and what didn't fit
            }
            SetGlob(a_kind, 1.0f);
            if (a_kind == kHunter && g_hunter.wolfRef && !g_hunter.wolfFollow) {
                if (auto* w = RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef)) {
                    auto den = Local(c.center, c.heading, -120.0f, 200.0f);
                    den.z = c.groundZ + 2.0f;
                    w->MoveTo(player);
                    w->SetPosition(den, true);
                    w->Enable(false);
                }
            }
            if (a_kind == kHunter || (a_kind == kNeutral && !g_camps[kHunter].active)) {
                LedgerOnSetUp();  // 0.52.0: the basic camp too (it has the Trophy Rack)
            }
            Sites::OnHostUp(TypeOfKind(a_kind));
            logger::info("Set up {}: centre ({:.0f},{:.0f},{:.0f}) heading {:.0f}, earthwork {:.0f} ({} probes), placed {} missing {}, cleared {}, ground level {} grass {} (stroke {})",
                d.id, center.x, center.y, groundZ, heading * 180.0f / std::numbers::pi_v<float>, earth, ground.size(), placed, missing, c.flora.size(), leveled, grass, c.stroke);
            Sounds::Play(Sounds::Cue::Setup);
            Notify(a_kind == kNeutral ? std::string(indoors ? "You make camp in here: a fire and a workbench. Craft what your camp needs at the workbench."
                                                            : "You make camp: a fire, a few hides to sit on and a workbench. Craft what your camp needs at the workbench.")
                                      : std::format("You set up the {}. Use the camp kit to pack it up or to build upgrades.", d.name));
            if (Settings::Get().respectCampfireLegality && !indoors) {
                WarnIfCampingIllegal();  // 0.45.0: optional (default off); a warning only, the camp stands
            }
            if (cold) {
                Notify("The fire is laid but not lit. To light it (1 Firewood, from camp storage first), cast Set up Camp at the camp or use a Supplies Chest.");
            }
        }

        void PackUp(std::int32_t a_kind, bool a_quiet)
        {
            auto&       c = g_camps[a_kind];
            const auto& d = kDefs[a_kind];
            if (!c.active) {
                return;
            }
            if (a_kind == kHunter) {
                CollectDrying(true);
                SkinSpeed(false);
                EmptyHunterContainers();
                // Hold a stay-at-camp wolf; a following wolf keeps walking with you.
                if (g_hunter.wolfRef && !g_hunter.wolfFollow) {
                    if (auto* w = RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef)) {
                        w->Disable();
                    }
                }
                LedgerOnPackUp();
            }
            if (a_kind == kNeutral && !g_camps[kHunter].active) {
                LedgerOnPackUp();  // 0.52.0
            }
            if (a_kind == kWar) {
                EmptyRack();
                ClearDisplay(c);
                gp.inTent = false;
            }
            if (a_kind == kRoost) {
                SunShelter(false);
            }
            if (a_kind == kCaravan) {
                StowTrunk(Settings::Get().prepareUninstall);
            }
            if (a_kind == kNeutral) {  // 0.19.0: the camp chest empties into your pack
                if (auto* player = RE::PlayerCharacter::GetSingleton(); player && f.neutralChest) {
                    if (auto* ref = Ref(PieceRef(kNeutral, f.neutralChest->GetFormID()))) {
                        if (const auto n = MoveAllItems(ref, player); n > 0) {
                            Notify(std::format("You take {} item{} back from the camp chest.", n, n == 1 ? "" : "s"));
                        }
                    }
                }
            }
            if (auto* fire = Ref(c.campfireRef)) {  // 0.55.7: preserve active campfire state across breakdown & setup
                SnapshotCampfire(a_kind, fire);
            }
            RemovePlaced(c.objects);
            Arrange::OwnerGone(c.center, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 100.0f);  // 0.28.0: built pieces into the stash
            if (a_kind == kNeutral) {
                Arrange::FoundationPacked(Arrange::OwnerId('C', "4"));  // 0.37.0: the foundation goes too (its tier is kept for the next camp)
            }
            for (const auto id : Ground::RestoreFlora(c.flora)) {
                gp.pending.push_back(id);
            }
            bool grass = false;
            if (c.stroke) {
                SkyBuild::Terrain::QueueRestore(c.stroke);
                grass = SkyBuild::Terrain::PaintGrass(c.worldspace, c.center.x, c.center.y, a_kind == kNeutral ? std::max(d.clearRadius, kClearRMax + Settings::Get().objectClearMarginUnits) : d.clearRadius, c.stroke, true);
            }
            logger::info("Pack up {}: removed {} pieces, restored {} cleared refs, grass {}, ground restore queued for stroke {}", d.id, c.objects.size(), c.flora.size(), grass,
                c.stroke);
            c = Camp{};
            SetGlob(a_kind, 0.0f);
            if (!g_noReturn && (a_kind != kHunter || !g_hunter.learned)) {
                GiveBundle(a_kind);
            }
            if (!a_quiet) {
                if (!a_quiet) {
                    Sounds::Play(Sounds::Cue::Pack);
                }
                Notify(a_kind == kNeutral ? std::string("You break camp.") : std::format("You pack up the {}.", d.name));
            }
        }

        std::int32_t g_askKind = -1;
        void         OnPackChoice(std::uint8_t a_button)
        {
            const auto kind = g_askKind;
            g_askKind = -1;
            if (a_button == 0 && kind >= 0) {
                QueueMain([kind] { PackUp(kind); });
            }
        }
        void AskPackUp(std::int32_t a_kind)
        {
            g_askKind = a_kind;
            const auto msg = std::format("Pack up the {}?", kDefs[a_kind].name);
            if (!RE::MessageBoxMenu::Create(msg.c_str(), OnPackChoice, 0, 4, 10, "Pack Up", "Cancel")) {
                logger::warn("Pack-up message box could not be shown; packing up directly");
                g_askKind = -1;
                PackUp(a_kind);
            }
        }

        // ---- 0.8.0 Hunter upgrades, Trophy Board, Set up Camp ----
        std::int32_t CountItem(RE::PlayerCharacter* a_player, RE::TESBoundObject* a_obj)
        {
            if (!a_player || !a_obj) {
                return 0;
            }
            std::int32_t n = 0;
            for (const auto& [obj, cnt] : a_player->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == a_obj; })) {
                n += cnt;
            }
            return n;
        }
        RE::TESBoundObject* BoundID(RE::FormID a_id)
        {
            auto* form = RE::TESForm::LookupByID(a_id);
            return (form && form->IsBoundObject()) ? static_cast<RE::TESBoundObject*>(form) : nullptr;
        }
        bool HasCosts(RE::PlayerCharacter* a_player, const UpgradeDef& a_u, std::string& a_missing)
        {
            a_missing.clear();
            for (std::int32_t i = 0; i < a_u.nCosts; ++i) {
                auto* obj = BoundID(a_u.costs[i].id);
                const auto have = CountItem(a_player, obj);
                if (have < a_u.costs[i].n) {
                    const char* nm = obj ? obj->GetName() : "item";
                    if (!a_missing.empty()) {
                        a_missing += ", ";
                    }
                    a_missing += std::format("{} {} (have {})", a_u.costs[i].n, nm, have);
                }
            }
            return a_missing.empty();
        }
        void PayCosts(RE::PlayerCharacter* a_player, const UpgradeDef& a_u)
        {
            for (std::int32_t i = 0; i < a_u.nCosts; ++i) {
                if (auto* obj = BoundID(a_u.costs[i].id)) {
                    a_player->RemoveItem(obj, a_u.costs[i].n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                }
            }
        }
        void EmptyHunterContainers()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            auto empty = [&](RE::TESBoundObject* a_base, const char* a_name) {
                if (!a_base) {
                    return;
                }
                if (auto* ref = Ref(PieceRef(kHunter, a_base->GetFormID()))) {
                    const auto n = MoveAllItems(ref, player);
                    if (n > 0) {
                        Notify(std::format("You take {} item{} back from the {}.", n, n == 1 ? "" : "s", a_name));
                    }
                }
            };
            empty(f.hunterChest, "chest");
            empty(f.hunterBowRack, "bow rack");
        }
        void RebuildHunter()
        {
            auto& c = g_camps[kHunter];
            if (!c.active) {
                return;
            }
            EmptyHunterContainers();
            if (auto* fire = Ref(c.campfireRef)) {
                SnapshotCampfire(kHunter, fire);
            }
            RemovePlaced(c.objects);
            c.objects.clear();
            c.items.clear();
            c.locked.clear();
            c.campfireRef = 0;
            c.ageOut = false;
            bool prevResolved = true;
            const auto& d = kDefs[kHunter];
            for (std::uint32_t i = 0; i < d.count; ++i) {
                const auto& p = d.pieces[i];
                if (p.alt && prevResolved) {
                    continue;
                }
                if (!Wanted(kHunter, p)) {
                    prevResolved = true;
                    continue;
                }
                bool resolved = false;
                PlacePiece(kHunter, i, resolved);
                prevResolved = resolved;
            }
            logger::info("Hunter camp rebuilt with mask {:08X} rank {} ({} pieces)", g_hunter.mask, HunterRank(), c.objects.size());
        }
        void TeachSetUpCamp(const char* a_why)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !f.setupPower) {
                return;
            }
            const bool had = g_hunter.learned || player->HasSpell(f.setupPower);
            g_hunter.learned = true;
            if (!player->HasSpell(f.setupPower)) {
                player->AddSpell(f.setupPower);
            }
            // 0.55.3 (Renzo): one power. Set up Camp also breaks camp; the old Break Down Camp power (0xE84) is taken off
            // (its SPEL/MGEF stay in the plugin for old saves, and its effect still routes to the break-down flow).
            if (f.breakDownPower && player->HasSpell(f.breakDownPower)) {
                player->RemoveSpell(f.breakDownPower);
                logger::info("Set up Camp: legacy Break Down Camp power removed ({})", a_why);
            }
            PublishHunter();
            Arrange::GiveGuideOnce();  // 0.37.2: the Camper's Guide, once, with the first kit (and for a camp that already stands)
            if (!had) {
                Sounds::Play(Sounds::Cue::Unlock);
                Notify("You've learned Set up / Break Down Camp. Cast it from the Magic menu (Powers) to make camp, and again to break it.");
                logger::info("Set up Camp learned ({})", a_why);
            }
        }
        void ApplyHunterBuffNow()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* spell = HunterBuffSpell();
            if (!player || !spell) {
                return;
            }
            Sites::CarrySleepBuffs(spell->GetFormID());  // 0.26.0: the earlier blessings stay (up to iSleepBuffStack)
            ClearSleepBuff();
            Lair::ClearSleepBuff();
            player->AddSpell(spell);
            gp.buffSpell = spell->GetFormID();
            gp.buffExpires = HoursNow() + 24.0f;
            Sounds::Play(Sounds::Cue::Buff);
            Notify(std::format("{}: 24 game hours.", spell->GetName()));
        }

        std::vector<std::int32_t> g_upPage;
        std::size_t               g_upOff = 0;
        void ShowUpgradePage();
        void OnUpgradeChoice(std::uint8_t a_button)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            const auto first = g_upOff;
            const auto shown = std::min<std::size_t>(5, g_upPage.size() - first);
            if (a_button < shown && player) {
                const auto& u = kUpgrades[g_upPage[first + a_button]];
                std::string missing;
                if (HunterBit(u.bit)) {
                    Notify(std::format("{} is already built.", u.name));
                } else if (HunterRank() < u.rank) {
                    Notify(std::format("{} needs camp rank {} (you are rank {}).", u.name, u.rank, HunterRank()));
                } else if (std::string kills; !HasCosts(player, u, missing) || !Sites::HuntReq(Sites::HuntUpSpend(u.rank), u.bit == 16 ? 200 : 0, kills, false)) {
                    Sites::HuntReq(Sites::HuntUpSpend(u.rank), u.bit == 16 ? 200 : 0, kills, false);
                    Notify(std::format("Need: {}{}{}.", missing, missing.empty() || kills.empty() ? "" : ", ", kills));  // 0.25.0: + a kill objective
                } else {
                    PayCosts(player, u);
                    Sites::HuntReq(Sites::HuntUpSpend(u.rank), u.bit == 16 ? 200 : 0, kills, true);
                    g_hunter.mask |= (1u << u.bit);
                    PublishHunter();
                    if (g_camps[kHunter].active) {
                        RebuildHunter();
                    }
                    Sounds::Play(Sounds::Cue::Unlock);
                    Notify(std::format("You build the {}.", u.name));
                    LedgerCheck();
                    logger::info("Hunter upgrade {}: mask {:08X}", u.name, g_hunter.mask);
                }
                return;
            }
            std::size_t b = shown;
            if (g_upPage.size() > first + shown && a_button == b) {
                g_upOff = first + 5;
                QueueMain([] { ShowUpgradePage(); });
            }
        }
        void ShowUpgradePage()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            std::vector<std::string> labels;
            const auto first = g_upOff;
            const auto shown = std::min<std::size_t>(5, g_upPage.size() - first);
            for (std::size_t i = 0; i < shown; ++i) {
                const auto& u = kUpgrades[g_upPage[first + i]];
                std::string missing;
                std::string kills;
                const bool  ok = HasCosts(player, u, missing);
                const bool  slain = Sites::HuntReq(Sites::HuntUpSpend(u.rank), u.bit == 16 ? 200 : 0, kills, false);
                labels.push_back(std::format("{}{}", u.name, ok && slain ? "" : !ok ? " (need materials)" : " (need kills)"));
            }
            const bool more = first + shown < g_upPage.size();
            std::string next = Sites::HuntRankNeed(HunterRank() + 1);
            const auto  title = std::format("Build an upgrade (rank {}){}:", HunterRank(),
                 HunterRank() < 5 && std::max<std::int32_t>(TotemLevel(), HunterRankFromPoints(g_hunter.points)) > HunterRank() ? std::format(". Rank {} needs: {}", HunterRank() + 1, next) : std::string());
            // MessageBoxMenu::Create takes up to a handful of buttons; we pass Pack/next via the last slot.
            auto* b0 = shown > 0 ? labels[0].c_str() : "Cancel";
            auto* b1 = shown > 1 ? labels[1].c_str() : (more ? "More" : "Cancel");
            auto* b2 = shown > 2 ? labels[2].c_str() : nullptr;
            auto* b3 = shown > 3 ? labels[3].c_str() : nullptr;
            auto* b4 = shown > 4 ? labels[4].c_str() : nullptr;
            if (!RE::MessageBoxMenu::Create(title.c_str(), OnUpgradeChoice, 0, 4, 10, b0, shown == 1 && !more ? "Cancel" : b1, b2, b3, b4, more && shown >= 2 ? "More" : (shown >= 5 ? "Cancel" : nullptr))) {
                Notify("Couldn't open the upgrade menu.");
            }
        }
        void OpenUpgradeMenu()
        {
            g_upPage.clear();
            g_upOff = 0;
            const auto rank = HunterRank();
            for (std::size_t i = 0; i < std::size(kUpgrades); ++i) {
                if (!HunterBit(kUpgrades[i].bit) && kUpgrades[i].rank <= rank) {
                    g_upPage.push_back(static_cast<std::int32_t>(i));
                }
            }
            if (g_upPage.empty()) {
                Notify(HunterRank() <= 0 ? "Finish the Hunter's Totem quests to raise your rank."
                                         : "Nothing left to build at this rank. Each Ledger quest finished at the Hunter's Totem raises it.");
                return;
            }
            ShowUpgradePage();
        }
        std::int32_t g_kitKind = -1;
        void OnKitChoice(std::uint8_t a_button)
        {
            const auto kind = g_kitKind;
            g_kitKind = -1;
            if (kind < 0) {
                return;
            }
            if (a_button == 0) {
                QueueMain([kind] { PackUp(kind); });
            } else if (a_button == 1 && kind == kHunter) {
                QueueMain([] { OpenUpgradeMenu(); });
            }
        }
        // 0.36.2: the basic camp has no Camp Kit bag (the Set up Camp power pitches and breaks it); only the retired
        // Hunter's Camp keeps a kit menu, and the other retired camps their pack-up question
        void UseKit(std::int32_t a_kind)
        {
            if (a_kind == kHunter) {
                g_kitKind = a_kind;
                if (!RE::MessageBoxMenu::Create("Hunter's Camp Kit", OnKitChoice, 0, 4, 10, "Pack Up", "Upgrade Camp", "Cancel")) {
                    AskPackUp(a_kind);
                }
                return;
            }
            AskPackUp(a_kind);
        }
        void OnSetupCastChoice(std::uint8_t a_button)
        {
            // 0.48.0 (GGMA-197 #16): Break camp / Cancel only; the camp styles stay in the camp ledger (Builder Workbench menu)
            if (a_button == 0) {
                QueueMain([] { PackUp(kNeutral); });  // 0.33.1: the power packs the basic camp
            }
        }
        bool LightVanillaFireImpl();
        void OnSetupCastColdChoice(std::uint8_t a_button)  // 0.46.0: the fire is cold (no Campfire): light it, or break camp
        {
            if (a_button == 0) {
                QueueMain([] { LightVanillaFireImpl(); });
            } else if (a_button == 1) {
                QueueMain([] { PackUp(kNeutral); });
            }
        }
        void HandleBreakDownCamp();
        void HandleSetUpCamp()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !g_ok) {
                return;
            }
            if (Settings::Get().prepareUninstall) {
                Notify("Hearthward is preparing to be uninstalled (bPrepareUninstall=1): no new camps.");
                return;
            }
            if (!g_hunter.learned) {
                Notify("You haven't learned how to Set up Camp yet. Craft a Camp Kit at a tanning rack.");
                return;
            }
            // 0.55.3 (Renzo: "combine break down camp and set up camp into 1 power"): a standing camp anywhere means
            // break camp. At the basic camp the cold-fire choice stays; everything else runs the Break Down Camp flow
            // (its confirmations, the near pack-up and the remote break-down from any distance).
            auto& c = g_camps[kNeutral];
            if (c.active) {
                const auto ws = PlaceOf(player);  // 0.42.0: the cell indoors
                const bool here = ws && c.worldspace == ws->GetFormID() && Dist2D(player->GetPosition(), c.center) < kDefs[kNeutral].clearRadius + Settings::Units(Settings::Get().campRadiusMeters);
                if (here && VanillaFireCold()) {  // 0.46.0
                    if (RE::MessageBoxMenu::Create("Your camp", OnSetupCastColdChoice, 0, 4, 10, "Light the fire (1 Firewood)", "Break camp", "Cancel")) {
                        return;
                    }
                }
                HandleBreakDownCamp();
                return;
            }
            for (std::int32_t k = 0; k < kKinds; ++k) {
                if (g_camps[k].active) {
                    HandleBreakDownCamp();
                    return;
                }
            }
            SetUp(kNeutral);  // 0.33.1: the basic camp (fire, hides, workbench)
        }
        // 0.53.16: Break Down Camp works at any distance. Standing at a camp it asks as before; from anywhere else (another
        // exterior cell, an interior, an unloaded camp) it runs the remote break-down (RemoteBreakDown), which packs the kit,
        // stashes unloaded built pieces and queues unloaded camp references to be taken down when their cell loads.
        std::int32_t g_remoteAskKind = -1;
        void         OnRemoteBreakChoice(std::uint8_t a_button)
        {
            const auto kind = g_remoteAskKind;
            g_remoteAskKind = -1;
            if (a_button == 0 && kind >= 0) {
                QueueMain([kind] { RemoteBreakDown(kind); });
            }
        }
        void HandleBreakDownCamp()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !g_ok) {
                return;
            }
            const auto ws = PlaceOf(player);  // 0.42.0: the cell indoors
            const auto isNear = [&](std::int32_t a_kind) {
                const auto& c = g_camps[a_kind];
                return ws && c.worldspace == ws->GetFormID() &&
                       Dist2D(player->GetPosition(), c.center) < kDefs[a_kind].clearRadius + Settings::Units(Settings::Get().campRadiusMeters);
            };
            // a camp you stand at first (the basic camp before the others), then any standing camp, wherever it is
            std::int32_t farKind = -1;
            if (g_camps[kNeutral].active) {
                if (isNear(kNeutral)) {
                    if (!RE::MessageBoxMenu::Create("Break camp?", OnSetupCastChoice, 0, 4, 10, "Break camp", "Cancel")) {
                        PackUp(kNeutral);
                    }
                    return;
                }
                farKind = kNeutral;
            }
            for (std::int32_t k = 0; k < kKinds; ++k) {
                if (k == kNeutral || !g_camps[k].active) {
                    continue;
                }
                if (isNear(k)) {
                    AskPackUp(k);
                    return;
                }
                if (farKind < 0) {
                    farKind = k;
                }
            }
            if (farKind >= 0) {
                g_remoteAskKind = farKind;
                const auto msg = farKind == kNeutral ? std::string("Break camp from afar?") : std::format("Pack up the {} from afar?", kDefs[farKind].name);
                if (!RE::MessageBoxMenu::Create(msg.c_str(), OnRemoteBreakChoice, 0, 4, 10, "Break camp", "Cancel")) {
                    g_remoteAskKind = -1;
                    RemoteBreakDown(farKind);
                }
                return;
            }
            Notify("You don't have a camp pitched right now.");
        }
        // 0.53.0: Skinner's Rest no longer rolls extra pelts (MaybeExtraHide and fHunterExtraHide0-5 are gone)
        void UseFletching()
        {
            Notify("The fletching bench will take arrow recipes in a later pass. For now it marks the station.");
        }
        void RangeHit()
        {
            auto&      s = Settings::Get();
            auto*      player = RE::PlayerCharacter::GetSingleton();
            if (!player || !HunterBit(BundleLayouts::kUpRange) || s.dummyXP <= 0.0f) {
                return;
            }
            const auto av = RE::ActorValue::kArchery;
            const float level = player->AsActorValueOwner()->GetBaseActorValue(av);
            if (level >= static_cast<float>(s.dummyMaxSkill)) {
                return;
            }
            const auto hour = static_cast<std::int32_t>(HoursNow());
            if (hour != gp.dummyHour) {
                gp.dummyHour = hour;
                gp.dummyHits = 0;
            }
            if (gp.dummyHits >= s.dummyHitsPerHour) {
                return;
            }
            player->AddSkillExperience(av, s.dummyXP);
            ++gp.dummyHits;
        }
        void SpawnWolf(bool a_pup)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !f.encWolf || !g_camps[kHunter].active) {
                Notify("The wolf needs a standing Hunter's Camp.");
                return;
            }
            if (g_hunter.wolfRef) {
                if (auto* old = RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef); old && !old->IsDead()) {
                    Notify("A wolf already lives at this camp.");
                    return;
                }
            }
            auto& c = g_camps[kHunter];
            auto pos = Local(c.center, c.heading, -120.0f, 200.0f);
            pos.z = c.groundZ + 4.0f;
            auto ref = player->PlaceObjectAtMe(CampWolfBase(), false);  // 0.53.11: HW_CampWolf (no aggro radius), not EncWolf
            auto* wolf = ref ? ref->As<RE::Actor>() : nullptr;
            if (!wolf) {
                Notify("The wolf would not come.");
                return;
            }
            wolf->SetPosition(pos, true);
            wolf->SetScale(a_pup ? 0.55f : 1.0f);
            if (Settings::Get().wolfFollow) {
                wolf->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
            } else {
                // Decorative camp wolf (default): no teammate flag, no follow. It joins the player faction and is
                // unaggressive so the wild-wolf record (EncWolf) doesn't attack you at its own den.
                if (auto* pf = RE::TESForm::LookupByID<RE::TESFaction>(0x000DB1)) {
                    wolf->AddToFaction(pf, 0);
                }
                wolf->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 0.0f);
            }
            if (wolf->IsHostileToActor(player)) {
                wolf->StopCombat();
            }
            g_hunter.wolfRef = wolf->GetFormID();
            GuardPup(wolf, false);  // 0.53.6
            g_hunter.wolfStage = a_pup ? 1 : 4;
            g_hunter.wolfFollow = 0;
            Notify(a_pup ? "A wolf pup stays by the den." : (Settings::Get().wolfFollow ? "A wolf companion stays by the den. Activate it to follow." : "A wolf rests by the den."));
        }
        void UseWolf()
        {
            auto* w = RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef);
            if (!w || w->IsDead()) {
                Notify("The wolf is gone.");
                g_hunter.wolfRef = 0;
                return;
            }
            if (IsWolfMate(w)) {
                return;  // 0.53.12: the companion wolf is talked to (Follow me, trade, wait, dismiss, a name); its dialogue opens by itself
            }
            if (const auto s = QuestStage(1); s == 10 || s == 40) {  // 0.9.0 Orphans of the Pack (if the game lets you activate it)
                FeedWolf();
                return;
            }
            if (QuestStage(1) == 50) {
                OpenQuestActions();  // keep the camp / walk with me
                return;
            }
            if (!Settings::Get().wolfFollow && QuestStage(1) < 100) {  // 0.53.7: once Orphans of the Pack is done the wolf is your companion and follows when asked
                Notify("The wolf rests by its den.");
                return;
            }
            g_hunter.wolfFollow = g_hunter.wolfFollow ? 0 : 1;
            if (g_hunter.wolfFollow) {
                w->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
            } else {
                w->GetActorRuntimeData().boolBits.reset(RE::Actor::BOOL_BITS::kPlayerTeammate);
            }
            Notify(g_hunter.wolfFollow ? "The wolf follows you." : "The wolf stays at camp.");
        }

#include "HunterLedger.inl"
#include "Wayshrine.inl"  // 0.53.4 the camp wayshrine (Wayshrines of the Holds)
        bool          LoreOn() { return g_q.lore != 0 && (g_q.mounted & (1u << kSlotApprentice)) && Rested(); }  // 0.52.0: once her quiver is mounted
        std::uint16_t QuestStage(std::int32_t a_q) { return g_q.stage[static_cast<std::size_t>(a_q)]; }

        // ---- Nomad's Caravan: travel from the hitching post ----
        RE::TESObjectREFR* TrunkRef()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? Ref(::HW::Integrations::LookupFormID(dh, kTrunkRef, kPlugin)) : nullptr;
        }
        void StowTrunk(bool a_empty)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* trunk = TrunkRef();
            auto* marker = dh ? Ref(::HW::Integrations::LookupFormID(dh, kHoldMarker, kPlugin)) : nullptr;
            if (!trunk) {
                return;
            }
            if (a_empty) {  // preparing to uninstall: nothing stays behind in the holding cell
                if (const auto n = MoveAllItems(trunk, RE::PlayerCharacter::GetSingleton()); n > 0) {
                    Notify(std::format("You take {} item{} out of the caravan trunk.", n, n == 1 ? "" : "s"));
                }
            }
            if (marker) {
                trunk->MoveTo(marker);
            }
        }

        bool SurvivalOn() { return f.survOn && f.survExh && f.survOn->value >= 1.0f; }


        // ---- 0.37.4: finding the player's horse (see HorseMath.h for the order) ----
        struct HorseMods
        {
            bool                          done{ false };
            std::vector<RE::TESFaction*>  own;    // a horse in one is the player's
            std::vector<RE::TESFaction*>  wild;   // a horse in one is wild or for sale, never taken
            std::vector<RE::BGSListForm*> lists;  // a horse in one is the player's
            std::string                   seen;
        } g_hm;
        RE::FormID                         g_lastHorse{ 0 };  // the horse Hearthward saw you mount (HWV1)
        RE::FormID                         g_mountCand{ 0 };  // a horse just activated; confirmed once you are on it
        clock::time_point                  g_mountCandAt{};
        std::string                        g_horseWhy;        // where the last look stopped (for the log)

        void ResolveHorseMods()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (g_hm.done || !dh) {
                return;
            }
            g_hm.done = true;
            struct Known { const char* plugin; RE::FormID id; int kind; const char* what; };
            // A Horse's Life (AHorsesLife.esl). Local ids were read from the plugin's own records.
            static constexpr Known kKnown[] = {
                { "AHorsesLife.esl", 0x007, 0, "AHLCurrentHorsesFaction" },
                { "AHorsesLife.esl", 0x1E6, 0, "AHLHorseOwnerFaction" },
                { "AHorsesLife.esl", 0x072, 1, "AHLWildHorseFaction" },
                { "AHorsesLife.esl", 0x008, 1, "AHLPotentialHorsesFaction" },
                { "AHorsesLife.esl", 0x00C, 2, "AHLCurrentHorses list" },
            };
            for (const auto& k : kKnown) {
                if (!::HW::Integrations::LookupModByName(dh, k.plugin)) {
                    continue;
                }
                bool ok = false;
                if (k.kind == 2) {
                    if (auto* l = ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, k.id, k.plugin)) {
                        g_hm.lists.push_back(l);
                        ok = true;
                    }
                } else if (auto* fa = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, k.id, k.plugin)) {
                    (k.kind == 0 ? g_hm.own : g_hm.wild).push_back(fa);
                    ok = true;
                }
                g_hm.seen += std::format("{}{}{}", g_hm.seen.empty() ? "" : ", ", k.what, ok ? "" : " (missing)");
            }
            for (const auto& e : HorseMath::ParseList(Settings::Get().horseFactions)) {
                if (!::HW::Integrations::LookupModByName(dh, e.plugin)) {
                    logger::info("Horses: sHorseFactions entry {}|{:X}: that plugin is not installed, skipped", e.plugin, e.id);
                    continue;
                }
                if (auto* fa = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, e.id, e.plugin)) {
                    g_hm.own.push_back(fa);
                    g_hm.seen += std::format("{}{}|{:X}", g_hm.seen.empty() ? "" : ", ", e.plugin, e.id);
                }
            }
            logger::info("Horses: player-horse sources: PlayerHorseFaction{}{}; A Horse's Life {}", g_hm.seen.empty() ? "" : ", ", g_hm.seen, ::HW::Integrations::LookupModByName(dh, "AHorsesLife.esl") ? "installed" : "not installed");
        }

        bool HorseLike(RE::Actor* a_actor)
        {
            if (!a_actor) {
                return false;
            }
            if (a_actor->IsAMount()) {
                return true;
            }
            auto* race = a_actor->GetRace();
            if (!race) {
                return false;
            }
            const auto low = [](const char* s) {
                std::string t = s ? s : "";
                std::ranges::transform(t, t.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                return t;
            };
            for (int sex = 0; sex < 2; ++sex) {  // the horse skeleton / behaviour graph is what makes a race mountable
                if (low(race->skeletonModels[sex].GetModel()).find("horse") != std::string::npos || low(race->behaviorGraphs[sex].GetModel()).find("horse") != std::string::npos) {
                    return true;
                }
            }
            return false;
        }

        bool InAny(RE::Actor* a_actor, const std::vector<RE::TESFaction*>& a_list)
        {
            return std::ranges::any_of(a_list, [&](auto* fa) { return fa && a_actor->IsInFaction(fa); });
        }

        bool PlayerHorse(RE::Actor* a_actor, RE::PlayerCharacter* a_player)
        {
            if (f.horseFaction && a_actor->IsInFaction(f.horseFaction)) {
                return true;
            }
            auto* owner = a_actor->GetOwner();
            if (owner && (owner == a_player || owner == a_player->GetActorBase())) {
                return true;
            }
            if (InAny(a_actor, g_hm.own)) {
                return true;
            }
            auto* base = a_actor->GetActorBase();
            return std::ranges::any_of(g_hm.lists, [&](auto* l) { return l && (l->HasForm(a_actor) || (base && l->HasForm(base))); });
        }

        HorseMath::Cand MakeCand(RE::Actor* a_actor, RE::PlayerCharacter* a_player)
        {
            HorseMath::Cand c;
            c.id = a_actor->GetFormID();
            c.dist = a_actor->GetWorldspace() == a_player->GetWorldspace() ? Dist2D(a_actor->GetPosition(), a_player->GetPosition()) : 1e9f;
            c.alive = !a_actor->IsDead() && !a_actor->IsDeleted() && !a_actor->IsDisabled();
            c.mountable = HorseLike(a_actor);
            c.hostile = a_actor->IsHostileToActor(a_player);
            auto* owner = a_actor->GetOwner();
            c.ownedByOther = owner && owner != a_player && owner != a_player->GetActorBase() && !(owner->Is(RE::FormType::Faction) && std::ranges::find(g_hm.own, static_cast<RE::TESFaction*>(owner)) != g_hm.own.end());
            c.wild = InAny(a_actor, g_hm.wild);
            c.playerOwned = PlayerHorse(a_actor, a_player);
            c.beingRidden = a_actor->IsBeingRidden();
            return c;
        }

        void HorseDump(RE::PlayerCharacter* a_player)
        {
            logger::info("Horses: none found ({}). On mount {}, engine last-ridden {:08X}, remembered {:08X}", g_horseWhy, a_player->IsOnMount(),
                a_player->GetInfoRuntimeData().lastRiddenMount.get() ? a_player->GetInfoRuntimeData().lastRiddenMount.get()->GetFormID() : 0u, g_lastHorse);
            auto* pl = RE::ProcessLists::GetSingleton();
            int   n = 0;
            if (!pl) {
                return;
            }
            for (auto* list : { &pl->highActorHandles, &pl->middleHighActorHandles }) {
                for (auto& h : *list) {
                    auto a = h.get();
                    if (!a || a.get() == a_player || !HorseLike(a.get()) || n >= 8) {
                        continue;
                    }
                    const auto c = MakeCand(a.get(), a_player);
                    if (c.dist > 3500.0f) {
                        continue;
                    }
                    ++n;
                    std::string fac;
                    if (auto* b = a->GetActorBase()) {
                        for (auto& fr : b->factions) {
                            if (fr.faction && fr.rank >= 0) {
                                fac += std::format(" {:08X}", fr.faction->GetFormID());
                            }
                        }
                    }
                    auto* ob = a->GetBaseObject();
                    auto* file = ob ? ob->GetFile(0) : nullptr;
                    logger::info("Horses:   {:08X} '{}' base {:08X} ({}) at {:.0f}: alive {} hostile {} owner {:08X} wild {} yours {} ridden {} factions{}", a->GetFormID(), a->GetName(),
                        ob ? ob->GetFormID() : 0u, file ? file->GetFilename() : "?", c.dist, c.alive, c.hostile, a->GetOwner() ? a->GetOwner()->GetFormID() : 0u, c.wild, c.playerOwned,
                        c.beingRidden, fac.empty() ? " none" : fac);
                }
            }
            if (!n) {
                logger::info("Horses:   no loaded horse within 3500 units");
            }
        }

        RE::Actor* FindHorse(RE::PlayerCharacter* a_player, HorseMath::Source* a_src = nullptr)
        {
            ResolveHorseMods();
            if (a_src) {
                *a_src = HorseMath::Source::None;
            }
            RE::NiPointer<RE::Actor> mount;
            if (a_player->IsOnMount() && a_player->GetMount(mount) && mount && g_lastHorse != mount->GetFormID()) {
                g_lastHorse = mount->GetFormID();  // you are on it right now: that is the one
                logger::info("Horses: remembered {:08X} '{}' (you are riding it)", g_lastHorse, mount->GetName());
            }
            std::optional<HorseMath::Cand> engine, remembered;
            RE::Actor*                     engineA = a_player->GetInfoRuntimeData().lastRiddenMount.get().get();
            if (engineA) {
                engine = MakeCand(engineA, a_player);
            }
            RE::Actor* remA = g_lastHorse ? RE::TESForm::LookupByID<RE::Actor>(g_lastHorse) : nullptr;
            if (remA) {
                remembered = MakeCand(remA, a_player);
            }
            std::vector<HorseMath::Cand> scan;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                for (auto* list : { &pl->highActorHandles, &pl->middleHighActorHandles }) {
                    for (auto& h : *list) {
                        auto a = h.get();
                        if (a && a.get() != a_player && HorseLike(a.get())) {
                            scan.push_back(MakeCand(a.get(), a_player));
                        }
                    }
                }
            }
            const auto r = HorseMath::Pick(engine, remembered, scan);
            if (r.source == HorseMath::Source::None) {
                g_horseWhy = std::format("engine {}, remembered {}, {} loaded horse(s) scanned", engineA ? "unusable" : "empty", remA ? "unusable" : g_lastHorse ? "not loaded" : "none", scan.size());
                return nullptr;
            }
            RE::Actor* out = r.source == HorseMath::Source::Engine ? engineA : r.source == HorseMath::Source::Remembered ? remA : RE::TESForm::LookupByID<RE::Actor>(r.id);
            if (a_src) {
                *a_src = r.source;
            }
            if (out && r.id != g_lastHorse && r.source != HorseMath::Source::Nearest) {
                g_lastHorse = r.id;
            }
            return out;
        }

        // the mount event: a horse you activate is confirmed once you are on it (a second or two later), then remembered in the co-save
        void MountCandidate(RE::FormID a_id)
        {
            g_mountCand = a_id;
            g_mountCandAt = clock::now();
        }
        void MountWatch(RE::PlayerCharacter* a_player)
        {
            if (!g_mountCand) {
                return;
            }
            if (clock::now() - g_mountCandAt > std::chrono::seconds(8)) {
                g_mountCand = 0;
                return;
            }
            RE::NiPointer<RE::Actor> mount;
            if (a_player->IsOnMount() && a_player->GetMount(mount) && mount) {
                if (g_lastHorse != mount->GetFormID()) {
                    logger::info("Horses: you mounted {:08X} '{}': remembered", mount->GetFormID(), mount->GetName());
                }
                g_lastHorse = mount->GetFormID();
                g_mountCand = 0;
            }
        }

        // the caravan's horse must be yours: the "nearest tame horse" fallback is for the hitching post only
        RE::Actor* OwnedHorse(RE::PlayerCharacter* a_player)
        {
            HorseMath::Source src{};
            auto*             h = FindHorse(a_player, &src);
            return src == HorseMath::Source::Nearest ? nullptr : h;
        }

        bool IsFeed(RE::TESBoundObject* a_obj)
        {
            if (!a_obj) {
                return false;
            }
            if (std::ranges::find(f.feed, a_obj) != f.feed.end()) {
                return true;
            }
            if (!Settings::Get().anyFoodAsFeed || !f.foodRaw || (a_obj->GetFormType() != RE::FormType::AlchemyItem && a_obj->GetFormType() != RE::FormType::Ingredient)) {
                return false;
            }
            auto* kwf = a_obj->As<RE::BGSKeywordForm>();
            return kwf && kwf->HasKeyword(f.foodRaw) && !IsRawMeat(a_obj);
        }
        // 0.53.3 (Renzo: the pup and the drying rack would not take his meat, "You aren't carrying any"): raw meat is the vanilla list and
        // Survival Mode's, and now any other raw food (VendorItemFoodRaw) whose name says it is meat: a mod's or a DLC's raw meat counts too
        bool IsRawMeat(const RE::TESBoundObject* a_obj)
        {
            if (!a_obj) {
                return false;
            }
            if (f.rawMeat.contains(a_obj->GetFormID())) {
                return true;
            }
            const auto* alch = a_obj->As<RE::AlchemyItem>();
            const auto* kwf = a_obj->As<RE::BGSKeywordForm>();
            if (!alch || !alch->IsFood() || !f.foodRaw || !kwf || !kwf->HasKeyword(f.foodRaw)) {
                return false;
            }
            std::string n = alch->GetName();
            std::ranges::transform(n, n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            static constexpr std::string_view kMeat[] = { "meat", "venison", "beef", "steak", "haunch", "flank", "leg", "breast", "chop", "loin", "rib",
                "flesh", "snout", "mutton", "pork", "boar", "goat", "horker", "mammoth", "rabbit", "hare", "pheasant", "chicken", "elk", "deer", "bear", "wolf",
                "sabre", "skeever", "fox", "horse" };
            if (n.find("cooked") != std::string::npos || n.find("roast") != std::string::npos || n.find("stew") != std::string::npos ||
                n.find("jerky") != std::string::npos || n.find("smoked") != std::string::npos) {
                return false;
            }
            return std::ranges::any_of(kMeat, [&](std::string_view w) { return n.find(w) != std::string::npos; });
        }
        std::int32_t FeedCount(RE::PlayerCharacter* a_player)
        {
            std::int32_t n = 0;
            for (const auto& [obj, cnt] : a_player->GetInventoryCounts([](RE::TESBoundObject& a_o) { return IsFeed(&a_o); })) {
                n += cnt;
            }
            return n;
        }
        std::int32_t FeedNeeded(RE::PlayerCharacter* a_player, RE::TESObjectREFR* a_dest)
        {
            const float cells = Dist2D(a_player->GetPosition(), a_dest->GetPosition()) / kCell;
            return std::max(1, static_cast<std::int32_t>(std::ceil(cells / Settings::Get().cellsPerFeed)));
        }

        struct Travel
        {
            bool                                                  pending{ false };
            std::string                                           dest;
            RE::NiPoint3                                          from{};
            RE::FormID                                            fromWs{ 0 };
            float                                                 startHours{ 0.0f };
            clock::time_point                                     at{};
            RE::FormID                                            horse{ 0 };
            std::vector<std::pair<RE::TESBoundObject*, std::int32_t>> fed;
        };
        Travel g_travel;  // not saved: a trip is over within seconds

        struct Option
        {
            std::string         name;
            RE::ObjectRefHandle ref;
        };
        std::vector<Option> g_options;
        std::size_t         g_page = 0;
        std::int32_t        g_choice = -1;
        constexpr std::size_t kPerPage = 5;

        // Everything but the destination: who may travel right now, and with which horse.
        RE::Actor* CanTravel(RE::PlayerCharacter* a_player, std::string& a_why)
        {
            if (!g_camps[kCaravan].active) {
                a_why = "The caravan isn't set up.";
                return nullptr;
            }
            if (a_player->IsInCombat() || HostileNear(a_player, 2100.0f)) {
                a_why = "Not with enemies this close.";
                return nullptr;
            }
            auto* race = a_player->GetRace();
            if (race && (race == f.werewolf || race == f.vampireLord)) {
                a_why = "Not in this form. The horse won't have you.";
                return nullptr;
            }
            if (a_player->IsOnMount()) {
                a_why = "Get down and tie your horse to the post first.";
                return nullptr;
            }
            auto* avo = a_player->AsActorValueOwner();
            if (avo && avo->GetActorValue(RE::ActorValue::kInventoryWeight) > avo->GetActorValue(RE::ActorValue::kCarryWeight)) {
                a_why = "You're carrying too much to travel.";
                return nullptr;
            }
            auto* horse = OwnedHorse(a_player);
            if (!horse) {
                a_why = "You need a living horse of your own to travel with the caravan.";
                return nullptr;
            }
            auto* post = Ref(PieceRef(kCaravan, f.hitch ? f.hitch->GetFormID() : 0));
            if (!post) {
                a_why = "The hitching post is missing.";
                return nullptr;
            }
            const bool sameWs = horse->GetWorldspace() == a_player->GetWorldspace() && horse->Is3DLoaded();
            const float d = sameWs ? Dist2D(horse->GetPosition(), post->GetPosition()) : 1e9f;
            if (d > kPostReach) {
                if (Settings::Get().summonHorseToPost && d < kCallReach) {
                    horse->MoveTo(post);
                    auto p = post->GetPosition();
                    p.x += 120.0f;
                    horse->SetPosition(p, true);
                    Notify("Your horse trots over to the hitching post.");
                } else {
                    a_why = "Bring your horse to the hitching post (within 40 m) first.";
                    return nullptr;
                }
            }
            for (const auto& [id, ready] : gp.horseReady) {
                if (id == horse->GetFormID() && HoursNow() < ready) {
                    a_why = std::format("Your horse needs {:.0f} more hour{} of rest before another trip.", std::ceil(ready - HoursNow()), ready - HoursNow() > 1.0f ? "s" : "");
                    return nullptr;
                }
            }
            return horse;
        }

        void ShowPage();
        void ConfirmTrip(std::size_t a_index);
        void OnPickChoice(std::uint8_t a_button)
        {
            const auto first = g_page * kPerPage;
            const auto shown = std::min(kPerPage, g_options.size() - first);
            const bool more = first + shown < g_options.size();
            const bool back = g_page > 0;
            if (a_button < shown) {
                const auto idx = first + a_button;
                QueueMain([idx] { ConfirmTrip(idx); });
                return;
            }
            std::size_t b = shown;
            if (more && a_button == b) {
                ++g_page;
                QueueMain([] { ShowPage(); });
                return;
            }
            b += more;
            if (back && a_button == b) {
                --g_page;
                QueueMain([] { ShowPage(); });
            }
        }
        void ShowPage()
        {
            std::array<const char*, kPerPage + 3> btn{};
            std::size_t                         n = 0;
            const auto                          first = g_page * kPerPage;
            for (std::size_t i = first; i < g_options.size() && i < first + kPerPage; ++i) {
                btn[n++] = g_options[i].name.c_str();
            }
            if (first + n < g_options.size()) {
                btn[n++] = "More...";
            }
            if (g_page > 0) {
                btn[n++] = "Back";
            }
            btn[n++] = "Cancel";
            // The game reads buttons up to the first nullptr, so unused slots end the list.
            if (!RE::MessageBoxMenu::Create("Where to?", OnPickChoice, 0, 4, 10, btn[0], btn[1], btn[2], btn[3], btn[4], btn[5], btn[6], btn[7])) {
                logger::warn("Caravan: destination menu could not be shown");
            }
        }

        void Depart(std::size_t a_index);
        void OnConfirmChoice(std::uint8_t a_button)
        {
            const auto idx = g_choice;
            g_choice = -1;
            if (a_button == 0 && idx >= 0) {
                QueueMain([idx] { Depart(static_cast<std::size_t>(idx)); });
            }
        }
        void ConfirmTrip(std::size_t a_index)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto  dest = a_index < g_options.size() ? g_options[a_index].ref.get() : nullptr;
            if (!player || !dest) {
                return;
            }
            const auto need = FeedNeeded(player, dest.get());
            const auto have = FeedCount(player);
            const float cells = Dist2D(player->GetPosition(), dest->GetPosition()) / kCell;
            if (have < need) {
                Notify(std::format("{} is about {:.0f} cells away: your horse needs {} feed (wheat, carrots or apples) and you have {}.", g_options[a_index].name, cells, need, have));
                return;
            }
            g_choice = static_cast<std::int32_t>(a_index);
            const auto msg = std::format("Travel to {}?\nAbout {:.0f} cells: {} feed for your horse (you carry {}).\nThe camp packs up and comes with you.", g_options[a_index].name, cells,
                need, have);
            if (!RE::MessageBoxMenu::Create(msg.c_str(), OnConfirmChoice, 0, 4, 10, "Travel", "Cancel")) {
                g_choice = -1;
            }
        }

        // ---- 0.37.2 the hitching post: it hitches your horse. ----
        // Activate it: your last-ridden horse (or the one you came on) is brought to the post and waits there; activate again to let it go. It stays
        // until you take it (get on it, or walk off with it) or the post goes (taken down, packed up). A horse that is hitched is held at the
        // post: if it drifts more than 6 m away and you are not with it, it is put back by the post. No packages and no new records: only the
        // horse's position. The hitched horse and post are kept in the co-save ('HWH1') so a reload keeps it.
        struct HitchState
        {
            RE::FormID horse{ 0 };
            RE::FormID post{ 0 };
            std::uint8_t      putBacks{ 0 };  // 0.37.4: put-backs in the current window; a horse mod keeps walking it off if this climbs
            clock::time_point windowFrom{};
            clock::time_point ahlWaitAt{};    // 0.47.0: when A Horse's Life was last told to keep it waiting
            float             ahlWaitDay{ -1.0f };
        } g_hitch;
        constexpr float kHitchHold = 420.0f;  // 6 m
        void            UsePost();
        // 0.47.0 (GGMA-196 #1) A Horse's Life 2.2 (AHorsesLife.esl, its patches left off): its quest AHLQuestHorses (0x001) carries
        // AHLFunctions with Wait(Actor, Bool skipIdle) (WaitingForPlayer = waiting, a 48-hour timer that sends it home) and
        // Follow(Actor, Bool skipIdle) (WaitingForPlayer = following, the timer cleared). A hitched horse is told to Wait, so the mod's
        // follow package no longer walks it off the post (the old put-back loop); the order is renewed once a game day while it is
        // tied, so the 48-hour timer never sends it home. Mounting it, untying it, or the post going tells it to Follow again.
        // Without the mod nothing is called.
        RE::TESQuest* AHLQuest()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh && ::HW::Integrations::LookupModByName(dh, "AHorsesLife.esl") ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, 0x001, "AHorsesLife.esl") : nullptr;
        }
        bool AHLCall(const char* a_fn, RE::Actor* a_horse)
        {
            auto* q = AHLQuest();
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!q || !policy || !a_horse) {
                return false;
            }
            const auto handle = policy->GetHandleForObject(RE::TESQuest::FORMTYPE, q);
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!handle || handle == policy->EmptyHandle() || !vm->FindBoundObject(handle, "AHLFunctions", obj) || !obj) {
                logger::warn("Hitching post: A Horse's Life is loaded but its AHLFunctions script is not bound to AHLQuestHorses; {} not called", a_fn);
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto*      args = RE::MakeFunctionArguments(static_cast<RE::Actor*>(a_horse), true);
            const bool ok = vm->DispatchMethodCall(handle, "AHLFunctions", a_fn, args, cb);
            logger::info("Hitching post: A Horse's Life {}({:08X}) {}", a_fn, a_horse->GetFormID(), ok ? "called" : "could not be called");
            return ok;
        }
        float GameDays()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetDaysPassed() : 0.0f;
        }
        // the ground by the post (the land or a static top), so a hitched horse never floats or sinks after a redeploy
        // 0.48.0 (GGMA-197 #13): the side of the post away from the camp (the post stands at the foundation's stair foot, the camp on
        // its plinth behind it), on the land: a hit on the foundation or another camp piece is passed through
        RE::NiPoint3 HitchSpot(RE::TESObjectREFR* a_post)
        {
            const auto  pp = a_post->GetPosition();
            const float yaw = a_post->GetAngleZ();
            RE::NiPoint3 centre = pp;
            const auto&  c = g_camps[kNeutral];
            const bool   camp = c.active;
            if (camp) {
                centre = c.center;
            }
            RE::NiPoint3 best = pp;
            float        bestD = -1.0f;
            for (int k = 0; k < 4; ++k) {  // the post's own +x first (0.47.0), then its other sides
                const float a = yaw + static_cast<float>(k) * std::numbers::pi_v<float> * 0.5f;
                RE::NiPoint3 p{ pp.x + 110.0f * std::cos(a), pp.y - 110.0f * std::sin(a), pp.z };
                const float  d = std::hypot(p.x - centre.x, p.y - centre.y);
                if (!camp) {
                    best = p;
                    break;
                }
                if (d > bestD + 1.0f) {
                    bestD = d, best = p;
                }
            }
            const auto hits = Ground::CastDown(RE::NiPoint3{ best.x, best.y, pp.z + 200.0f }, 800.0f, 6);
            bool       landed = false;
            for (const auto& h : hits) {
                if (h.terrain) {
                    best.z = h.z, landed = true;
                    break;
                }
            }
            if (!landed) {
                for (const auto& h : hits) {
                    if (h.ref && h.ref != a_post->GetFormID() && !Arrange::IsFree(h.ref) && !Arrange::IsFoundationPart(h.ref)) {
                        best.z = h.z;
                        break;
                    }
                }
            }
            return best;
        }
        void HitchRelease(const char* a_why, bool a_follow = true)
        {
            if (g_hitch.horse) {
                logger::info("Hitching post: horse {:08X} released ({})", g_hitch.horse, a_why);
                if (auto* h = Ref(g_hitch.horse) ? Ref(g_hitch.horse)->As<RE::Actor>() : nullptr; h && !h->IsDead()) {
                    if (!(a_follow && AHLQuest() && AHLCall("Follow", h))) {
                        h->EvaluatePackage();  // 0.37.4: back to whatever the horse's own mod has it doing (follow, wait, graze, stable)
                    }
                }
            }
            g_hitch = HitchState{};
        }
        void UseHitch(RE::FormID a_post)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* post = Ref(a_post);
            if (!player || !post) {
                return;
            }
            const bool caravanPost = std::ranges::find(g_camps[kCaravan].objects, a_post) != g_camps[kCaravan].objects.end();
            if (g_hitch.horse && g_hitch.post == a_post) {
                if (caravanPost) {
                    UsePost();  // the Nomad's Caravan camp's own post: a hitched horse can set out for a stop
                    return;
                }
                HitchRelease("you let it go");
                Notify("You untie your horse. It is free to go; mount it when you are ready.");
                return;
            }
            if (player->IsOnMount()) {
                Notify("Get down first, then tie your horse to the post.");
                return;
            }
            HorseMath::Source src{};
            auto*             horse = FindHorse(player, &src);
            if (!horse) {
                HorseDump(player);  // 0.37.4: what it saw, for the log
                Notify("No horse of yours is close enough to hitch. Bring it near the post, or ride it once.");
                return;
            }
            logger::info("Hitching post {:08X}: horse {:08X} '{}' chosen: {}", a_post, horse->GetFormID(), horse->GetName(), HorseMath::Name(src));
            const bool sameWs = horse->GetWorldspace() == player->GetWorldspace();
            const float d = sameWs ? Dist2D(horse->GetPosition(), post->GetPosition()) : 1e9f;
            if (d > kCallReach) {
                logger::info("Hitching post: horse {:08X} is {:.0f} away (over {:.0f})", horse->GetFormID(), d, kCallReach);
                Notify("Your horse is too far away to hear you. Bring it closer to the post.");
                return;
            }
            if (d > kHitchHold) {  // call it over
                horse->MoveTo(post);
            }
            horse->SetPosition(HitchSpot(post), true);
            g_hitch = { horse->GetFormID(), a_post };
            if (AHLQuest()) {
                AHLCall("Wait", horse);
                g_hitch.ahlWaitAt = clock::now();
                g_hitch.ahlWaitDay = GameDays();
            }
            logger::info("Hitching post {:08X}: horse {:08X} hitched{}", a_post, g_hitch.horse, AHLQuest() ? " (A Horse's Life: told to wait)" : "");
            Notify("Your horse is hitched to the post. It waits here until you mount it.");
        }
        // held at the post; let go when you take it or the post is gone (called about once a second)
                // 0.55.9: automatically feed & rest owned horses (A Horse's Life + Health/Stamina restore) whenever near an active camp
        void CampHorseCareTick(RE::PlayerCharacter* a_player)
        {
            if (!a_player) {
                return;
            }
            const auto ws = a_player->GetWorldspace() ? a_player->GetWorldspace()->GetFormID() : 0;
            std::vector<RE::NiPoint3> campCenters;
            for (const auto& c : g_camps) {
                if (c.active && c.worldspace == ws) {
                    campCenters.push_back(c.center);
                }
            }
            if (campCenters.empty()) {
                return;
            }
            auto* pl = RE::ProcessLists::GetSingleton();
            if (!pl) {
                return;
            }
            static std::unordered_map<RE::FormID, clock::time_point> s_lastCare;
            const auto now = clock::now();
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* ahlQuest = dh ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, 0x001, "AHorsesLife.esl") : nullptr;  // AHLQuestHorses
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* pol = vm ? vm->GetObjectHandlePolicy() : nullptr;
            RE::BSTSmartPointer<RE::BSScript::Object> ahlObj;
            RE::VMHandle ahlHandle = 0;
            if (ahlQuest && pol) {
                ahlHandle = pol->GetHandleForObject(RE::TESQuest::FORMTYPE, ahlQuest);
                if (ahlHandle) {
                    vm->FindBoundObject(ahlHandle, "AHLFunctions", ahlObj);
                }
            }
            constexpr float kCareRadius = 1200.0f;
            pl->ForEachHighActor([&](RE::Actor* a_act) {
                if (!a_act || a_act->IsDead(false) || !HorseLike(a_act) || !PlayerHorse(a_act, a_player)) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto pos = a_act->GetPosition();
                bool nearCamp = false;
                for (const auto& cc : campCenters) {
                    if (Dist2D(pos, cc) <= kCareRadius) {
                        nearCamp = true;
                        break;
                    }
                }
                if (!nearCamp) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto fid = a_act->GetFormID();
                if (const auto it = s_lastCare.find(fid); it != s_lastCare.end() && now - it->second < 30s) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                s_lastCare[fid] = now;
                if (auto* avo = a_act->AsActorValueOwner()) {
                    avo->RestoreActorValue(RE::ActorValue::kHealth, 10000.0f);
                    avo->RestoreActorValue(RE::ActorValue::kStamina, 10000.0f);
                }
                if (ahlObj && ahlHandle && vm) {
                    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
                    auto* argsS = RE::MakeFunctionArguments(std::move(a_act), 100.0f, false, false);
                    vm->DispatchMethodCall(ahlHandle, "AHLFunctions", "ModSustenance", argsS, cb);
                    auto* argsM = RE::MakeFunctionArguments(std::move(a_act), 100.0f, false, false);
                    vm->DispatchMethodCall(ahlHandle, "AHLFunctions", "ModMood", argsM, cb);
                }
                logger::info("Horses: camp auto-care fed & rested {} ({:08X}) near camp{}", a_act->GetDisplayFullName(), fid, ahlObj ? " (AHL ModSustenance + ModMood)" : "");
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }

void HitchTick(RE::PlayerCharacter* a_player)
        {
            if (!g_hitch.horse) {
                return;
            }
            auto* horse = Ref(g_hitch.horse);
            auto* post = Ref(g_hitch.post);
            if (!horse || horse->IsDeleted() || (horse->As<RE::Actor>() && horse->As<RE::Actor>()->IsDead())) {
                HitchRelease("the horse is gone");
                return;
            }
            if (!post || post->IsDeleted() || post->IsDisabled()) {
                HitchRelease("the post is gone");  // taken down or the camp packed up: it is free again
                return;
            }
            if (auto* h = horse->As<RE::Actor>(); h && h->IsBeingRidden()) {
                HitchRelease("you mounted it");  // 0.47.0: at once, wherever it stands (A Horse's Life: told to follow again)
                return;
            }
            if (auto* h = horse->As<RE::Actor>(); h && AHLQuest() && GameDays() - g_hitch.ahlWaitDay >= 1.0f) {
                AHLCall("Wait", h);  // renewed once a game day, loaded or not: its 48-hour wait never runs out at the post
                g_hitch.ahlWaitDay = GameDays();
            }
            if (!horse->Is3DLoaded() || !post->Is3DLoaded() || horse->GetWorldspace() != post->GetWorldspace()) {
                return;
            }
            const float away = Dist2D(horse->GetPosition(), post->GetPosition());
            if (away <= kHitchHold) {
                return;
            }
            if (Dist2D(a_player->GetPosition(), horse->GetPosition()) < 350.0f) {
                HitchRelease("you took it");  // you are leading it
                return;
            }
            // 0.37.4: a horse mod's follow / wait package walks it off again and again: do not fight it, give it back
            if (clock::now() - g_hitch.windowFrom > std::chrono::seconds(90)) {
                g_hitch.windowFrom = clock::now();
                g_hitch.putBacks = 0;
            }
            if (++g_hitch.putBacks > 3) {
                HitchRelease("another mod keeps moving this horse (a follow or wait package): left to it");
                Notify("Your horse will not stay tied: another mod is moving it. It is free.");
                return;
            }
            const auto p = HitchSpot(post);  // 0.47.0: the post's own hitch spot on the ground (was 110 units east of it at the post's height)
            if (auto* h = horse->As<RE::Actor>()) {
                h->SetPosition(p, true);
                if (AHLQuest()) {
                    AHLCall("Wait", h);  // something moved it: tell its mod again that it waits here
                    g_hitch.ahlWaitDay = GameDays();
                }
            }
            logger::info("Hitching post: horse {:08X} put back by the post ({:.0f} away)", g_hitch.horse, away);
        }
        void UsePost()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || g_travel.pending) {
                return;
            }
            std::string why;
            if (!CanTravel(player, why)) {
                Notify(why);
                return;
            }
            g_options.clear();
            g_page = 0;
            auto* ws = player->GetWorldspace();
            for (const auto& st : kStops) {
                auto* r = Ref(st.ref);
                if (r && r->GetWorldspace() == ws && Dist2D(r->GetPosition(), player->GetPosition()) > 2.0f * kCell) {
                    g_options.push_back({ st.name, r->CreateRefHandle() });
                }
            }
            if (auto marker = player->GetInfoRuntimeData().playerMapMarker.get(); marker && marker->GetWorldspace() == ws) {
                const float water = ws ? ws->GetDefaultWaterHeight() : -1e9f;
                if (marker->GetPositionZ() > water + 16.0f && Dist2D(marker->GetPosition(), player->GetPosition()) > 2.0f * kCell) {
                    g_options.push_back({ "Your map marker", marker->CreateRefHandle() });
                } else if (marker->GetPositionZ() <= water + 16.0f) {
                    Notify("Your map marker is out on the water: the caravan can't go there.");
                }
            }
            if (g_options.empty()) {
                Notify("There's nowhere to travel to from here.");
                return;
            }
            ShowPage();
        }

        void Depart(std::size_t a_index)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto  dest = a_index < g_options.size() ? g_options[a_index].ref.get() : nullptr;
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (!player || !dest || !vm || g_travel.pending) {
                return;
            }
            std::string why;
            auto*       horse = CanTravel(player, why);
            if (!horse) {
                Notify(why);
                return;
            }
            const auto need = FeedNeeded(player, dest.get());
            if (FeedCount(player) < need) {
                Notify("You don't have enough feed for your horse.");
                return;
            }
            Travel t;
            std::int32_t left = need;
            auto inv = player->GetInventoryCounts([](RE::TESBoundObject& a_o) { return IsFeed(&a_o); });
            std::vector<RE::TESBoundObject*> order(f.feed.begin(), f.feed.end());  // wheat first, then carrots, apples, anything else
            for (const auto& [obj, cnt] : inv) {
                if (std::ranges::find(order, obj) == order.end()) {
                    order.push_back(obj);
                }
            }
            for (auto* obj : order) {
                const auto it = inv.find(obj);
                if (left <= 0 || it == inv.end() || it->second <= 0) {
                    continue;
                }
                const auto n = std::min(left, it->second);
                player->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                t.fed.emplace_back(obj, n);
                left -= n;
            }
            t.pending = true;
            t.dest = g_options[a_index].name;
            t.from = player->GetPosition();
            t.fromWs = player->GetWorldspace() ? player->GetWorldspace()->GetFormID() : 0;
            t.startHours = HoursNow();
            t.at = clock::now();
            t.horse = horse->GetFormID();
            g_travel = std::move(t);
            PackUp(kCaravan, true);
            Notify(std::format("You hitch up and set out for {}.", g_travel.dest));
            logger::info("Caravan: travel to {} ({:08X}), {} feed, horse {:08X}", g_travel.dest, dest->GetFormID(), need, g_travel.horse);
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* args = RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(dest.get()));
            if (!vm->DispatchStaticCall("Game"sv, "FastTravel"sv, args, cb)) {
                logger::warn("Caravan: Game.FastTravel could not be called");
            }
        }

        // Called every second: the trip ends when you're somewhere else (or never started).
        void TravelUpkeep(RE::PlayerCharacter* a_player)
        {
            if (!g_travel.pending) {
                return;
            }
            auto*      ws = a_player->GetWorldspace();
            const bool moved = (ws ? ws->GetFormID() : 0) != g_travel.fromWs || Dist2D(a_player->GetPosition(), g_travel.from) > 2.0f * kCell;
            if (moved) {
                auto&       s = Settings::Get();
                const float hours = std::max(HoursNow() - g_travel.startHours, 0.0f);
                std::erase_if(gp.horseReady, [&](const auto& p) { return p.first == g_travel.horse || HoursNow() >= p.second; });
                gp.horseReady.emplace_back(g_travel.horse, HoursNow() + s.horseCooldownHours);
                std::string tired;
                if (SurvivalOn() && s.travelFatigue > 0.0f) {
                    const float maxv = f.survExhMax ? f.survExhMax->value : 1000.0f;
                    f.survExh->value = std::min(f.survExh->value + s.travelFatigue * hours, maxv);
                    tired = " The road has tired you.";
                } else if (!SurvivalOn() && s.roadWearyHours > 0.0f && f.roadWeary) {
                    if (!a_player->HasSpell(f.roadWeary)) {
                        a_player->AddSpell(f.roadWeary);
                    }
                    gp.roadWearyExpires = HoursNow() + s.roadWearyHours;
                    tired = " You're Road-Weary for a few hours.";
                }
                Notify(std::format("You reach {} after {:.0f} hours on the road.{}", g_travel.dest, hours, tired));
                Sites::OnCaravanTrip();
                logger::info("Caravan: arrived at {} after {:.1f} h (survival {})", g_travel.dest, hours, SurvivalOn());
                g_travel = Travel{};
                return;
            }
            if (clock::now() - g_travel.at > 45s) {
                // Fast travel didn't happen (a quest or the area blocks it): give the feed back.
                for (const auto& [obj, n] : g_travel.fed) {
                    a_player->AddObjectToContainer(obj, nullptr, n, nullptr);
                }
                Notify("The caravan couldn't set out from here. Your feed is back in your pack; drop the bundle to make camp again.");
                logger::info("Caravan: no travel after 45 s; feed returned");
                g_travel = Travel{};
            }
        }

        // ---- 0.40.0 Route Planning Table ----
        // A camp piece (Crafting stations I, rank II): the vanilla war-room table and its campaign map (HW_RouteTable 0xE6E, the map
        // HW_RouteTableMap 0xE6F laid on it as an extra; both say "Plan route"). Activating it with your own horse nearby opens the
        // world map with fast travel allowed, Survival Mode included, for that one map; your horse comes along, the trip eats horse
        // feed (one per fRouteCellsPerFeed cells, at least 1) and the travel time passes as for any fast travel.
        // Survival: the engine's fast travel is blocked in Survival Mode by Survival Mode Improved (SurvivalModeImproved.dll,
        // bDisableFastTravel): its MenuOpenCloseEvent sink calls the Papyrus native Game.EnableFastTravel(false) when the map opens
        // and EnableFastTravel(true) when it closes. While a route is planned, the map open again with fast travel off is switched back
        // on every frame (after SMI's sink has run), and nothing else is touched: on close SMI re-enables it as always, and the next map
        // opened any other way is blocked again. A quest that has fast travel off (IsFastTravelEnabled false before the map) is respected.
        //   Game.EnableFastTravel native: RELOCATION_ID(54946, 55563) (void*, void*, void*, bool), as SMI calls it.
        //   Game.IsFastTravelEnabled native: RELOCATION_ID(54848, 55481), bool().
        namespace FastTravel
        {
            bool Enabled()
            {
                using func_t = bool (*)();
                static REL::Relocation<func_t> fn{ RELOCATION_ID(54848, 55481) };
                return fn();
            }
            void Enable(bool a_on)
            {
                using func_t = void (*)(void*, void*, void*, bool);
                static REL::Relocation<func_t> fn{ RELOCATION_ID(54946, 55563) };
                fn(nullptr, nullptr, nullptr, a_on);
            }
        }
        struct Route
        {
            bool              armed{ false };
            bool              mapSeen{ false };
            bool              loading{ false };   // a loading screen came after the map: travelling
            bool              switched{ false };  // fast travel had to be switched on while the map was open
            clock::time_point at{}, closedAt{};
            RE::NiPoint3      from{};
            RE::FormID        fromWs{ 0 };
            float             startHours{ 0.0f };
            RE::FormID        horse{ 0 };
            std::int32_t      feedHad{ 0 };
        };
        Route g_route;  // not saved: a trip is over within seconds (a load forgets it; fast travel is never left changed)

        RE::Actor* RouteHorse(RE::PlayerCharacter* a_player, std::string& a_why)
        {
            if (a_player->IsInCombat() || HostileNear(a_player, 2100.0f)) {
                a_why = "Not with enemies this close.";
                return nullptr;
            }
            auto* race = a_player->GetRace();
            if (race && (race == f.werewolf || race == f.vampireLord)) {
                a_why = "Not in this form. The horse won't have you.";
                return nullptr;
            }
            if (a_player->IsOnMount()) {
                a_why = "Get down from your horse to plan a route.";
                return nullptr;
            }
            auto* horse = OwnedHorse(a_player);
            if (!horse || horse->IsDead()) {
                a_why = "You need a horse of your own nearby to travel.";
                return nullptr;
            }
            const bool  sameWs = horse->GetWorldspace() == a_player->GetWorldspace() && horse->Is3DLoaded();
            const float d = sameWs ? Dist2D(horse->GetPosition(), a_player->GetPosition()) : 1e9f;
            if (d > kCallReach) {
                a_why = "Bring your horse closer (within about 100 m) first.";
                return nullptr;
            }
            for (const auto& [id, ready] : gp.horseReady) {
                if (id == horse->GetFormID() && HoursNow() < ready) {
                    a_why = std::format("Your horse needs {:.0f} more hour{} of rest before another trip.", std::ceil(ready - HoursNow()), ready - HoursNow() > 1.0f ? "s" : "");
                    return nullptr;
                }
            }
            return horse;
        }
        // 0.48.0 (GGMA-197 #11): a trip is provisioned from the camp's storage first (Horsefeed, A Horse's Life's feed sacks and the foods
        // its horses eat), then from your pack (Horsefeed and feed sacks only: your own food stays yours). It eats one feed per
        // fRouteCellsPerFeed exterior cells (6; another worldspace counts as 12 cells), at least one, scaled by A Horse's Life's needs rate
        // (GLOB AHLNeedsRate 0x28F: 5 is its default and counts as x1) when that mod is installed.
        std::int32_t PackFeed(RE::PlayerCharacter* a_p)
        {
            std::int32_t n = 0;
            for (const auto& [obj, k] : a_p->GetInventoryCounts([](RE::TESBoundObject& a_o) { return Arrange::IsHorseFeedItem(&a_o) && a_o.Is(RE::FormType::Misc); })) {
                n += std::max(0, k);
            }
            return n;
        }
        float AhlRate()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* g = dh && ::HW::Integrations::LookupModByName(dh, "AHorsesLife.esl") ? ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, 0x28F, "AHorsesLife.esl") : nullptr;
            return g ? std::clamp(g->value / 5.0f, 0.2f, 5.0f) : 1.0f;
        }
        std::int32_t TripFeedNeed(float a_cells)
        {
            const float per = std::max(1.0f, Settings::Get().routeCellsPerFeed);
            return std::max(1, static_cast<std::int32_t>(std::ceil(a_cells / per * AhlRate() - 0.01f)));
        }
        void UseRouteTable()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto& s = Settings::Get();
            if (!player || g_route.armed) {
                return;
            }
            if (!s.routeTable) {
                Notify("The Route Planning Table is switched off (bRouteTable=0).");
                return;
            }
            std::string why;
            auto*       horse = RouteHorse(player, why);
            if (!horse) {
                Notify(why);
                return;
            }
            // 0.43.0 (Renzo): a trip eats Horsefeed (cooked at any cooking pot from vegetables and fruit); none, no trip.
            // 0.48.0 (GGMA-197 #11): the camp's storage counts first (and A Horse's Life's feed)
            auto*      hf = Arrange::Horsefeed();
            const auto stored = Arrange::CampFeedCount(Arrange::OwnerId('C', "4"));
            const auto carried = PackFeed(player);
            const auto feed = stored + carried;
            if (feed <= 0) {
                Notify(hf ? "You have no horse feed, in your pack or in camp storage. Cook Horsefeed at a cooking pot from vegetables or fruit." : "Horsefeed is missing from Hearthward.esp: no trips.");
                Sounds::Play(Sounds::Cue::Fail);
                logger::info("Route table: refused, no horse feed (Horsefeed form {}; camp storage 0, pack 0)", hf ? "found" : "MISSING");
                return;
            }
            if (!FastTravel::Enabled()) {
                Notify("Fast travel is blocked here right now.");
                logger::info("Route table: fast travel is off before the map (a quest or a mod); not overriding it");
                return;
            }
            auto* ws = player->GetWorldspace();
            g_route = Route{};
            g_route.armed = true;
            g_route.at = clock::now();
            g_route.from = player->GetPosition();
            g_route.fromWs = ws ? ws->GetFormID() : 0;
            g_route.startHours = HoursNow();
            g_route.horse = horse->GetFormID();
            g_route.feedHad = feed;
            Notify(std::format("Plan your route: pick a destination on the map. Your horse eats one feed per {:.0f} cells of road{} ({} in camp storage, {} in your pack){}.",
                std::max(1.0f, s.routeCellsPerFeed) / AhlRate(), AhlRate() != 1.0f ? " (A Horse's Life's needs rate)" : "", stored, carried,
                g_camps[kNeutral].active ? ", and you break camp as you leave" : ""));
            logger::info("Route table: armed (horse {:08X} '{}', feed {} in camp storage + {} in the pack, {:.0f} cells per feed x{:.2f} AHL rate, survival {}, SMI {})",
                horse->GetFormID(), horse->GetName(), stored, carried, s.routeCellsPerFeed, AhlRate(), SurvivalOn(), ::HW::Integrations::DllLoaded(L"SurvivalModeImproved.dll"));
            if (auto* q = RE::UIMessageQueue::GetSingleton()) {
                q->AddMessage(RE::MapMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
            }
        }
        void RouteArrive(RE::PlayerCharacter* a_player)
        {
            auto&      s = Settings::Get();
            auto*      ws = a_player->GetWorldspace();
            const bool sameWs = (ws ? ws->GetFormID() : 0) == g_route.fromWs;
            const float cells = sameWs ? Dist2D(a_player->GetPosition(), g_route.from) / kCell : 12.0f;  // another worldspace: a long trip
            // 0.48.0 (GGMA-197 #11): feed for the trip's length (A Horse's Life's needs rate too), from the camp's storage first
            // (before the camp is broken below), then your pack
            const std::int32_t need = TripFeedNeed(cells);
            std::int32_t       left = need;
            std::string        what;
            left -= Arrange::TakeCampFeed(Arrange::OwnerId('C', "4"), left, what);
            if (left > 0) {
                std::vector<RE::TESBoundObject*> kinds;
                if (auto* hf = Arrange::Horsefeed()) {
                    kinds.push_back(hf);
                }
                for (const auto& [obj, k] : a_player->GetInventoryCounts([](RE::TESBoundObject& a_o) { return Arrange::IsHorseFeedItem(&a_o) && a_o.Is(RE::FormType::Misc); })) {
                    if (k > 0 && std::ranges::find(kinds, obj) == kinds.end()) {
                        kinds.push_back(obj);
                    }
                }
                for (auto* obj : kinds) {
                    const auto have = left > 0 ? a_player->GetItemCount(obj) : 0;
                    const auto k = std::min(have, left);
                    if (k > 0) {
                        a_player->RemoveItem(obj, k, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                        left -= k;
                        what += std::format("{}{} {} (pack)", what.empty() ? "" : ", ", k, obj->GetName());
                    }
                }
            }
            // 0.43.0 (Renzo): the camp you rode away from is broken down (its bundle back in your pack, its ground and clutter restored)
            std::string broke;
            for (std::int32_t k = 0; k < kKinds; ++k) {
                auto& c = g_camps[k];
                if (!c.active || (c.worldspace && c.worldspace != g_route.fromWs) || Dist2D(c.center, g_route.from) > 8000.0f) {
                    continue;
                }
                logger::info("Route table: breaking down the {} left behind at ({:.0f},{:.0f})", kDefs[k].id, c.center.x, c.center.y);
                PackUp(k, true);
                broke = k == kNeutral ? " You broke camp before you rode out." : std::format(" You packed up the {} before you rode out.", kDefs[k].name);
            }
            const bool short_ = left > 0;
            // your horse comes along (the engine brings a horse you ride; one standing nearby is moved to you)
            auto* horse = RE::TESForm::LookupByID<RE::Actor>(g_route.horse);
            bool  moved = false;
            if (horse && !horse->IsDead()) {
                const bool close = horse->GetWorldspace() == ws && horse->Is3DLoaded() && Dist2D(horse->GetPosition(), a_player->GetPosition()) < 2000.0f;
                if (!close) {
                    horse->MoveTo(a_player);
                    auto p = a_player->GetPosition();
                    p.x += 150.0f;
                    horse->SetPosition(p, true);
                    moved = true;
                }
            }
            const float hours = std::max(HoursNow() - g_route.startHours, 0.0f);
            std::erase_if(gp.horseReady, [&](const auto& p) { return p.first == g_route.horse || HoursNow() >= p.second; });
            gp.horseReady.emplace_back(g_route.horse, HoursNow() + s.horseCooldownHours * (short_ ? 2.0f : 1.0f));
            std::string tired;
            if (SurvivalOn() && s.travelFatigue > 0.0f) {
                const float maxv = f.survExhMax ? f.survExhMax->value : 1000.0f;
                f.survExh->value = std::min(f.survExh->value + s.travelFatigue * hours, maxv);
                tired = " The road has tired you.";
            } else if (!SurvivalOn() && s.roadWearyHours > 0.0f && f.roadWeary) {
                if (!a_player->HasSpell(f.roadWeary)) {
                    a_player->AddSpell(f.roadWeary);
                }
                gp.roadWearyExpires = HoursNow() + s.roadWearyHours;
                tired = " You're Road-Weary for a few hours.";
            }
            const auto ate = need - left;
            Notify(std::format("You arrive after {:.0f} hours on the road. Your horse ate {} feed{}{}.{}{}", hours, ate, what.empty() ? "" : std::format(" ({})", what),
                short_ ? std::format(", {} short: it needs twice the rest", left) : "", broke, tired));
            Sites::OnCaravanTrip();
            logger::info("Route table: arrived after {:.1f} h, {:.1f} cells, {} of {} feed eaten ({}), horse {:08X} {}, fast travel switched on {}, survival {}", hours, cells,
                ate, need, what.empty() ? "none" : what, g_route.horse, moved ? "moved to you" : "came along", g_route.switched, SurvivalOn());
            g_route = Route{};
        }
        // The map pauses the game, so the per-frame tick does not run while it is open: the map's opening (MenuOpenCloseEvent) starts
        // a short chain of SKSE tasks (they run every frame, menus open or not) that switch fast travel back on after Survival Mode
        // Improved's own sink has switched it off, whichever sink runs first.
        std::atomic<bool> g_routeMapOpen{ false };
        void RoutePump(int a_left)
        {
            if (!g_route.armed || !g_routeMapOpen.load()) {
                return;
            }
            g_route.mapSeen = true;
            if (!FastTravel::Enabled()) {
                FastTravel::Enable(true);
                if (!g_route.switched) {
                    g_route.switched = true;
                    logger::info("Route table: fast travel switched on for this map (it was switched off as the map opened)");
                }
            }
            if (a_left > 0) {
                SKSE::GetTaskInterface()->AddTask([a_left] { RoutePump(a_left - 1); });
            }
        }
        class RouteMenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            static RouteMenuSink* Get()
            {
                static RouteMenuSink s;
                return &s;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_e && a_e->menuName == RE::MapMenu::MENU_NAME) {
                    g_routeMapOpen = a_e->opening;
                    if (a_e->opening) {
                        SKSE::GetTaskInterface()->AddTask([] { RoutePump(20); });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // every frame while a route is planned
        void RouteFrame(RE::PlayerCharacter* a_player)
        {
            if (!g_route.armed || !a_player) {
                return;
            }
            auto*      ui = RE::UI::GetSingleton();
            const auto now = clock::now();
            if (!ui) {
                return;
            }
            if (ui->IsMenuOpen(RE::MapMenu::MENU_NAME)) {
                g_route.mapSeen = true;
                g_route.closedAt = {};
                if (!FastTravel::Enabled()) {  // Survival Mode Improved switched it off as the map opened: on again, for this map only
                    FastTravel::Enable(true);
                    if (!g_route.switched) {
                        g_route.switched = true;
                        logger::info("Route table: fast travel switched on for this map (it was switched off as the map opened)");
                    }
                }
                return;
            }
            if (!g_route.mapSeen) {
                if (now - g_route.at > 5s) {
                    logger::warn("Route table: the map did not open");
                    g_route = Route{};
                }
                return;
            }
            if (g_route.closedAt == clock::time_point{}) {
                g_route.closedAt = now;
            }
            if (ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {
                g_route.loading = true;
                return;
            }
            auto*      ws = a_player->GetWorldspace();
            const bool moved = (ws ? ws->GetFormID() : 0) != g_route.fromWs || Dist2D(a_player->GetPosition(), g_route.from) > 1000.0f;
            if (moved && a_player->Is3DLoaded()) {
                RouteArrive(a_player);
                return;
            }
            if (now - g_route.closedAt > (g_route.loading ? 60s : 4s)) {
                Notify("You fold the map away. No route taken; nothing spent.");
                logger::info("Route table: map closed without travelling");
                g_route = Route{};
            }
        }

        // ---- per frame ----
        void LockPieces(Camp& a_c)
        {
            if (!Settings::Get().lockObjects) {
                return;
            }
            for (const auto id : a_c.objects) {
                auto* ref = Ref(id);
                auto* obj = ref ? ref->Get3D() : nullptr;
                if (!obj) {
                    continue;
                }
                auto& seen = a_c.locked[id];
                if (seen != obj) {
                    seen = obj;
                    ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
                }
            }
        }

        // 0.37.1: the three hides a camp from 0.36.2 to 0.37.0 laid by default are taken away (rugs are crafted now). Only refs the
        // layout placed (c.objects) go; a rug you crafted is one of Arrange's built pieces and is never touched.
        std::int32_t PurgeStarterFloors()
        {
            auto&        c = g_camps[kNeutral];
            const auto&  d = kDefs[kNeutral];
            std::int32_t n = 0;
            for (std::size_t k = c.objects.size(); k-- > 0;) {
                if (k >= c.items.size() || c.items[k] >= d.count || !IsStarterFloor(d.pieces[c.items[k]].it)) {
                    continue;
                }
                if (auto* r = Ref(c.objects[k])) {
                    r->Disable();
                    r->SetDelete(true);
                }
                c.objects.erase(c.objects.begin() + static_cast<std::ptrdiff_t>(k));
                c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(k));
                ++n;
            }
            if (n > 0) {
                logger::info("Camp: {} default hide rug(s) taken away (rugs are crafted at the bench since 0.37.1)", n);
            }
            return n;
        }
        void FireUpkeep(std::int32_t a_kind)
        {
            auto& c = g_camps[a_kind];
            auto* camp = CampfireBase();
            if (!camp) {
                return;
            }
            if (!c.campfireRef) {
                c.campfireRef = PieceRef(a_kind, camp->GetFormID());
                c.ageOut = false;
            }
            auto* ref = Ref(c.campfireRef);
            if (ref && !ref->IsDeleted() && !ref->IsDisabled()) {
                if (ref->Is3DLoaded()) {
                    const auto now = clock::now();
                    const auto seen = g_fireSeen.try_emplace(ref->GetFormID(), now).first->second;
                    if (now - seen > 2500ms) {
                        // lit once after placement; later only if it burned out on its own (stage 0 ash or 1 embers). A fire you
                        // put out yourself (stage 3, fuel kept) stays out.
                        // 0.45.0 (bug 2): only with bAutoLightCampfire=1. By default a new camp's fire is laid cold (Campfire's own
                        // unlit, unfuelled fire): activating it opens Campfire's fire-lighting (tinder, kindling, fuel from your pack).
                        // A fire that was burning when Hearthward laid it again (moved, or lifted onto a new foundation) is lit again.
                        static std::unordered_map<RE::FormID, clock::time_point> s_relit;
                        const bool auto_ = Settings::Get().autoLightCampfire;
                        const bool first = !g_fireLit.contains(ref->GetFormID());
                        const bool carry = first && g_fireRelight.erase(a_kind) > 0;
                        bool       restored = false;
                        if (first && g_savedFire[a_kind].active) {  // 0.55.7: restore active campfire from before breakdown/move
                            const float remHours = CampfireState::RemainingAtSetup(g_savedFire[a_kind].burnEndDays, CampfireNowDays());
                            if (remHours > CampfireState::kMinActiveHours) {
                                g_fireLit.insert(ref->GetFormID());
                                s_relit[ref->GetFormID()] = now;
                                const bool ok = CampfireRestore(ref, g_savedFire[a_kind], remHours);
                                logger::info("{}: restored active campfire {:08X} (size {}, {:.1f} h left; {})", kDefs[a_kind].id, ref->GetFormID(), g_savedFire[a_kind].size, remHours,
                                    ok ? "SetFuel and LightFire sent" : "script or forms not found");
                                restored = true;
                            } else {
                                g_savedFire[a_kind] = SavedFire{};
                                logger::info("{}: saved campfire burned out while packed up ({:.1f} h past end)", kDefs[a_kind].id, -remHours);
                            }
                        }
                        if (!restored) {
                            const auto stage = first ? -1 : CampfireStage(ref);
                            const bool burnt = auto_ && !first && (stage == 0 || stage == 1) && now - s_relit[ref->GetFormID()] > 30s;
                            if (first && !auto_ && !carry) {
                                g_fireLit.insert(ref->GetFormID());
                                logger::info("{}: camp fire {:08X} laid cold (bAutoLightCampfire=0); Campfire lights it when you activate it", kDefs[a_kind].id, ref->GetFormID());
                            } else if (first || burnt) {
                                g_fireLit.insert(ref->GetFormID());
                                s_relit[ref->GetFormID()] = now;
                                logger::info("{}: lighting the camp fire {:08X} ({}{})", kDefs[a_kind].id, ref->GetFormID(), CampfireLight(ref) ? "SetFuel and LightFire sent" : "script or forms not found",
                                    carry ? ", it was burning before it was laid again" : first ? "" : ", it had burnt out");
                            } else if (!first) {
                                SnapshotCampfire(a_kind, ref);  // keep live campfire snapshot fresh for breakdown/remote breakdown
                            }
                        }
                    }
                }
                if (!c.ageOut && DisableCampfireAgeOut(ref)) {
                    c.ageOut = true;
                    logger::info("{}: campfire {:08X} will not age out", kDefs[a_kind].id, ref->GetFormID());
                }
                return;
            }
            // 0.42.0: indoors, only with you in the camp's cell (a fresh fire is placed at you, then moved to the camp's spot)
            if (IsInteriorPlace(c.worldspace)) {
                auto* p = RE::PlayerCharacter::GetSingleton();
                if (!p || PlaceOf(p).id != c.worldspace) {
                    return;
                }
            }
            // Gone (Campfire removed it): put a fresh one back.
            for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
                if (c.objects[k] == c.campfireRef) {
                    const auto item = c.items[k];
                    c.objects.erase(c.objects.begin() + static_cast<std::ptrdiff_t>(k));
                    c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(k));
                    c.campfireRef = 0;
                    bool resolved = false;
                    if (PlacePiece(a_kind, item, resolved)) {
                        logger::info("{}: the camp fire was gone; placed a new one", kDefs[a_kind].id);
                    }
                    break;
                }
            }
        }

        // 0.37.0: the basic camp's pieces up (or down) onto a new foundation's top. The fire is Campfire's: it is taken down
        // and laid again at the new height (as FireUpkeep lays a fresh one), so its flames and light come with it.
        // 0.37.3: the basic camp's levelled and cleared disk follow its foundation's radius
        float FlatR(std::int32_t a_kind)
        {
            float flat = 0.0f, clear = 0.0f;
            if (a_kind == kNeutral) {
                Arrange::FoundationFit(Arrange::OwnerId('C', "4"), flat, clear);
            }
            return std::max(kDefs[a_kind].flatRadius, flat);
        }
        float ClearR(std::int32_t a_kind)
        {
            float flat = 0.0f, clear = 0.0f;
            if (a_kind == kNeutral) {
                Arrange::FoundationFit(Arrange::OwnerId('C', "4"), flat, clear);
            }
            return std::max(kDefs[a_kind].clearRadius, clear);
        }
        std::int32_t LiftNeutral(float a_delta)
        {
            auto&        c = g_camps[kNeutral];
            std::int32_t n = 0;
            if (!c.active || std::abs(a_delta) < 0.5f) {
                return 0;
            }
            std::size_t fireAt = c.objects.size();
            for (std::size_t k = 0; k < c.objects.size(); ++k) {
                auto* r = Ref(c.objects[k]);
                if (!r || r->IsDeleted()) {
                    continue;
                }
                if (c.objects[k] == c.campfireRef) {
                    fireAt = k;
                    continue;
                }
                if (f.trophyRack && r->GetBaseObject() == f.trophyRack) {
                    continue;  // 0.53.0: the Hunter's Totem stands on the ground outside the foundation (Arrange::SettleTotem)
                }
                auto pos = r->GetPosition();
                pos.z += a_delta;
                r->SetPosition(pos);
                ++n;
            }
            if (fireAt < c.objects.size() && fireAt < c.items.size()) {
                const auto id = c.objects[fireAt];
                const auto item = c.items[fireAt];
                if (auto* fire = Ref(id)) {
                    NoteBurning(kNeutral, fire);
                    if (CampfireTakeDown(fire)) {
                        g_fireCleanup.push_back({ id, clock::now() + 5s });
                    } else {
                        fire->Disable();
                        fire->SetDelete(true);
                    }
                }
                c.objects.erase(c.objects.begin() + static_cast<std::ptrdiff_t>(fireAt));
                c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(fireAt));
                c.campfireRef = 0;
                bool resolved = false;
                if (PlacePiece(kNeutral, item, resolved)) {
                    ++n;
                }
            }
            logger::info("Camp: {} basic camp piece(s) moved {:.0f} units {} onto the foundation", n, std::abs(a_delta), a_delta > 0 ? "up" : "down");
            return n;
        }

        // 0.46.0 the cold fire without Campfire: the flames piece of the basic camp, if it stands
        std::int32_t FlameIndex()
        {
            const auto& d = kDefs[kNeutral];
            for (std::uint32_t i = 0; i < d.count; ++i) {
                if (IsFlameFx(d.pieces[i].it)) {
                    return static_cast<std::int32_t>(i);
                }
            }
            return -1;
        }
        bool FlamesStand()
        {
            const auto& c = g_camps[kNeutral];
            const auto  fx = FlameIndex();
            for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
                if (static_cast<std::int32_t>(c.items[k]) == fx) {
                    if (auto* r = Ref(c.objects[k]); r && !r->IsDeleted()) {
                        return true;
                    }
                }
            }
            return false;
        }
        bool VanillaFireColdImpl() { return g_camps[kNeutral].active && !CampfireBase() && FlameIndex() >= 0 && !FlamesStand(); }
        bool LightVanillaFireImpl()
        {
            auto& c = g_camps[kNeutral];
            auto* p = RE::PlayerCharacter::GetSingleton();
            auto* fw = RE::TESForm::LookupByID<RE::TESBoundObject>(0x06F993);  // Firewood01
            if (!p || !fw || !VanillaFireColdImpl()) {
                return false;
            }
            auto       from = "camp storage";
            const auto owner = Arrange::OwnerId('C', "4");
            if (Arrange::TakeFromCampStores(owner, fw, 1) < 1) {
                if (CountItem(p, fw) < 1) {
                    Notify("You need 1 Firewood to light the fire (none in camp storage or your pack).");
                    logger::info("Camp: the cold fire was not lit: no firewood");
                    return false;
                }
                p->RemoveItem(fw, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                from = "your pack";
            }
            bool       resolved = false;
            const auto id = PlacePiece(kNeutral, static_cast<std::uint32_t>(FlameIndex()), resolved);
            // the flames sit on the fire's own stones (the camp may have been lifted onto a foundation since)
            for (std::size_t k = 0; id && k < c.objects.size() && k < c.items.size(); ++k) {
                const auto& it = kDefs[kNeutral].pieces[c.items[k]].it;
                if (it.editorID && std::string_view(it.editorID) == "Campfire01Off") {
                    if (auto* stones = Ref(c.objects[k]); stones && Ref(id)) {
                        auto pos = stones->GetPosition();
                        pos.z += 10.0f;
                        Ref(id)->SetPosition(pos);
                    }
                    break;
                }
            }
            logger::info("Camp: the cold fire lit ({:08X}), 1 Firewood from {}", id, from);
            if (!id) {
                p->AddObjectToContainer(fw, nullptr, 1, nullptr);
                return false;
            }
            Notify(std::format("You light the fire (1 Firewood from {}).", from));
            return true;
        }

        std::int32_t CampAt(RE::PlayerCharacter* a_player)
        {
            const auto ws = PlaceOf(a_player);  // 0.42.0: the cell indoors
            if (!ws) {
                return -1;
            }
            const float r = Settings::Units(Settings::Get().campRadiusMeters);
            for (std::int32_t k = 0; k < kKinds; ++k) {
                const auto& c = g_camps[k];
                if (c.active && c.worldspace == ws->GetFormID() && Dist2D(a_player->GetPosition(), c.center) < r) {
                    return k;
                }
            }
            return -1;
        }

        // 0.33.1: style features come from placed add-on pieces at the one camp or a founded base, not from a camp identity.
        bool AtHome(RE::PlayerCharacter* a_player)
        {
            if (!a_player) {
                return false;
            }
            if (CampAt(a_player) >= 0) {
                return true;
            }
            const auto ws = PlaceOf(a_player);
            return ws && Sites::BaseWithin(ws->GetFormID(), a_player->GetPosition(), 0.0f);
        }
        bool AddonNear(const RE::NiPoint3& a_c, float a_r, RE::TESBoundObject* a_base)
        {
            if (!a_base) {
                return false;
            }
            for (const auto id : Arrange::FreeRefsWithin(a_c, a_r)) {
                auto* ref = Ref(id);
                if (ref && !ref->IsDisabled() && !ref->IsDeleted() && ref->GetBaseObject() == a_base) {
                    return true;
                }
            }
            return false;
        }
        bool AddonStandingOf(RE::TESBoundObject* a_base)
        {
            if (!a_base) {
                return false;
            }
            const float r = Settings::Units(Settings::Get().campRadiusMeters);
            for (std::int32_t k = 0; k < kKinds; ++k) {
                const auto& c = g_camps[k];
                if (!c.active) {
                    continue;
                }
                if (AddonNear(c.center, r, a_base)) {
                    return true;
                }
                for (const auto id : c.objects) {
                    auto* ref = Ref(id);
                    if (ref && !ref->IsDisabled() && !ref->IsDeleted() && ref->GetBaseObject() == a_base) {
                        return true;
                    }
                }
            }
            return Sites::AddonStandingInBases(a_base->GetFormID());
        }
        RE::TESBoundObject* SkyrimBound(RE::FormID a_id)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? AsBound(::HW::Integrations::LookupForm(dh, a_id, "Skyrim.esm"sv)) : nullptr;
        }

        // ---- 0.53.0 the retired Trophy Board's hanging hides (0.37.2-0.52.x): an older save's come down once ----
        void OldHidesTick()
        {
            for (const auto id : std::exchange(g_oldHides, {})) {
                if (auto* r = Ref(id); r && !r->IsDeleted()) {
                    r->Disable();
                    r->SetDelete(true);
                }
            }
        }
        bool HunterAddonOn()
        {
            return AddonStandingOf(f.hunterChest) || AddonStandingOf(f.fletch) || AddonStandingOf(f.rack) ||
                   AddonStandingOf(SkyrimBound(0x08E5E1)) || AddonStandingOf(SkyrimBound(0x0D928D));  // Cat's Eye totem (or the old plaque)
        }
        bool WarAddonOn() { return AddonStandingOf(f.dummy) || AddonStandingOf(f.warRack) || g_camps[kWar].active; }
        bool RoostAddonOn() { return AddonStandingOf(f.chalice) || g_camps[kRoost].active; }
        bool CaravanAddonOn() { return AddonStandingOf(f.hitch) || AddonStandingOf(f.trunk) || g_camps[kCaravan].active; }
        bool ArcaneAddonOn()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* altar = dh ? AsBound(::HW::Integrations::LookupForm(dh, 0x0289DA, "Skyrim.esm"sv)) : nullptr;
            auto* ench = dh ? AsBound(::HW::Integrations::LookupForm(dh, 0x0BAD0D, "Skyrim.esm"sv)) : nullptr;
            return AddonStandingOf(altar) || AddonStandingOf(ench);
        }
        bool NearPlacedTent(RE::PlayerCharacter* a_player)
        {
            if (!a_player) {
                return false;
            }
            static constexpr RE::FormID kTents[] = { 0x0800E2, 0x0800DC, 0x0800D9, 0x0800DE, 0x054623 };  // nordic, imperial, large, lean-to
            for (const auto id : Arrange::FreeRefsWithin(a_player->GetPosition(), 220.0f)) {
                auto* ref = Ref(id);
                auto* base = ref && !ref->IsDisabled() ? ref->GetBaseObject() : nullptr;
                if (!base) {
                    continue;
                }
                const auto fid = base->GetFormID() & 0x00FFFFFFu;
                if (std::ranges::find(kTents, fid) != std::end(kTents)) {
                    return true;
                }
            }
            return false;
        }
        RE::SpellItem* SleepAddonSpell(const char*& a_name, float& a_hours)
        {
            a_hours = Settings::Get().bundleCampBuffHours;
            if (HunterAddonOn()) {
                a_name = "Hunter's Rest";
                a_hours = 24.0f;
                return HunterBuffSpell();
            }
            if (WarAddonOn() && f.buff[kWar]) {
                a_name = kDefs[kWar].buffName;
                return f.buff[kWar];
            }
            if (RoostAddonOn() && f.buff[kRoost]) {
                a_name = kDefs[kRoost].buffName;
                return f.buff[kRoost];
            }
            if (CaravanAddonOn() && f.buff[kCaravan]) {
                a_name = kDefs[kCaravan].buffName;
                return f.buff[kCaravan];
            }
            if (ArcaneAddonOn() && f.buff[kArcane]) {
                a_name = kDefs[kArcane].buffName;
                return f.buff[kArcane];
            }
            a_name = "";
            return nullptr;
        }

        // ---- 0.53.5 remote break-down (Renzo: "add the option to break down hearthward camp from a distance") ----
        // The Hearthward page's "Break down camp (remote)" runs PackUp, the same path as breaking camp by hand. A camp far away may have
        // its cell unloaded: its outdoor pieces are temporary references the game has unloaded with the cell, so they cannot be found,
        // disabled or emptied now. Those ids are queued here (co-save 'HWU5') and taken down the moment their cell loads again (the
        // check runs every 2 s in Slow): a chest's contents go to your pack first, anything else (the Missive Board's notes
        // included) goes with the piece. The camp itself counts as gone at once: its kit is back in your pack and you can pitch again.
        struct Doomed
        {
            RE::FormID   id{ 0 };
            std::uint8_t mode{ 0 };  // 0 take down; 2 a chest: its contents to your pack first
        };
        std::vector<Doomed>                  g_doomed;
        std::array<RE::FormID, kKinds>       g_campLoc{};  // the location each camp stands in (seen while you were there)
        std::mutex                           g_campListLock;
        std::vector<PitchedCamp>             g_campList;   // what the Hearthward page lists (rebuilt every 2 s)
        std::string LocationLabel(RE::FormID a_loc)
        {
            auto* loc = a_loc ? RE::TESForm::LookupByID<RE::BGSLocation>(a_loc) : nullptr;
            if (!loc) {
                return {};
            }
            std::string s = loc->GetName() ? loc->GetName() : "";
            for (auto* p = loc->parentLoc; p; p = p->parentLoc) {
                if (p->HasKeywordString("LocTypeHold") && p->GetName() && *p->GetName() && s.find(p->GetName()) == std::string::npos) {
                    s += s.empty() ? std::string(p->GetName()) : std::format(", {}", p->GetName());
                    break;
                }
            }
            return s;
        }
        void DoomedTick()
        {
            if (g_doomed.empty()) {
                return;
            }
            auto*        player = RE::PlayerCharacter::GetSingleton();
            std::int32_t items = 0, done = 0;
            std::erase_if(g_doomed, [&](const Doomed& a_d) {
                auto* r = Ref(a_d.id);
                if (!r) {
                    return false;  // its cell is still unloaded
                }
                if (!r->IsDeleted()) {
                    if (a_d.mode == 2 && player && r->GetBaseObject() && r->GetBaseObject()->Is(RE::FormType::Container)) {
                        items += MoveAllItems(r, player);
                    }
                    r->Disable();
                    r->SetDelete(true);
                }
                ++done;
                return true;
            });
            if (done) {
                logger::info("Remote break-down: {} queued piece(s) taken down as their cell loaded ({} item(s) to your pack); {} still waiting", done, items, g_doomed.size());
                if (items > 0) {
                    Notify(std::format("You take {} item{} back from the camp chest you broke down from afar.", items, items == 1 ? "" : "s"));
                }
            }
        }
        void CampListTick(RE::PlayerCharacter* a_player)
        {
            std::vector<PitchedCamp> v;
            const auto            ws = a_player && a_player->GetWorldspace() ? a_player->GetWorldspace()->GetFormID() : 0;
            for (std::int32_t k = 0; k < kKinds; ++k) {
                const auto& c = g_camps[k];
                if (!c.active) {
                    continue;
                }
                PitchedCamp ci;
                ci.kind = k;
                ci.name = kDefs[k].name;
                const bool same = a_player && c.worldspace == ws && (ws || a_player->GetParentCell());
                const float dist = same ? Dist2D(a_player->GetPosition(), c.center) : -1.0f;
                if (same && dist < 4000.0f && a_player->GetCurrentLocation()) {
                    g_campLoc[k] = a_player->GetCurrentLocation()->GetFormID();
                }
                ci.where = LocationLabel(g_campLoc[k]);
                if (ci.where.empty()) {
                    auto* w = c.worldspace ? RE::TESForm::LookupByID<RE::TESWorldSpace>(c.worldspace) : nullptr;
                    ci.where = w && w->GetName() && *w->GetName() ? w->GetName() : (c.worldspace ? "somewhere in the wilds" : "an interior");
                }
                ci.meters = dist >= 0.0f ? dist / Settings::kUnitsPerMeter : -1.0f;
                v.push_back(std::move(ci));
            }
            std::lock_guard lk(g_campListLock);
            g_campList = std::move(v);
        }

        void Slow()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            const auto now = clock::now();
            std::erase_if(g_fireCleanup, [&](const PendingDelete& p) {
                if (now < p.at) {
                    return false;
                }
                if (auto* ref = Ref(p.id); ref && !ref->IsDeleted()) {
                    ref->Disable();
                    ref->SetDelete(true);
                }
                return true;
            });
            DoomedTick();  // 0.53.5
            CampListTick(player);
            if (!gp.pending.empty()) {
                auto later = Ground::RestoreFlora(gp.pending, true);
                if (later.size() != gp.pending.size()) {
                    gp.pending = std::move(later);
                }
            }
            for (std::int32_t k = 0; k < kKinds; ++k) {
                auto& c = g_camps[k];
                if (!c.active) {
                    continue;
                }
                for (const auto id : c.objects) {
                    if (auto* ref = Ref(id); ref && id != c.campfireRef && ref->IsDisabled() && !ref->IsDeleted()) {
                        ref->Enable(false);
                    }
                }
                LockPieces(c);
                if (k == kNeutral) {
                    PurgeStarterFloors();
                }
                FireUpkeep(k);
                TidyCamp(k);  // 0.31.5
            }
            const auto at = CampAt(player);
            const bool home = AtHome(player);
            const bool hunterBuffOn = gp.buffSpell != 0 && HoursNow() < gp.buffExpires &&
                std::ranges::any_of(f.hunterBuff, [&](RE::SpellItem* sp) { return sp && sp->GetFormID() == gp.buffSpell; });
            SkinSpeed(hunterBuffOn || (home && HunterAddonOn()) || at == kHunter);
            LedgerTick(player);
            if (static auto s_hitchAt = clock::now(); clock::now() - s_hitchAt >= 1s) {
                s_hitchAt = clock::now();
                MountWatch(player);
                HitchTick(player);  // 0.37.2
                CampHorseCareTick(player);  // 0.55.9: auto-feed & rest owned horses near camp
                GroundKeep();       // 0.37.4
                CampStones(Arrange::FirePitStanding());  // 0.37.4
            }
            if (!g_oldHides.empty()) {
                OldHidesTick();  // 0.53.0: the retired board's hides
            }
            if (g_camps[kWar].active && at == kWar) {
                RefreshDisplay();
            }
            TentShelter(player, (at == kWar) || (home && (WarAddonOn() || NearPlacedTent(player))));
            const bool shelter = Settings::Get().roostSunShelter && (
                (at == kRoost && InTent(kRoost, player->GetPosition(), 15.0f)) ||
                (home && RoostAddonOn() && NearPlacedTent(player)));
            SunShelter(shelter);
            if (DryingDone() && !gp.dryingAnnounced) {
                gp.dryingAnnounced = true;
                if (at == kHunter || (home && AddonStandingOf(f.rack))) {
                    Notify("The meat on the drying rack has turned to jerky.");
                }
            }
            if (gp.buffSpell && HoursNow() >= gp.buffExpires) {
                ClearSleepBuff();
            }
            if (g_bedRest.spell && HoursNow() >= g_bedRest.expires) {
                ClearBedRest(player);
            }
            TravelUpkeep(player);
            if (f.horseGlob) {
                f.horseGlob->value = OwnedHorse(player) ? 1.0f : 0.0f;  // the caravan recipe's condition
            }
            if (gp.roadWearyExpires > 0.0f && HoursNow() >= gp.roadWearyExpires) {
                gp.roadWearyExpires = 0.0f;
                if (f.roadWeary && player->HasSpell(f.roadWeary)) {
                    player->RemoveSpell(f.roadWeary);
                    Notify("You've shaken off the road.");
                }
            }
            auto status = StatusText();
            auto ledger = QuestsOn() ? LedgerText() : std::string();
            auto acts = QuestActionLabels();
            const bool elsa = ElsaBase() != nullptr;
            const bool wolfNameable = WolfNameable();
            std::string wolfName = g_hunter.wolfName;
            std::scoped_lock l(g_statusLock);
            g_wolfNameable = wolfNameable;  // 0.53.12
            g_wolfNameCache = std::move(wolfName);
            g_questActCache = std::move(acts);
            g_elsaInstalled = elsa;
            g_status = std::move(status);
            g_ledgerCache = std::move(ledger);
        }

        // ---- events ----
        std::int32_t KindOfBundle(RE::FormID a_base)
        {
            for (std::int32_t k = 0; k < kKinds; ++k) {
                if (f.bundle[k] && f.bundle[k]->GetFormID() == a_base) {
                    return k;
                }
            }
            return -1;
        }
        std::int32_t KindOfKit(RE::TESBoundObject* a_base)
        {
            for (std::int32_t k = 0; k < kKinds; ++k) {
                if (a_base && f.kit[k] == a_base) {
                    return k;
                }
            }
            return -1;
        }

        struct Sinks :
            RE::BSTEventSink<RE::TESContainerChangedEvent>,
            RE::BSTEventSink<RE::TESActivateEvent>,
            RE::BSTEventSink<RE::TESSleepStartEvent>,
            RE::BSTEventSink<RE::TESSleepStopEvent>,
            RE::BSTEventSink<RE::TESHitEvent>,
            RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
            RE::BSTEventSink<RE::TESDeathEvent>,
            RE::BSTEventSink<RE::TESSpellCastEvent>,
            RE::BSTEventSink<RE::TESTopicInfoEvent>
        {
            // 0.52.0 Elsa Wolfsong's follower lines
            RE::BSEventNotifyControl ProcessEvent(const RE::TESTopicInfoEvent* a_event, RE::BSTEventSource<RE::TESTopicInfoEvent>*) override
            {
                if (!a_event || !a_event->speakerRef || a_event->type != RE::TESTopicInfoEvent::TopicInfoEventType::kTopicEnd || a_event->speakerRef->GetFormType() != RE::FormType::ActorCharacter) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto info = a_event->topicInfoFormID;
                const auto who = a_event->speakerRef->GetFormID();
                QueueMain([info, who] {
                    ElsaTopicEnd(info, RE::TESForm::LookupByID<RE::Actor>(who));
                    WolfTopicEnd(info, RE::TESForm::LookupByID<RE::Actor>(who));  // 0.53.12 the camp wolf's follower lines
                });
                return RE::BSEventNotifyControl::kContinue;
            }
            // 0.47.0 (GGMA-187): the player casts Predator Vision's thermal power: checked that it did something (HunterLedger.inl)
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event, RE::BSTEventSource<RE::TESSpellCastEvent>*) override
            {
                if (a_event && a_event->object && a_event->object->IsPlayerRef() && a_event->spell) {
                    // 0.48.0 (GGMA-197 #7): read at once, in the cast event (before the power's own effect script runs), both powers
                    const auto spell = a_event->spell;
                    if (auto* t = PredatorToggle(); t && t->GetFormID() == spell) {
                        PVThermalCast();
                    } else if (auto* n = NightToggle(); n && n->GetFormID() == spell) {
                        PVNightCast();
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*) override
            {
                if (a_event && a_event->dead && a_event->actorDying) {
                    const auto id = a_event->actorDying->GetFormID();
                    const auto killer = a_event->actorKiller ? a_event->actorKiller->GetFormID() : 0;  // 0.53.0: the Ledger's hunts
                    QueueMain([id, killer] {
                        auto*      k = killer ? RE::TESForm::LookupByID<RE::Actor>(killer) : nullptr;
                        const bool byPlayer = k && (k->IsPlayerRef() || k->IsPlayerTeammate());
                        LedgerOnDeath(Ref(id), byPlayer);
                        if (byPlayer) {
                            ThreeTotems::OnEnemyKilled(Ref(id));
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                // 0.33.1: the first Camp Kit entering the pack teaches Set up Camp (the kit is kept).
                if (a_event->newContainer == 0x14 && KindOfBundle(a_event->baseObj) == kNeutral && a_event->itemCount > 0) {
                    QueueMain([] { TeachSetUpCamp("Camp Kit"); });
                }
                // 0.8.0: the Field Manual entering the pack still teaches Set up Camp and is consumed (legacy).
                if (a_event->newContainer == 0x14 && KindOfBundle(a_event->baseObj) == kHunter && a_event->itemCount > 0) {
                    QueueMain([] {
                        auto* player = RE::PlayerCharacter::GetSingleton();
                        if (!player || !f.bundle[kHunter]) {
                            return;
                        }
                        TeachSetUpCamp("Field Manual");
                        const auto have = player->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == f.bundle[kHunter]; });
                        std::int32_t n = 0;
                        for (const auto& [obj, cnt] : have) {
                            n += cnt;
                        }
                        if (n > 0) {
                            player->RemoveItem(f.bundle[kHunter], n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                        }
                    });
                }
                if (a_event->newContainer == 0x14 && a_event->oldContainer == 0 && a_event->itemCount > 0) {
                    const auto baseId = a_event->baseObj;
                    const auto cnt = a_event->itemCount;
                    if (auto* bf = RE::TESForm::LookupByID(baseId); bf && bf->Is(RE::FormType::Ingredient)) {
                        QueueMain([cnt] { ThreeTotems::OnIngredientHarvested(cnt); });
                    }
                }
                if (a_event->newContainer == 0x14 && a_event->oldContainer != 0x14) {
                    const auto base = a_event->baseObj;
                    const auto from = a_event->oldContainer;
                    QueueMain([base, from] {
                        // 0.9.0: only hides that come off a dead animal count (0.8.0 also counted merchants, chests and
                        // the Hunter's Chest). With Simple Hunting Overhaul the pelt is added from nowhere when you finish
                        // skinning, so a hide from nowhere within 20 s of activating an animal corpse counts as well.
                        RE::FormID corpse = 0;
                        if (from != 0) {
                            if (auto* a = RE::TESForm::LookupByID<RE::Actor>(from); a && a->IsDead() && IsAnimal(a)) {
                                corpse = from;
                            }
                        } else if (!f.sho.empty() && g_q.lastCorpse && clock::now() - g_q.lastCorpseAt < 20s) {
                            corpse = g_q.lastCorpse;
                        }
                        if (!corpse || !IsHide(base)) {
                            return;
                        }
                        LedgerOnSkinned(corpse);
                    });
                }
                // 0.36.2: dropping a bundle does nothing (the drop-the-kit path to make camp is gone)
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (!a_event || !a_event->objectActivated || a_event->actionRef.get() != player) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                auto* base = a_event->objectActivated->GetBaseObject();
                const auto id = a_event->objectActivated->GetFormID();
                if (auto* a = a_event->objectActivated->As<RE::Actor>(); a && a->IsDead() && IsAnimal(a)) {
                    g_q.lastCorpse = id;  // 0.9.0: for SHO's skinning (see the container sink)
                    g_q.lastCorpseAt = clock::now();
                }
                if (auto* mt = a_event->objectActivated->As<RE::Actor>(); mt && !mt->IsDead() && HorseLike(mt)) {
                    QueueMain([id] { MountCandidate(id); });  // 0.37.4: you activated a horse: remembered once you are on it
                }
                if (LedgerOnActivate(a_event->objectActivated.get())) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (base && Arrange::IsFree(id) && IsCampWayshrine(base)) {
                    QueueMain([] { UseWayshrine(); });  // 0.53.4 the camp wayshrine
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (const auto kind = KindOfKit(base); kind >= 0) {
                    if (std::ranges::find(g_camps[kind].objects, id) != g_camps[kind].objects.end()) {
                        QueueMain([kind] { UseKit(kind); });
                    }
                } else if (base && f.trophyRack && base == f.trophyRack) {
                    QueueMain([] { UseTotem(); });  // 0.52.0 the Trophy Rack, 0.53.0 the Hunter's Totem (one quest at a time, in order)
                } else if (base && f.runicTotemActi && base == f.runicTotemActi) {
                    QueueMain([] {
                        ThreeTotems::UseRunicTotem([](const std::string& t, const std::vector<std::string>& lbls, std::vector<std::function<void()>> acts) {
                            g_boardActs = std::move(acts);
                            ShowButtons(t, lbls);
                        });
                    });
                } else if (base && f.wayfarerTotemActi && base == f.wayfarerTotemActi) {
                    QueueMain([] {
                        ThreeTotems::UseWayfarerTotem([](const std::string& t, const std::vector<std::string>& lbls, std::vector<std::function<void()>> acts) {
                            g_boardActs = std::move(acts);
                            ShowButtons(t, lbls);
                        });
                    });
                } else if (base && f.trophyBoard && base == f.trophyBoard) {  // 0.53.0: retired (an older camp may still have one standing)
                    QueueMain([] { Notify("The Trophy Board is retired: nothing is offered here any more. The Hunter's Totem at your camp offers its quests."); });
                } else if (base && f.fletch && base == f.fletch && (Arrange::IsFree(id) || std::ranges::find(g_camps[kHunter].objects, id) != g_camps[kHunter].objects.end())) {
                    QueueMain([] { UseFletching(); });
                } else if (g_hunter.wolfRef && id == g_hunter.wolfRef) {
                    QueueMain([] { UseWolf(); });
                } else if (base && base == f.rack && (Arrange::IsFree(id) || std::ranges::find(g_camps[kHunter].objects, id) != g_camps[kHunter].objects.end())) {
                    QueueMain([] { UseRack(); });
                } else if (base && base == f.chalice && (Arrange::IsFree(id) || std::ranges::find(g_camps[kRoost].objects, id) != g_camps[kRoost].objects.end())) {
                    QueueMain([] { UseChalice(); });
                } else if (base && base == f.hitch && (Arrange::IsFree(id) || std::ranges::find(g_camps[kCaravan].objects, id) != g_camps[kCaravan].objects.end())) {
                    QueueMain([id] { UseHitch(id); });  // 0.37.2: hitches your horse (the caravan camp's post also lists its stops once hitched)
                } else if (base && ((f.routeTable && base == f.routeTable) || (f.routeMap && base == f.routeMap))) {
                    QueueMain([] { UseRouteTable(); });  // 0.40.0 the Route Planning Table (the table or the map on it)
                } else if (CampWell::IsWell(base)) {
                    QueueMain([id] { CampWell::Use(id); });  // 0.41.0 the camp well (with Tears of Kyne its own sink refills; this only logs)
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            // War Camp training dummy: your melee hits and shield bashes on it teach a little skill.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
            {
                if (!a_event || !a_event->caster || a_event->caster.get() != RE::PlayerCharacter::GetSingleton()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (f.setupEffect && a_event->magicEffect == f.setupEffect->GetFormID()) {
                    QueueMain([] { HandleSetUpCamp(); });
                } else if (f.breakDownEffect && a_event->magicEffect == f.breakDownEffect->GetFormID()) {
                    QueueMain([] { HandleBreakDownCamp(); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (!a_event || !a_event->target || !a_event->cause) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->cause.get() == RE::PlayerCharacter::GetSingleton() && f.archeryTarget && g_camps[kHunter].active &&
                    a_event->target->GetBaseObject() == f.archeryTarget &&
                    std::ranges::find(g_camps[kHunter].objects, a_event->target->GetFormID()) != g_camps[kHunter].objects.end()) {
                    QueueMain([] { RangeHit(); });
                }
                // 0.52.0 The Hunter's Apprentice, her bow lesson: your arrows on any archery target or on game, while she watches
                if (a_event->cause.get() == RE::PlayerCharacter::GetSingleton() && g_q.stage[5] == 30 && a_event->source) {
                    auto* w = RE::TESForm::LookupByID<RE::TESObjectWEAP>(a_event->source);
                    auto* tb = a_event->target->GetBaseObject();
                    auto* ta = a_event->target->As<RE::Actor>();
                    static auto* animal = RE::TESForm::LookupByID<RE::BGSKeyword>(0x013798);  // ActorTypeAnimal
                    const bool target = tb && ((f.archeryTarget && tb == f.archeryTarget) ||
                                                  (tb->GetName() && std::string_view(tb->GetName()).find("Target") != std::string_view::npos && !ta));
                    const bool game = ta && animal && ta->HasKeyword(animal);
                    if (w && (w->IsBow() || w->IsCrossbow()) && (target || game)) {
                        QueueMain([] { LedgerOnRangeHit(); });
                    }
                }
                if (!f.dummy) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->cause.get() != RE::PlayerCharacter::GetSingleton() || a_event->target->GetBaseObject() != f.dummy) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto id = a_event->target->GetFormID();
                if (!Arrange::IsFree(id) && std::ranges::find(g_camps[kWar].objects, id) == g_camps[kWar].objects.end()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto src = a_event->source;
                const bool bash = a_event->flags.any(RE::TESHitEvent::Flag::kBashAttack);
                QueueMain([src, bash] { DummyHit(src, bash); });
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent*, RE::BSTEventSource<RE::TESSleepStartEvent>*) override
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                gp.sleepKind = player ? CampAt(player) : -1;
                if (gp.sleepKind < 0 && player && AtHome(player)) {
                    gp.sleepKind = kNeutral;  // 0.33.1: sleeping at the one camp or a base still counts
                }
                g_sleepXpCamp = gp.sleepKind;  // 0.7.1: every camp counts for Campfire Camping XP, the caravan too
                CampingXP::OnSleepStart();
                if (gp.sleepKind >= 0 && gp.sleepKind != kNeutral && !f.buff[gp.sleepKind]) {
                    gp.sleepKind = -1;  // a kind whose after-sleep buff record is missing
                }
                gp.sleepStart = HoursNow();
                g_sleepBedTier = BedTierUnder(player);
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent*, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                const auto  kind = gp.sleepKind;
                const float slept = HoursNow() - gp.sleepStart;
                gp.sleepKind = -1;
                int bedTier = std::exchange(g_sleepBedTier, -1);
                if (bedTier < 0) {
                    bedTier = BedTierUnder(RE::PlayerCharacter::GetSingleton());  // the furniture was not set yet when sleep began
                }
                if (const auto xp = std::exchange(g_sleepXpCamp, -1); xp >= 0) {
                    CampingXP::OnShelterSleepStop(kDefs[xp].name);
                }
                if (kind < 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const float need = Settings::Get().sleepMinHours;
                logger::info("Sleep in the {}: {:.2f} h (need {:.1f})", kDefs[kind].id, slept, need);
                QueueMain([kind, slept, need, bedTier] {
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    const char* bname = "";
                    float hours = Settings::Get().bundleCampBuffHours;
                    auto* spell = (kind == kHunter) ? HunterBuffSpell() : ((kind >= 0 && kind < kKinds) ? f.buff[kind] : nullptr);
                    if (kind == kHunter && spell) {
                        bname = spell->GetName();
                        hours = 24.0f;
                    } else if (kind >= 0 && kind < kKinds && kind != kNeutral) {
                        bname = kDefs[kind].buffName;
                    }
                    if (kind == kNeutral || !spell) {
                        spell = SleepAddonSpell(bname, hours);
                    }
                    if (player && slept + 0.05f >= need) {
                        ApplyBedRest(player, bedTier);  // 0.37.2: the tier of the bed you slept in
                        Sites::CampSlept(slept, HoursNow());  // 0.37.2: +1 camp point for a night at camp (once a game day)
                    }
                    if (kind == kHunter || kind == kNeutral || HunterAddonOn()) {
                        LedgerOnSleep(slept);  // 0.52.0: any camp, with or without a blessing
                    }
                    if (!player || !spell) {
                        return;
                    }
                    if (slept + 0.05f < need) {
                        Notify(std::format("You slept {:.1f} hours. Sleep at least {:.0f} at camp for {}.", slept, need, bname && *bname ? bname : "a blessing"));
                        return;
                    }
                    Sites::CarrySleepBuffs(spell->GetFormID());  // 0.26.0
                    ClearSleepBuff();
                    Lair::ClearSleepBuff();
                    player->AddSpell(spell);
                    gp.buffSpell = spell->GetFormID();
                    gp.buffExpires = HoursNow() + hours;
                    Notify(std::format("{}: you wake rested at camp ({} hours).", bname && *bname ? bname : spell->GetName(), static_cast<int>(hours)));
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        constexpr std::uint32_t kRecord = 'HWC1';  // camps ('HWB1' is the 0.6.0 blessings record)
        constexpr std::uint32_t kRecordVersion = 6;  // 6 (pass 8): bundles MISC again, favorite state dropped; 5 (pass 6/7, ALCH bundles): + favorite/hotkey bytes (read and discarded); 2 (pass 2): + War Camp display refs per camp; 3 (pass 3): + Night Roost shelter state; 4 (pass 4): + caravan horse rest, Road-Weary

        void WriteIds(SKSE::SerializationInterface* a_intfc, const std::vector<RE::FormID>& a_ids)
        {
            const auto n = static_cast<std::uint32_t>(a_ids.size());
            a_intfc->WriteRecordData(n);
            for (const auto id : a_ids) {
                a_intfc->WriteRecordData(id);
            }
        }
        std::vector<RE::FormID> ReadIds(SKSE::SerializationInterface* a_intfc, std::vector<bool>* a_ok = nullptr)
        {
            std::vector<RE::FormID> out;
            std::uint32_t           n = 0;
            a_intfc->ReadRecordData(n);
            for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                RE::FormID id = 0, nid = 0;
                a_intfc->ReadRecordData(id);
                const bool ok = a_intfc->ResolveFormID(id, nid);
                if (a_ok) {
                    a_ok->push_back(ok);
                    out.push_back(ok ? nid : 0);
                } else if (ok) {
                    out.push_back(nid);
                }
            }
            return out;
        }
    }

    void Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh) {
            return;
        }
        std::size_t ok = 0, total = 0;
        for (std::int32_t k = 0; k < kKinds; ++k) {
            const auto& d = kDefs[k];
            f.bundle[k] = Bound(d.bundle, kPlugin);
            f.kit[k] = Bound(d.kit, kPlugin);
            f.glob[k] = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, d.glob, kPlugin);
            f.buff[k] = d.buff ? ::HW::Integrations::LookupForm<RE::SpellItem>(dh, d.buff, kPlugin) : nullptr;
            // 0.16.0: the caravan's after-sleep buff is Wayfarer's Rest (0xFB0, Site Ledgers); a kind with d.buff 0 would not be counted
            ok += (f.bundle[k] != nullptr) + (f.kit[k] != nullptr) + (f.glob[k] != nullptr) + (d.buff ? (f.buff[k] != nullptr) : 0);
            total += d.buff ? 4 : 3;
            // Layout self-test: every required piece resolves (Campfire pieces are optional, with a vanilla fallback).
            std::size_t pOk = 0, pReq = 0;
            std::string missing;
            for (std::size_t i = 0; i < d.count; ++i) {
                const auto& it = d.pieces[i].it;
                if (it.optional) {
                    continue;
                }
                ++pReq;
                if (Bound(it.id, it.plugin)) {
                    ++pOk;
                } else {
                    missing += std::format(" {}:{:06X}({})", it.plugin, it.id, it.editorID);
                }
            }
            logger::info("Bundle {}: bundle {} kit {} glob {} buff {}; pieces {}/{}{}", d.id, f.bundle[k] != nullptr, f.kit[k] != nullptr, f.glob[k] != nullptr,
                d.buff ? (f.buff[k] != nullptr ? "true" : "false") : "n/a", pOk, pReq, missing.empty() ? " - OK" : " - MISSING:" + missing);
        }
        f.neutralChest = Bound(BundleLayouts::kNeutralChest, kPlugin);
        f.rack = Bound(BundleLayouts::kDryingRack, kPlugin);
        f.warRack = Bound(BundleLayouts::kWarRack, kPlugin);
        if (auto* d = RE::TESForm::LookupByID(kCombatDummy); d && d->IsBoundObject()) {
            f.dummy = static_cast<RE::TESBoundObject*>(d);
        }
        logger::info("Bundles: War Camp weapon rack {}, training dummy {}", f.warRack != nullptr, f.dummy != nullptr);
        PVClearNoRecast();  // 0.48.0 (GGMA-197 #7)
        f.chalice = Bound(BundleLayouts::kChalice, kPlugin);
        f.vampireKw = RE::TESForm::LookupByID<RE::BGSKeyword>(kVampireKw);
        f.bloodPotion = ::HW::Integrations::LookupForm<RE::AlchemyItem>(dh, kBloodPotion, kDawnguard);
        f.eclipse = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kEclipseGlobal, kDawnguard);
        if (::HW::Integrations::LookupModByName(dh, kBV)) {
            for (const auto id : kBVBurn) {
                if (auto* sp = ::HW::Integrations::LookupForm<RE::SpellItem>(dh, id, kBV)) {
                    f.bvBurn.push_back(sp);
                }
            }
        }
        logger::info("Bundles: Night Roost chalice {}, vial of blood {}, eclipse global {}, Better Vampires burn abilities {}", f.chalice != nullptr,
            f.bloodPotion != nullptr, f.eclipse != nullptr, f.bvBurn.size());
        f.trunk = Bound(BundleLayouts::kCaravanTrunk, kPlugin);
        f.hitch = Bound(BundleLayouts::kHitchPost, kPlugin);
        f.routeTable = Bound(0xE6E, kPlugin);  // 0.40.0
        f.routeMap = Bound(0xE6F, kPlugin);
        logger::info("Bundles: Route Planning Table {} / map {}", f.routeTable != nullptr, f.routeMap != nullptr);
        f.roadWeary = ::HW::Integrations::LookupForm<RE::SpellItem>(dh, kRoadWeary, kPlugin);
        f.horseGlob = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kCaravanHorseGlob, kPlugin);
        f.horseFaction = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerHorseFaction);
        f.werewolf = RE::TESForm::LookupByID<RE::TESRace>(kWerewolfRace);
        f.vampireLord = ::HW::Integrations::LookupForm<RE::TESRace>(dh, kVampireLordRace, kDawnguard);
        for (const auto id : kFeed) {
            if (auto* fm = RE::TESForm::LookupByID(id); fm && fm->IsBoundObject()) {
                f.feed.push_back(static_cast<RE::TESBoundObject*>(fm));
            }
        }
        f.foodRaw = RE::TESForm::LookupByID<RE::BGSKeyword>(kFoodRawKw);
        if (::HW::Integrations::LookupModByName(dh, kSurvival)) {
            f.survExh = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kSurvExhaustion, kSurvival);
            f.survExhMax = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kSurvExhaustionMax, kSurvival);
            f.survOn = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kSurvEnabled, kSurvival);
        }
        auto* trunkRef = Ref(::HW::Integrations::LookupFormID(dh, kTrunkRef, kPlugin));
        logger::info("Bundles: Nomad's Caravan trunk {} (ref {}), hitching post {}, Road-Weary {}, horse global {}, horse faction {}, feed {}, Survival exhaustion {}",
            f.trunk != nullptr, trunkRef != nullptr, f.hitch != nullptr, f.roadWeary != nullptr, f.horseGlob != nullptr, f.horseFaction != nullptr, f.feed.size(),
            f.survExh != nullptr && f.survOn != nullptr);
        f.jerky = ::HW::Integrations::LookupForm<RE::AlchemyItem>(dh, kJerky, kPlugin);
        for (const auto id : kVanillaRawMeat) {
            f.rawMeat.insert(id);
        }
        std::size_t survMeat = 0;
        const bool  survival = ::HW::Integrations::LookupModByName(dh, kSurvival) != nullptr;
        if (auto* list = survival ? ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, kSurvivalRawMeat, kSurvival) : nullptr) {
            list->ForEachForm([&](RE::TESForm* a_form) {
                if (a_form && a_form->GetFormType() == RE::FormType::AlchemyItem) {
                    survMeat += f.rawMeat.insert(a_form->GetFormID()).second;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        // Jerky feeds you in Survival Mode like a medium meal: Update.esm's hunger effect, magnitude copied from a vanilla food.
        std::string jerkyHunger = "no (Survival Mode not loaded)";
        if (auto* hunger = survival ? ::HW::Integrations::LookupForm<RE::EffectSetting>(dh, kHungerMedium, "Update.esm") : nullptr; hunger && f.jerky) {
            const RE::Effect* model = nullptr;
            for (auto* alch : dh->GetFormArray<RE::AlchemyItem>()) {
                if (!alch || alch == f.jerky || !alch->IsFood()) {
                    continue;
                }
                for (auto* e : alch->effects) {
                    if (e && e->baseEffect == hunger) {
                        model = e;
                        break;
                    }
                }
                if (model) {
                    break;
                }
            }
            if (std::ranges::none_of(f.jerky->effects, [&](RE::Effect* e) { return e && e->baseEffect == hunger; })) {
                auto* e = new RE::Effect();
                e->baseEffect = hunger;
                e->effectItem.magnitude = model ? model->effectItem.magnitude : 0.0f;
                e->effectItem.area = 0;
                e->effectItem.duration = model ? model->effectItem.duration : 0;
                e->cost = 0.0f;
                f.jerky->effects.push_back(e);
            }
            jerkyHunger = std::format("yes (magnitude {:.0f}{})", model ? model->effectItem.magnitude : 0.0f, model ? "" : ", no vanilla model found");
        }
        if (::HW::Integrations::LookupModByName(dh, kSHO)) {
            for (RE::FormID id = kSHOFirst; id <= kSHOLast; ++id) {
                if (id == kSHOMin) {
                    continue;
                }
                if (auto* g = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, id, kSHO)) {
                    f.sho.push_back(g);
                }
            }
        }
        f.setupPower = ::HW::Integrations::LookupForm<RE::SpellItem>(dh, BundleLayouts::kSetUpCampPower, kPlugin);
        f.setupEffect = ::HW::Integrations::LookupForm<RE::EffectSetting>(dh, BundleLayouts::kSetUpCampEffect, kPlugin);
        f.breakDownPower = ::HW::Integrations::LookupForm<RE::SpellItem>(dh, BundleLayouts::kBreakDownCampPower, kPlugin);
        f.breakDownEffect = ::HW::Integrations::LookupForm<RE::EffectSetting>(dh, BundleLayouts::kBreakDownCampEffect, kPlugin);
        f.learnedCamp = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, BundleLayouts::kLearnedCamp, kPlugin);
        f.trophyBoard = Bound(BundleLayouts::kTrophyBoard, kPlugin);
        f.trophyRack = Bound(BundleLayouts::kTrophyRack, kPlugin);
        f.runicTotemActi = Bound(ThreeTotems::kRunicWardTotemActi, kPlugin);
        f.wayfarerTotemActi = Bound(ThreeTotems::kWayfarerTotemActi, kPlugin);
        f.hunterChest = Bound(BundleLayouts::kHunterChest, kPlugin);
        f.fletch = Bound(BundleLayouts::kFletchingBench, kPlugin);
        f.hunterBowRack = Bound(BundleLayouts::kHunterBowRack, kPlugin);
        f.hunterRankGlob = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, BundleLayouts::kHunterRankGlob, kPlugin);
        for (int i = 0; i < 6; ++i) {
            f.hunterBuff[static_cast<std::size_t>(i)] = ::HW::Integrations::LookupForm<RE::SpellItem>(dh, BundleLayouts::kBuffSkinnersRest + static_cast<RE::FormID>(i), kPlugin);
        }
        f.gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
        f.animalHideKw = RE::TESForm::LookupByID<RE::BGSKeyword>(kHideKw);
        f.encWolf = RE::TESForm::LookupByID<RE::TESNPC>(kEncWolf);
        InitWolfMate();  // 0.53.12 the companion wolf's race wears the wolf skins
        f.archeryTarget = RE::TESForm::LookupByID<RE::TESBoundObject>(kArcheryTarget);
        logger::info("Bundles 0.8.0: Set up Camp {}/{}, board {}, chest {}, fletch {}, bow rack {}, rank buffs {}/{}, wolf base {}, target {}",
            f.setupPower != nullptr, f.setupEffect != nullptr, f.trophyBoard != nullptr, f.hunterChest != nullptr, f.fletch != nullptr,
            f.hunterBowRack != nullptr, std::count_if(f.hunterBuff.begin(), f.hunterBuff.end(), [](auto* s) { return s != nullptr; }), 6,
            f.encWolf != nullptr, f.archeryTarget != nullptr);
        logger::info("Bundles: records {}/{}, rack {}, jerky {}, raw meats {} ({} from Survival Mode), jerky hunger {}, SHO skinning globals {}", ok, total, f.rack != nullptr,
            f.jerky != nullptr, f.rawMeat.size(), survMeat, jerkyHunger, f.sho.size());
        g_ok = std::ranges::all_of(f.bundle, [](auto* b) { return b != nullptr; }) && std::ranges::all_of(f.kit, [](auto* b) { return b != nullptr; });
        if (!g_ok) {
            logger::error("Bundles: records missing from {}; camp bundles disabled", kPlugin);
            return;
        }
        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESActivateEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStartEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStopEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESHitEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESTopicInfoEvent>(Sinks::Get());  // 0.52.0
        holder->AddEventSink<RE::TESMagicEffectApplyEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESDeathEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSpellCastEvent>(Sinks::Get());  // 0.47.0 GGMA-187
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(RouteMenuSink::Get());  // 0.40.0 the Route Planning Table's map
        }
        class LocDiscoverySink : public RE::BSTEventSink<RE::LocationDiscovery::Event>
        {
        public:
            static LocDiscoverySink* Get()
            {
                static LocDiscoverySink s;
                return &s;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::LocationDiscovery::Event*, RE::BSTEventSource<RE::LocationDiscovery::Event>*) override
            {
                QueueMain([] { ThreeTotems::OnLocationDiscovered(); });
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        if (auto* ld = RE::LocationDiscovery::GetEventSource()) {
            ld->AddEventSink(LocDiscoverySink::Get());
        }
        CampWell::Install();  // 0.41.0 the camp well: Tears of Kyne's refill keyword on its base, or CACO's jug
    }

    namespace
    {
        // 0.7.0 pass 6/7 made the bundles ALCH. Using one fired TESEquipEvent (set the camp up) and also
        // TESContainerChangedEvent player -> nowhere, which the drop sink took for a drop with no handle: the second
        // SetUp found the camp already standing, refused and handed a bundle back, so every use left a standing camp
        // AND a bundle in the pack. The bundles are MISC again (same FormIDs, so saves keep them 1:1); this cleans
        // what those builds left behind, once, for saves made with them: hotkey/favorite extra data on the bundle
        // entries is removed, a bundle in your pack while its camp stands is the duplicate and goes, and more than one
        // of a kind is cut back to one (the recipe never allows a second).
        void MigrateAlchBundles()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* chg = player ? player->GetInventoryChanges() : nullptr;
            if (!chg || !chg->entryList) {
                return;
            }
            std::int32_t removedTotal = 0;
            for (std::int32_t k = 0; k < kKinds; ++k) {
                auto* obj = f.bundle[k];
                RE::InventoryEntryData* entry = nullptr;
                for (auto* e : *chg->entryList) {
                    if (e && obj && e->object == obj) {
                        entry = e;
                        break;
                    }
                }
                if (!entry) {
                    continue;
                }
                std::int32_t fav = 0;
                if (entry->extraLists) {
                    std::vector<RE::ExtraDataList*> lists;
                    for (auto* x : *entry->extraLists) {
                        if (x && x->GetByType<RE::ExtraHotkey>()) {
                            lists.push_back(x);
                        }
                    }
                    for (auto* x : lists) {
                        chg->RemoveFavorite(entry, x);
                        ++fav;
                    }
                }
                const std::int32_t have = entry->countDelta;
                const std::int32_t keep = g_camps[k].active ? 0 : std::min(have, 1);
                const std::int32_t extra = have - keep;
                if (extra > 0) {
                    player->RemoveItem(obj, extra, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    removedTotal += extra;
                }
                logger::info("Migration (ALCH bundles -> MISC): {}: had {}, camp {}, kept {}, removed {}; favorites cleared {}", kDefs[k].id, have,
                    g_camps[k].active ? "standing" : "packed", keep, std::max(extra, 0), fav);
            }
            if (removedTotal > 0) {
                Notify(std::format("Hearthward: removed {} duplicate camp bundle{} left by the 0.7.0 test build.", removedTotal, removedTotal == 1 ? "" : "s"));
            }
        }
    }

    void InstallPreyCalm() { PreyCalmInstall(); }  // 0.53.7 (HunterLedger.inl, anonymous namespace)

    void OnGameReady()
    {
        if (!g_ok) {
            return;
        }
        QueueMain([] {
            if (g_migrateAlchBundles) {
                g_migrateAlchBundles = false;
                MigrateAlchBundles();
            }
            for (std::int32_t k = 0; k < kKinds; ++k) {
                auto& c = g_camps[k];
                c.locked.clear();
                c.campfireRef = 0;
                c.ageOut = false;
                SetGlob(k, c.active ? 1.0f : 0.0f);
                if (c.active && c.stroke && Settings::Get().shapeTerrain && !SkyBuild::Terrain::HasStroke(c.stroke)) {
                    SkyBuild::Terrain::FootprintRequest r;
                    r.world = c.worldspace;
                    r.x = c.center.x;
                    r.y = c.center.y;
                    r.flatRadius = FlatR(k);
                    r.height = c.groundZ;
                    r.ramp = Settings::Get().bundleRampUnits;
                    r.stroke = c.stroke;
                    std::string err;
                    SkyBuild::Terrain::QueueLevel(r, err);
                }
                if (c.active && Settings::Get().prepareUninstall) {
                    logger::info("Prepare uninstall: packing up the {}", kDefs[k].id);
                    PackUp(k, true);
                    Notify(std::format("Hearthward: your {} was packed up; the bundle is back in your pack.", kDefs[k].name));
                }
            }
            // 0.33.1: a Camp Kit in the pack, a standing camp, or the power already on the player grants Set up Camp.
            // Leftover Field Manuals are still consumed (the 0.8.0 Hunter path).
            {
                bool stood = false;
                for (std::int32_t k = 0; k < kKinds; ++k) {
                    stood = stood || g_camps[k].active;
                }
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (g_hunter.learned || stood || DebugCount(kNeutral) > 0 || DebugCount(kHunter) > 0 ||
                    (f.setupPower && player && player->HasSpell(f.setupPower))) {
                    TeachSetUpCamp("save migration");
                }
                // 0.36.1: one Camp Kit at most. Before 0.36.1 every pack-up after a Set up Camp pitch handed one more back.
                if (player && f.bundle[kNeutral]) {
                    if (const auto n = DebugCount(kNeutral); n > 1) {
                        player->RemoveItem(f.bundle[kNeutral], n - 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                        logger::info("Camp Kit: {} extra kit(s) from earlier pack-ups removed; one kept", n - 1);
                    }
                }
                if (player && f.bundle[kHunter]) {
                    if (const auto n = DebugCount(kHunter); n > 0) {
                        player->RemoveItem(f.bundle[kHunter], n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                    }
                }
            }
            PublishHunter();
            if (Settings::Get().prepareUninstall) {
                StowTrunk(true);
                if (auto* pl = RE::PlayerCharacter::GetSingleton(); pl && f.roadWeary && pl->HasSpell(f.roadWeary)) {
                    pl->RemoveSpell(f.roadWeary);
                }
                gp.roadWearyExpires = 0.0f;
                SunShelter(false);
                SkinSpeed(false);
                CollectDrying(true);
                ClearSleepBuff();
                if (auto* pl = RE::PlayerCharacter::GetSingleton(); pl && f.setupPower && pl->HasSpell(f.setupPower)) {
                    pl->RemoveSpell(f.setupPower);
                }
                if (auto* pl = RE::PlayerCharacter::GetSingleton(); pl && f.breakDownPower && pl->HasSpell(f.breakDownPower)) {
                    pl->RemoveSpell(f.breakDownPower);
                }
            }
            logger::info("Bundles on load: {}", StatusText());
        });
    }

    void Tick()
    {
        if (!g_ok) {
            return;
        }
        DrainQueue();
        RouteFrame(RE::PlayerCharacter::GetSingleton());  // 0.40.0
        static clock::time_point last{};
        if (const auto now = clock::now(); now - last >= 1s) {
            last = now;
            Slow();
        }
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc->OpenRecord(kRecord, kRecordVersion)) {
            return;
        }
        const auto kinds = static_cast<std::uint32_t>(kKinds);
        a_intfc->WriteRecordData(kinds);
        for (const auto& c : g_camps) {
            const std::uint8_t active = c.active;
            a_intfc->WriteRecordData(active);
            a_intfc->WriteRecordData(c.worldspace);
            a_intfc->WriteRecordData(c.center);
            a_intfc->WriteRecordData(c.heading);
            a_intfc->WriteRecordData(c.groundZ);
            a_intfc->WriteRecordData(c.stroke);
            WriteIds(a_intfc, c.objects);
            const auto n = static_cast<std::uint32_t>(c.items.size());
            a_intfc->WriteRecordData(n);
            for (const auto i : c.items) {
                a_intfc->WriteRecordData(i);
            }
            WriteIds(a_intfc, c.flora);
            WriteIds(a_intfc, c.display);
        }
        const auto nd = static_cast<std::uint32_t>(gp.drying.size());
        a_intfc->WriteRecordData(nd);
        for (const auto& [id, cnt] : gp.drying) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(cnt);
        }
        a_intfc->WriteRecordData(gp.dryingSince);
        a_intfc->WriteRecordData(gp.buffSpell);
        a_intfc->WriteRecordData(gp.buffExpires);
        const std::uint8_t skin = gp.skinApplied;
        a_intfc->WriteRecordData(skin);
        const auto ns = static_cast<std::uint32_t>(gp.skinOrig.size());
        a_intfc->WriteRecordData(ns);
        for (const auto& [id, v] : gp.skinOrig) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(v);
        }
        WriteIds(a_intfc, gp.pending);
        const std::uint8_t shelter = gp.shelterOn;
        a_intfc->WriteRecordData(shelter);
        a_intfc->WriteRecordData(gp.eclipseOrig);
        WriteIds(a_intfc, gp.burnRemoved);
        const auto nh = static_cast<std::uint32_t>(gp.horseReady.size());
        a_intfc->WriteRecordData(nh);
        for (const auto& [id, t] : gp.horseReady) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(t);
        }
        a_intfc->WriteRecordData(gp.roadWearyExpires);
        constexpr std::uint32_t kRecordK = 'HWK1';
        if (a_intfc->OpenRecord(kRecordK, 1)) {
            a_intfc->WriteRecordData(g_hunter.mask);
            a_intfc->WriteRecordData(g_hunter.points);
            a_intfc->WriteRecordData(g_hunter.wolfPelts);
            a_intfc->WriteRecordData(g_hunter.wolfStage);
            a_intfc->WriteRecordData(g_hunter.wolfRef);
            a_intfc->WriteRecordData(g_hunter.wolfFollow);
            a_intfc->WriteRecordData(g_hunter.retiredPackedAt);
            const std::uint8_t learned = g_hunter.learned ? 1 : 0;
            a_intfc->WriteRecordData(learned);
        }
        SaveLedger(a_intfc);  // 0.9.0 quests ('HWK2')
        SaveRack(a_intfc);  // 0.52.0 the Trophy Rack ('HWK3')
        SaveTotemPath(a_intfc);  // 0.53.14 the Hunter's Path totem ('HWK4')
        if ((!g_doomed.empty() || std::ranges::any_of(g_campLoc, [](RE::FormID a_l) { return a_l != 0; })) && a_intfc->OpenRecord('HWU5', 1)) {  // 0.53.5 remote break-down
            const auto nd = static_cast<std::uint32_t>(g_doomed.size());
            a_intfc->WriteRecordData(nd);
            for (const auto& dm : g_doomed) {
                a_intfc->WriteRecordData(dm.id);
                a_intfc->WriteRecordData(dm.mode);
            }
            for (const auto l : g_campLoc) {
                a_intfc->WriteRecordData(l);
            }
        }
        SaveCatsEye(a_intfc);  // 0.37.2: the totem was built ('HWY1'; 0.37.2 wrote it as 'HWP1', which the lairs' own record also uses)
        // 0.53.0: no 'HWT1' (the pelts offered and the board's hides); an older one is read once to take its hides down
        if (!g_hunter.wolfName.empty() && a_intfc->OpenRecord('HWWN', 1)) {  // 0.53.12 the camp wolf's name
            const auto n = static_cast<std::uint32_t>(g_hunter.wolfName.size());
            a_intfc->WriteRecordData(n);
            a_intfc->WriteRecordData(g_hunter.wolfName.data(), n);
        }
        if (g_hitch.horse && a_intfc->OpenRecord('HWH1', 1)) {  // 0.37.2: the horse hitched at a post
            a_intfc->WriteRecordData(g_hitch.horse);
            a_intfc->WriteRecordData(g_hitch.post);
        }
        if (std::ranges::any_of(g_savedFire, [](const SavedFire& a_s) { return a_s.active; }) && a_intfc->OpenRecord('HWCF', 1)) {  // 0.55.7: active campfire state
            const auto nk = static_cast<std::uint32_t>(kKinds);
            a_intfc->WriteRecordData(nk);
            for (const auto& s : g_savedFire) {
                const std::uint8_t act = s.active ? 1 : 0;
                a_intfc->WriteRecordData(act);
                a_intfc->WriteRecordData(s.size);
                a_intfc->WriteRecordData(s.burnEndDays);
                a_intfc->WriteRecordData(s.litForm);
                a_intfc->WriteRecordData(s.unlitForm);
                a_intfc->WriteRecordData(s.lightForm);
                a_intfc->WriteRecordData(s.branches);
                a_intfc->WriteRecordData(s.kindling);
                a_intfc->WriteRecordData(s.books);
                a_intfc->WriteRecordData(s.deadwood);
                a_intfc->WriteRecordData(s.firewood);
            }
        }
        if (g_lastHorse && a_intfc->OpenRecord('HWV1', 1)) {  // 0.37.4: the horse you were seen to mount
            a_intfc->WriteRecordData(g_lastHorse);
        }
        if (g_bedRest.spell && a_intfc->OpenRecord('HWR1', 1)) {  // 0.37.2: a bed's rest that is still running
            a_intfc->WriteRecordData(g_bedRest.spell);
            a_intfc->WriteRecordData(g_bedRest.expires);
        }
    }

    RE::Actor* FindPlayerHorse(RE::PlayerCharacter* a_player) { return FindHorse(a_player); }  // 0.37.4: Horse's Rest uses the same look

    void LoadCatsEyeLegacy(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        LoadCatsEye(a_intfc, a_version);
    }

    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type == 'HWT1') {  // 0.37.2-0.52.x: pelts offered (dropped) and the retired board's hanging hides (taken down)
            g_oldHides.clear();
            if (a_version == 1) {
                std::int32_t n{};
                for (int i = 0; i < 9; ++i) {
                    a_intfc->ReadRecordData(n);
                }
                std::uint32_t cnt{};
                a_intfc->ReadRecordData(cnt);
                for (std::uint32_t i = 0; i < cnt && i < 64; ++i) {
                    RE::FormID   board{}, ref{};
                    std::uint8_t slot{}, kind{};
                    a_intfc->ReadRecordData(board);
                    a_intfc->ReadRecordData(slot);
                    a_intfc->ReadRecordData(kind);
                    a_intfc->ReadRecordData(ref);
                    if (a_intfc->ResolveFormID(ref, ref)) {
                        g_oldHides.push_back(ref);
                    }
                }
            }
            return true;
        }
        if (a_type == 'HWH1') {
            g_hitch = HitchState{};
            if (a_version == 1) {
                RE::FormID h{}, p{};
                a_intfc->ReadRecordData(h);
                a_intfc->ReadRecordData(p);
                if (a_intfc->ResolveFormID(h, h) && a_intfc->ResolveFormID(p, p)) {
                    g_hitch = { h, p };
                }
            }
            return true;
        }
        if (a_type == 'HWV1') {
            g_lastHorse = 0;
            if (a_version == 1) {
                RE::FormID h{};
                a_intfc->ReadRecordData(h);
                if (!a_intfc->ResolveFormID(h, h)) {
                    h = 0;
                }
                g_lastHorse = h;
            }
            return true;
        }
        if (a_type == 'HWR1') {
            g_bedRest = BedRestState{};
            if (a_version == 1) {
                std::uint32_t sp{};
                float         ex{};
                a_intfc->ReadRecordData(sp);
                a_intfc->ReadRecordData(ex);
                g_bedRest.spell = sp;
                g_bedRest.expires = ex;
            }
            return true;
        }
        if (a_type == 'HWU5') {  // 0.53.5
            g_doomed.clear();
            g_campLoc.fill(0);
            if (a_version == 1) {
                std::uint32_t nd = 0;
                a_intfc->ReadRecordData(nd);
                for (std::uint32_t i = 0; i < nd && i < 100000; ++i) {
                    Doomed dm;
                    a_intfc->ReadRecordData(dm.id);
                    a_intfc->ReadRecordData(dm.mode);
                    if (RE::FormID nid = 0; a_intfc->ResolveFormID(dm.id, nid)) {
                        dm.id = nid;
                        g_doomed.push_back(dm);
                    }
                }
                for (auto& l : g_campLoc) {
                    RE::FormID v = 0, nv = 0;
                    a_intfc->ReadRecordData(v);
                    l = v && a_intfc->ResolveFormID(v, nv) ? nv : 0;
                }
                logger::info("Co-save: HWU5 {} piece(s) waiting to be taken down (remote break-down)", g_doomed.size());
            }
            return true;
        }
        if (a_type == 'HWCF') {  // 0.55.7: active campfire state across breakdown & setup
            if (a_version != 1) {
                logger::warn("Co-save: HWCF version {} not understood; skipped", a_version);
                return true;
            }
            std::uint32_t nk = 0;
            a_intfc->ReadRecordData(nk);
            g_savedFire = {};
            for (std::uint32_t k = 0; k < nk; ++k) {
                SavedFire    s{};
                std::uint8_t act = 0;
                a_intfc->ReadRecordData(act);
                a_intfc->ReadRecordData(s.size);
                a_intfc->ReadRecordData(s.burnEndDays);
                a_intfc->ReadRecordData(s.litForm);
                a_intfc->ReadRecordData(s.unlitForm);
                a_intfc->ReadRecordData(s.lightForm);
                a_intfc->ReadRecordData(s.branches);
                a_intfc->ReadRecordData(s.kindling);
                a_intfc->ReadRecordData(s.books);
                a_intfc->ReadRecordData(s.deadwood);
                a_intfc->ReadRecordData(s.firewood);
                s.active = act != 0;
                auto resolveId = [&](RE::FormID& a_id) {
                    RE::FormID r = 0;
                    a_id = (a_id && a_intfc->ResolveFormID(a_id, r)) ? r : 0;
                };
                resolveId(s.litForm);
                resolveId(s.unlitForm);
                resolveId(s.lightForm);
                if (k < static_cast<std::uint32_t>(kKinds)) {
                    g_savedFire[k] = s;
                }
            }
            return true;
        }
        if (a_type == 'HWWN') {  // 0.53.12 the camp wolf's name
            std::uint32_t n = 0;
            a_intfc->ReadRecordData(n);
            if (a_version == 1 && n > 0 && n <= 256) {
                std::string name(n, '\0');
                a_intfc->ReadRecordData(name.data(), n);
                g_hunter.wolfName = WolfNameMath::Normalize(name);
                logger::info("Co-save: HWWN the camp wolf is called '{}'", g_hunter.wolfName);
            }
            return true;
        }
        if (a_type == 'HWY1') {
            LoadCatsEye(a_intfc, a_version);
            return true;
        }
        if (a_type == 'HWK3') {
            LoadRack(a_intfc, a_version);
            return true;
        }
        if (a_type == 'HWK4') {
            LoadTotemPath(a_intfc, a_version);
            return true;
        }
        if (a_type == 'HWK2') {
            LoadLedger(a_intfc, a_version);
            QueueMain([] { PublishLedger(); });
            return true;
        }
        if (a_type == 'HWK1') {
            if (a_version != 1) {
                logger::warn("Co-save: HWK1 version {} not understood; skipped", a_version);
                return true;
            }
            a_intfc->ReadRecordData(g_hunter.mask);
            a_intfc->ReadRecordData(g_hunter.points);
            a_intfc->ReadRecordData(g_hunter.wolfPelts);
            a_intfc->ReadRecordData(g_hunter.wolfStage);
            a_intfc->ReadRecordData(g_hunter.wolfRef);
            a_intfc->ReadRecordData(g_hunter.wolfFollow);
            a_intfc->ReadRecordData(g_hunter.retiredPackedAt);
            std::uint8_t learned = 0;
            a_intfc->ReadRecordData(learned);
            g_hunter.learned = learned != 0;
            RE::FormID wr = 0;
            if (g_hunter.wolfRef && a_intfc->ResolveFormID(g_hunter.wolfRef, wr)) {
                g_hunter.wolfRef = wr;
            } else if (g_hunter.wolfRef) {
                g_hunter.wolfRef = 0;
            }
            logger::info("Co-save: HWK1 mask {:08X} points {} rank {} learned {} wolf {:08X}", g_hunter.mask, g_hunter.points, HunterRank(), g_hunter.learned, g_hunter.wolfRef);
            return true;
        }
        if (a_type != kRecord) {
            return false;
        }
        if (a_version < 1 || a_version > kRecordVersion) {
            logger::warn("Co-save: bundle record version {} not understood; skipped", a_version);
            return true;
        }
        std::uint32_t kinds = 0;
        a_intfc->ReadRecordData(kinds);
        for (std::uint32_t k = 0; k < kinds; ++k) {
            Camp         c;
            std::uint8_t active = 0;
            a_intfc->ReadRecordData(active);
            a_intfc->ReadRecordData(c.worldspace);
            a_intfc->ReadRecordData(c.center);
            a_intfc->ReadRecordData(c.heading);
            a_intfc->ReadRecordData(c.groundZ);
            a_intfc->ReadRecordData(c.stroke);
            std::vector<bool> ok;
            auto              objs = ReadIds(a_intfc, &ok);
            std::uint32_t     n = 0;
            a_intfc->ReadRecordData(n);
            std::vector<std::uint32_t> items;
            for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                std::uint32_t v = 0;
                a_intfc->ReadRecordData(v);
                items.push_back(v);
            }
            for (std::size_t i = 0; i < objs.size() && i < items.size(); ++i) {
                if (ok[i] && objs[i]) {
                    c.objects.push_back(objs[i]);
                    c.items.push_back(items[i]);
                }
            }
            c.flora = ReadIds(a_intfc);
            if (a_version >= 2) {
                c.display = ReadIds(a_intfc);
            }
            c.active = active != 0;
            RE::FormID ws = 0;
            if (a_intfc->ResolveFormID(c.worldspace, ws)) {
                c.worldspace = ws;
            }
            if (k < static_cast<std::uint32_t>(kKinds)) {
                g_camps[k] = std::move(c);
            }
        }
        std::uint32_t nd = 0;
        a_intfc->ReadRecordData(nd);
        gp.drying.clear();
        for (std::uint32_t i = 0; i < nd && i < 1000; ++i) {
            RE::FormID   id = 0, nid = 0;
            std::int32_t cnt = 0;
            a_intfc->ReadRecordData(id);
            a_intfc->ReadRecordData(cnt);
            if (a_intfc->ResolveFormID(id, nid)) {
                gp.drying.emplace_back(nid, cnt);
            }
        }
        a_intfc->ReadRecordData(gp.dryingSince);
        a_intfc->ReadRecordData(gp.buffSpell);
        a_intfc->ReadRecordData(gp.buffExpires);
        RE::FormID bs = 0;
        gp.buffSpell = (gp.buffSpell && a_intfc->ResolveFormID(gp.buffSpell, bs)) ? bs : 0;
        std::uint8_t skin = 0;
        a_intfc->ReadRecordData(skin);
        std::uint32_t ns = 0;
        a_intfc->ReadRecordData(ns);
        gp.skinOrig.clear();
        for (std::uint32_t i = 0; i < ns && i < 100; ++i) {
            RE::FormID id = 0, nid = 0;
            float      v = 0.0f;
            a_intfc->ReadRecordData(id);
            a_intfc->ReadRecordData(v);
            if (a_intfc->ResolveFormID(id, nid)) {
                gp.skinOrig.emplace_back(nid, v);
            }
        }
        gp.pending = ReadIds(a_intfc);
        if (a_version >= 3) {
            std::uint8_t shelter = 0;
            a_intfc->ReadRecordData(shelter);
            a_intfc->ReadRecordData(gp.eclipseOrig);
            gp.burnRemoved = ReadIds(a_intfc);
            // The save holds the sheltered state: put the sun back now (the tent check turns it off again inside).
            gp.shelterOn = shelter != 0;
            if (gp.shelterOn) {
                SunShelter(false);
            }
        }
        if (a_version >= 4) {
            std::uint32_t nh = 0;
            a_intfc->ReadRecordData(nh);
            for (std::uint32_t i = 0; i < nh && i < 1000; ++i) {
                RE::FormID id = 0, nid = 0;
                float      t = 0.0f;
                a_intfc->ReadRecordData(id);
                a_intfc->ReadRecordData(t);
                if (a_intfc->ResolveFormID(id, nid)) {
                    gp.horseReady.emplace_back(nid, t);
                }
            }
            a_intfc->ReadRecordData(gp.roadWearyExpires);
        }
        if (a_version == 5) {
            // pass 6/7 (ALCH bundles): per-kind favorite state, no longer used; clean up after those builds on load
            for (std::int32_t k = 0; k < kKinds; ++k) {
                std::uint8_t fav = 0;
                std::int8_t  slot = -1;
                a_intfc->ReadRecordData(fav);
                a_intfc->ReadRecordData(slot);
            }
            g_migrateAlchBundles = true;
        }
        // The save holds the sped-up SHO values: put the originals back now (the camp check re-applies them).
        gp.skinApplied = skin != 0;
        if (gp.skinApplied) {
            for (const auto& [id, v] : gp.skinOrig) {
                if (auto* g = RE::TESForm::LookupByID<RE::TESGlobal>(id)) {
                    g->value = v;
                }
            }
            gp.skinOrig.clear();
            gp.skinApplied = false;
        }
        logger::info("Co-save: bundles {}", StatusText());
        return true;
    }

    void Revert()
    {
        for (auto& c : g_camps) {
            c = Camp{};
        }
        // Globals revert with the save; just forget our copy.
        gp = Persist{};
        g_hunter = HunterState{};
        g_wolfNamePending = false;  // 0.53.12
        g_catsEye = CatsEyeState{};
        g_bedRest = BedRestState{};
        g_hitch = HitchState{};
        g_lastHorse = 0;
        g_mountCand = 0;
        g_doomed.clear();  // 0.53.5
        g_savedFire = {};  // 0.55.7
        g_fireRestoreUntil.clear();
        g_fireRelight.clear();
        g_campLoc.fill(0);
        g_hm = HorseMods{};
        g_oldHides.clear();
        g_q = Ledger{};
        g_skinSet.clear();
        g_migrateAlchBundles = false;
        g_travel = Travel{};
        g_options.clear();
        g_route = Route{};
        std::scoped_lock l(g_queueLock);
        g_queue.clear();
    }

    bool CampFrame(std::int32_t a_kind, CampInfo& a_out)
    {
        if (a_kind < 0 || a_kind >= kKinds || !g_camps[a_kind].active) {
            return false;
        }
        const auto& c = g_camps[a_kind];
        a_out = CampInfo{ c.worldspace, c.center, c.heading, c.groundZ, FlatR(a_kind), nullptr };
        for (const auto id : c.objects) {
            if (auto* r = Ref(id); r && r->Is3DLoaded() && !r->IsDisabled()) {
                a_out.anchor = r;
                break;
            }
        }
        return true;
    }

    bool DetachForBase(std::int32_t a_kind, HW::DetachedHost& a_out, bool a_allowNeutral)
    {
        if (a_kind < 0 || a_kind >= kKinds || (a_kind == kNeutral && !a_allowNeutral) || a_kind == kHunter || !g_camps[a_kind].active) {
            return false;  // the neutral camp and the Hunter's Camp are never founded as bases
        }
        auto&       c = g_camps[a_kind];
        const auto& d = kDefs[a_kind];
        if (a_kind == kWar) {
            EmptyRack();
            ClearDisplay(c);
            gp.inTent = false;
        }
        if (a_kind == kRoost) {
            SunShelter(false);
        }
        if (a_kind == kCaravan) {
            StowTrunk(false);
        }
        a_out = HW::DetachedHost{};
        a_out.objects = c.objects;
        a_out.flora = c.flora;
        a_out.worldspace = c.worldspace;
        a_out.center = c.center;
        a_out.heading = c.heading;
        a_out.zOrigin = c.groundZ;
        a_out.radius = d.clearRadius;
        a_out.stroke = c.stroke;
        logger::info("Detach {}: {} pieces and {} cleared refs handed to a permanent base; ground stroke {} kept", d.id, c.objects.size(), c.flora.size(), c.stroke);
        c = Camp{};
        SetGlob(a_kind, 0.0f);
        GiveBundle(a_kind);  // the kit comes back: the camp itself now stays where it is
        return true;
    }

    void GrantCampBuff(std::int32_t a_kind)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* spell = (a_kind >= 0 && a_kind < kKinds && a_kind != kNeutral && a_kind != kHunter) ? f.buff[a_kind] : nullptr;
        if (!player || !spell) {
            return;
        }
        Sites::CarrySleepBuffs(spell->GetFormID());  // 0.26.0
        ClearSleepBuff();
        Lair::ClearSleepBuff();
        player->AddSpell(spell);
        gp.buffSpell = spell->GetFormID();
        const float hours = Settings::Get().bundleCampBuffHours;
        gp.buffExpires = HoursNow() + hours;
        Notify(std::format("{}: you wake rested at your {} ({} hours).", kDefs[a_kind].buffName, kDefs[a_kind].name, static_cast<int>(hours)));
    }

    bool AnyCampWithin(RE::FormID a_worldspace, const RE::NiPoint3& a_pos, float a_radius)
    {
        for (std::int32_t k = 0; k < kKinds; ++k) {
            const auto& c = g_camps[k];
            if (c.active && c.worldspace == a_worldspace && Dist2D(c.center, a_pos) < a_radius + kDefs[k].clearRadius) {
                return true;
            }
        }
        return false;
    }

    void CurrentSleepBuff(RE::FormID& a_spell, float& a_until)
    {
        a_spell = gp.buffSpell;
        a_until = gp.buffExpires;
    }

    void ClearSleepBuff()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player) {
            for (auto* b : f.buff) {
                if (b && player->HasSpell(b) && !Sites::SleepStackHolds(b->GetFormID())) {  // 0.26.0: a carried blessing keeps its own time
                    player->RemoveSpell(b);
                }
            }
            for (auto* b : f.hunterBuff) {
                if (b && player->HasSpell(b) && !Sites::SleepStackHolds(b->GetFormID())) {
                    player->RemoveSpell(b);
                }
            }
            if (auto* qb = Own<RE::SpellItem>(kQuestBuffs); qb && player->HasSpell(qb)) {
                player->RemoveSpell(qb);  // 0.9.0 quest rewards ride with the tier buff
            }
            SyncCatsEyePower(player);  // drops Predator Vision's toggle when the rested buff ends
        }
        gp.buffSpell = 0;
        gp.buffExpires = 0.0f;
    }

    std::string StatusText()
    {
        std::string out;
        for (std::int32_t k = 0; k < kKinds; ++k) {
            const auto& c = g_camps[k];
            out += std::format("{}{}: {}", out.empty() ? "" : "; ", kDefs[k].name, c.active ? std::format("standing ({} pieces)", c.objects.size()) : "packed");
        }
        if (!gp.drying.empty()) {
            const float left = Settings::Get().jerkyHours - (HoursNow() - gp.dryingSince);
            out += std::format("; drying rack: {} piece(s), {}", DryingCount(), left <= 0.0f ? "jerky ready" : std::format("{:.1f} h left", left));
        }
        if (g_hunter.learned || g_hunter.points > 0 || g_hunter.mask) {
            out += std::format("; Hunter rank {} ({} pts, upgrades {:08X}){}", HunterRank(), g_hunter.points, g_hunter.mask, g_hunter.learned ? ", Set up Camp learned" : "");
        }
        if (gp.buffSpell) {
            out += std::format("; camp buff: {:.1f} h left", std::max(gp.buffExpires - HoursNow(), 0.0f));
        }
        if (gp.roadWearyExpires > 0.0f) {
            out += std::format("; Road-Weary: {:.1f} h left", std::max(gp.roadWearyExpires - HoursNow(), 0.0f));
        }
        return out;
    }

    std::string CachedStatus()
    {
        std::scoped_lock l(g_statusLock);
        return g_status;
    }
    bool ElsaInstalled()
    {
        std::scoped_lock l(g_statusLock);
        return g_elsaInstalled;
    }
    std::string CachedHunterLedger()
    {
        std::scoped_lock l(g_statusLock);
        return g_ledgerCache;
    }
    std::vector<std::string> CachedQuestActions()
    {
        std::scoped_lock l(g_statusLock);
        return g_questActCache;
    }
    void QuestAction(const std::string& a_label) { RunQuestAction(a_label); }
    // 0.53.12 the camp wolf's name (the naming window and the Hearthward page; applied on the main thread)
    bool CachedWolfNameable()
    {
        std::scoped_lock l(g_statusLock);
        return g_wolfNameable;
    }
    std::string CachedWolfName()
    {
        std::scoped_lock l(g_statusLock);
        return g_wolfNameCache;
    }
    void NameWolf(std::string a_name)
    {
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([n = std::move(a_name)] { ApplyWolfName(n); });
        }
    }

    // 0.53.4: from a hold wayshrine of Wayshrines of the Holds to the camp's wayshrine (the Hearthward page), for an Attunement Stone
    void WayshrineToCamp()
    {
        auto* p = RE::PlayerCharacter::GetSingleton();
        if (!p || !Way::Ready()) {
            Notify("Wayshrines of the Holds is not active (installed and switched on in Mod Support).");
            return;
        }
        auto* shrine = Way::Get<RE::TESForm>(Way::kShrineActi);
        bool  atShrine = false;
        if (auto* tes = RE::TES::GetSingleton(); tes && shrine) {
            tes->ForEachReferenceInRange(p, Way::kNearShrine, [&](RE::TESObjectREFR* a_r) {
                if (a_r && a_r->GetBaseObject() == shrine) {
                    atShrine = true;
                    return RE::BSContainer::ForEachResult::kStop;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        if (!atShrine) {
            Notify("Stand at a hold wayshrine first: the camp wayshrine answers only from the wayshrine network.");
            return;
        }
        const auto refs = Arrange::BuiltRefs("Camp wayshrine");
        if (refs.empty()) {
            Notify("You have no camp wayshrine standing.");
            return;
        }
        if (!Way::Pay(p)) {
            return;
        }
        auto* dest = refs.front();
        const auto a = dest->GetAngle();
        auto       at = dest->GetPosition();
        at.x += 180.0f * std::sin(a.z), at.y += 180.0f * std::cos(a.z);  // in front of it (it faces the camp)
        auto* xm = RE::TESForm::LookupByID<RE::TESBoundObject>(0x00003B);  // XMarker
        auto  mk = xm ? dest->PlaceObjectAtMe(xm, false) : RE::NiPointer<RE::TESObjectREFR>{};
        logger::info("Wayshrines: hold wayshrine to the camp wayshrine {:08X}", dest->GetFormID());
        if (mk) {
            mk->SetPosition(at);
            p->MoveTo(mk.get());
            mk->Disable();
            mk->SetDelete(true);
        } else {
            p->MoveTo(dest);
        }
    }

    // 0.7.2 debug menu
    std::int32_t DebugCount(std::int32_t a_kind)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* chg = player ? player->GetInventoryChanges() : nullptr;
        if (a_kind < 0 || a_kind >= kKinds || !chg || !chg->entryList || !f.bundle[a_kind]) {
            return 0;
        }
        for (auto* e : *chg->entryList) {
            if (e && e->object == f.bundle[a_kind]) {
                return std::max(e->countDelta, 0);
            }
        }
        return 0;
    }

    void DebugGive(std::int32_t a_kind)
    {
        if (a_kind < 0 || a_kind >= kKinds || !f.bundle[a_kind] || DebugCount(a_kind) > 0) {
            return;
        }
        GiveBundle(a_kind);
        if (a_kind == kNeutral) {
            TeachSetUpCamp("debug menu");
        }
        logger::info("Debug menu: gave a {} bundle", kDefs[a_kind].id);
    }

    void DebugGiveCampKit()
    {
        if (DebugCount(kNeutral) <= 0) {
            GiveBundle(kNeutral);
        }
        TeachSetUpCamp("debug menu");
        logger::info("Debug menu: Camp Kit in the pack, Set up Camp granted");
    }

    void DebugTake(std::int32_t a_kind)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        const auto have = DebugCount(a_kind);
        if (!player || have <= 0) {
            return;
        }
        player->RemoveItem(f.bundle[a_kind], have, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        logger::info("Debug menu: took {} {} bundle(s) out of the pack", have, kDefs[a_kind].id);
    }

    void DebugLearnCamp()
    {
        TeachSetUpCamp("debug menu");
    }

    void DebugSetHunterTier(std::int32_t a_tier)
    {
        a_tier = std::clamp(a_tier, 0, 5);
        const auto& s = Settings::Get();
        g_hunter.points = (a_tier <= 0) ? 0 : s.hunterRankPoints[a_tier];
        std::uint32_t mask = 0;
        for (const auto& u : kUpgrades) {
            if (u.rank <= a_tier) {
                mask |= (1u << u.bit);
            }
        }
        g_hunter.mask = mask;
        g_hunter.learned = true;
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            if (f.setupPower && !player->HasSpell(f.setupPower)) {
                player->AddSpell(f.setupPower);
            }
            if (f.breakDownPower && player->HasSpell(f.breakDownPower)) {
                player->RemoveSpell(f.breakDownPower);  // 0.55.3: one camp power
            }
        }
        PublishHunter();
        if (g_camps[kHunter].active) {
            RebuildHunter();
        }
        ApplyHunterBuffNow();
        logger::info("Debug menu: Hunter tier {} points {} mask {:08X} ({} pieces if standing)", a_tier, g_hunter.points, g_hunter.mask, g_camps[kHunter].objects.size());
    }

    void DebugSpawnWolf()
    {
        if (!HunterBit(BundleLayouts::kUpDen)) {
            g_hunter.mask |= (1u << BundleLayouts::kUpDen);
            if (g_camps[kHunter].active) {
                RebuildHunter();
            }
        }
        SpawnWolf(false);
    }

    bool DebugSetUpKind(std::int32_t a_kind)
    {
        if (a_kind < 0 || a_kind >= kKinds) {
            return false;
        }
        if (!g_camps[a_kind].active) {
            SetUp(a_kind);
        }
        logger::info("Test: set up camp kind {} -> active {}", a_kind, g_camps[a_kind].active);
        return g_camps[a_kind].active;
    }

    bool DebugSetUpHunter()
    {
        if (g_camps[kHunter].active) {
            return true;
        }
        SetUp(kHunter);
        logger::info("Dev: Set up Camp -> active {}", g_camps[kHunter].active);
        return g_camps[kHunter].active;
    }

    bool DebugCampLocal(float a_lx, float a_ly, RE::NiPoint3& a_world, float& a_heading)
    {
        const auto& c = g_camps[kHunter];
        if (!c.active) {
            return false;
        }
        a_world = Local(c.center, c.heading, a_lx, a_ly);
        a_world.z = c.groundZ;
        a_heading = c.heading;
        return true;
    }

    std::string DebugBuffReport()
    {
        auto*       player = RE::PlayerCharacter::GetSingleton();
        std::string out = std::format("rank {} mask {:08X} points {} pieces {} camp {}", HunterRank(), g_hunter.mask, g_hunter.points,
            g_camps[kHunter].objects.size(), g_camps[kHunter].active ? "standing" : "none");
        out += std::format("; buff {} {:.1f}h left", gp.buffSpell ? std::format("{:08X}", gp.buffSpell) : "none", std::max(gp.buffExpires - HoursNow(), 0.0f));
        if (player) {
            auto* av = player->AsActorValueOwner();
            out += std::format("; BowSpeedBonus {:.1f} MarksmanModifier {:.1f} StaminaRateMult {:.1f}", av->GetActorValue(RE::ActorValue::kBowSpeedBonus),
                av->GetActorValue(RE::ActorValue::kMarksmanModifier), av->GetActorValue(RE::ActorValue::kStaminaRateMult));
            if (f.setupPower) {
                out += std::format("; hasSetUpCamp {}", player->HasSpell(f.setupPower));
            }
            if (f.breakDownPower) {
                out += std::format("; hasBreakDownCamp {}", player->HasSpell(f.breakDownPower));
            }
        }
        out += std::format("; SHO globals {} (skinApplied {})", f.sho.size(), gp.skinApplied);
        for (auto* g : f.sho) {
            out += std::format(" {:08X}={:.1f}", g->GetFormID(), g->value);
        }
        if (g_hunter.wolfRef) {
            if (auto* w = RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef)) {
                out += std::format("; wolf {:08X} dead {} hostileToPlayer {} teammate {} inCombat {} cell {}", g_hunter.wolfRef, w->IsDead(),
                    player ? w->IsHostileToActor(player) : false, w->IsPlayerTeammate(), w->IsInCombat(), w->GetParentCell() ? "yes" : "no");
            }
        }
        return out;
    }

    std::int32_t  DebugHunterRank() { return HunterRank(); }
    // 0.53.0 debug menu: the Hunter's Totem's height (it replaced the Hunt Points setter). Mounts the first a_level tiers in the
    // Ledger order and takes the rest down; the quests' own progress is not touched (a rank and visuals test only). Old Hunt
    // Points are cleared so the rank is the totem's.
    std::int32_t DebugTotemLevel() { return TotemLevel(); }
    // 0.53.13 debug quest stage stepper (main thread)
    std::vector<::HW::DebugQuestRow> DebugQuestRows() { return DebugStageRows(); }
    std::string                      DebugQuestStep(std::int32_t a_q, std::int32_t a_alt) { return DebugStageStep(a_q, a_alt); }
    void         DebugSetTotemLevel(std::int32_t a_level)
    {
        a_level = std::clamp<std::int32_t>(a_level, 0, kSlotQuestCount);
        g_q.mounted = static_cast<std::uint16_t>((g_q.mounted & ~((1u << kSlotQuestCount) - 1u)) | ((1u << a_level) - 1u));
        if (a_level > 0) {
            TotemUnlock("debug: totem height");  // 0.53.14
        }
        g_hunter.points = 0;
        g_hunter.learned = true;
        PublishHunter();
        RackSync();
        ApplyHunterBuffNow();
        logger::info("Debug: Hunter's Totem height set to {} (rank {})", TotemLevel(), HunterRank());
    }
    // pack the neutral camp up and set it up again where you stand: the fire, the hides and the bench. 0.36.1: the
    // crafted pieces are forgotten (they came back 3 s after the pitch before) and the pack-up wait is skipped (it
    // refused the pitch for a game hour)
    bool DebugResetBasicCamp()
    {
        if (g_camps[kNeutral].active) {
            PackUpNoReturn(kNeutral);
        }
        const auto gone = Arrange::ForgetCampPieces();
        const bool ok = DebugSetUpKind(kNeutral);
        logger::info("Debug: reset camp to basic: {} crafted piece(s) dropped, camp standing {}", gone, ok);
        return ok;
    }
    std::uint32_t DebugHunterMask() { return g_hunter.mask; }

    void CatsEyeTotemTakenDown() { CatsEyeTakenDown(); }
    bool CampStanding(std::int32_t a_kind) { return a_kind >= 0 && a_kind < kKinds && g_camps[a_kind].active; }
    std::int32_t LiftCamp(float a_delta) { return LiftNeutral(a_delta); }
    bool CampfireKindOf(RE::FormID a_ref, std::int32_t& a_kind)
    {
        for (std::int32_t k = 0; k < kKinds; ++k) {
            if (g_camps[k].active && a_ref && g_camps[k].campfireRef == a_ref) {
                a_kind = k;
                return true;
            }
        }
        return false;
    }
    bool CampfireAtKind(std::int32_t a_kind, RE::NiPoint3& a_pos)
    {
        if (a_kind < 0 || a_kind >= kKinds) {
            return false;
        }
        const auto& c = g_camps[a_kind];
        auto*       r = c.active && c.campfireRef ? Ref(c.campfireRef) : nullptr;
        if (!r || r->IsDeleted()) {
            return false;
        }
        a_pos = r->GetPosition();
        return true;
    }
    float CampFlatRadius(std::int32_t a_kind) { return a_kind >= 0 && a_kind < kKinds ? FlatR(a_kind) : 0.0f; }
    bool  RelayCampfire(std::int32_t a_kind)
    {
        if (a_kind < 0 || a_kind >= kKinds) {
            return false;
        }
        auto& c = g_camps[a_kind];
        if (!c.active || !c.campfireRef) {
            return false;
        }
        for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
            if (c.objects[k] != c.campfireRef) {
                continue;
            }
            const auto id = c.objects[k];
            const auto item = c.items[k];
            if (auto* fire = Ref(id)) {
                NoteBurning(a_kind, fire);
                if (CampfireTakeDown(fire)) {
                    g_fireCleanup.push_back({ id, clock::now() + 5s });
                } else {
                    fire->Disable();
                    fire->SetDelete(true);
                }
            }
            c.objects.erase(c.objects.begin() + static_cast<std::ptrdiff_t>(k));
            c.items.erase(c.items.begin() + static_cast<std::ptrdiff_t>(k));
            c.campfireRef = 0;
            bool       resolved = false;
            const auto now = PlacePiece(a_kind, item, resolved);
            logger::info("{}: the camp fire laid again at its moved spot ({:08X})", kDefs[a_kind].id, now);
            return now != 0;
        }
        return false;
    }
    // 0.48.0 (GGMA-197 #3): the basic camp's fire, and the references Campfire's script keeps for it (its fuel, flames, embers, light,
    // steam: every ObjectReference variable of its CampCampfire script), so a move carries them with it instead of laying it again
    RE::TESObjectREFR* CampfireRef()
    {
        const auto& c = g_camps[kNeutral];
        auto*       r = c.active && c.campfireRef ? Ref(c.campfireRef) : nullptr;
        return r && !r->IsDeleted() ? r : nullptr;
    }
    std::vector<RE::FormID> CampfireParts(RE::TESObjectREFR* a_fire)
    {
        std::vector<RE::FormID> out;
        auto*                   obj = CampfireObject(a_fire);
        auto*                   ti = obj ? obj->GetTypeInfo() : nullptr;
        if (!ti) {
            return out;
        }
        const auto n = ti->GetTotalNumVariables();
        for (std::uint32_t i = 0; i < n && i < 256; ++i) {
            const auto& v = obj->variables[i];
            if (!v.IsObject() || !v.GetObject()) {
                continue;
            }
            auto* r = v.Unpack<RE::TESObjectREFR*>();
            if (r && r != a_fire && !r->IsDeleted() && !r->As<RE::Actor>() && std::ranges::find(out, r->GetFormID()) == out.end() &&
                r->GetPosition().GetDistance(a_fire->GetPosition()) < 400.0f) {
                out.push_back(r->GetFormID());
            }
        }
        return out;
    }
    bool VanillaFireCold() { return VanillaFireColdImpl(); }    // 0.46.0
    bool LightVanillaFire() { return LightVanillaFireImpl(); }  // 0.46.0
    bool CampfireAt(RE::NiPoint3& a_pos)
    {
        const auto& c = g_camps[kNeutral];
        auto*       r = c.active && c.campfireRef ? Ref(c.campfireRef) : nullptr;
        if (!r || r->IsDeleted()) {
            return false;
        }
        a_pos = r->GetPosition();
        return true;
    }
    // 0.37.4: the base campfire's round ring of stones (the only visible shape of _camp_campfirebase.nif, 'L1_RocksBottomLogsDirt01': 292
    // vertices, 17 rocks 40..110 units out, one texture, MountainSlab02) is hidden while the stone fire pit stands round it. Its logs, flames, embers
    // and light are other meshes (the Campfire mod's fuel nifs) and its collision, activator, scripts and furniture markers are untouched: the shape
    // is only culled (a flag on the node), so taking the pit down brings it back at once, and it is re-applied whenever the fire's 3D is rebuilt.
    void         CampStones(bool a_hide)
    {
        auto&       c = g_camps[kNeutral];
        auto*       ref = c.active && c.campfireRef ? Ref(c.campfireRef) : nullptr;
        auto* root = ref && !ref->IsDeleted() ? ref->Get3D() : nullptr;
        if (!root) {
            return;
        }
        int changed = 0, seen = 0;
        RE::BSVisit::TraverseScenegraphGeometries(root, [&](RE::BSGeometry* a_geo) {
            std::string n = a_geo->name.c_str() ? a_geo->name.c_str() : "";
            std::ranges::transform(n, n.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            if (n.starts_with("l1_rocks")) {
                ++seen;
                if (a_geo->GetAppCulled() != a_hide) {
                    a_geo->SetAppCulled(a_hide);
                    ++changed;
                }
            }
            return RE::BSVisit::BSVisitControl::kContinue;
        });
        if (changed) {
            logger::info("Campfire: its round stones {} ({} shape(s)); the stone fire pit's blocks {}", a_hide ? "hidden" : "shown again", seen, a_hide ? "stay" : "are gone");
        }
    }
    void         RefitCamp()
    {
        auto&       c = g_camps[kNeutral];
        const auto& s = Settings::Get();
        if (!c.active) {
            return;
        }
        const float newR = ClearR(kNeutral) + s.objectClearMarginUnits;
        const float oldR = g_clearedR > 0.0f ? g_clearedR : kClearRMax + s.objectClearMarginUnits;
        const bool  shrink = newR < oldR - 1.0f;  // a smaller foundation: what lay past it comes back
        std::size_t cleared = 0, back = 0;
        if (s.clearObjects) {
            if (shrink) {
                const auto n = c.flora.size();
                c.flora = Ground::RestoreFlora(c.flora, true);  // every ref we hid is shown again; those under the new disk are hidden again below
                back = n - c.flora.size();
            }
            const auto more = Ground::ClearObjects(c.center, newR, c.groundZ - 512.0f, c.groundZ + 700.0f, s.maxClearObjectUnits, s.clearLooseItems, nullptr);
            for (const auto id : more) {
                if (std::find(c.flora.begin(), c.flora.end(), id) == c.flora.end()) {
                    c.flora.push_back(id);
                    ++cleared;
                }
            }
        }
        bool leveled = false, grass = false;
        if (c.stroke && s.shapeTerrain) {
            SkyBuild::Terrain::FootprintRequest r;
            r.world = c.worldspace;
            r.x = c.center.x;
            r.y = c.center.y;
            r.flatRadius = FlatR(kNeutral);
            r.height = c.groundZ;
            r.ramp = s.bundleRampUnits;
            r.stroke = c.stroke;
            std::string err;
            leveled = SkyBuild::Terrain::QueueLevel(r, err);
            if (!leveled) {
                logger::warn("Camp refit: ground level not queued: {}", err);
            }
        }
        if (c.stroke && s.clearGrass) {
            if (shrink) {
                SkyBuild::Terrain::PaintGrass(c.worldspace, c.center.x, c.center.y, oldR, c.stroke, true);  // the grass past the new rim grows back
            }
            grass = SkyBuild::Terrain::PaintGrass(c.worldspace, c.center.x, c.center.y, newR, c.stroke, false);
        }
        g_clearedR = newR;
        g_keepUntil = clock::now() + 150s, g_keepNext = clock::now() + 4s;
        logger::info("Camp refit: levelled to {:.0f} ({}), cleared to {:.0f} ({} more object(s), {} shown again, grass {}{}); {}", FlatR(kNeutral), leveled, newR, cleared, back, grass,
            shrink ? ", the ring past the new rim restored" : "", SkyBuild::Terrain::GrassStatus());
    }
    // a camp's ground keeps its clearing for a couple of minutes after it is set up or refitted: cells and refs that stream in late
    // (the disk is up to 2.4 km across) are hidden when they arrive, the level is asked for again (it is idempotent) and the grass hider's
    // state is logged, so a patch of grass that shows says what the hider was doing
    void         GroundKeep()
    {
        auto& c = g_camps[kNeutral];
        if (!c.active) {
            g_clearedR = 0.0f;
            return;
        }
        const auto now = clock::now();
        if (g_clearedR <= 0.0f) {  // after a load: the first keep also re-asserts the clearing
            g_clearedR = ClearR(kNeutral) + Settings::Get().objectClearMarginUnits;
            g_keepUntil = now + 90s, g_keepNext = now;
        }
        if (now > g_keepUntil || now < g_keepNext) {
            return;
        }
        g_keepNext = now + 8s;
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || player->GetWorldspace() == nullptr || player->GetWorldspace()->GetFormID() != c.worldspace ||
            std::hypot(player->GetPosition().x - c.center.x, player->GetPosition().y - c.center.y) > 3200.0f) {
            return;
        }
        const auto& s = Settings::Get();
        std::size_t cleared = 0;
        if (s.clearObjects) {
            for (const auto id : Ground::ClearObjects(c.center, g_clearedR, c.groundZ - 512.0f, c.groundZ + 700.0f, s.maxClearObjectUnits, s.clearLooseItems, nullptr)) {
                if (std::find(c.flora.begin(), c.flora.end(), id) == c.flora.end()) {
                    c.flora.push_back(id);
                    ++cleared;
                }
            }
        }
        bool level = false;
        if (c.stroke && s.shapeTerrain && !SkyBuild::Terrain::Busy()) {
            SkyBuild::Terrain::FootprintRequest r;
            r.world = c.worldspace, r.x = c.center.x, r.y = c.center.y, r.flatRadius = FlatR(kNeutral), r.height = c.groundZ, r.ramp = s.bundleRampUnits, r.stroke = c.stroke;
            std::string err;
            level = SkyBuild::Terrain::QueueLevel(r, err);
        }
        const bool grass = c.stroke && s.clearGrass && SkyBuild::Terrain::PaintGrass(c.worldspace, c.center.x, c.center.y, g_clearedR, c.stroke, false);
        logger::info("Camp ground keep: radius {:.0f}, {} late object(s) hidden, level asked {}, grass newly painted {}; {}", g_clearedR, cleared, level, grass, SkyBuild::Terrain::GrassStatus());
    }
    bool AtYourCamp(RE::PlayerCharacter* a_player) { return AtHome(a_player); }
    bool AddonStanding(RE::TESBoundObject* a_base) { return AddonStandingOf(a_base); }
    void PackUpNoReturn(std::int32_t a_kind)
    {
        if (a_kind < 0 || a_kind >= kKinds || !g_camps[a_kind].active) {
            return;
        }
        g_noReturn = true;
        PackUp(a_kind, true);
        g_noReturn = false;
    }
    // ---- 0.53.5 remote break-down (the Hearthward page; see Doomed above) ----
    std::vector<PitchedCamp> PitchedCamps()
    {
        std::lock_guard lk(g_campListLock);
        return g_campList;
    }
    void RemoteBreakDown(std::int32_t a_kind)
    {
        if (a_kind < 0 || a_kind >= kKinds || !g_camps[a_kind].active) {
            Notify("That camp is not standing any more.");
            return;
        }
        auto&       c = g_camps[a_kind];
        const auto& d = kDefs[a_kind];
        // every reference the break-down takes down: the camp's pieces, the built pieces at it (and their lights), the foundation
        std::vector<Doomed> watch;
        for (std::size_t k = 0; k < c.objects.size(); ++k) {
            const bool chest = k < c.items.size() && c.items[k] < d.count && d.pieces[c.items[k]].it.role == Layouts::Role::kChest;
            watch.push_back({ c.objects[k], static_cast<std::uint8_t>(chest ? 2 : 0) });
        }
        std::vector<std::uint32_t> owners{ Arrange::OwnerId('C', std::to_string(a_kind)) };
        if (a_kind == kNeutral) {
            owners.push_back(Arrange::OwnerId('C', "4"));
        }
        std::size_t stashedFar = 0;
        for (const auto o : owners) {
            for (const auto& [id, chest] : Arrange::OwnedRefs(o)) {
                watch.push_back({ id, static_cast<std::uint8_t>(chest ? 2 : 0) });
            }
            stashedFar += Arrange::OwnerGoneUnloaded(o);  // built pieces not in memory: into the stash now (OwnerGone needs their position)
        }
        const auto where = LocationLabel(g_campLoc[a_kind]);
        logger::info("Remote break-down: {} at {} ({:.0f}, {:.0f}); {} reference(s) to take down, {} built piece(s) stashed unloaded", d.name, where.empty() ? "?" : where,
            c.center.x, c.center.y, watch.size(), stashedFar);
        PackUp(a_kind);  // the same break-down as by hand: the kit, the chest, the built pieces, the pup and the quests, the ground
        std::size_t queued = 0;
        for (const auto& w : watch) {
            auto* r = Ref(w.id);
            if (!r && w.id && std::ranges::none_of(g_doomed, [&](const Doomed& a_d) { return a_d.id == w.id; })) {
                g_doomed.push_back(w);
                ++queued;
            }
        }
        g_campLoc[a_kind] = 0;
        if (queued) {
            logger::info("Remote break-down: {} piece(s) are in an unloaded cell; queued to be taken down when it loads ({} waiting in all)", queued, g_doomed.size());
            Notify(std::format("{} broken down from afar. {} piece{} out there vanish{} as soon as that place loads again.", d.name, queued, queued == 1 ? "" : "s", queued == 1 ? "es" : ""));
        }
        CampListTick(RE::PlayerCharacter::GetSingleton());
    }
    // ---- 0.29.0 camp to base ----
    bool RetireCamp(std::int32_t a_kind, std::int32_t& a_items)
    {
        a_items = 0;
        if (a_kind < 0 || a_kind >= kKinds || a_kind == kNeutral || !g_camps[a_kind].active) {
            return false;
        }
        auto* player = RE::PlayerCharacter::GetSingleton();
        for (const auto id : g_camps[a_kind].objects) {  // every container of the camp empties into your pack first
            auto* r = Ref(id);
            auto* b = r ? r->GetBaseObject() : nullptr;
            if (player && b && b->Is(RE::FormType::Container)) {
                a_items += MoveAllItems(r, player);
            }
        }
        if (a_kind == kCaravan) {
            if (auto* trunk = TrunkRef(); trunk && player) {
                a_items += MoveAllItems(trunk, player);
            }
        }
        PackUpNoReturn(a_kind);
        logger::info("{}: retired (camp to base), {} item(s) to the player", kDefs[a_kind].id, a_items);
        return true;
    }
    RE::TESObjectREFR* NeutralChest()
    {
        if (!g_camps[kNeutral].active || !f.neutralChest) {
            return nullptr;
        }
        return Ref(PieceRef(kNeutral, f.neutralChest->GetFormID()));
    }
    std::vector<HuntUp> HunterUpgrades()
    {
        std::vector<HuntUp> out;
        auto*               player = RE::PlayerCharacter::GetSingleton();
        for (const auto& u : kUpgrades) {
            HuntUp h;
            h.bit = u.bit;
            h.rank = u.rank;
            h.name = u.name;
            h.brief = u.brief;
            h.built = HunterBit(u.bit);
            if (!h.built && player) {
                std::string missing, kills;
                HasCosts(player, u, missing);
                Sites::HuntReq(Sites::HuntUpSpend(u.rank), u.bit == 16 ? 200 : 0, kills, false);
                h.need = missing + (missing.empty() || kills.empty() ? "" : ", ") + kills;
            }
            out.push_back(std::move(h));
        }
        return out;
    }
    bool BuildHunterUpgrade(std::int32_t a_bit, std::string& a_msg)
    {
        auto*             player = RE::PlayerCharacter::GetSingleton();
        const UpgradeDef* u = nullptr;
        for (const auto& x : kUpgrades) {
            if (x.bit == a_bit) {
                u = &x;
            }
        }
        if (!player || !u) {
            return false;
        }
        std::string missing, kills;
        if (HunterBit(u->bit)) {
            a_msg = std::format("{} is already built.", u->name);
            return false;
        }
        if (HunterRank() < u->rank) {
            a_msg = std::format("{} needs Hunter rank {} (it is rank {}).", u->name, u->rank, HunterRank());
            return false;
        }
        const bool mats = HasCosts(player, *u, missing);
        const bool slain = Sites::HuntReq(Sites::HuntUpSpend(u->rank), u->bit == 16 ? 200 : 0, kills, false);
        if (!mats || !slain) {
            a_msg = std::format("Need: {}{}{}.", missing, missing.empty() || kills.empty() ? "" : ", ", kills);
            return false;
        }
        PayCosts(player, *u);
        Sites::HuntReq(Sites::HuntUpSpend(u->rank), u->bit == 16 ? 200 : 0, kills, true);
        g_hunter.mask |= (1u << u->bit);
        PublishHunter();
        LedgerCheck();
        logger::info("Hunter upgrade {} built as style pieces: mask {:08X}", u->name, g_hunter.mask);
        a_msg = std::format("You build the {}.", u->name);
        return true;
    }
    std::vector<RE::FormID> HunterUpgradeForms(std::int32_t a_bit)
    {
        std::vector<RE::FormID> out;
        bool                    prevResolved = false;
        for (const auto& p : BundleLayouts::kHunter) {
            if (p.alt && prevResolved) {
                continue;  // the Campfire piece before it is there
            }
            auto* base = Bound(p.it.id, p.it.plugin);
            prevResolved = base != nullptr;
            if (p.up == a_bit && base) {
                out.push_back(base->GetFormID());
            }
        }
        return out;
    }
    void GrantHunterRest() { ApplyHunterBuffNow(); }
    std::int32_t RefundRecipe(RE::TESBoundObject* a_item, std::int32_t a_count, std::string& a_what)
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!dh || !player || !a_item || a_count <= 0) {
            return 0;
        }
        std::int32_t n = 0;
        for (auto* cobj : dh->GetFormArray<RE::BGSConstructibleObject>()) {
            if (!cobj || cobj->createdItem != a_item) {
                continue;
            }
            cobj->requiredItems.ForEachContainerObject([&](RE::ContainerObject& a_c) {
                if (a_c.obj && a_c.count > 0 && a_c.obj->GetFormID() != 0xF) {  // never gold
                    player->AddObjectToContainer(a_c.obj, nullptr, a_c.count * a_count, nullptr);
                    n += a_c.count * a_count;
                    const char* nm = a_c.obj->GetName();
                    a_what += std::format("{}{} {}", a_what.empty() ? "" : ", ", a_c.count * a_count, nm && *nm ? nm : "?");
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            break;  // the first recipe that makes it
        }
        return n;
    }
    std::int32_t RetireBundles(std::string& a_log, bool a_giveKit)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return 0;
        }
        std::int32_t removed = 0;
        for (std::int32_t k = 0; k < kKinds; ++k) {
            if (k == kNeutral || !f.bundle[k]) {
                continue;
            }
            std::int32_t have = 0;
            for (const auto& [obj, cnt] : player->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == f.bundle[k]; })) {
                have += cnt;
            }
            if (have <= 0) {
                continue;
            }
            std::string what;
            RefundRecipe(f.bundle[k], have, what);
            player->RemoveItem(f.bundle[k], have, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            removed += have;
            a_log += std::format("{}{} x{} ({})", a_log.empty() ? "" : "; ", kDefs[k].name, have, what.empty() ? "no recipe materials" : "refunded: " + what);
        }
        if (a_giveKit && removed > 0 && !g_camps[kNeutral].active && f.bundle[kNeutral]) {
            std::int32_t kits = 0;
            for (const auto& [obj, cnt] : player->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == f.bundle[kNeutral]; })) {
                kits += cnt;
            }
            if (kits == 0) {
                player->AddObjectToContainer(f.bundle[kNeutral], nullptr, 1, nullptr);
                a_log += "; a Camp Kit given (no camp stood and none was carried)";
            }
        }
        return removed;
    }
    std::int32_t HunterPoints() { return g_hunter.points; }
    bool         HunterLearned() { return g_hunter.learned; }
    // a style dedication (legacy site ledgers): the neutral camp is packed away (no Camp Kit back) and the style's camp is
    // pitched where you stand; 0.36.2: there is no dropping a bundle any more, and a retired style refuses as usual
    void DedicateNeutral(std::int32_t a_kind)
    {
        if (a_kind < 0 || a_kind >= kKinds || a_kind == kNeutral) {
            return;
        }
        if (g_camps[kNeutral].active) {
            g_noReturn = true;
            PackUp(kNeutral, true);
            g_noReturn = false;
        }
        if (a_kind == kHunter) {
            TeachSetUpCamp("dedication");
        }
        Notify(std::format("Your camp is now a {}.", kDefs[a_kind].name));
        SetUp(a_kind);
    }

    // 0.27.0 arrange mode: every standing camp's placed pieces (not Campfire's interactive fire, the War Camp's display
    // weapons or the moved-in caravan trunk, which keep their own spots)
    std::vector<TestPiece> TestCampPieces(std::int32_t a_kind)
    {
        std::vector<TestPiece> out;
        if (a_kind < 0 || a_kind >= kKinds || !g_camps[a_kind].active) {
            return out;
        }
        const auto& c = g_camps[a_kind];
        for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
            auto* r = Ref(c.objects[k]);
            if (!r || !r->GetBaseObject()) {
                continue;
            }
            const auto& it = kDefs[a_kind].pieces[c.items[k]].it;
            out.push_back(TestPiece{ c.objects[k], r->GetBaseObject()->GetFormID(), it.editorID ? it.editorID : "", it.role == Layouts::Role::kStation && it.id == BundleLayouts::kBuilderCamp });
        }
        return out;
    }
    std::vector<std::array<std::string, 3>> TestPlacement(std::int32_t a_kind)
    {
        std::vector<std::array<std::string, 3>> out;
        if (a_kind < 0 || a_kind >= kKinds || !g_camps[a_kind].active) {
            out.push_back({ "SKIP", "camp placement", "no camp standing" });
            return out;
        }
        auto&       c = g_camps[a_kind];
        const auto& d = kDefs[a_kind];
        // one of each piece
        std::unordered_map<RE::FormID, int> n;
        std::string                         dup;
        for (const auto id : c.objects) {
            if (auto* r = Ref(id); r && r->GetBaseObject() && !r->IsDisabled() && !r->IsDeleted()) {
                if (++n[r->GetBaseObject()->GetFormID()] == 2) {
                    dup += std::format("{}{}", dup.empty() ? "" : ", ", r->GetBaseObject()->GetName());
                }
            }
        }
        // strays: run-time copies of a layout prop inside the disk that the camp does not track (read-only count)
        int strays = 0;
        {
            RE::TESObjectREFR* anchor = nullptr;
            for (const auto id : c.objects) {
                if (auto* r = Ref(id); r && r->GetParentCell()) {
                    anchor = r;
                    break;
                }
            }
            std::unordered_set<RE::FormID> bases, tracked;
            for (std::size_t i = 0; i < d.count; ++i) {
                const auto& it = d.pieces[i].it;
                if ((it.role == Layouts::Role::kDecor || it.role == Layouts::Role::kBed) && !IsFxLike(it)) {
                    if (auto* bb = Bound(it.id, it.plugin)) {
                        bases.insert(bb->GetFormID());
                    }
                }
            }
            for (const auto& cc : g_camps) {
                tracked.insert(cc.objects.begin(), cc.objects.end());
            }
            if (auto* tes = RE::TES::GetSingleton(); tes && anchor) {
                tes->ForEachReferenceInRange(anchor, d.flatRadius + 120.0f, [&](RE::TESObjectREFR* a_ref) {
                    auto* b = a_ref ? a_ref->GetBaseObject() : nullptr;
                    if (b && bases.contains(b->GetFormID()) && ClearGuard::IsRuntime(a_ref->GetFormID()) && !tracked.contains(a_ref->GetFormID()) && !a_ref->IsDisabled() &&
                        !a_ref->IsDeleted() && !Arrange::IsFree(a_ref->GetFormID())) {
                        ++strays;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
        }
        out.push_back({ dup.empty() && strays == 0 ? "PASS" : "FAIL", "no duplicate camp props", dup.empty() && strays == 0 ? std::format("{} pieces, one of each, no strays", c.objects.size()) : std::format("twice: {}; strays {}", dup, strays) });
        // no two footprints on one spot
        const auto  props = CampProps(a_kind);
        std::string clash;
        for (std::size_t i = 0; i < props.size(); ++i) {
            for (std::size_t j = i + 1; j < props.size(); ++j) {
                if (!props[i].tent && !props[j].tent && BoxHit(props[i].ft, props[j].ft)) {
                    const auto& ea = d.pieces[c.items[props[i].k]].it.editorID;
                    const auto& eb = d.pieces[c.items[props[j].k]].it.editorID;
                    const auto  isRug = [](const std::string& e) { return e.starts_with("PeltFloor"); };
                    const auto  isBed = [](const std::string& e) { return e.starts_with("Bedroll"); };
                    if ((isRug(ea) && isBed(eb)) || (isRug(eb) && isBed(ea))) {
                        continue;  // a fur rug laid under a bedroll is the layout's design (the rug is flat, the bed lies on it)
                    }
                    clash += std::format("{}{} / {}", clash.empty() ? "" : "; ", d.pieces[c.items[props[i].k]].it.editorID, d.pieces[c.items[props[j].k]].it.editorID);
                }
            }
        }
        out.push_back({ clash.empty() ? "PASS" : "FAIL", "no overlapping camp props", clash.empty() ? std::format("{} props, every footprint its own", props.size()) : clash });
        // every prop's bottom clears the ground under it
        std::string sunk;
        int         sampled = 0;
        float       margin = 1e9f;
        for (std::size_t k = 0; k < c.objects.size() && k < c.items.size(); ++k) {
            auto* r = Ref(c.objects[k]);
            if (!r || r->IsDisabled() || r->IsDeleted() || !r->GetParentCell() || IsCampfirePlugin(d.pieces[c.items[k]].it) || c.objects[k] == c.campfireRef) {
                continue;
            }
            const auto ft = FootOf(r, r->GetPosition(), r->GetAngle().z);
            float      gmax = 0.0f;
            if (!GroundUnder(ft, c.groundZ, gmax)) {
                continue;
            }
            ++sampled;
            const float m = r->GetPosition().z + ft.minZ - gmax;
            margin = std::min(margin, m);
            if (m < -6.0f) {
                sunk += std::format("{}{} ({:.0f} below)", sunk.empty() ? "" : ", ", d.pieces[c.items[k]].it.editorID, -m);
            }
        }
        out.push_back({ sampled == 0 ? "WARN" : sunk.empty() ? "PASS" : "FAIL", "camp props stand on the ground (bottom bound >= ground - 6)",
            sampled == 0 ? "no piece's ground was loaded" : sunk.empty() ? std::format("{} pieces, lowest clearance {:.1f} units", sampled, margin) : "under the ground: " + sunk });
        // 0.31.6: no rock-like static still stands under the camp's disk (the ground cast sees what the physics world holds)
        {
            std::string rocks, kept;
            std::unordered_set<RE::FormID> seenRock;
            int         rays = 0;
            for (float dx = -d.clearRadius; dx <= d.clearRadius; dx += 90.0f) {
                for (float dy = -d.clearRadius; dy <= d.clearRadius; dy += 90.0f) {
                    if (std::hypot(dx, dy) > d.clearRadius) {
                        continue;
                    }
                    ++rays;
                    for (const auto& h : Ground::CastDown(RE::NiPoint3{ c.center.x + dx, c.center.y + dy, c.groundZ + 320.0f }, 640.0f, 4)) {
                        auto* r = h.ref && seenRock.insert(h.ref).second ? Ref(h.ref) : nullptr;
                        auto* b = r ? r->GetBaseObject() : nullptr;
                        auto* m = b ? b->As<RE::TESModel>() : nullptr;
                        auto* bo = b ? b->As<RE::TESBoundObject>() : nullptr;
                        if (!r || !m || !m->GetModel() || !bo || r->IsDisabled() || !PlacementMath::IsRockLike(m->GetModel()) || PlacementMath::IsLandscapeScale(m->GetModel())) {
                            continue;
                        }
                        const auto& bd = bo->boundData;
                        const float half = 0.5f * std::max({ static_cast<float>(bd.boundMax.x - bd.boundMin.x), static_cast<float>(bd.boundMax.y - bd.boundMin.y) }) * r->GetScale();
                        if (Ground::LeftOnPurpose(h.ref)) {
                            kept += std::format("{}{:08X}", kept.empty() ? "" : ", ", h.ref);  // protected on purpose: the camp sits on top of it
                            continue;
                        }
                        if (half <= Settings::Get().maxClearObjectUnits && !r->HasQuestObject()) {
                            rocks += std::format("{}{:08X} ({})", rocks.empty() ? "" : ", ", h.ref, m->GetModel());
                        }
                    }
                }
            }
            out.push_back({ rays == 0 ? "WARN" : rocks.empty() ? "PASS" : "FAIL", "no rock-like static under the camp disk (ground cast)",
                rocks.empty() ? std::format("{} rays, nothing rock-like left standing there{}", rays, kept.empty() ? "" : "; kept on purpose (scripted/quest/owned), the camp sits on top: " + kept) : "still standing: " + rocks });
        }
        return out;
    }
    // 0.42.0 test mode: the Set up Camp rules. The pure rules (CampRules.h, also host-tested), the location keywords, known
    // interiors judged by their own location (an inn and a house refused; a barrow and a mine allowed), and the verdict here.
    std::vector<std::array<std::string, 3>> TestPitchRules()
    {
        std::vector<std::array<std::string, 3>> out;
        using namespace CampRules;
        {
            const bool ok = EnemyBlock(false, { ActorView{ false, false, true, false, false, 300.0f } }, kDefaultHostileRadius) == Enemy::kNone &&
                            EnemyBlock(false, { ActorView{ false, false, true, true, false, 300.0f } }, kDefaultHostileRadius) == Enemy::kHostileNear &&
                            EnemyBlock(false, { ActorView{ true, false, true, true, true, 50.0f } }, kDefaultHostileRadius) == Enemy::kNone &&
                            EnemyBlock(true, {}, kDefaultHostileRadius) == Enemy::kPlayerInCombat &&
                            PlaceBlock(PlaceView{ true, false, 0, false, false }) == CampRules::Place::kOk && PlaceBlock(PlaceView{ true, false, kLocInn, false, false }) == CampRules::Place::kTownInterior &&
                            PlaceBlock(PlaceView{ false, false, kLocCity, true, false }) == CampRules::Place::kCityStreets;
            out.push_back({ ok ? "PASS" : "FAIL", "pitch rules (enemies, interiors)", ok ? "an unaware hostile, a dead one: no block; an aware one, a fight, an inn, the city streets: blocked" : "a rule answered wrong" });
        }
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            out.push_back({ "SKIP", "pitch rules in the game", "no player" });
            return out;
        }
        const auto bitsHere = LocBits(player, player->GetParentCell(), true);  // resolves the keywords once
        int        found = 0;
        for (const char* e : { "LocTypeCity", "LocTypeTown", "LocTypeSettlement", "LocTypeInn", "LocTypeHouse", "LocTypePlayerHouse", "LocTypeStore", "LocTypeCastle",
                 "LocTypeHabitation", "LocTypeDwelling" }) {
            found += RE::TESForm::LookupByEditorID<RE::BGSKeyword>(e) ? 1 : 0;
        }
        out.push_back({ found == 10 ? "PASS" : "FAIL", "settlement location keywords", std::format("{} of 10 found by editor ID", found) });
        struct Known
        {
            const char* cell;
            bool        blocked;
        };
        for (const auto& k : { Known{ "WhiterunBanneredMare", true }, Known{ "RiverwoodSleepingGiantInn", true }, Known{ "WhiterunBreezehome", true }, Known{ "BleakFallsBarrow01", false },
                 Known{ "EmbershardMine", false } }) {
            auto* cell = RE::TESForm::LookupByEditorID<RE::TESObjectCELL>(k.cell);
            auto* loc = cell ? cell->GetLocation() : nullptr;
            if (!loc) {
                out.push_back({ "SKIP", std::format("interior {}", k.cell), cell ? "the cell has no location" : "cell not found by editor ID" });
                continue;
            }
            std::uint32_t bits = 0;
            for (auto* l = loc; l; l = l->parentLoc) {
                for (const char* e : { "LocTypeCity", "LocTypeTown", "LocTypeSettlement", "LocTypeInn", "LocTypeHouse", "LocTypePlayerHouse", "LocTypeStore", "LocTypeCastle",
                         "LocTypeHabitation", "LocTypeDwelling" }) {
                    if (auto* kw = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(e); kw && l->HasKeyword(kw)) {
                        bits |= 1u;
                    }
                }
            }
            PlaceView pv{ true, cell->cellFlags.any(RE::TESObjectCELL::Flag::kPublicArea), bits ? kLocTown : 0u, false, false };
            const bool blocked = PlaceBlock(pv) != CampRules::Place::kOk;
            out.push_back({ blocked == k.blocked ? "PASS" : "FAIL", std::format("interior {}", k.cell),
                std::format("location '{}': {} (expected {})", loc->GetName(), blocked ? "refused" : "allowed", k.blocked ? "refused" : "allowed") });
        }
        auto*      cell = player->GetParentCell();
        const bool indoors = cell && cell->IsInteriorCell();
        PlaceView  pv{ indoors, indoors && cell->cellFlags.any(RE::TESObjectCELL::Flag::kPublicArea), indoors ? bitsHere : LocBits(player, cell, false), false,
             Settings::Get().blockInSettlements };
        pv.cityWorld = !indoors && player->GetWorldspace() && player->GetWorldspace()->parentWorld;
        float       nearest = 0.0f;
        std::string who;
        const auto  en = PitchEnemy(player, nearest, who);
        out.push_back({ "INFO", "Set up Camp here",
            std::format("{} {:08X}: place rule {}, enemies {}{}, hostile radius {:.0f}, interior camps {}", indoors ? "interior" : "exterior", cell ? cell->GetFormID() : 0u,
                static_cast<int>(PlaceBlock(pv)), static_cast<int>(en), who.empty() ? "" : " (" + who + ")", Settings::Get().pitchHostileRadius, Settings::Get().interiorCamps) });
        return out;
    }
    // 0.31.6 test mode: pack the standing camp away (no kit back) and pitch it again here, so the clearing and the ground
    // placement run on the real spot (the RockShelf under Renzo's camp); TestPlacement then checks the result
    std::vector<std::array<std::string, 3>> TestReplaceCamp()
    {
        std::vector<std::array<std::string, 3>> out;
        constexpr std::int32_t                  k = kNeutral;
        auto*                                   player = RE::PlayerCharacter::GetSingleton();
        if (!player || !g_camps[k].active || !player->GetParentCell() || player->GetParentCell()->IsInteriorCell()) {
            out.push_back({ "SKIP", "camp pitched again on the spot", "no neutral camp standing outdoors" });
            return out;
        }
        const auto n0 = DebugCount(k);
        PackUpNoReturn(k);
        const bool packed = !g_camps[k].active;
        SetUp(k);
        const bool again = g_camps[k].active;
        const auto cleared = g_camps[k].flora.size();
        out.push_back({ packed && again ? "PASS" : "FAIL", "the camp packs up and is pitched again on the spot",
            std::format("packed {}, standing again {}, {} refs cleared, {} pieces, kits {} -> {}", packed, again, cleared, g_camps[k].objects.size(), n0, DebugCount(k)) });
        return out;
    }

    void ForEachArrangeable(const Arrange::Visit& a_fn)
    {
        auto* fire = CampfireBase();
        for (std::int32_t k = 0; k < kKinds; ++k) {
            const auto& c = g_camps[k];
            if (!c.active) {
                continue;
            }
            const auto owner = Arrange::OwnerId('C', std::to_string(k));
            for (const auto id : c.objects) {
                auto* r = Ref(id);
                if (!r || id == c.campfireRef || (fire && r->GetBaseObject() == fire) || (f.trunk && r->GetBaseObject() == f.trunk)) {
                    continue;
                }
                a_fn(id, owner, c.center, c.heading);
            }
        }
    }
}

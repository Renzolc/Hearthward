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

// 0.10.0 Site Ledgers. A data-driven copy of the Hunter's Ledger (HunterLedger.inl) for the other sites: a board
// placed with the site (offerings -> points -> ranks I-V), upgrades built from the board (pieces placed by the
// DLL, rested effects, provisions, stations), five quests run by a small step engine and mirrored in the journal,
// unique foes at the end of marker trails, and a companion. Rested gating: the site's ranks/rewards/upgrade
// spells ride on the host's own sleep buff (Lair/Bundles add and remove it), so they last exactly as long.
#include "Sites.h"
#include "PlaceId.h"
#include "PlacementMath.h"
#include "Arrange.h"
#include "Sounds.h"
#include "Catalog.h"
#include "Bundles.h"
#include "DayNight.h"
#include "Lair.h"
#include "WardFx.h"
#include "Settings.h"
#include "SiteTypes.h"
#include "SleepEvent.h"
#include "SiteDefs.inl"
#include "BaseDefs.inl"
#include "FoundationMath.h"
#include "Ground.h"
#include "NavmeshBridge.h"
#include "terrain/TerrainTool.h"

#include <fstream>
#include <map>
#include <set>

namespace HW::Sites
{
    namespace
    {
        using namespace std::chrono_literals;
        using clock = std::chrono::steady_clock;
        using namespace Data;

        constexpr const char* kPlugin = "Hearthward.esp";
        constexpr std::uint32_t kRecord = 'HWS1';
        constexpr std::uint32_t kVersion = 15;  // 0.37.2: + camp points earned at the camp  // 0.31.0: + home defense  // 0.30.0: + bases built piece by piece  // 0.29.0: + the camp ledger and the camp-to-base migration report  // 0.26.0: + decor, cross-path slots, the sleep-buff stack  // 0.25.0: + objectives (kill banks, lifetime counts, places, nights, earned pets, rank floors)  // 0.24.0: + per-site customization (pet, light, container sets)  // 0.23.0: + staff, pets, wanderers, Horse's Rest  // 0.22.0: + portal stones  // 0.21.0: + permanent bases  // 0.20.0: + First Ward casts, attunement  // 0.17.0: + comfort, bounty, cosmetics; 0.18.0: + 6th quest, raid, trophies, dreams; 0.19.0: + site instances
        constexpr std::int32_t  kRankPoints[5] = { 5, 15, 30, 50, 80 };  // 0.37.2: was 10, 35, 80, 150, 260
        constexpr RE::FormID    kLairStorageRef = 0x805, kCaravanTrunkRef = 0xE19;
        constexpr RE::FormID    kOffChest = 0x01, kOffChestRef = 0x2F, kHoldingMarker = 0x806;
        constexpr RE::FormID    kOffMarker = 0x02, kOffStation = 0x06, kOffQuest = 0x09, kOffRank = 0x0E;
        constexpr RE::FormID    kPlayerFaction = 0x00000DB1, kMarriedFaction = 0x000C6472, kLoversComfort = 0x000CDA1D, kGold = 0x0000000F;
        constexpr float         kUnitsPerM = 70.0f;
        constexpr RE::FormID    kHunterRankGlobal = 0xE6A;  // HW_HunterRank (Bundles keeps it current)
        constexpr std::size_t   kN = std::size(kSites);
        constexpr std::size_t   kQ = 6;           // 0.18.0: five quests + the companion's follow-up
        constexpr std::size_t   kProvSlots = 18;  // 12 upgrades + 6 quests (17 before co-save v3)

        struct Trail
        {
            RE::FormID   world{ 0 };
            RE::NiPoint3 pos[4]{};
            RE::FormID   marker{ 0 };
            RE::FormID   foe{ 0 };
            std::int32_t quest{ -1 };
            std::uint8_t found{ 0 };    // markers found (0-3)
            std::uint8_t boosted{ 0 };  // foe Health raised
            std::uint8_t planned{ 0 };
        };
        struct State
        {
            std::int32_t                           points{ 0 };
            std::uint32_t                          mask{ 0 };
            std::array<std::uint16_t, kQ>           stage{};
            std::array<std::int32_t, kQ>            count{};
            std::array<std::int32_t, kQ>            since{};  // game day the current step began
            std::array<std::vector<RE::FormID>, kQ> seen;     // distinct locations / objects of the current step
            Trail                                  trail;
            std::array<std::int32_t, kProvSlots>   provDay{};
            std::array<float, 3>                   stationAt{};  // game hours (cure) / day + 1 (study) of the last use
            std::int32_t                           healDay{ -1 };
            float                                  loverUntil{ 0.0f };
            std::vector<RE::FormID>                refs;  // board + upgrade pieces
            std::uint32_t                          builtMask{ 0 };
            std::uint8_t                           builtBoard{ 0 };
            RE::NiPoint3                           builtAt{};
            RE::FormID                             companion{ 0 };
            RE::FormID                             npc{ 0 };
            std::int32_t                           npcQuest{ -1 };
            std::uint8_t                           follow{ 0 };
            // 0.17.0 (saved, HWS1 v2)
            float                                  comfort{ 100.0f };  // 9: upkeep, 25-100
            std::int32_t                           visitDay{ -1 };
            std::int32_t                           decayDay{ -1 };
            std::int32_t                           tidyDay{ -1 };
            RE::FormID                             bountyLoc{ 0 };  // 2: the contract's location
            std::uint8_t                           bountyFort{ 0 };
            std::int32_t                           bountyDay{ 0 };
            std::int32_t                           bountiesDone{ 0 };
            std::uint8_t                           banner{ 0 }, rug{ 0 }, dome{ 0 };  // 16: style index + 1 (0 = none / own colour)
            std::uint32_t                          builtCos{ 0 };
            // 0.18.0 (saved, HWS1 v3)
            std::int32_t                           raidDay{ -100 };  // 3: the last raid (start day)
            std::uint8_t                           raidOn{ 0 };      //    attackers out
            std::uint8_t                           raidWon{ 0 };
            std::vector<RE::FormID>                raiders;          //    attackers (live and dead; cleaned up when you leave)
            std::array<std::uint8_t, 5>            trophies{};       // 7: kind + 1 per display slot
            std::int32_t                           dreamDay{ -100 }; // 12
            std::int32_t                           dreamUntil{ 0 };
            std::vector<RE::FormID>                dreamRefs;        //    the cache chest / ingredient spot
            // 0.23.0 (saved, HWS1 v8)
            std::uint8_t                           staff{ 0 };       // #10: bit r hired (0 cook, 1 guard, 2 smith)
            std::array<std::int32_t, 3>            staffDay{};       //      the day their goods were last left
            std::array<RE::FormID, 3>              staffRef{};       //      the placed staff
            RE::FormID                             pet{ 0 };         // #13: the lair pet
            std::int32_t                           petDay{ -100 };   //      the day it died (a new one comes the next day)
            RE::FormID                             guest{ 0 };       // #14: the wanderer here now
            std::int8_t                            guestKind{ -1 };
            std::uint8_t                           guestDone{ 0 };   //      bit 0 traded, bit 1 rumor told
            std::int32_t                           guestDay{ -100 }; //      the day the last one came
            float                                  guestUntil{ 0.0f };
            // 0.24.0 (saved, HWS1 v9): per-site customization, kept with the site instance
            std::uint8_t                           petKind{ 0 };     //      0 the site's own pet, 1.. a chosen kind, 255 none
            std::array<char, 24>                   petName{};        //      its name ("" = the kind's own)
            std::uint8_t                           lightSet{ 0 };    //      0 as built, 1.. braziers and candles
            std::uint8_t                           boxSet{ 0 };      //      0 as built, 1.. barrels and crates
            std::uint8_t                           lookSet{ 0 };     //      the last style preset applied (display)
            std::array<std::uint8_t, 12>           pieceVar{};       //      per upgrade: the variant of its pieces (0 as built)
            // 0.25.0 (saved, HWS1 v10)
            std::uint8_t                           rankFloor{ 0 };   //      the highest rank reached (kept when the tier gates change)
            std::int32_t                           petGiftDay{ -100 }; //    the day the pet last left a gift (its role)
            // 0.26.0 (saved, HWS1 v11)
            std::uint8_t                           decor{ 0 };       //      the building bench: bit n = decor piece n built
            std::array<std::uint8_t, 2>            cross{};          //      cross-path slots: the element's style (site index + 1), 0 empty
            // not saved (0.26.0): the snap pass after a rebuild
            clock::time_point                      snapAt{};
            std::int32_t                           snapLeft{ 0 };
            // not saved (0.18.0)
            bool                                   wasAt{ false };
            clock::time_point                      raidAt{};         // the attackers come at this time (0: none pending)
            clock::time_point                      raidPoke{};
            std::vector<RE::FormID>                shocked;          // attackers the dome threw back
            float                                  lifeAt{ -1.0f };  // 4: game hours of the companion's last errand
            float                                  sayAt{ -100.0f }; //    and of its last line
            std::int32_t                           lifePhase{ -1 };
            // not saved
            float                                  nightMul{ 1.0f };  // 15: the magnitude multiplier last applied
            std::int32_t                           domeSent{ -1 };
            std::int32_t                           warnedDay{ -1 };
            bool                                   refreshSpells{ true };
            bool                                   verify{ true };
        };
        std::array<State, kN> g_s{};
        std::array<std::int32_t, std::size(kTrophyKinds)> g_trophyPending{};  // 0.18.0 #7: trophies taken, not yet mounted (saved)
        bool                  g_testForce{ false };  // 0.24.3: ClaimHost lets a test-spawned site through (test mode only; never saved)
        std::uint32_t         g_loadedVersion{ 0 };  // 0.24.2: the HWS1 version of the record this session loaded (0: none); read by the test mode
        std::int32_t          g_seasonApplied{ -1 };                              // 0.18.1 #5: the season whose rested spell is on (0 none)
        std::int32_t          g_siteHere{ -1 };                                   // 0.18.1 #11: the HW_SiteHere value last written
        std::int32_t          g_trophyApplied{ -1 };                              //            the trophy spell's current count
        float                 g_sleepStart{ 0.0f };
        RE::FormID            g_lastLocation{ 0 };
        clock::time_point     g_lastSlow{};

        // ---- small helpers ----
        float HoursNow()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetHoursPassed() : 0.0f;
        }
        std::int32_t DayNow() { return static_cast<std::int32_t>(std::floor(HoursNow() / 24.0f)); }
        void         Notify(const std::string& a_text)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_text.c_str());
            logger::info("HUD: {}", a_text);
        }
        void         QueueMain(std::function<void()> a_fn)
        {
            if (auto* t = SKSE::GetTaskInterface()) {
                t->AddTask(std::move(a_fn));
            }
        }
        RE::TESObjectREFR* Ref(RE::FormID a_id)
        {
            auto* r = a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr;
            return (r && !r->IsDeleted()) ? r : nullptr;
        }
        RE::Actor* LiveActor(RE::FormID a_id)
        {
            auto* a = a_id ? RE::TESForm::LookupByID<RE::Actor>(a_id) : nullptr;
            return (a && !a->IsDead() && !a->IsDeleted()) ? a : nullptr;
        }
        RE::TESForm* Lookup(const Form& a_f)
        {
            if (!a_f.plugin || !a_f.id) {
                return nullptr;
            }
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? ::HW::Integrations::LookupForm(dh, a_f.id, a_f.plugin) : nullptr;
        }
        template <class T>
        T* Own(RE::FormID a_local)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* f = dh ? ::HW::Integrations::LookupForm(dh, a_local, kPlugin) : nullptr;  // 0.31.1: As<> (LookupForm<T> fails for TESBoundObject)
            return f ? f->As<T>() : nullptr;
        }
        RE::TESBoundObject* Bound(const Form& a_f)
        {
            auto* f = Lookup(a_f);
            return f ? f->As<RE::TESBoundObject>() : nullptr;
        }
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
        void Take(RE::PlayerCharacter* a_player, RE::TESBoundObject* a_obj, std::int32_t a_n)
        {
            if (a_player && a_obj && a_n > 0) {
                a_player->RemoveItem(a_obj, a_n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            }
        }
        float        Dist2D(const RE::NiPoint3& a, const RE::NiPoint3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
        RE::NiPoint3 Local(const RE::NiPoint3& a_center, float a_heading, float a_x, float a_y)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            return { a_center.x + a_x * c + a_y * s, a_center.y - a_x * s + a_y * c, a_center.z };
        }
        bool GroundAt(float a_x, float a_y, float a_nearZ, float& a_z)
        {
            auto* tes = RE::TES::GetSingleton();
            float h = 0.0f;
            if (tes && tes->GetLandHeight(RE::NiPoint3{ a_x, a_y, a_nearZ + 1500.0f }, h) && std::abs(h - a_nearZ) < 2500.0f) {
                a_z = h;
                return true;
            }
            return false;
        }
        const char* Roman(std::int32_t a_r)
        {
            static constexpr const char* k[6] = { "0", "I", "II", "III", "IV", "V" };
            return k[std::clamp(a_r, 0, 5)];
        }
        std::int32_t RankOf(std::int32_t a_points)
        {
            std::int32_t r = 0;
            while (r < 5 && a_points >= kRankPoints[r]) {
                ++r;
            }
            return r;
        }
        void Calm(RE::Actor* a_actor)
        {
            if (auto* pf = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerFaction)) {
                a_actor->AddToFaction(pf, 0);
            }
            a_actor->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 0.0f);
            if (a_actor->IsHostileToActor(RE::PlayerCharacter::GetSingleton())) {
                a_actor->StopCombat();
            }
        }
        void Unplace(RE::FormID& a_id)
        {
            if (auto* r = Ref(a_id)) {
                r->Disable();
                r->SetDelete(true);
            }
            a_id = 0;
        }
        bool Rested(const SiteDef& d)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* buff = Own<RE::SpellItem>(d.baseBuff);
            return player && buff && player->HasSpell(buff);
        }
        bool On() { return Settings::Get().siteLedgers; }
        bool InstOn();  // 0.19.0 (SiteInstances.inl)
        std::uint32_t EffMask(std::size_t a_i);           // 0.30.0 (BaseBuild.inl): upgrades in effect (placed style pieces in camp-to-base mode)
        bool          StyleStationActivated(RE::FormID a_ref);
        std::int32_t  StyleSlept(float a_slept);
        RE::TESObjectREFR* StyleChest();
        bool          C2B();                              // Chain.inl
        void FirstWardCast(RE::PlayerCharacter* a_player);  // 0.20.0 (SiteInstances.inl)

        // ---- 0.18.1 #5 seasons: Seasons of Skyrim's own month map when it is installed, else the calendar ----
        struct SeasonSource
        {
            bool         po3{ false };         // po3_SeasonsOfSkyrim.dll loaded
            bool         landscapes{ false };  // Seasonal Landscapes.esp loaded (report only; it follows po3's seasons)
            std::int32_t type{ 5 };            // po3 "Season Type": 0 off, 1-4 permanent, 5 seasonal
            std::int32_t months[12]{ 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 1 };
        };
        SeasonSource g_seasonSrc;
        std::string  Trim(std::string a_s)
        {
            const auto b = a_s.find_first_not_of(" \t\r\n");
            const auto e = a_s.find_last_not_of(" \t\r\n");
            return b == std::string::npos ? std::string{} : a_s.substr(b, e - b + 1);
        }
        void DetectSeasons()
        {
            g_seasonSrc = {};
            for (std::size_t m = 0; m < 12; ++m) {
                g_seasonSrc.months[m] = kSeasonMonths[m];
            }
            if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                g_seasonSrc.landscapes = ::HW::Integrations::LookupLoadedModByName(dh, "Seasonal Landscapes.esp"sv) != nullptr;
            }
            g_seasonSrc.po3 = ::HW::Integrations::DllLoaded(L"po3_SeasonsOfSkyrim.dll");
            if (g_seasonSrc.po3) {
                static constexpr const char* kMonthKeys[12] = { "Morning Star", "Sun's Dawn", "First Seed", "Rain's Hand", "Second Seed", "Mid Year",
                    "Sun's Height", "Last Seed", "Hearthfire", "Frost Fall", "Sun's Dusk", "Evening Star" };
                std::ifstream in("Data/SKSE/Plugins/po3_SeasonsOfSkyrim.ini");
                std::string   line, section;
                while (in && std::getline(in, line)) {
                    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) {
                        line = line.substr(3);  // UTF-8 BOM
                    }
                    line = Trim(line);
                    if (line.empty() || line[0] == ';' || line[0] == '#') {
                        continue;
                    }
                    if (line[0] == '[') {
                        section = line;
                        continue;
                    }
                    const auto eq = line.find('=');
                    if (section != "[Settings]" || eq == std::string::npos) {
                        continue;
                    }
                    const auto key = Trim(line.substr(0, eq));
                    const auto val = std::atoi(Trim(line.substr(eq + 1)).c_str());
                    if (key == "Season Type") {
                        g_seasonSrc.type = std::clamp(val, 0, 5);
                    }
                    for (std::size_t m = 0; m < 12; ++m) {
                        if (key == kMonthKeys[m]) {
                            g_seasonSrc.months[m] = std::clamp(val, 0, 4);
                        }
                    }
                }
            }
            logger::info("Sites: seasons from {} (type {}){}", g_seasonSrc.po3 ? "Seasons of Skyrim" : "the calendar", g_seasonSrc.type,
                g_seasonSrc.landscapes ? ", Seasonal Landscapes loaded" : "");
        }
        std::int32_t SeasonNow()  // 0 none, 1 winter, 2 spring, 3 summer, 4 autumn
        {
            if (!Settings::Get().siteSeasons) {
                return 0;
            }
            if (g_seasonSrc.po3 && g_seasonSrc.type >= 1 && g_seasonSrc.type <= 4) {
                return g_seasonSrc.type;  // a permanent season in Seasons of Skyrim
            }
            auto*      cal = RE::Calendar::GetSingleton();
            const auto m = cal ? std::min<std::uint32_t>(cal->GetMonth(), 11u) : 0u;
            if (g_seasonSrc.po3 && g_seasonSrc.type == 5) {
                return g_seasonSrc.months[m];  // 0 = that month has no season in its INI
            }
            return kSeasonMonths[m];  // no Seasons of Skyrim, or its seasons are switched off
        }
        const char* SeasonSourceName()
        {
            return g_seasonSrc.po3 ? (g_seasonSrc.landscapes ? "Seasons of Skyrim + Seasonal Landscapes" : "Seasons of Skyrim") : "the calendar";
        }

        // ---- 0.17.0 helpers ----
        constexpr std::int32_t kGraceDays = 5;
        constexpr float        kDecayPerDay = 4.0f, kComfortFloor = 25.0f, kComfortLow = 50.0f;
        bool                   UpkeepOn() { return Settings::Get().siteUpkeep; }
        // 0.24.1: per-piece variant groups
#include "Variants.inl"
        // 0.24.0 look sets: braziers and candles ("light set"), barrels and crates ("container set"). Each set swaps the base of
        // the crafted pieces of its kind and rescales it to roughly the original's footprint; 0 leaves the site as built.
        constexpr const char* kLightSetName[] = { "as built", "Imperial", "Nordic", "Gilded" };
        constexpr const char* kBoxSetName[] = { "as built", "Barrels", "Crates", "Small crates" };
        constexpr std::uint8_t kLightSets = 3, kBoxSets = 3;
        // set n uses entry n-1. Braziers: ImpBrazier01 05F227, WRBrazier01 08278D, SOVBrazier01 0BD064 (STAT).
        // Candles: CandleLanternwithCandle01 02D847, CandleHornFloor01 01F249, SovCandleStick03Static 0DAB89 (STAT).
        // Containers: Barrel02Static 10C0E3, CommonCrate01 0DAE80, CommonCrate02 0DAE82 (STAT).
        constexpr Form  kBraziers[3] = { { "Skyrim.esm", 0x05F227 }, { "Skyrim.esm", 0x08278D }, { "Skyrim.esm", 0x0BD064 } };
        constexpr float kBrazierScale[3] = { 1.0f, 0.9f, 0.55f };
        constexpr Form  kCandles[3] = { { "Skyrim.esm", 0x02D847 }, { "Skyrim.esm", 0x01F249 }, { "Skyrim.esm", 0x0DAB89 } };
        constexpr float kCandleScale[3] = { 3.0f, 1.0f, 2.2f };
        constexpr Form  kBoxes[3] = { { "Skyrim.esm", 0x10C0E3 }, { "Skyrim.esm", 0x0DAE80 }, { "Skyrim.esm", 0x0DAE82 } };
        constexpr float kBoxScale[3] = { 1.0f, 0.8f, 1.0f };
        bool SameForm(const Form& a, const Form& b) { return a.id == b.id && a.plugin && b.plugin && std::string_view(a.plugin) == b.plugin; }
        Piece Variant(const State& s, Piece p, std::size_t a_up = 99)
        {
            if (a_up < s.pieceVar.size() && s.pieceVar[a_up] > 0) {  // 0.24.1: this upgrade's own variant wins
                return ApplyV(p, s.pieceVar[a_up]);
            }
            auto swap = [&p](const Form* a_group, const float* a_scale, std::uint8_t a_set) {
                if (a_set == 0 || a_set > 3) {
                    return;
                }
                for (std::size_t k = 0; k < 3; ++k) {
                    if (SameForm(p.base, a_group[k])) {
                        p.base = a_group[a_set - 1];
                        p.scale *= a_scale[a_set - 1] / a_scale[k];
                        return;
                    }
                }
            };
            swap(kBraziers, kBrazierScale, s.lightSet);
            swap(kCandles, kCandleScale, s.lightSet);
            swap(kBoxes, kBoxScale, s.boxSet);
            return p;
        }
        std::uint32_t          CosKey(const State& s)
        {
            std::uint32_t k = Settings::Get().siteCosmetics ? (static_cast<std::uint32_t>(s.banner) | (static_cast<std::uint32_t>(s.rug) << 8)) : 0u;
            k ^= (static_cast<std::uint32_t>(s.lightSet) << 24) | (static_cast<std::uint32_t>(s.boxSet) << 28);
            if (Settings::Get().siteTrophies) {  // 0.18.0 #7: the mounted trophies rebuild the site too
                for (std::size_t n = 0; n < s.trophies.size(); ++n) {
                    k |= (static_cast<std::uint32_t>(s.trophies[n]) & 3u) << (16 + 2 * n);
                }
            }
            if (Settings::Get().siteInstances) {  // 0.19.0: the builder workbench comes and goes with the setting
                k |= 1u << 30;
            }
            if (Settings::Get().siteDecor) {  // 0.26.0: the building bench
                k = k * 16777619u + s.decor + 1u;
                k = k * 16777619u + s.cross[0] * 31u + s.cross[1] + 1u;
            }
            for (std::size_t n = 0; n < s.pieceVar.size(); ++n) {  // 0.24.1: per-piece variants (hashed last so every change shows)
                k = k * 16777619u + s.pieceVar[n] + 1u;
            }
            return k;
        }
        float ComfortMul(const State& s)  // study XP: 60% at the floor, 100% from comfort 100
        {
            return UpkeepOn() ? 0.6f + 0.4f * std::clamp((s.comfort - kComfortFloor) / (100.0f - kComfortFloor), 0.0f, 1.0f) : 1.0f;
        }
        const char*            ComfortWord(float a_c)
        {
            return a_c >= 90.0f ? "well kept" : a_c >= 70.0f ? "lived in" : a_c >= kComfortLow ? "a little dusty" : a_c >= 35.0f ? "neglected" : "cold and forlorn";
        }
        float NightMul(const SiteDef& d) { return (d.nightBoost > 1.0f && DayNight::Dark()) ? d.nightBoost : 1.0f; }
        // the original magnitudes of the rank spells' effects (the Night Roost scales them after dark)
        float BaseMag(RE::Effect* a_e)
        {
            static std::unordered_map<RE::Effect*, float> base;
            const auto [it, added] = base.try_emplace(a_e, a_e->effectItem.magnitude);
            return it->second;
        }

        // ---- host frames ----
        struct Frame
        {
            RE::NiPoint3       center{};
            float              heading{ 0.0f };
            float              zOrigin{ 0.0f };
            float              radius{ 0.0f };
            RE::FormID         worldspace{ 0 };
            RE::TESObjectREFR* anchor{ nullptr };
        };
        bool BaseFrameFor(const SiteDef& d, Frame& f);  // 0.21.0 (Compound.inl)
        bool         HeartFrameFor(std::size_t a_i, Frame& a_f);       // 0.34.0 (LairHeart.inl)
        std::int32_t HeartRankFor(std::size_t a_i);                    // 0.34.0
        std::int32_t CampRank();                                       // Migration.inl
        std::int32_t HeartSlept(RE::PlayerCharacter* a_player);        // 0.34.0
        bool         WardWithin(const RE::NiPoint3& a_c, float a_r);  // 0.34.0
        float BaseResidentDecay(std::size_t a_i, std::int32_t a_day);
        void  BaseFed(std::size_t a_i);
        bool  BaseRaidBlocked(std::size_t a_i);
        void  BaseSlept(float a_slept);
        void  OnBaseToken(std::int32_t a_tok, std::int32_t a_count);
        bool  PortalActivated(RE::FormID a_ref);  // 0.22.0 (Compound.inl)
        // 0.26.0 (Bench.inl)
        void         PlaceBench(std::size_t a_i, const Frame& f, State& s);
        void         BenchSyncGlobs(std::int32_t a_site);
        void         OnDecorToken(RE::FormID a_local, std::int32_t a_count);
        void         CrossSleep(std::size_t a_i, float a_slept);
        std::int32_t SnapSite(std::size_t a_i, std::vector<std::string>* a_log = nullptr);
        std::string  BenchText(std::size_t a_i);
        void         StackTick(RE::PlayerCharacter* a_player);
        void         StackSave(SKSE::SerializationInterface* a_intfc);
        void         StackLoad(SKSE::SerializationInterface* a_intfc);
        void  PortalTick(RE::PlayerCharacter* a_player);
        // 0.23.0 (Folk.inl)
        void  FolkTick(RE::PlayerCharacter* a_player);
        void  FolkSlept(float a_slept);
        void  FolkTearDown(std::size_t a_i);
        bool  FolkTendShown(std::size_t a_i);
        void  FolkTend(std::size_t a_i, std::vector<std::string>& a_labels);
        std::string FolkText();
        std::string PetLabel(std::size_t a_i);  // 0.24.0
        bool        Linear();
        bool        VariantOpen(std::uint8_t a_v);  // Chain.inl
        void        OpenCustomize(std::size_t a_i);
        void        OpenFurnishings(std::uint32_t a_inst, std::size_t a_i);  // Compound.inl
        bool        OptionOpen(std::uint8_t a_need);  // Chain.inl
        void        PetCycle(std::size_t a_i);
        void        OpenPetEarn(std::size_t a_i);  // 0.25.0
        void  OpenHome(std::size_t a_i);
        bool  BaseMenuShown(std::size_t a_i);
        void  OpenTrophies(std::size_t a_i);
        std::int32_t Mounted(const State& s);
        // The temporary host only: the standing lair of the key or the camp of the style.
        bool TempHostFrame(const SiteDef& d, Frame& f)
        {
            if (d.host == 0) {
                if (Lair::StandingLair() != d.key) {
                    return false;
                }
                Lair::Frame lf;
                if (!Lair::StandingFrame(lf)) {
                    return false;
                }
                f = Frame{ lf.center, lf.heading, lf.zOrigin, lf.radius, lf.worldspace, lf.anchor };
                return true;
            }
            Bundles::CampInfo ci;
            if (!Bundles::CampFrame(d.host, ci)) {
                return false;
            }
            f = Frame{ ci.center, ci.heading, ci.groundZ, ci.radius, ci.worldspace, ci.anchor };
            return true;
        }
        // 0.21.0: when the type's active instance is a permanent base, its compound is the host (it always stands).
        bool HostFrame(const SiteDef& d, Frame& f) { return BaseFrameFor(d, f) || TempHostFrame(d, f); }
        bool PlayerAt(const SiteDef& d, float a_extra = 0.0f)
        {
            Frame f;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !HostFrame(d, f)) {
                return false;
            }
            const auto ws = PlaceOf(player);  // 0.42.0: the cell indoors
            return ws && ws->GetFormID() == f.worldspace && Dist2D(player->GetPosition(), f.center) < f.radius + a_extra;
        }
        RE::NiPoint3 SitePoint(const Frame& f, float a_x, float a_y, float a_z, bool a_yard)
        {
            auto p = Local(f.center, f.heading, a_x, a_y);
            if (a_yard) {
                float h = f.zOrigin;
                GroundAt(p.x, p.y, f.center.z, h);
                p.z = h + a_z;
            } else {
                p.z = f.zOrigin + a_z;
            }
            return p;
        }
        RE::TESObjectREFR* Storage(const SiteDef& d)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (d.storage == 0) {
                return Ref(::HW::Integrations::LookupFormID(dh, kLairStorageRef, kPlugin));
            }
            if (d.storage == 2) {
                return Ref(::HW::Integrations::LookupFormID(dh, kCaravanTrunkRef, kPlugin));
            }
            return Ref(::HW::Integrations::LookupFormID(dh, d.block + kOffChestRef, kPlugin));  // the site chest (persistent; waits in the holding cell)
        }
        // ---- camp chests: one persistent ref per site, moved in with the camp and home again on pack-up (contents kept) ----
        bool IsChestPiece(const SiteDef& d, const Piece& p)
        {
            return d.storage == 1 && p.base.plugin && std::string_view(p.base.plugin) == kPlugin && p.base.id == d.block + kOffChest;
        }
        void ChestHome(const SiteDef& d)
        {
            if (d.storage != 1) {
                return;
            }
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* chest = Storage(d);
            auto* mark = Ref(::HW::Integrations::LookupFormID(dh, kHoldingMarker, kPlugin));
            if (!chest || !mark || chest->GetParentCell() == mark->GetParentCell()) {
                return;
            }
            chest->MoveTo(mark);
            logger::info("Sites: {} chest back in the holding cell", d.key);
        }

        // ---- journal mirror (the vanilla Quest natives through the VM, as in the Hunter's Ledger) ----
        template <class... Args>
        bool Native(RE::TESForm* a_form, const char* a_class, const char* a_fn, Args... a_args)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!a_form || !policy) {
                return false;
            }
            const auto handle = policy->GetHandleForObject(a_form->GetFormType(), a_form);
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!vm->FindBoundObject(handle, a_class, obj) || !obj) {
                if (!vm->CreateObject(a_class, obj) || !obj) {
                    logger::warn("Sites: no VM object for {:08X} ({})", a_form->GetFormID(), a_class);
                    return false;
                }
                vm->BindObject(obj, handle, false);
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto*      args = RE::MakeFunctionArguments(std::forward<Args>(a_args)...);
            const bool ok = vm->DispatchMethodCall(obj, a_fn, args, cb);
            if (!ok) {
                logger::warn("Sites: {}.{} on {:08X} was not dispatched", a_class, a_fn, a_form->GetFormID());
            }
            return ok;
        }
        RE::TESQuest* QuestOf(const SiteDef& d, std::int32_t a_q)
        {
            return Own<RE::TESQuest>(a_q < 5 ? d.block + kOffQuest + static_cast<RE::FormID>(a_q) : d.followQuest);  // 0.18.0: the sixth entry
        }
        void          Alias(const SiteDef& d, std::int32_t a_q, RE::TESObjectREFR* a_ref)
        {
            if (auto* q = QuestOf(d, a_q); q && a_ref && q->IsRunning()) {
                q->ForceRefIntoAlias(0, a_ref);
            }
        }
        std::int32_t TierCapOf(std::size_t a_i);  // 0.25.0 (Objectives.inl): the rank the tier gates allow
        std::int32_t RankNow(std::size_t a_i) { return std::min(RankOf(g_s[a_i].points), TierCapOf(a_i)); }
        void         BeginStep(std::size_t a_i, std::int32_t a_q);
        void         Complete(std::size_t a_i, std::int32_t a_q);
        void         Rebuild(std::size_t a_i);
        void         SetStage(std::size_t a_i, std::int32_t a_q, std::uint16_t a_stage)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  prev = s.stage[a_q];
            if (a_stage <= prev) {
                return;
            }
            s.stage[a_q] = a_stage;
            logger::info("Sites: {} Q{} stage {} -> {}", d.key, a_q + 1, prev, a_stage);
            auto* q = QuestOf(d, a_q);
            if (!q) {
                return;
            }
            const auto last = static_cast<std::uint16_t>(10 * d.quests[a_q].steps.size());
            Native(q, "Quest", "SetCurrentStageID", static_cast<std::int32_t>(a_stage));
            if (prev >= 10 && prev <= last) {
                Native(q, "Quest", "SetObjectiveCompleted", static_cast<std::int32_t>(prev), true);
            }
            if (a_stage >= 10 && a_stage <= last) {
                Native(q, "Quest", "SetObjectiveDisplayed", static_cast<std::int32_t>(a_stage), true, false);
            }
        }
        std::int32_t StepIdx(std::size_t a_i, std::int32_t a_q)
        {
            const auto st = g_s[a_i].stage[a_q];
            const auto n = static_cast<std::int32_t>(kSites[a_i].quests[a_q].steps.size());
            if (st < 10 || st >= 100) {
                return -1;
            }
            const auto idx = st / 10 - 1;
            return idx < n ? idx : -1;
        }
        const Step* CurStep(std::size_t a_i, std::int32_t a_q)
        {
            const auto idx = StepIdx(a_i, a_q);
            return idx < 0 ? nullptr : &kSites[a_i].quests[a_q].steps[idx];
        }
        void NextStep(std::size_t a_i, std::int32_t a_q)
        {
            const auto idx = StepIdx(a_i, a_q);
            if (idx < 0) {
                return;
            }
            const auto& q = kSites[a_i].quests[a_q];
            if (idx + 1 >= static_cast<std::int32_t>(q.steps.size())) {
                Complete(a_i, a_q);
                return;
            }
            SetStage(a_i, a_q, static_cast<std::uint16_t>(10 * (idx + 2)));
            BeginStep(a_i, a_q);
            Notify(std::format("{}: {}", q.name, q.steps[idx + 1].objective));
        }
        void Progress(std::size_t a_i, std::int32_t a_q, const Step& a_st)
        {
            auto& s = g_s[a_i];
            if (s.count[a_q] >= a_st.n) {
                NextStep(a_i, a_q);
            } else {
                Notify(std::format("{} ({}/{})", a_st.objective, s.count[a_q], a_st.n));
            }
        }

        // ---- unique foes: three markers 150/50/50 m out, the foe 40 m past the last (Greymantle's trail) ----
        float        RandAngle() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) * 2.0f * std::numbers::pi_v<float>; }
        RE::NiPoint3 Toward(const RE::NiPoint3& a_from, float a_angle, float a_dist) { return { a_from.x + a_dist * std::cos(a_angle), a_from.y + a_dist * std::sin(a_angle), a_from.z }; }
        RE::TESObjectREFR* PlaceAt(RE::TESBoundObject* a_base, const RE::NiPoint3& a_pos, bool a_persist)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !a_base) {
                return nullptr;
            }
            auto ref = player->PlaceObjectAtMe(a_base, a_persist);
            if (!ref) {
                return nullptr;
            }
            ref->SetPosition(a_pos);
            return ref.get();
        }
        bool PlanTrail(std::size_t a_i, std::int32_t a_q)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!ws) {
                return false;  // indoors: plan when the player is outside
            }
            auto&      t = g_s[a_i].trail;
            Frame      f;
            const bool here = HostFrame(kSites[a_i], f) && f.worldspace == ws->GetFormID();
            const auto origin = here ? f.center : player->GetPosition();
            const float a = RandAngle();
            t = Trail{};
            t.world = ws->GetFormID();
            t.quest = a_q;
            t.pos[0] = Toward(origin, a, 150.0f * kUnitsPerM);
            t.pos[1] = Toward(t.pos[0], a + 0.5f, 50.0f * kUnitsPerM);
            t.pos[2] = Toward(t.pos[1], a - 0.4f, 50.0f * kUnitsPerM);
            t.pos[3] = Toward(t.pos[2], a, 40.0f * kUnitsPerM);
            for (auto& p : t.pos) {
                p.z = origin.z;
            }
            t.planned = 1;
            logger::info("Sites: {} Q{} trail planned in {:08X} from ({:.0f},{:.0f})", kSites[a_i].key, a_q + 1, t.world, origin.x, origin.y);
            return true;
        }
        void PlaceTrailRef(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       t = g_s[a_i].trail;
            if (t.found < 3) {
                if (!Ref(t.marker)) {
                    if (auto* m = PlaceAt(Own<RE::TESBoundObject>(d.block + kOffMarker), t.pos[t.found], true)) {
                        t.marker = m->GetFormID();
                        Alias(d, t.quest, m);
                    }
                }
                return;
            }
            if (auto* foe = t.foe ? RE::TESForm::LookupByID<RE::Actor>(t.foe) : nullptr; foe && !foe->IsDeleted()) {
                return;
            }
            const auto idx = StepIdx(a_i, t.quest);
            if (idx < 0) {
                return;
            }
            const auto& u = d.uniques[d.quests[t.quest].steps[idx].arg];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            auto        pos = t.pos[3];
            if (player && !GroundAt(pos.x, pos.y, player->GetPositionZ(), pos.z)) {
                pos.z = player->GetPositionZ();
            }
            if (auto* r = PlaceAt(Bound(u.base), pos, true)) {
                t.foe = r->GetFormID();
                t.boosted = 0;
                r->SetDisplayName(u.name, true);
                if (u.scale != 1.0f) {
                    r->SetScale(u.scale);
                }
                if (auto* trophy = Bound(u.trophy)) {
                    r->AddObjectToContainer(trophy, nullptr, 1, nullptr);
                }
                Alias(d, t.quest, r);
                logger::info("Sites: {} placed {} {:08X}", d.key, u.name, t.foe);
            }
        }
        void ClearTrail(std::size_t a_i)
        {
            auto& t = g_s[a_i].trail;
            Unplace(t.marker);
            t = Trail{};
        }
        void TrailUpkeep(std::size_t a_i, RE::PlayerCharacter* a_player)
        {
            auto& t = g_s[a_i].trail;
            if (t.quest < 0) {
                return;
            }
            const auto* st = CurStep(a_i, t.quest);
            if (!st || st->t != StepT::kUnique) {
                ClearTrail(a_i);
                return;
            }
            if (!t.planned && !PlanTrail(a_i, t.quest)) {
                return;
            }
            auto* ws = a_player->GetWorldspace();
            if (!ws || ws->GetFormID() != t.world) {
                return;
            }
            PlaceTrailRef(a_i);
            const auto& u = kSites[a_i].uniques[st->arg];
            if (t.found < 3) {
                auto* m = Ref(t.marker);
                if (!m) {
                    return;
                }
                const float dist = Dist2D(a_player->GetPosition(), m->GetPosition());
                if (dist < 80.0f * kUnitsPerM && !m->extraList.HasType(RE::ExtraDataType::kTextDisplayData)) {
                    float z = 0.0f;  // the cell is loaded now: put the marker on the ground
                    if (GroundAt(m->GetPositionX(), m->GetPositionY(), a_player->GetPositionZ(), z)) {
                        m->SetPosition(RE::NiPoint3{ m->GetPositionX(), m->GetPositionY(), z });
                    }
                    m->SetDisplayName(m->GetDisplayFullName(), true);  // also marks "grounded"
                }
                if (dist < 6.0f * kUnitsPerM) {
                    static constexpr const char* kHint[3] = { "The trail goes on.", "Fresher signs. It is close now.", "Its lair can't be far." };
                    Notify(std::format("{}. {}", m->GetDisplayFullName(), kHint[t.found]));
                    Unplace(t.marker);
                    ++t.found;
                    PlaceTrailRef(a_i);
                    if (t.found == 3) {
                        Notify(std::format("{} is near.", u.name));
                    }
                }
                return;
            }
            auto* foe = t.foe ? RE::TESForm::LookupByID<RE::Actor>(t.foe) : nullptr;
            if (foe && foe->IsDead()) {
                const auto q = t.quest;
                ClearTrail(a_i);
                Notify(std::format("{} is laid low. Take what it carried.", u.name));
                NextStep(a_i, q);
                return;
            }
            if (foe && !t.boosted && foe->Is3DLoaded()) {
                auto*       av = foe->AsActorValueOwner();
                const float base = av->GetBaseActorValue(RE::ActorValue::kHealth);
                av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kHealth, base * (u.hp - 1.0f));
                t.boosted = 1;
            }
        }

        // ---- steps ----
        void BeginStep(std::size_t a_i, std::int32_t a_q)
        {
            auto& s = g_s[a_i];
            s.count[a_q] = 0;
            s.seen[a_q].clear();
            s.since[a_q] = DayNow();
            const auto* st = CurStep(a_i, a_q);
            if (st && st->t == StepT::kUnique) {
                ClearTrail(a_i);
                s.trail.quest = a_q;
                PlanTrail(a_i, a_q);
            }
        }
        void Complete(std::size_t a_i, std::int32_t a_q)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto& q = d.quests[a_q];
            SetStage(a_i, a_q, 100);
            auto* player = RE::PlayerCharacter::GetSingleton();
            for (const auto& r : q.rewards) {
                if (r.t == RewT::kItem) {
                    if (auto* it = Bound(r.form); it && player) {
                        player->AddObjectToContainer(it, nullptr, r.n, nullptr);
                    }
                } else if (r.t == RewT::kPoints) {
                    s.points += r.n;
                } else if (r.t == RewT::kProv) {
                    s.provDay[12 + a_q] = DayNow();
                }
            }
            s.refreshSpells = true;
            Notify(std::format("{} complete. {}", q.name, q.done));
            Rebuild(a_i);  // the companion / visitor
        }
        void OnStepTick(std::size_t a_i, std::int32_t a_q)
        {
            const auto* st = CurStep(a_i, a_q);
            if (!st) {
                return;
            }
            auto& s = g_s[a_i];
            if (st->t == StepT::kBuild && ((s.mask >> st->arg) & 1u)) {
                NextStep(a_i, a_q);
            } else if (st->t == StepT::kUnique && s.trail.quest < 0) {
                s.trail.quest = a_q;  // the trail was cleared (or an old save): plan it again
            }
        }
        void StartQuests(std::size_t a_i)
        {
            if (!On() || !PlayerAt(kSites[a_i], 1500.0f)) {
                return;  // a ledger opens its entries while you stand at the site
            }
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  rank = RankNow(a_i);
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (q == 5 && (!Settings::Get().siteCompanionLife || s.stage[4] < 100)) {
                    continue;  // 0.18.0 #4: the follow-up opens once the companion has joined
                }
                if (s.stage[q] == 0 && rank >= d.quests[q].start) {
                    SetStage(a_i, q, 10);
                    BeginStep(a_i, q);
                    Notify(std::format("{}: a new entry in the ledger, {}.", d.title, d.quests[q].name));
                    Rebuild(a_i);  // a visitor may come with it
                }
            }
        }
        void AddPoints(std::size_t a_i, std::int32_t a_pts)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  before = RankNow(a_i);
            s.points += a_pts;
            const auto after = RankNow(a_i);
            if (after > before) {
                Notify(std::format("{}: rank {} ({}).", d.title, Roman(after), d.ranks[after]));
                s.refreshSpells = true;
                StartQuests(a_i);
            }
        }

        // ---- rested spells ----
        void SyncSpells(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            const bool rested = Rested(d);
            const auto rank = RankNow(a_i);
            const auto mul = NightMul(d);  // 0.17.0: the Night Roost after dark
            if (mul != s.nightMul) {
                if (rested && d.nightBoost > 1.0f) {
                    Notify(mul > 1.0f ? std::format("Night falls over the {}. Its gifts grow stronger.", d.shortName) : std::format("Dawn at the {}. Its gifts settle.", d.shortName));
                }
                s.nightMul = mul;
                s.refreshSpells = true;
            }
            if (s.refreshSpells && d.nightBoost > 1.0f) {
                for (std::int32_t r = 1; r <= 5; ++r) {
                    if (auto* sp = Own<RE::SpellItem>(d.block + kOffRank + static_cast<RE::FormID>(r - 1))) {
                        for (auto* e : sp->effects) {
                            if (e) {
                                e->effectItem.magnitude = BaseMag(e) * mul;
                            }
                        }
                    }
                }
            }
            auto       want = [&](RE::SpellItem* a_sp, bool a_on) {
                if (!a_sp) {
                    return;
                }
                const bool has = player->HasSpell(a_sp);
                if (has && (!a_on || s.refreshSpells)) {
                    player->RemoveSpell(a_sp);
                }
                if (a_on && (!has || s.refreshSpells)) {
                    player->AddSpell(a_sp);
                }
            };
            for (std::int32_t r = 1; r <= 5; ++r) {
                want(Own<RE::SpellItem>(d.block + kOffRank + static_cast<RE::FormID>(r - 1)), rested && rank == r);
            }
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (d.quests[q].rewardSpell) {
                    want(Own<RE::SpellItem>(d.quests[q].rewardSpell), rested && s.stage[q] >= 100);
                }
            }
            for (std::int32_t slot = 0; slot < 3; ++slot) {
                auto* sp = d.upSpell[slot] ? Own<RE::SpellItem>(d.upSpell[slot]) : nullptr;
                if (!sp) {
                    continue;
                }
                const Upgrade* best = nullptr;
                for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                    const auto& u = d.upgrades[b];
                    if (u.eff == Eff::kUpbuff && u.slot == slot && ((EffMask(a_i) >> b) & 1u)) {
                        best = &u;  // the later (higher) upgrade of the slot wins
                    }
                }
                if (best && s.refreshSpells) {
                    std::size_t k = 0;
                    for (auto* e : sp->effects) {
                        if (e && k < best->mags.size()) {
                            e->effectItem.magnitude = best->mags[k] * mul;
                        }
                        ++k;
                    }
                }
                want(sp, rested && best != nullptr);
            }
            s.refreshSpells = false;
        }

        // ---- pieces ----
        void RemoveRefs(State& s)
        {
            for (auto& id : s.refs) {
                Unplace(id);
            }
            s.refs.clear();
            s.builtMask = 0;
            s.builtBoard = 0;
        }
        RE::FormID PlacePiece(const Frame& f, const Piece& p)
        {
            auto* base = Bound(p.base);
            if (!base || !f.anchor) {
                logger::warn("Sites: piece {} {:06X} not found; skipped", p.base.plugin ? p.base.plugin : "?", p.base.id);
                return 0;
            }
            auto ref = f.anchor->PlaceObjectAtMe(base, false);
            if (!ref) {
                return 0;
            }
            ref->SetPosition(SitePoint(f, p.x, p.y, p.z, p.yard));
            ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, f.heading + p.yaw * std::numbers::pi_v<float> / 180.0f });
            if (p.scale != 1.0f) {
                ref->SetScale(p.scale);
            }
            return ref->GetFormID();
        }
        bool MoveChest(const SiteDef& d, const Frame& f, const Piece& p)
        {
            auto* chest = Storage(d);
            if (!chest || !f.anchor) {
                return false;
            }
            chest->MoveTo(f.anchor);
            chest->SetPosition(SitePoint(f, p.x, p.y, p.z, p.yard));
            chest->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, f.heading + p.yaw * std::numbers::pi_v<float> / 180.0f });
            chest->Disable();
            chest->Enable(false);
            return true;
        }
        RE::Actor* PlaceActor(const Frame& f, const Form& a_base, float a_x, float a_y, float a_z, const char* a_name)
        {
            auto* base = Bound(a_base);
            if (!base || !f.anchor) {
                return nullptr;
            }
            auto  ref = f.anchor->PlaceObjectAtMe(base, true);
            auto* a = ref ? ref->As<RE::Actor>() : nullptr;
            if (!a) {
                return nullptr;
            }
            a->SetPosition(SitePoint(f, a_x, a_y, a_z + 8.0f, false), true);
            a->SetDisplayName(a_name, true);
            Calm(a);
            return a;
        }
        void ApplyFollow(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            auto* a = LiveActor(s.companion);
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!a || !player) {
                return;
            }
            if (s.follow && Settings::Get().siteCompanionsFollow) {
                Native(a, "Actor", "KeepOffsetFromActor", static_cast<RE::Actor*>(player), -120.0f, -180.0f, 0.0f, 0.0f, 0.0f, 0.0f, 300.0f, 150.0f);
            } else {
                s.follow = 0;
                Native(a, "Actor", "ClearKeepOffsetFromActor");
            }
        }
        bool CompanionEarned(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            for (std::size_t q = 0; q < d.quests.size(); ++q) {
                for (const auto& r : d.quests[q].rewards) {
                    if (r.t == RewT::kCompanion && g_s[a_i].stage[q] >= 100) {
                        return true;
                    }
                }
            }
            return false;
        }
        std::int32_t VisitorQuest(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (d.quests[q].npc.plugin && g_s[a_i].stage[q] >= 10 && g_s[a_i].stage[q] < 100) {
                    return q;
                }
            }
            return -1;
        }
        void Rebuild(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            Frame       f;
            if (!HostFrame(d, f)) {
                return;
            }
            RemoveRefs(s);
            bool chestPlaced = false;
            if (On()) {
                if (const auto id = PlacePiece(f, d.board)) {
                    s.refs.push_back(id);
                    s.builtBoard = 1;
                }
            }
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if (!((s.mask >> b) & 1u)) {
                    continue;
                }
                for (const auto& piece : d.upgrades[b].pieces) {
                    if (IsChestPiece(d, piece)) {
                        chestPlaced = MoveChest(d, f, piece);
                        continue;
                    }
                    const Piece p = Variant(s, piece, b);  // 0.24.0: the chosen light and container sets
                    if (const auto id = PlacePiece(f, p)) {
                        s.refs.push_back(id);
                    }
                }
            }
            if (!chestPlaced) {
                ChestHome(d);
            }
            if (Settings::Get().siteCosmetics) {  // 0.17.0: the chosen banner and rug (cosmetic only)
                auto cos = [&](const Piece& a_slot, float a_mul, const Style* a_styles, std::size_t a_n, std::uint8_t a_pick) {
                    if (a_pick == 0 || a_pick > a_n) {
                        return;
                    }
                    const auto& st = a_styles[a_pick - 1];
                    Piece       p = a_slot;
                    p.base = st.base;
                    p.scale = st.scale * a_mul;
                    if (const auto id = PlacePiece(f, p)) {
                        s.refs.push_back(id);
                    }
                };
                cos(d.bannerSlot, d.bannerMul, kBanners, std::size(kBanners), s.banner);
                cos(d.rugSlot, d.rugMul, kRugs, std::size(kRugs), s.rug);
            }
            if (Settings::Get().siteTrophies) {  // 0.18.0 #7: the trophy displays
                for (std::size_t n = 0; n < s.trophies.size() && n < std::size(d.trophySlot); ++n) {
                    const auto k = s.trophies[n];
                    if (k == 0 || k > std::size(kTrophyKinds)) {
                        continue;
                    }
                    Piece p = d.trophySlot[n];
                    p.base = kTrophyKinds[k - 1].display;
                    p.scale = kTrophyKinds[k - 1].scale * d.trophyMul[n];
                    if (const auto id = PlacePiece(f, p)) {
                        s.refs.push_back(id);
                    }
                }
            }
            if (d.hasBench && InstOn()) {  // 0.19.0: the camp's builder workbench (its upgrade recipes)
                if (const auto id = PlacePiece(f, d.benchSlot)) {
                    s.refs.push_back(id);
                }
            }
            PlaceBench(a_i, f, s);  // 0.26.0: decor and cross-path elements
            s.snapAt = clock::now() + 3s, s.snapLeft = Settings::Get().snapPieces ? 4 : 0;
            s.builtCos = CosKey(s);
            s.builtMask = s.mask;
            s.builtAt = f.center;
            if (CompanionEarned(a_i) && !LiveActor(s.companion)) {
                Unplace(s.companion);
                const auto& c = d.companion;
                if (auto* a = PlaceActor(f, c.base, c.x, c.y, c.z, c.name)) {
                    s.companion = a->GetFormID();
                    ApplyFollow(a_i);
                }
            }
            const auto vq = VisitorQuest(a_i);
            if (vq != s.npcQuest || (vq >= 0 && !LiveActor(s.npc))) {
                Unplace(s.npc);
                s.npcQuest = vq;
                if (vq >= 0) {
                    const auto& q = d.quests[vq];
                    if (auto* a = PlaceActor(f, q.npc, d.board.x - 90.0f, d.board.y + 60.0f, d.board.z, q.npcName)) {
                        s.npc = a->GetFormID();
                    }
                }
            }
            logger::info("Sites: {} built: board {}, mask {:03X}, {} refs, companion {:08X}, visitor {:08X}", d.key, s.builtBoard, s.mask, s.refs.size(), s.companion, s.npc);
        }
        void TearDown(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            ChestHome(kSites[a_i]);  // cheap: moves only when the chest is out
            FolkTearDown(a_i);  // 0.23.0: staff, pet and wanderer go with the site
            if (s.refs.empty() && !s.companion && !s.npc) {
                return;
            }
            RemoveRefs(s);
            if (!s.follow) {
                Unplace(s.companion);
            }
            Unplace(s.npc);
            s.npcQuest = -1;
            logger::info("Sites: {} folded away with its host", kSites[a_i].key);
        }
        void BuildUpkeep(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            Frame       f;
            if (!HostFrame(d, f)) {
                TearDown(a_i);
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            const auto ws = PlaceOf(player);  // 0.42.0: the cell indoors
            if (!ws || ws->GetFormID() != f.worldspace || Dist2D(player->GetPosition(), f.center) > 8000.0f || !f.anchor) {
                return;  // build when the player is near (pieces go into the dome's / camp's cell)
            }
            bool need = s.builtMask != s.mask || (s.builtBoard != 0) != On() || Dist2D(s.builtAt, f.center) > 1.0f || s.builtCos != CosKey(s);
            if (!need && s.verify) {
                need = std::ranges::any_of(s.refs, [](RE::FormID id) { return !Ref(id); });
            }
            s.verify = false;
            if (!need) {
                need = (CompanionEarned(a_i) && !LiveActor(s.companion)) || VisitorQuest(a_i) != s.npcQuest;
            }
            if (need) {
                Rebuild(a_i);
            } else if (s.snapLeft > 0 && clock::now() >= s.snapAt) {  // 0.26.0: once the pieces have their 3D
                --s.snapLeft;
                s.snapAt = clock::now() + 4s;
                if (SnapSite(a_i) == 0 && std::ranges::all_of(s.refs, [](RE::FormID id) { auto* r = Ref(id); return !r || r->Get3D(); })) {
                    s.snapLeft = 0;
                }
            }
        }

        // ---- provisions ----
        void Provide(std::size_t a_i, std::size_t a_slot, std::span<const Count> a_items, std::int32_t a_days)
        {
            auto&      s = g_s[a_i];
            const auto day = DayNow();
            if (s.provDay[a_slot] <= 0) {
                s.provDay[a_slot] = day;
                return;
            }
            if (day - s.provDay[a_slot] < a_days) {
                return;
            }
            Frame      hf;
            const bool home = C2B() && !HostFrame(kSites[a_i], hf);  // 0.30.0: placed style pieces fill your base's or camp's chest
            if (UpkeepOn() && s.comfort < kComfortLow && !home) {
                return;  // 0.17.0: provisions wait (not lost) until the site is tended
            }
            auto* box = home ? StyleChest() : Storage(kSites[a_i]);
            if (!box) {
                return;
            }
            const std::int32_t extra = SeasonNow() == 3 ? kSeasonSummerYield : 0;  // 0.18.1 #5: summer plenty
            for (const auto& c : a_items) {
                if (auto* it = Bound(c.form)) {
                    box->AddObjectToContainer(it, nullptr, c.n + extra, nullptr);
                }
            }
            s.provDay[a_slot] = day;
            logger::info("Sites: {} provisions (slot {}) into storage", kSites[a_i].key, a_slot);
        }
        void ProvisionUpkeep(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            for (std::size_t b = 0; b < d.upgrades.size() && b < 12; ++b) {
                if (d.upgrades[b].eff == Eff::kProv && ((EffMask(a_i) >> b) & 1u)) {
                    Provide(a_i, b, d.upgrades[b].prov, d.upgrades[b].days);
                }
            }
            for (std::size_t q = 0; q < d.quests.size(); ++q) {
                if (s.stage[q] < 100) {
                    continue;
                }
                for (const auto& r : d.quests[q].rewards) {
                    if (r.t == RewT::kProv) {
                        Provide(a_i, 12 + q, r.prov, r.days);
                    }
                }
            }
        }

        // ---- the board ----
        std::vector<std::function<void()>> g_acts;
        void OnChoice(std::uint8_t a_button)
        {
            if (a_button < g_acts.size()) {
                auto fn = g_acts[a_button];
                QueueMain([fn] { fn(); });
            }
        }
        bool ShowButtons(const std::string& a_title, const std::vector<std::string>& a_labels)
        {
            const auto n = a_labels.size();
            auto       b = [&](std::size_t i) { return a_labels[i].c_str(); };
            switch (n) {
            case 1: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0));
            case 2: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1));
            case 3: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2));
            case 4: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2), b(3));
            case 5: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4));
            default: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4), b(5));
            }
        }
        void Message(const std::string& a_text)
        {
            g_acts.assign(1, [] {});
            if (!ShowButtons(a_text, { "Close" })) {
                Notify(a_text);
            }
        }
        std::string Name(const Form& a_f)
        {
            auto*       f = Lookup(a_f);
            const char* n = f ? f->GetName() : nullptr;
            return (n && *n) ? n : "?";
        }
        void Pay(RE::PlayerCharacter* a_player, std::span<const Count> a_items, std::int32_t a_gold)
        {
            Take(a_player, RE::TESForm::LookupByID<RE::TESBoundObject>(kGold), a_gold);
            for (const auto& c : a_items) {
                Take(a_player, Bound(c.form), c.n);
            }
        }
        // 0.25.0 objectives instead of gold (src/Objectives.inl)
        struct Req
        {
            std::int32_t pool{ -1 };
            std::int32_t n{ 0 };      // kills from the pool's bank (scaled)
            std::int32_t level{ 0 };  // character level (not spent)
            std::int32_t gold{ 0 };   // bGoldCosts=1: this much gold instead of the kills
        };
        bool        ReqMet(const Req& a_r);
        void        ReqSpend(const Req& a_r);
        std::string ReqText(const Req& a_r);
        std::string NeedText(std::span<const Count> a_items, const Req& a_r);
        Req         UpReq(std::size_t a_i, std::size_t a_b);
        Req         StepReq(std::size_t a_i, const Step& a_st);
        Req         DedReq(std::int32_t a_t);
        Req         HeartReq(std::int32_t a_l);
        Req         BaseReq(std::int32_t a_tok, std::int32_t a_pool);
        Req         StaffReq(std::size_t a_i, std::int32_t a_cost);
        std::string NextRankText(std::size_t a_i);
        std::string RankGrants(std::size_t a_i, std::int32_t a_rank);
        void        ObjRefreshCaps();
        void        ObjSyncGlobs(std::int32_t a_site);
        void        ObjSyncBaseGlobs(std::int32_t a_pool);
        std::int32_t PoolOfSite(std::size_t a_i);
        bool ItemsOk(RE::PlayerCharacter* a_player, std::span<const Count> a_items)
        {
            return std::ranges::all_of(a_items, [&](const Count& c) { return CountItem(a_player, Bound(c.form)) >= c.n; });
        }
        std::int32_t HeldBack(std::size_t a_i, RE::TESBoundObject* a_obj)
        {
            std::int32_t n = 0;  // what an open hand-in step of this site still needs stays in the pack
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[a_i].quests.size()); ++q) {
                if (const auto* st = CurStep(a_i, q); st && st->t == StepT::kOffer) {
                    for (const auto& c : st->items) {
                        if (Bound(c.form) == a_obj) {
                            n += c.n;
                        }
                    }
                }
            }
            return n;
        }
        void MakeOffering(std::size_t a_i)
        {
            const auto&  d = kSites[a_i];
            auto*        player = RE::PlayerCharacter::GetSingleton();
            std::int32_t pts = 0, items = 0;
            for (const auto& o : d.offers) {
                auto*      obj = Bound(o.form);
                const auto spare = CountItem(player, obj) - HeldBack(a_i, obj);
                const auto sets = spare / std::max(o.per, 1);
                if (sets > 0) {
                    Take(player, obj, sets * o.per);
                    pts += sets * o.pts;
                    items += sets * o.per;
                }
            }
            if (!pts) {
                std::string what;
                for (const auto& o : d.offers) {
                    what += std::format("{}{}{}", what.empty() ? "" : ", ", o.per > 1 ? std::format("{} ", o.per) : "", Name(o.form));
                }
                Message(std::format("The {} accepts: {}.", d.shortName, what));
                return;
            }
            Notify(std::format("You offer {} items: +{} {}.", items, pts, d.points));
            AddPoints(a_i, pts);
        }
        std::string StepText(std::size_t a_i, std::int32_t a_q)
        {
            const auto& s = g_s[a_i];
            const auto* st = CurStep(a_i, a_q);
            if (!st) {
                return "-";
            }
            switch (st->t) {
            case StepT::kKill:
            case StepT::kSleep:
            case StepT::kCast:
            case StepT::kHits:
            case StepT::kTrips:
            case StepT::kVisit:
            case StepT::kVisitKw:
            case StepT::kActivate:
                return std::format("{} ({}/{})", st->objective, s.count[a_q], st->n);
            case StepT::kWait:
                return std::format("{} ({}/{} days)", st->objective, std::clamp(DayNow() - s.since[a_q], 0, st->n), st->n);
            case StepT::kUnique:
                return std::format("{} (signs found {}/3)", st->objective, s.trail.quest == a_q ? s.trail.found : 0);
            case StepT::kOffer:
                return std::format("{} (hand in at the board: {})", st->objective, NeedText(st->items, StepReq(a_i, *st)));
            default:
                return st->objective;
            }
        }
        std::string LedgerText(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            const auto& s = g_s[a_i];
            const auto  r = RankNow(a_i);
            std::string out = std::format("{} Ledger: {}, rank {} ({}), {} {}", d.shortName, d.tiers[r], Roman(r), d.ranks[r], s.points, d.points);
            if (r < 5) {  // 0.25.0: points and the tier's objectives
                out += std::format(" (rank {}: {}).\n{}", Roman(r + 1), NextRankText(a_i), RankGrants(a_i, r + 1));
            } else {
                out += ".";
            }
            if (UpkeepOn()) {
                out += std::format("\nThe site is {} (comfort {:.0f}).", ComfortWord(s.comfort), s.comfort);  // 0.17.0
            }
            if (!On()) {
                return out + "\n(Quests are off: bSiteLedgers=0.)";
            }
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                const auto& qd = d.quests[q];
                std::string now;
                if (s.stage[q] == 0) {
                    now = std::format("opens at rank {}", Roman(qd.start));
                } else if (s.stage[q] >= 100) {
                    std::string labels;
                    for (const auto& rw : qd.rewards) {
                        if (rw.t == RewT::kBuff && rw.label && *rw.label && labels.find(rw.label) == std::string::npos) {
                            labels += std::format("{}{}", labels.empty() ? "" : ", ", rw.label);
                        }
                    }
                    now = labels.empty() ? "done" : std::format("done ({})", labels);
                } else {
                    now = StepText(a_i, q);
                }
                out += std::format("\n{}: {}", qd.name, now);
            }
            return out;
        }
        void OpenBuild(std::size_t a_i, std::size_t a_page);
        void Built(std::size_t a_i, std::size_t a_b);
        void Build(std::size_t a_i, std::size_t a_b)
        {
            const auto& u = kSites[a_i].upgrades[a_b];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            auto&       s = g_s[a_i];
            if ((s.mask >> a_b) & 1u) {
                return;
            }
            if (RankNow(a_i) < u.rank) {
                Notify(std::format("{} needs rank {}.", u.name, Roman(u.rank)));
                return;
            }
            const auto req = UpReq(a_i, a_b);  // 0.25.0: materials + a slay objective, no gold
            if (!player || !ItemsOk(player, u.cost) || !ReqMet(req)) {
                Notify(std::format("{} needs {}.", u.name, NeedText(u.cost, req)));
                return;
            }
            Pay(player, u.cost, 0);
            ReqSpend(req);
            Built(a_i, a_b);
        }
        // 0.19.0: also from a builder workbench recipe (the recipe took the cost)
        void Built(std::size_t a_i, std::size_t a_b)
        {
            const auto& u = kSites[a_i].upgrades[a_b];
            auto&       s = g_s[a_i];
            s.mask |= 1u << a_b;
            s.refreshSpells = true;
            if (u.eff == Eff::kProv) {
                s.provDay[a_b] = DayNow();
            }
            logger::info("Sites: {} built {} (mask {:03X})", kSites[a_i].key, u.name, s.mask);
            Rebuild(a_i);
            Notify(std::format("{}: {} built.", kSites[a_i].shortName, u.name));
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[a_i].quests.size()); ++q) {
                OnStepTick(a_i, q);
            }
        }
        void ConfirmBuild(std::size_t a_i, std::size_t a_b)
        {
            const auto& u = kSites[a_i].upgrades[a_b];
            g_acts.clear();
            g_acts.push_back([a_i, a_b] { Build(a_i, a_b); });
            g_acts.push_back([a_i] { OpenBuild(a_i, 0); });
            ShowButtons(std::format("{} (rank {}). {}\nNeeds: {}.", u.name, Roman(u.rank), u.desc, NeedText(u.cost, UpReq(a_i, a_b))), { "Build", "Back" });
        }
        void OpenBuild(std::size_t a_i, std::size_t a_page)
        {
            const auto&              d = kSites[a_i];
            const auto&              s = g_s[a_i];
            const auto               rank = RankNow(a_i);
            std::vector<std::size_t> open;
            std::int32_t             nextRank = 0;
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if ((s.mask >> b) & 1u) {
                    continue;
                }
                if (d.upgrades[b].rank <= rank) {
                    open.push_back(b);
                } else if (!nextRank) {
                    nextRank = d.upgrades[b].rank;
                }
            }
            if (open.empty()) {
                Message(nextRank ? std::format("Nothing more to build at rank {}. More at rank {}.", Roman(rank), Roman(nextRank)) : std::string("Every upgrade is built."));
                return;
            }
            constexpr std::size_t kPer = 4;
            const auto            first = std::min(a_page * kPer, (open.size() - 1) / kPer * kPer);
            g_acts.clear();
            std::vector<std::string> labels;
            for (std::size_t k = first; k < open.size() && k < first + kPer; ++k) {
                const auto b = open[k];
                labels.emplace_back(d.upgrades[b].name);
                g_acts.push_back([a_i, b] { ConfirmBuild(a_i, b); });
            }
            if (first + kPer < open.size()) {
                labels.emplace_back("More");
                g_acts.push_back([a_i, a_page] { OpenBuild(a_i, a_page + 1); });
            }
            labels.emplace_back("Back");
            g_acts.push_back([] {});
            ShowButtons(std::format("Build at the {} (rank {})", d.shortName, Roman(rank)), labels);
        }
        void HandIn(std::size_t a_i, std::int32_t a_q)
        {
            const auto* st = CurStep(a_i, a_q);
            auto*       player = RE::PlayerCharacter::GetSingleton();
            if (!st || st->t != StepT::kOffer || !player) {
                return;
            }
            const auto req = StepReq(a_i, *st);  // 0.25.0: the old gold part is a slay objective
            if (!ItemsOk(player, st->items) || !ReqMet(req)) {
                Notify(std::format("{}: {}.", st->objective, NeedText(st->items, req)));
                return;
            }
            Pay(player, st->items, 0);
            ReqSpend(req);
            NextStep(a_i, a_q);
        }
        // ---- 0.17.0 #9: upkeep ----
        void UpkeepTick(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            if (!UpkeepOn()) {
                return;
            }
            const auto day = DayNow();
            if (s.visitDay < 0) {
                s.visitDay = day;
            }
            if (s.decayDay < 0 || s.decayDay > day) {
                s.decayDay = day;
            }
            const bool established = s.points > 0 || s.mask != 0;  // a site you never used does not gather dust
            while (s.decayDay < day) {
                ++s.decayDay;
                if (established && s.decayDay - s.visitDay > kGraceDays) {
                    // 0.19.0: a bigger site needs more keeping (+0.5 a day per 5 upgrades built)
                    const float more = InstOn() ? 0.5f * static_cast<float>(std::popcount(s.mask) / 5) : 0.0f;
                    s.comfort = std::max(kComfortFloor, s.comfort - kDecayPerDay - more - BaseResidentDecay(a_i, s.decayDay));
                }
            }
            if (PlayerAt(kSites[a_i], 200.0f)) {
                if (s.warnedDay != day && s.comfort < 70.0f) {
                    s.warnedDay = day;
                    Notify(std::format("{} is {} (comfort {:.0f}). Tend it at the board.", kSites[a_i].title, ComfortWord(s.comfort), s.comfort));
                }
                s.visitDay = day;
            }
        }
        void Comfort(std::size_t a_i, float a_add, const char* a_what)
        {
            auto& s = g_s[a_i];
            s.comfort = std::min(100.0f, s.comfort + a_add);
            s.visitDay = DayNow();
            Notify(std::format("{}. {} is {} (comfort {:.0f}).", a_what, kSites[a_i].shortName, ComfortWord(s.comfort), s.comfort));
        }
        void Tidy(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            if (s.tidyDay == DayNow()) {
                Notify(std::format("You have already tidied the {} today.", kSites[a_i].shortName));
                return;
            }
            s.tidyDay = DayNow();
            Comfort(a_i, 20.0f, "You sweep, air the bedding and stack the firewood");
        }
        void LeaveSupplies(std::size_t a_i)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* wood = Bound(kFirewood);
            if (!player || !wood) {
                return;
            }
            struct Food
            {
                RE::TESBoundObject* obj;
                std::int32_t        count;
                std::int32_t        value;
            };
            std::vector<Food> food;  // cheapest first; favourited and quest items kept
            for (auto& [obj, data] : player->GetInventory([](RE::TESBoundObject& o) { auto* a = o.As<RE::AlchemyItem>(); return a && a->IsFood(); })) {
                auto& [count, entry] = data;
                if (obj && count > 0 && entry && !entry->IsQuestObject() && !entry->IsFavorited()) {
                    food.push_back({ obj, count, entry->GetValue() });
                }
            }
            std::ranges::sort(food, {}, &Food::value);
            std::int32_t have = 0;
            for (const auto& f : food) {
                have += f.count;
            }
            if (CountItem(player, wood) < kFirewoodN || have < 2) {
                Notify(std::format("Supplies for the {}: {} {} and 2 food.", kSites[a_i].shortName, kFirewoodN, Name(kFirewood)));
                return;
            }
            Take(player, wood, kFirewoodN);
            std::int32_t left = 2;
            for (const auto& f : food) {
                const auto n = std::min(left, f.count);
                Take(player, f.obj, n);
                left -= n;
                if (!left) {
                    break;
                }
            }
            Comfort(a_i, 40.0f, "You stock the larder and the woodpile");
            BaseFed(a_i);
        }

        // ---- 0.17.0 #2: War Camp bounty board ----
        struct BountyOffer
        {
            RE::FormID   loc{ 0 };
            bool         fort{ false };
            float        dist{ 0.0f };
            RE::NiPoint3 at{};
        };
        std::vector<BountyOffer> g_bountyOffers;
        bool BountyKind(RE::BGSLocation* a_loc, bool& a_fort, const char*& a_label)
        {
            for (const auto& k : kBountyKw) {
                auto* kw = Lookup(k.kw);
                if (kw && kw->As<RE::BGSKeyword>() && a_loc->HasKeyword(kw->As<RE::BGSKeyword>())) {
                    a_fort = k.fort;
                    a_label = k.label;
                    return true;
                }
            }
            return false;
        }
        bool MarkerAt(RE::BGSLocation* a_loc, RE::FormID& a_ws, RE::NiPoint3& a_pos)
        {
            auto marker = a_loc->worldLocMarker.get();
            auto* ws = marker ? marker->GetWorldspace() : nullptr;
            if (!ws) {
                return false;
            }
            a_ws = ws->GetFormID();
            a_pos = marker->GetPosition();
            return true;
        }
        std::string Where(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to)
        {
            static constexpr const char* kDir[8] = { "east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east" };
            const float ang = std::atan2(a_to.y - a_from.y, a_to.x - a_from.x);  // +y is north
            const auto  oct = static_cast<std::int32_t>(std::lround(ang / (std::numbers::pi_v<float> / 4.0f)) + 8) % 8;
            return std::format("{:.1f} km {}", Dist2D(a_from, a_to) / kUnitsPerM / 1000.0f, kDir[oct]);
        }
        std::string LocName(RE::FormID a_loc)
        {
            auto*       l = RE::TESForm::LookupByID<RE::BGSLocation>(a_loc);
            const char* n = l ? l->GetName() : nullptr;
            return (n && *n) ? n : "an unnamed place";
        }
        std::int32_t BountyGold(std::size_t a_i, bool a_fort)
        {
            const auto g = 120 + 60 * RankNow(a_i);
            return a_fort ? g * 3 / 2 : g;
        }
        void FindBounties(std::size_t a_i, const Frame& f)
        {
            g_bountyOffers.clear();
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh) {
                return;
            }
            std::vector<BountyOffer> all;
            for (auto* loc : dh->GetFormArray<RE::BGSLocation>()) {
                bool        fort = false;
                const char* label = nullptr;
                RE::FormID  ws = 0;
                RE::NiPoint3 at;
                if (!loc || loc->IsCleared() || !BountyKind(loc, fort, label) || !MarkerAt(loc, ws, at) || ws != f.worldspace) {
                    continue;
                }
                all.push_back({ loc->GetFormID(), fort, Dist2D(f.center, at), at });
            }
            std::ranges::sort(all, {}, &BountyOffer::dist);
            for (std::size_t k = 0; k < all.size() && k < 3; ++k) {
                g_bountyOffers.push_back(all[k]);
            }
            logger::info("Sites: {} bounty board: {} uncleared targets in the worldspace, offering {}", kSites[a_i].key, all.size(), g_bountyOffers.size());
        }
        void BountyTick(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            if (!s.bountyLoc) {
                return;
            }
            auto* loc = RE::TESForm::LookupByID<RE::BGSLocation>(s.bountyLoc);
            if (!loc) {
                s.bountyLoc = 0;
                return;
            }
            if (!loc->IsCleared()) {
                return;
            }
            auto*      player = RE::PlayerCharacter::GetSingleton();
            const auto gold = BountyGold(a_i, s.bountyFort != 0);
            if (auto* g = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold); g && player) {
                player->AddObjectToContainer(g, nullptr, gold, nullptr);
            }
            ++s.bountiesDone;
            const auto name = LocName(s.bountyLoc);
            const auto pts = s.bountyFort ? 10 : 6;
            s.bountyLoc = 0;
            logger::info("Sites: {} bounty on {} paid: {} gold, +{}", kSites[a_i].key, name, gold, pts);
            Notify(std::format("Bounty paid: {} is cleared. {} gold.", name, gold));
            AddPoints(a_i, pts);
        }
        void OpenBoard(std::size_t a_i);
        void OpenCare(std::size_t a_i);
        void OpenBounties(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            g_acts.clear();
            if (s.bountyLoc) {
                const auto name = LocName(s.bountyLoc);
                g_acts.push_back([a_i] {
                    Notify(std::format("You strike {} from the bounty board.", LocName(g_s[a_i].bountyLoc)));
                    g_s[a_i].bountyLoc = 0;
                });
                g_acts.push_back([a_i] { OpenCare(a_i); });
                std::string where;
                Frame       f;
                RE::FormID  ws = 0;
                RE::NiPoint3 at;
                if (auto* loc = RE::TESForm::LookupByID<RE::BGSLocation>(s.bountyLoc); loc && HostFrame(kSites[a_i], f) && MarkerAt(loc, ws, at)) {
                    where = std::format(", {} from camp", Where(f.center, at));
                }
                ShowButtons(std::format("Bounty: clear {}{}. Pays {} gold when it is cleared. Bounties paid: {}.", name, where, BountyGold(a_i, s.bountyFort != 0), s.bountiesDone),
                    { "Abandon the contract", "Back" });
                return;
            }
            Frame f;
            if (!HostFrame(kSites[a_i], f)) {
                return;
            }
            FindBounties(a_i, f);
            if (g_bountyOffers.empty()) {
                Message("The bounty board is bare: every bandit camp, fort and Forsworn camp in these lands is cleared.");
                return;
            }
            std::vector<std::string> labels;
            for (const auto& o : g_bountyOffers) {
                bool        fort = false;
                const char* label = "Camp";
                if (auto* loc = RE::TESForm::LookupByID<RE::BGSLocation>(o.loc)) {
                    BountyKind(loc, fort, label);
                }
                labels.push_back(std::format("{} ({}, {}): {} gold", LocName(o.loc), label, Where(f.center, o.at), BountyGold(a_i, o.fort)));
                g_acts.push_back([a_i, o] {
                    auto& st = g_s[a_i];
                    st.bountyLoc = o.loc;
                    st.bountyFort = o.fort ? 1 : 0;
                    st.bountyDay = DayNow();
                    logger::info("Sites: {} bounty taken on {:08X}", kSites[a_i].key, o.loc);
                    Notify(std::format("Contract taken: clear {}.", LocName(o.loc)));
                });
            }
            labels.emplace_back("Back");
            g_acts.push_back([a_i] { OpenCare(a_i); });
            ShowButtons("Bounty board. Clear one of these and the war chest pays.", labels);
        }

        // ---- 0.17.0 #16: customization ----
        std::size_t g_custPage{ 0 }, g_furnPage{ 0 };
        // 0.24.1: a list longer than the six buttons a message box has: four entries, "More...", "Back"
        void ShowPaged(const std::string& a_title, const std::vector<std::string>& a_labels, const std::vector<std::function<void()>>& a_acts, std::size_t& a_page,
            std::function<void()> a_reopen, std::function<void()> a_back)
        {
            constexpr std::size_t per = 4;
            const auto pages = std::max<std::size_t>(1, (a_labels.size() + per - 1) / per);
            a_page = std::min(a_page, pages - 1);
            std::vector<std::string>           labels;
            std::vector<std::function<void()>> acts;
            for (std::size_t k = a_page * per; k < std::min(a_labels.size(), (a_page + 1) * per); ++k) {
                labels.push_back(a_labels[k]);
                acts.push_back(a_acts[k]);
            }
            std::size_t* page = &a_page;
            if (pages > 1) {
                labels.push_back(std::format("More ({}/{})...", a_page + 1, pages));
                acts.push_back([page, pages, a_reopen] {
                    *page = (*page + 1) % pages;
                    a_reopen();
                });
            }
            labels.emplace_back("Back");
            acts.push_back([page, a_back] {
                *page = 0;
                a_back();
            });
            g_acts = std::move(acts);
            ShowButtons(a_title, labels);
        }
        // 0.24.1: every built upgrade whose pieces have a variant group (tables, shelves, storage, braziers, candles, seats, banners, floor covers)
        struct FurnSlot
        {
            std::size_t  up;
            std::uint8_t nv;
            Form         sample;
        };
        std::vector<FurnSlot> FurnitureSlots(std::size_t a_i)
        {
            std::vector<FurnSlot> out;
            const auto&           d = kSites[a_i];
            const auto&           s = g_s[a_i];
            for (std::size_t b = 0; b < d.upgrades.size() && b < s.pieceVar.size(); ++b) {
                if (!((s.mask >> b) & 1u)) {
                    continue;
                }
                std::uint8_t nv = 0;
                Form         sample{};
                for (const auto& p : d.upgrades[b].pieces) {
                    if (const auto c = VCount(p.base); c > nv) {
                        nv = c, sample = p.base;
                    }
                }
                if (nv > 0) {
                    out.push_back({ b, nv, sample });
                }
            }
            return out;
        }
        void OpenFurniture(std::size_t a_i)
        {
            const auto&                        d = kSites[a_i];
            std::vector<std::string>           labels;
            std::vector<std::function<void()>> acts;
            for (const auto& f : FurnitureSlots(a_i)) {
                const auto up = f.up;
                labels.push_back(std::format("{}: {}", d.upgrades[up].name, VLabel(f.sample, g_s[a_i].pieceVar[up])));
                acts.push_back([a_i, up, nv = f.nv] {
                    auto& st = g_s[a_i];
                    for (int n = 0; n <= nv + 1; ++n) {  // next variant you have unlocked, then back to as built
                        st.pieceVar[up] = static_cast<std::uint8_t>(st.pieceVar[up] >= nv ? 0 : st.pieceVar[up] + 1);
                        if (VariantOpen(st.pieceVar[up]) && SafeUp(kSites[a_i].key, up, st.pieceVar[up])) {
                            break;
                        }
                    }
                    Rebuild(a_i);
                    OpenFurniture(a_i);
                });
            }
            ShowPaged(std::format("Furniture of the {}: each piece swaps for another of its kind, scaled to fit. Nothing you built is lost.{}", d.shortName,
                          Linear() ? " More kinds open with each style you unlock." : ""),
                labels, acts, g_furnPage, [a_i] { OpenFurniture(a_i); }, [a_i] { g_custPage = 0; OpenCustomize(a_i); });
        }
        struct Look
        {
            const char*  label;
            std::uint8_t banner, rug, dome, light, box;  // style index + 1, 0 = none / own colour
        };
        // 0.24.0: in linear mode an option opens with the style (g_unlocked bit) it belongs to; opened options stay swappable
        constexpr std::uint8_t kLightNeed[3] = { 0xFF, 0, 4 }, kBoxNeed[3] = { 0xFF, 1, 3 }, kLookNeed[5] = { 0xFF, 0, 0, 4, 1 };
        constexpr Look kLooks[] = {
            { "Imperial", 4, 4, 1, 1, 2 },  // Raven Rock banner post, border rug, sun gold dome
            { "Nordic", 1, 7, 6, 2, 1 },    // war standard, fur pelt, frost dome
            { "Wild", 3, 8, 3, 2, 1 },      // farmstead pennants, dark fur pelt, emerald dome
            { "Arcane", 4, 6, 5, 3, 3 },    // violet dome, gilded lights
            { "Ember", 2, 2, 7, 1, 2 },     // old war standard, hearth rug, ember dome
        };
        void OpenCustomize(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            auto        label = [](const Style* a_st, std::size_t a_n, std::uint8_t a_pick) { return (a_pick == 0 || a_pick > a_n) ? std::string("none") : std::string(a_st[a_pick - 1].label); };
            g_acts.clear();
            std::vector<std::string> labels;
            const bool cosmetics = Settings::Get().siteCosmetics;
            if (cosmetics) {
            labels.push_back(std::format("Banner: {}", label(kBanners, std::size(kBanners), s.banner)));
            g_acts.push_back([a_i] {
                auto& st = g_s[a_i];
                st.banner = static_cast<std::uint8_t>((st.banner + 1) % (std::size(kBanners) + 1));
                Rebuild(a_i);
                OpenCustomize(a_i);
            });
            labels.push_back(std::format("Rug: {}", label(kRugs, std::size(kRugs), s.rug)));
            g_acts.push_back([a_i] {
                auto& st = g_s[a_i];
                st.rug = static_cast<std::uint8_t>((st.rug + 1) % (std::size(kRugs) + 1));
                Rebuild(a_i);
                OpenCustomize(a_i);
            });
            }
            if (cosmetics && d.host == 0) {
                labels.push_back(std::format("Dome color: {}", s.dome == 0 || s.dome > std::size(kDomeColours) ? "its own" : kDomeColours[s.dome - 1].label));
                g_acts.push_back([a_i] {
                    auto& st = g_s[a_i];
                    st.dome = static_cast<std::uint8_t>((st.dome + 1) % (std::size(kDomeColours) + 1));
                    OpenCustomize(a_i);
                });
            }
            // 0.24.0: look presets, light and container sets, the pet (each saved with the site, swappable any time)
            labels.push_back(std::format("Style preset: {}", s.lookSet == 0 || s.lookSet > std::size(kLooks) ? "custom" : kLooks[s.lookSet - 1].label));
            g_acts.push_back([a_i] {
                auto& st = g_s[a_i];
                for (int n = 0; n < 6; ++n) {
                    st.lookSet = static_cast<std::uint8_t>(st.lookSet % std::size(kLooks) + 1);
                    if (OptionOpen(kLookNeed[st.lookSet - 1])) {
                        break;
                    }
                }
                const auto& lk = kLooks[st.lookSet - 1];
                st.banner = lk.banner, st.rug = lk.rug;
                st.lightSet = SafeLight(kSites[a_i].key, lk.light) ? lk.light : 0;  // only what fits this site
                st.boxSet = SafeBox(kSites[a_i].key, lk.box) ? lk.box : 0;
                if (kSites[a_i].host == 0) {
                    st.dome = lk.dome;
                }
                Rebuild(a_i);
                OpenCustomize(a_i);
            });
            labels.push_back(std::format("Lights: {}", kLightSetName[std::min<std::size_t>(s.lightSet, kLightSets)]));
            g_acts.push_back([a_i] {
                auto& st = g_s[a_i];
                for (int n = 0; n < 4; ++n) {
                    st.lightSet = static_cast<std::uint8_t>((st.lightSet + 1) % (kLightSets + 1));
                    if (st.lightSet == 0 || (OptionOpen(kLightNeed[st.lightSet - 1]) && SafeLight(kSites[a_i].key, st.lightSet))) {
                        break;
                    }
                }
                Rebuild(a_i);
                OpenCustomize(a_i);
            });
            labels.push_back(std::format("Containers: {}", kBoxSetName[std::min<std::size_t>(s.boxSet, kBoxSets)]));
            g_acts.push_back([a_i] {
                auto& st = g_s[a_i];
                for (int n = 0; n < 4; ++n) {
                    st.boxSet = static_cast<std::uint8_t>((st.boxSet + 1) % (kBoxSets + 1));
                    if (st.boxSet == 0 || (OptionOpen(kBoxNeed[st.boxSet - 1]) && SafeBox(kSites[a_i].key, st.boxSet))) {
                        break;
                    }
                }
                Rebuild(a_i);
                OpenCustomize(a_i);
            });
            if (Settings::Get().sitePets) {
                labels.push_back(std::format("Pet: {}", PetLabel(a_i)));
                g_acts.push_back([a_i] {
                    PetCycle(a_i);
                    OpenCustomize(a_i);
                });
            }
            if (Settings::Get().sitePets && Settings::Get().petsEarned) {  // 0.25.0
                labels.emplace_back("Earn a pet...");
                g_acts.push_back([a_i] { OpenPetEarn(a_i); });
            }
            if (Settings::Get().siteDecor) {  // 0.26.0: what the building bench placed; cross-path elements come down here
                for (std::size_t c = 0; c < s.cross.size(); ++c) {
                    if (const auto k = s.cross[c]; k && k <= kN) {
                        labels.push_back(std::format("Take down the {} (cross-path {})", kCross[k - 1].label, c + 1));
                        g_acts.push_back([a_i, c] {
                            g_s[a_i].cross[c] = 0;
                            Rebuild(a_i);
                            OpenCustomize(a_i);
                        });
                    }
                }
            }
            if (Settings::Get().siteTrophies) {
                labels.push_back(std::format("Trophy wall ({}/{})", Mounted(s), kTrophySlots));
                g_acts.push_back([a_i] { OpenTrophies(a_i); });
            }
            // 0.36.1: the 0.27.0 "Arrange pieces" entry is gone with the arrange keys (0.36.0 has no keys to pick pieces up)
            if (!FurnitureSlots(a_i).empty()) {
                labels.push_back(std::format("Furniture ({} pieces)...", FurnitureSlots(a_i).size()));
                g_acts.push_back([a_i] { g_furnPage = 0; OpenFurniture(a_i); });
            }
            ShowPaged(std::format("Customize the {} (cosmetic only, saved with this site). Each choice cycles to the next style you have unlocked.{}", d.shortName,
                          Linear() ? " More options open as your camp grows." : ""),
                labels, g_acts, g_custPage, [a_i] { OpenCustomize(a_i); }, [a_i] { OpenCare(a_i); });
        }
        void SyncDome(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  want = Settings::Get().siteCosmetics ? static_cast<std::int32_t>(s.dome) : 0;
            if (d.host != 0 || want == s.domeSent) {
                return;
            }
            s.domeSent = want;
            if (want > 0 && want <= static_cast<std::int32_t>(std::size(kDomeColours))) {
                const auto& c = kDomeColours[want - 1];
                Lair::SetDomeColour(d.key, true, c.r, c.g, c.b);
            } else {
                Lair::SetDomeColour(d.key, false, 1.0f, 1.0f, 1.0f);
            }
        }

        // ---- 0.17.0: the care menu (tend, customize, bounties, the companion) ----
        bool         Matches(RE::Actor* a_actor, const Form& a_form, bool a_faction);
        void         OpenTrophies(std::size_t a_i);
        std::int32_t Mounted(const State& s);
        void         OpenCare(std::size_t a_i);
        void         OpenTend(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            g_acts.clear();
            std::vector<std::string> labels;
            auto add = [&](std::string a_label, std::function<void()> a_fn) {
                labels.push_back(std::move(a_label));
                g_acts.push_back(std::move(a_fn));
            };
            if (UpkeepOn()) {
                add(std::format("Tidy up (comfort {:.0f}){}", s.comfort, s.tidyDay == DayNow() ? ", done today" : ""), [a_i] { Tidy(a_i); });
                add(std::format("Leave supplies ({} {}, 2 food)", kFirewoodN, Name(kFirewood)), [a_i] { LeaveSupplies(a_i); });
            }
            if (Settings::Get().siteCompanionsFollow && LiveActor(s.companion)) {
                add(s.follow ? std::format("{}: stay here", d.companion.name) : std::format("{}: walk with me", d.companion.name), [a_i] {
                    g_s[a_i].follow = g_s[a_i].follow ? 0 : 1;
                    ApplyFollow(a_i);
                });
            }
            FolkTend(a_i, labels);  // 0.23.0: staff, the wanderer (pushes its own actions)
            add("Back", [a_i] { OpenCare(a_i); });
            std::string season;
            if (const auto sn = SeasonNow(); sn > 0) {
                season = std::format(" Season: {}.", kSeasonNames[sn]);  // 0.18.1 #5
            }
            if (Settings::Get().siteRecipes && RankNow(a_i) >= kRecipeRank) {
                season += std::format(" Cook here: {}.", kRecipeNames[a_i < 7 ? a_i : a_i + 1]);  // 0.18.1 #11 (ENABLED order; the Hunter's is index 7)
            }
            ShowButtons(std::format("{}: {} (comfort {:.0f}).{}{}", d.title, ComfortWord(s.comfort), s.comfort, season,
                            Settings::Get().siteDecor ? " " + BenchText(a_i) + " (decor and cross-path elements: the builder workbench)." : std::string()),
                labels);
        }
        void OpenCare(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            g_acts.clear();
            std::vector<std::string> labels;
            auto add = [&](std::string a_label, std::function<void()> a_fn) {
                labels.push_back(std::move(a_label));
                g_acts.push_back(std::move(a_fn));
            };
            std::int32_t handins = 0;
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (const auto* st = CurStep(a_i, q); st && st->t == StepT::kOffer && ++handins > 1 && labels.empty()) {
                    add(std::format("Hand in: {}", d.quests[q].name), [a_i, q] { HandIn(a_i, q); });  // the first one is on the board itself
                }
            }
            if (d.bounties && Settings::Get().siteBounties) {
                add(s.bountyLoc ? std::string("Bounty board (contract taken)") : std::string("Bounty board"), [a_i] { OpenBounties(a_i); });
            }
            const bool companion = Settings::Get().siteCompanionsFollow && LiveActor(s.companion);
            if (UpkeepOn() || companion || FolkTendShown(a_i)) {
                add("Tend the site", [a_i] { OpenTend(a_i); });  // 0.18.0: tidy, supplies and the companion (six buttons at most)
            }
            if (Settings::Get().siteCosmetics || Settings::Get().siteTrophies) {
                add("Customize", [a_i] { OpenCustomize(a_i); });  // 0.21.0: the trophy wall is under Customize
            }
            if (BaseMenuShown(a_i)) {
                add("Home", [a_i] { OpenHome(a_i); });
            }
            if (Settings::Get().arrange && labels.size() < 5) {
                add("Camp options", [] { OpenBuilding(0); });  // 0.36.2
            }
            add("Back", [a_i] { OpenBoard(a_i); });
            ShowButtons(std::format("{}: {} (comfort {:.0f}).", d.title, ComfortWord(s.comfort), s.comfort), labels);
        }

        void OpenBoard(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            g_acts.clear();
            std::vector<std::string> labels;
            auto add = [&](std::string a_label, std::function<void()> a_fn) {
                labels.push_back(std::move(a_label));
                g_acts.push_back(std::move(a_fn));
            };
            add("Make an offering", [a_i] { MakeOffering(a_i); });
            add(std::format("{} Ledger", d.shortName), [a_i] { Message(LedgerText(a_i)); });
            add("Build an upgrade", [a_i] { OpenBuild(a_i, 0); });
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()) && labels.size() < 4; ++q) {  // one hand-in here, more under Site care
                if (const auto* st = CurStep(a_i, q); st && st->t == StepT::kOffer) {
                    add(std::format("Hand in: {}", d.quests[q].name), [a_i, q] { HandIn(a_i, q); });
                }
            }
            add(d.bounties && Settings::Get().siteBounties ? "Bounties and site care" : "Site care", [a_i] { OpenCare(a_i); });  // 0.17.0
            add("Close", [] {});
            const auto r = RankNow(a_i);
            ShowButtons(std::format("{}: rank {} ({}), {} {}", d.title, Roman(r), d.ranks[r], s.points, d.points), labels);
        }

        // ---- 0.17.0 #1: study XP, a share of what the next level of the skill costs ----
        std::string SkillName(RE::ActorValue a_av)
        {
            auto*       info = RE::ActorValueList::GetActorValueInfo(a_av);
            const char* n = info ? info->GetName() : nullptr;
            return (n && *n) ? n : "skill";
        }
        // Returns the skill-use amount for AddSkillExperience (the engine multiplies it by the skill's use mult) and the
        // share of the next level it is worth. Share = (10% + 6% x site rank) x (1 + player level / 120, at most 1.5) x comfort.
        float StudyXP(RE::PlayerCharacter* a_player, RE::ActorValue a_skill, std::int32_t a_rank, float a_comfortMul, float& a_share)
        {
            a_share = 0.0f;
            if (!Settings::Get().siteStudyScaled) {
                return 250.0f;
            }
            auto* info = RE::ActorValueList::GetActorValueInfo(a_skill);
            auto* sk = info ? info->skill : nullptr;
            if (!sk || sk->useMult <= 0.0f) {
                return 250.0f;
            }
            const float level = a_player->AsActorValueOwner()->GetBaseActorValue(a_skill);
            if (level >= 100.0f) {
                return 0.0f;
            }
            const float need = sk->improveMult * std::pow(std::max(level, 1.0f), 1.95f) + sk->improveOffset;
            const float plv = std::min(static_cast<float>(a_player->GetLevel()), 60.0f);
            a_share = std::clamp((0.10f + 0.06f * static_cast<float>(std::clamp(a_rank, 0, 5))) * (1.0f + plv / 120.0f) * a_comfortMul, 0.02f, 0.60f);
            return need * a_share / sk->useMult;
        }

        // ---- stations ----
        void UseStation(std::size_t a_i, std::int32_t a_idx)
        {
            const auto&    d = kSites[a_i];
            auto&          s = g_s[a_i];
            auto*          player = RE::PlayerCharacter::GetSingleton();
            const Upgrade* u = nullptr;
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if (d.upgrades[b].eff == Eff::kStation && d.upgrades[b].stationIdx == a_idx && ((s.mask >> b) & 1u)) {
                    u = &d.upgrades[b];
                }
            }
            if (!u || !player || a_idx < 0 || a_idx > 2) {
                return;
            }
            const float now = HoursNow();
            auto*       av = player->AsActorValueOwner();
            const char* name = d.stations[a_idx];
            if (u->station == StationT::kCure) {
                if (s.stationAt[a_idx] > 0.0f && now - s.stationAt[a_idx] < 1.0f) {
                    Notify(std::format("The {} is still. Come back in an hour.", name));
                    return;
                }
                s.stationAt[a_idx] = now;
                std::vector<RE::SpellItem*> sick;
                for (auto* sp : player->GetActorRuntimeData().addedSpells) {
                    if (sp && sp->GetSpellType() == RE::MagicSystem::SpellType::kDisease) {
                        sick.push_back(sp);
                    }
                }
                for (auto* sp : sick) {
                    player->RemoveSpell(sp);
                }
                const RE::ActorValue bars[3] = { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina };
                for (std::int32_t k = 0; k < (u->arg == 1 ? 2 : 3); ++k) {
                    av->RestoreActorValue(bars[k], 100000.0f);
                }
                Notify(sick.empty() ? std::format("{}: you feel whole again.", name) : std::format("{}: you feel whole again, and the sickness leaves you.", name));
            } else if (u->station == StationT::kStudy) {
                const auto day = DayNow();
                if (static_cast<std::int32_t>(s.stationAt[a_idx]) == day + 1) {
                    Notify(std::format("You have already studied the {} today.", name));
                    return;
                }
                s.stationAt[a_idx] = static_cast<float>(day + 1);
                const auto skill = static_cast<RE::ActorValue>(u->arg);
                float      share = 0.0f;
                const auto xp = StudyXP(player, skill, RankNow(a_i), ComfortMul(s), share);
                if (xp <= 0.0f) {
                    Notify(std::format("You study the {}, but it has nothing left to teach you.", name));
                    return;
                }
                player->AddSkillExperience(skill, xp);
                logger::info("Sites: {} study {} -> skill AV {} +{:.1f} use ({:.0f}% of the next level)", d.key, name, u->arg, xp, share * 100.0f);
                Notify(share > 0.0f ? std::format("You study the {}. About {:.0f}% of the way to your next {} level.", name, share * 100.0f, SkillName(skill))
                                    : std::format("You study the {}. You feel more practised.", name));
            } else if (u->station == StationT::kTransmute || u->station == StationT::kRecharge) {
                const auto day = DayNow();
                if (static_cast<std::int32_t>(s.stationAt[a_idx]) == day + 1) {
                    Notify(std::format("The {} needs a day to settle.", name));
                    return;
                }
                if (u->station == StationT::kRecharge) {
                    s.stationAt[a_idx] = static_cast<float>(day + 1);
                    av->RestoreActorValue(RE::ActorValue::kRightItemCharge, 100000.0f);
                    av->RestoreActorValue(RE::ActorValue::kLeftItemCharge, 100000.0f);
                    Notify(std::format("{}: your equipped weapons drink their fill.", name));
                    return;
                }
                std::int32_t done = 0, cap = 0;
                std::string  made;
                for (const auto& row : kTransmute) {
                    if (row.arg != u->arg) {
                        continue;
                    }
                    cap = row.cap;
                    auto* from = Bound(row.from);
                    auto* to = Bound(row.to);
                    std::int32_t n = 0;
                    while (from && to && done < cap && CountItem(player, from) >= row.nFrom) {
                        Take(player, from, row.nFrom);
                        player->AddObjectToContainer(to, nullptr, row.nTo, nullptr);
                        ++done, ++n;
                    }
                    if (n) {
                        made += std::format("{}{} {}", made.empty() ? "" : ", ", n * row.nTo, Name(row.to));
                    }
                }
                if (!done) {
                    std::string need;
                    for (const auto& row : kTransmute) {
                        if (row.arg == u->arg) {
                            need += std::format("{}{}", need.empty() ? "" : " or ", Name(row.from));
                        }
                    }
                    Notify(std::format("The {} needs {}.", name, need));
                    return;
                }
                s.stationAt[a_idx] = static_cast<float>(day + 1);
                Notify(std::format("{}: {}.", name, made));
            } else {
                // trade: once a day, sell loose loot (weapons, armour, gems and other misc goods) up to 500 gold at 60% of value
                const auto day = DayNow();
                if (static_cast<std::int32_t>(s.stationAt[a_idx]) == day + 1) {
                    Notify(std::format("The {} has bought all it can today.", name));
                    return;
                }
                constexpr std::int32_t kCap = 500;
                auto inv = player->GetInventory([](RE::TESBoundObject& o) { return o.IsWeapon() || o.IsArmor() || o.Is(RE::FormType::Misc); });
                std::int32_t paid = 0, sold = 0;
                auto*        gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
                for (auto& [obj, data] : inv) {
                    auto& [count, entry] = data;
                    if (!obj || obj == gold || count <= 0 || !entry || entry->IsQuestObject() || entry->IsWorn() || entry->IsFavorited()) {
                        continue;
                    }
                    if (const auto* file = obj->GetFile(0); file && std::string_view(file->GetFilename()) == kPlugin) {
                        continue;  // Hearthward's own trophies and tokens
                    }
                    const auto each = static_cast<std::int32_t>(static_cast<float>(entry->GetValue()) * 0.6f);
                    const auto spare = count - HeldBack(a_i, obj);
                    if (each <= 0 || spare <= 0) {
                        continue;
                    }
                    const auto n = std::min(spare, (kCap - paid) / each);
                    if (n <= 0) {
                        continue;
                    }
                    Take(player, obj, n);
                    paid += n * each;
                    sold += n;
                    if (paid >= kCap) {
                        break;
                    }
                }
                if (!sold) {
                    Notify(std::format("Nothing to sell at the {} (equipped, favourited and quest items are kept).", name));
                    return;
                }
                s.stationAt[a_idx] = static_cast<float>(day + 1);
                player->AddObjectToContainer(gold, nullptr, paid, nullptr);
                Notify(std::format("{}: sold {} item(s) for {} gold.", name, sold, paid));
            }
        }

        // ---- sleep and world events ----
        std::vector<RE::Actor*> NearActors(const RE::NiPoint3& a_at, float a_r, const std::function<bool(RE::Actor*)>& a_pred)
        {
            std::vector<RE::Actor*> out;
            auto*                   pl = RE::ProcessLists::GetSingleton();
            if (!pl) {
                return out;
            }
            for (auto& h : pl->highActorHandles) {
                auto a = h.get();
                if (a && !a->IsDead() && Dist2D(a->GetPosition(), a_at) < a_r && a_pred(a.get())) {
                    out.push_back(a.get());
                }
            }
            return out;
        }
        // ======== 0.18.0 planned features, batch 2 (docs/plans/planned-features.md) ========
        float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
        std::string Metres(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to)
        {
            static constexpr const char* kDir[8] = { "east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east" };
            const float ang = std::atan2(a_to.y - a_from.y, a_to.x - a_from.x);
            const auto  oct = static_cast<std::int32_t>(std::lround(ang / (std::numbers::pi_v<float> / 4.0f)) + 8) % 8;
            return std::format("about {:.0f} m {}", Dist2D(a_from, a_to) / kUnitsPerM, kDir[oct]);
        }

        // ---- #3 raids: themed attackers come to an established site while you are there; nothing is destroyed ----
        void EndRaid(std::size_t a_i, bool a_scatter)
        {
            auto& s = g_s[a_i];
            if (a_scatter) {
                for (auto& id : s.raiders) {
                    Unplace(id);
                }
                s.raiders.clear();
            }
            s.raidOn = 0;
            s.raidAt = {};
            s.shocked.clear();
        }
        void SpawnRaid(std::size_t a_i, const Frame& f)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            if (d.raiders.empty()) {
                return;
            }
            const auto  rank = RankNow(a_i);
            const auto  n = std::min(4, 2 + rank / 2);
            const float base = RandAngle();
            const float out = d.host == 0 ? 15.0f * kUnitsPerM : 25.0f * kUnitsPerM;  // lairs: just outside the dome
            for (auto& id : s.raiders) {
                Unplace(id);  // bodies of an earlier raid
            }
            s.raiders.clear();
            for (std::int32_t k = 0; k < n; ++k) {
                const float a = base + 0.45f * static_cast<float>(k - n / 2);
                auto        pos = Toward(f.center, a, f.radius + out);
                if (!GroundAt(pos.x, pos.y, f.center.z, pos.z)) {
                    continue;
                }
                pos.z += 16.0f;
                if (auto* r = PlaceAt(Bound(d.raiders[static_cast<std::size_t>(k) % d.raiders.size()]), pos, false)) {
                    s.raiders.push_back(r->GetFormID());
                }
            }
            s.raidOn = s.raiders.empty() ? 0 : 1;
            s.raidWon = 0;
            s.raidDay = DayNow();
            logger::info("Sites: {} raid ({}): {} attacker(s)", d.key, d.raidLabel, s.raiders.size());
            if (s.raidOn) {
                Notify(std::format("{}: {}!", d.title, d.raidLabel));
            }
        }
        void RaidTick(std::size_t a_i, RE::PlayerCharacter* a_player)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            Frame       f;
            const bool  standing = HostFrame(d, f);
            auto*       ws = a_player->GetWorldspace();
            const bool  here = standing && ws && ws->GetFormID() == f.worldspace;
            const float dist = here ? Dist2D(a_player->GetPosition(), f.center) : 1.0e9f;
            const bool  at = here && dist < f.radius;
            const bool  arrived = at && !s.wasAt;
            s.wasAt = at;
            if (!Settings::Get().siteRaids || !On()) {
                if (s.raidOn || !s.raiders.empty()) {
                    EndRaid(a_i, true);
                }
                return;
            }
            const auto now = clock::now();
            if (s.raidOn) {
                if (!here || dist > f.radius + 3000.0f) {
                    EndRaid(a_i, true);
                    Notify(std::format("The raiders at the {} scatter.", d.shortName));
                    return;
                }
                std::size_t alive = 0;
                const bool  poke = now - s.raidPoke >= 2s;
                for (const auto id : s.raiders) {
                    auto* a = LiveActor(id);
                    if (!a) {
                        continue;
                    }
                    ++alive;
                    if (poke && a->Is3DLoaded() && !a->IsInCombat()) {
                        Native(a, "Actor", "StartCombat", static_cast<RE::Actor*>(a_player));
                    }
                    // the barrier siege: the dome throws back each attacker once as it crosses in
                    if (d.host == 0 && Dist2D(a->GetPosition(), f.center) < f.radius && std::ranges::find(s.shocked, id) == s.shocked.end()) {
                        s.shocked.push_back(id);
                        auto*       av = a->AsActorValueOwner();
                        const float hp = av->GetPermanentActorValue(RE::ActorValue::kHealth);
                        av->DamageActorValue(RE::ActorValue::kHealth, 0.3f * hp);
                        Notify(std::format("The dome flares: {} is thrown back!", a->GetDisplayFullName()));
                    }
                }
                if (poke) {
                    s.raidPoke = now;
                }
                if (alive == 0) {
                    const auto pts = kRaidPts + kRaidPtsRank * RankNow(a_i);
                    s.raidOn = 0;
                    s.raidWon = 1;
                    s.shocked.clear();
                    if (UpkeepOn()) {
                        s.comfort = std::min(100.0f, s.comfort + 10.0f);
                    }
                    Notify(std::format("The raid on the {} is broken. +{} {}.", d.shortName, pts, d.points));
                    AddPoints(a_i, pts);
                }
                return;
            }
            if (!s.raiders.empty() && (!here || dist > f.radius + 4000.0f)) {
                for (auto& id : s.raiders) {
                    Unplace(id);  // the fallen are gone when you come back
                }
                s.raiders.clear();
            }
            if (s.raidAt != clock::time_point{}) {
                if (!at) {
                    s.raidAt = {};
                } else if (now >= s.raidAt) {
                    s.raidAt = {};
                    SpawnRaid(a_i, f);
                }
                return;
            }
            if (arrived && !Settings::Get().autoTest && RankNow(a_i) >= 1 && DayNow() - s.raidDay >= kRaidCooldown && !a_player->IsInCombat() && !BaseRaidBlocked(a_i) &&  // 0.31.0: none during the test mode
                Rand01() < Settings::Get().siteRaidChance) {
                s.raidDay = DayNow();
                s.raidAt = now + 12s;
                Notify(d.raidLine);
            }
        }

        // ---- #4 companion life: beds at night, stations by day, a word now and then ----
        bool ForFurniture(const Frame& f, const std::function<void(RE::TESObjectREFR*, RE::TESFurniture*)>& a_fn)
        {
            auto* tes = RE::TES::GetSingleton();
            if (!tes || !f.anchor) {
                return false;
            }
            tes->ForEachReferenceInRange(f.anchor, f.radius + 200.0f, [&](RE::TESObjectREFR* a_ref) {
                auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
                auto* furn = base ? base->As<RE::TESFurniture>() : nullptr;
                if (furn && !a_ref->IsDisabled() && !a_ref->IsDeleted()) {
                    a_fn(a_ref, furn);
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return true;
        }
        void CompanionTick(std::size_t a_i, RE::PlayerCharacter* a_player)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            auto*       c = LiveActor(s.companion);
            if (!Settings::Get().siteCompanionLife || !c || s.follow || !c->Is3DLoaded() || !PlayerAt(d, 1500.0f)) {
                return;
            }
            Frame f;
            if (!HostFrame(d, f)) {
                return;
            }
            const float hours = HoursNow();
            const float hour = std::fmod(hours, 24.0f);
            const bool  night = hour >= 22.0f || hour < 6.0f;
            const auto  phase = night ? 1 : 0;
            const bool  idle = c->AsActorState()->GetSitSleepState() == RE::SIT_SLEEP_STATE::kNormal && !c->IsInCombat();
            if (idle && (phase != s.lifePhase || hours - s.lifeAt >= 2.0f || hours < s.lifeAt)) {
                RE::TESObjectREFR* pick = nullptr;
                float              best = -1.0f;
                std::vector<RE::TESObjectREFR*> day;
                ForFurniture(f, [&](RE::TESObjectREFR* a_ref, RE::TESFurniture* a_furn) {
                    const bool bed = a_furn->furnFlags.all(RE::TESFurniture::ActiveMarker::kCanSleep);
                    if (night && bed) {
                        const float away = Dist2D(a_ref->GetPosition(), a_player->GetPosition());  // leave the bed nearest you
                        if (away > best) {
                            best = away;
                            pick = a_ref;
                        }
                    } else if (!night && !bed) {
                        day.push_back(a_ref);
                    }
                });
                if (!night && !day.empty()) {
                    pick = day[static_cast<std::size_t>(std::rand()) % day.size()];
                }
                s.lifeAt = hours;
                s.lifePhase = phase;
                if (pick) {
                    Native(pick, "ObjectReference", "Activate", static_cast<RE::TESObjectREFR*>(c), false);
                    logger::info("Sites: {} companion to {:08X} ({})", d.key, pick->GetFormID(), night ? "bed" : "station");
                }
            }
            // a line when you are close (once every 2 game hours)
            if (Dist2D(c->GetPosition(), a_player->GetPosition()) < 250.0f && !a_player->IsInCombat() && (hours - s.sayAt >= 2.0f || hours < s.sayAt)) {
                std::size_t kind = night ? 1 : 0;
                if (s.raidWon && DayNow() - s.raidDay <= 1) {
                    kind = 3;
                } else if (UpkeepOn() && s.comfort < kComfortLow) {
                    kind = 2;
                } else if (RankNow(a_i) >= 4 && Rand01() < 0.35f) {
                    kind = 4;
                }
                const auto& lines = d.lines[kind];
                if (!lines.empty()) {
                    s.sayAt = hours;
                    Notify(std::format("{}: \"{}\"", d.companion.name, lines[static_cast<std::size_t>(std::rand()) % lines.size()]));
                }
            }
        }

        // ---- #7 trophy wall ----
        std::int32_t Mounted(const State& s)
        {
            std::int32_t n = 0;
            for (const auto k : s.trophies) {
                n += (k > 0 && k <= std::size(kTrophyKinds)) ? 1 : 0;
            }
            return n;
        }
        void OnTrophyKill(RE::Actor* a_dead)
        {
            if (!Settings::Get().siteTrophies || !a_dead) {
                return;
            }
            std::int32_t kind = -1;
            for (std::size_t k = 0; k < std::size(kTrophyKinds) && kind < 0; ++k) {
                const auto& tk = kTrophyKinds[k];
                if (tk.kw.plugin) {
                    if (Matches(a_dead, tk.kw, false)) {
                        kind = static_cast<std::int32_t>(k);
                    }
                    continue;
                }
                // named: the sites' trail foes, or a unique actor that was hostile to you
                bool named = std::ranges::any_of(g_s, [&](const State& s) { return s.trail.foe && s.trail.foe == a_dead->GetFormID(); });
                if (!named) {
                    auto* npc = a_dead->GetActorBase();
                    named = npc && npc->IsUnique() && a_dead->IsHostileToActor(RE::PlayerCharacter::GetSingleton());
                }
                if (named) {
                    kind = static_cast<std::int32_t>(k);
                }
            }
            if (kind < 0) {
                return;
            }
            auto& n = g_trophyPending[static_cast<std::size_t>(kind)];
            n = std::min(n + 1, 9);
            Notify(std::format("Trophy taken: {}. Mount it at a site's board (Site care > Trophy wall).", kTrophyKinds[kind].label));
        }
        void OpenTrophies(std::size_t a_i);
        void Mount(std::size_t a_i, std::size_t a_kind)
        {
            auto& s = g_s[a_i];
            for (auto& slot : s.trophies) {
                if (slot == 0 && g_trophyPending[a_kind] > 0) {
                    slot = static_cast<std::uint8_t>(a_kind + 1);
                    --g_trophyPending[a_kind];
                    Notify(std::format("{} mounted at the {}.", kTrophyKinds[a_kind].label, kSites[a_i].shortName));
                    g_trophyApplied = -1;
                    break;
                }
            }
            OpenTrophies(a_i);
        }
        void TakeDown(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            for (auto it = s.trophies.rbegin(); it != s.trophies.rend(); ++it) {
                if (*it > 0 && *it <= std::size(kTrophyKinds)) {
                    auto& n = g_trophyPending[*it - 1];
                    n = std::min(n + 1, 9);  // back in your pack, nothing lost
                    *it = 0;
                    g_trophyApplied = -1;
                    break;
                }
            }
            OpenTrophies(a_i);
        }
        void OpenTrophies(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            g_acts.clear();
            std::vector<std::string> labels;
            auto add = [&](std::string a_label, std::function<void()> a_fn) {
                labels.push_back(std::move(a_label));
                g_acts.push_back(std::move(a_fn));
            };
            const auto mounted = Mounted(s);
            for (std::size_t k = 0; k < std::size(kTrophyKinds) && mounted < kTrophySlots; ++k) {
                if (g_trophyPending[k] > 0) {
                    add(std::format("Mount: {} ({})", kTrophyKinds[k].label, g_trophyPending[k]), [a_i, k] { Mount(a_i, k); });
                }
            }
            if (mounted > 0) {
                add("Take down the last trophy", [a_i] { TakeDown(a_i); });
            }
            add("Back", [a_i] { OpenCare(a_i); });
            ShowButtons(std::format("{} trophy wall: {}/{} mounted. Rested here: +{:.0f} Health per trophy (one Trophy Wall effect, whichever site you rested at).",
                            d.shortName, mounted, kTrophySlots, kTrophyPer),
                labels);
        }
        void SyncTrophySpell(RE::PlayerCharacter* a_player)
        {
            auto* sp = Own<RE::SpellItem>(kTrophySpell);
            if (!sp) {
                return;
            }
            std::int32_t best = 0;  // the best wall among the sites you are rested at: one spell, never stacks
            if (Settings::Get().siteTrophies) {
                for (std::size_t i = 0; i < kN; ++i) {
                    if (Rested(kSites[i])) {
                        best = std::max(best, Mounted(g_s[i]));
                    }
                }
            }
            const bool has = a_player->HasSpell(sp);
            if (best == g_trophyApplied && has == (best > 0)) {
                return;
            }
            if (has) {
                a_player->RemoveSpell(sp);
            }
            if (best > 0) {
                for (auto* e : sp->effects) {
                    if (e) {
                        e->effectItem.magnitude = kTrophyPer * static_cast<float>(best);
                    }
                }
                a_player->AddSpell(sp);
            }
            g_trophyApplied = best;
        }

        // ---- 0.18.1 #5: one season spell, only while rested at a site, never stacks ----
        void SyncSeasonSpell(RE::PlayerCharacter* a_player)
        {
            bool rested = false;
            for (std::size_t i = 0; i < kN && !rested; ++i) {
                rested = Rested(kSites[i]);
            }
            const auto want = rested ? SeasonNow() : 0;
            if (want == g_seasonApplied) {
                return;
            }
            for (std::int32_t k = 0; k < 4; ++k) {
                auto* sp = Own<RE::SpellItem>(kSeasonSpell + static_cast<RE::FormID>(k));
                if (!sp) {
                    continue;
                }
                const bool has = a_player->HasSpell(sp);
                if (k + 1 == want && !has) {
                    a_player->AddSpell(sp);
                } else if (k + 1 != want && has) {
                    a_player->RemoveSpell(sp);
                }
            }
            if (g_seasonApplied >= 0 || want > 0) {
                logger::info("Sites: season effect {} -> {} ({})", g_seasonApplied, want, SeasonSourceName());
            }
            g_seasonApplied = want;
        }

        // ---- 0.18.1 #11: HW_SiteHere tells the cooking-fire recipes which established site you stand in ----
        void SyncSiteHere(RE::PlayerCharacter* a_player)
        {
            std::int32_t here = 0;
            if (Settings::Get().siteRecipes && On()) {
                for (std::size_t i = 0; i < kN && here == 0; ++i) {
                    if (RankNow(i) >= kRecipeRank && PlayerAt(kSites[i], 200.0f)) {
                        here = static_cast<std::int32_t>(i) + 1;
                    }
                }
                Bundles::CampInfo ci;
                auto*             rank = Own<RE::TESGlobal>(kHunterRankGlobal);
                const auto        ws = PlaceOf(a_player);
                if (here == 0 && rank && rank->value >= static_cast<float>(kRecipeRank) && Bundles::CampFrame(0, ci) && ws && ws->GetFormID() == ci.worldspace &&
                    Dist2D(a_player->GetPosition(), ci.center) < ci.radius + 200.0f) {
                    here = kRecipeHunter;  // the Hunter's Camp (Bundles kind 0)
                }
            }
            if (here == g_siteHere) {
                return;
            }
            if (auto* g = Own<RE::TESGlobal>(kSiteHereGlob)) {
                g->value = static_cast<float>(here);
                g_siteHere = here;
                if (Settings::Get().verboseLog) {
                    logger::info("Sites: HW_SiteHere = {}", here);
                }
            }
        }

        // ---- #12 rested dreams ----
        void ClearDream(State& s)
        {
            for (auto& id : s.dreamRefs) {
                Unplace(id);
            }
            s.dreamRefs.clear();
            s.dreamUntil = 0;
        }
        void DreamUpkeep(std::size_t a_i, RE::PlayerCharacter* a_player)
        {
            auto& s = g_s[a_i];
            if (s.dreamRefs.empty() || DayNow() < s.dreamUntil) {
                return;
            }
            for (const auto id : s.dreamRefs) {
                if (auto* r = Ref(id); r && r->GetParentCell() == a_player->GetParentCell() && a_player->GetPosition().GetDistance(r->GetPosition()) < 3000.0f) {
                    return;  // never vanish in front of you
                }
            }
            ClearDream(s);
        }
        void Dream(std::size_t a_i, const Frame& f, float a_slept)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  day = DayNow();
            if (!Settings::Get().siteDreams || a_slept < 6.0f || d.dreams.empty() || day - s.dreamDay < kDreamDays || (UpkeepOn() && s.comfort < kComfortLow) ||
                Rand01() >= kDreamChance) {
                return;
            }
            s.dreamDay = day;
            const auto& dr = d.dreams[static_cast<std::size_t>(std::rand()) % d.dreams.size()];
            std::string text = dr.text;
            if (dr.kind != 0) {
                ClearDream(s);
                auto pos = Toward(f.center, RandAngle(), f.radius + (40.0f + 40.0f * Rand01()) * kUnitsPerM);
                if (GroundAt(pos.x, pos.y, f.center.z, pos.z)) {
                    if (dr.kind == 1) {
                        if (auto* r = PlaceAt(Bound(d.dreamCache), pos, true)) {
                            r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, RandAngle() });
                            s.dreamRefs.push_back(r->GetFormID());
                        }
                    } else {
                        for (std::int32_t k = 0; k < 4; ++k) {
                            auto p = Toward(pos, RandAngle(), 40.0f + 60.0f * Rand01());
                            if (GroundAt(p.x, p.y, pos.z, p.z)) {
                                if (auto* r = PlaceAt(Bound(kDreamHerbs[static_cast<std::size_t>(std::rand()) % std::size(kDreamHerbs)]), p, true)) {
                                    s.dreamRefs.push_back(r->GetFormID());
                                }
                            }
                        }
                    }
                    if (!s.dreamRefs.empty()) {
                        s.dreamUntil = day + 3;
                        text += std::format(" (On waking you are sure of it: {} of the {}.)", Metres(f.center, pos), d.shortName);
                    }
                }
            }
            if (UpkeepOn()) {
                s.comfort = std::min(100.0f, s.comfort + 5.0f);
            }
            logger::info("Sites: {} dream (kind {}), {} ref(s)", d.key, dr.kind, s.dreamRefs.size());
            Message(text);
        }

        void OnSleptAt(std::size_t a_i, float a_slept)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            Frame       f;
            if (!player || a_slept < 1.0f || !HostFrame(d, f)) {
                return;
            }
            logger::info("Sites: slept {:.1f} h at the {}", a_slept, d.key);
            if (On()) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    const auto* st = CurStep(a_i, q);
                    if (st && st->t == StepT::kSleep) {
                        ++s.count[q];
                        Progress(a_i, q, *st);
                    } else if (st && st->t == StepT::kWait && DayNow() - s.since[q] >= st->n) {
                        NextStep(a_i, q);
                    }
                }
            }
            const auto day = DayNow();
            if (UpkeepOn()) {
                s.visitDay = day;
                s.comfort = std::min(100.0f, s.comfort + 10.0f);  // 0.17.0: a night's rest keeps a site lived in
            }
            if (d.companion.heals && LiveActor(s.companion) && s.healDay != day) {
                s.healDay = day;
                player->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, 100000.0f);
                Notify(std::format("{} tended you while you slept.", d.companion.name));
            }
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if (!((s.mask >> b) & 1u)) {
                    continue;
                }
                if (d.upgrades[b].eff == Eff::kHealFollowers) {
                    for (auto* a : NearActors(f.center, f.radius + 300.0f, [](RE::Actor* x) { return x->IsPlayerTeammate(); })) {
                        for (auto v : { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina }) {
                            a->AsActorValueOwner()->RestoreActorValue(v, 100000.0f);
                        }
                    }
                } else if (d.upgrades[b].eff == Eff::kLover) {
                    auto* married = RE::TESForm::LookupByID<RE::TESFaction>(kMarriedFaction);
                    auto* lover = RE::TESForm::LookupByID<RE::SpellItem>(kLoversComfort);
                    if (married && lover && !NearActors(f.center, f.radius + 300.0f, [&](RE::Actor* x) { return x->IsInFaction(married); }).empty()) {
                        if (!player->HasSpell(lover)) {
                            player->AddSpell(lover);
                            s.loverUntil = HoursNow() + 8.0f;
                        }
                        Notify("Your spouse slept beside you. Lover's Comfort.");
                    }
                }
            }
            CrossSleep(a_i, a_slept);  // 0.26.0: other styles' elements give their blessings too
            Dream(a_i, f, a_slept);  // 0.18.0 #12
        }
        bool Matches(RE::Actor* a_actor, const Form& a_form, bool a_faction)
        {
            auto* form = Lookup(a_form);
            if (!form) {
                return false;
            }
            if (a_faction) {
                auto* fac = form->As<RE::TESFaction>();
                return fac && a_actor->IsInFaction(fac);
            }
            auto* kw = form->As<RE::BGSKeyword>();
            return kw && a_actor->HasKeyword(kw);
        }
        void OnKill(RE::Actor* a_dead)
        {
            OnTrophyKill(a_dead);  // 0.18.0 #7 (before the trail is cleared: trail foes are named foes)
            for (std::size_t i = 0; i < kN; ++i) {
                const auto& d = kSites[i];
                if (auto& t = g_s[i].trail; t.foe && t.foe == a_dead->GetFormID() && t.quest >= 0) {
                    const auto q = t.quest;
                    const auto* st = CurStep(i, q);
                    ClearTrail(i);
                    if (st && st->t == StepT::kUnique) {
                        Notify(std::format("{} is laid low. Take what it carried.", d.uniques[st->arg].name));
                        NextStep(i, q);
                    }
                }
                for (const auto& k : d.kills) {
                    if (Matches(a_dead, k.form, k.faction)) {
                        AddPoints(i, k.pts);
                    }
                }
                if (!On()) {
                    continue;
                }
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    if (const auto* st = CurStep(i, q); st && st->t == StepT::kKill && Matches(a_dead, st->form, st->faction)) {
                        ++g_s[i].count[q];
                        Progress(i, q, *st);
                    }
                }
            }
        }
        void CountStep(StepT a_t, std::int32_t a_every)
        {
            if (!On()) {
                return;
            }
            for (std::size_t i = 0; i < kN; ++i) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    if (const auto* st = CurStep(i, q); st && st->t == a_t) {
                        const auto c = ++g_s[i].count[q];
                        if (c >= st->n || c % a_every == 0) {
                            Progress(i, q, *st);
                        }
                    }
                }
            }
        }
        void OnCast(RE::MagicItem* a_spell)
        {
            if (!On() || !a_spell) {
                return;
            }
            const auto skill = static_cast<std::int32_t>(a_spell->GetAssociatedSkill());
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                FirstWardCast(player);  // 0.20.0 the Arcane unlock
            }
            for (std::size_t i = 0; i < kN; ++i) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    if (const auto* st = CurStep(i, q); st && st->t == StepT::kCast && st->arg == skill) {
                        const auto c = ++g_s[i].count[q];
                        if (c >= st->n || c % 5 == 0) {
                            Progress(i, q, *st);
                        }
                    }
                }
            }
        }
        bool LocIn(RE::BGSLocation* a_loc, RE::TESForm* a_target)
        {
            for (auto* l = a_loc; l; l = l->parentLoc) {
                if (l == a_target) {
                    return true;
                }
            }
            return false;
        }
        void ObjPlace(RE::BGSLocation* a_loc);  // 0.25.0
        void OnLocation(RE::BGSLocation* a_loc)
        {
            ObjPlace(a_loc);
            if (!On() || !a_loc) {
                return;
            }
            for (std::size_t i = 0; i < kN; ++i) {
                auto& s = g_s[i];
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    const auto* st = CurStep(i, q);
                    if (!st) {
                        continue;
                    }
                    RE::FormID key = 0;
                    if (st->t == StepT::kVisit) {
                        for (const auto& f : st->forms) {
                            if (auto* target = Lookup(f); target && LocIn(a_loc, target)) {
                                key = target->GetFormID();
                            }
                        }
                    } else if (st->t == StepT::kVisitKw) {
                        auto* kw = Lookup(st->form);
                        if (kw && kw->As<RE::BGSKeyword>() && a_loc->HasKeyword(kw->As<RE::BGSKeyword>())) {
                            key = a_loc->GetFormID();
                        }
                    }
                    if (key && std::ranges::find(s.seen[q], key) == s.seen[q].end()) {
                        s.seen[q].push_back(key);
                        s.count[q] = static_cast<std::int32_t>(s.seen[q].size());
                        Progress(i, q, *st);
                    }
                }
            }
        }
        void OnActivate(RE::FormID a_ref)
        {
            auto* ref = Ref(a_ref);
            auto* base = ref ? ref->GetBaseObject() : nullptr;
            if (!base) {
                return;
            }
            if (PortalActivated(a_ref)) {  // 0.22.0 #6
                return;
            }
            if (StyleStationActivated(a_ref)) {  // 0.30.0: a station placed as a style piece
                return;
            }
            for (std::size_t i = 0; i < kN; ++i) {
                const auto& d = kSites[i];
                auto&       s = g_s[i];
                if (std::ranges::find(s.refs, a_ref) != s.refs.end()) {
                    if (base == Bound(d.board.base)) {
                        OpenBoard(i);
                        return;
                    }
                    for (std::int32_t k = 0; k < d.nStations; ++k) {
                        if (base == Own<RE::TESBoundObject>(d.block + kOffStation + static_cast<RE::FormID>(k))) {
                            UseStation(i, k);
                            return;
                        }
                    }
                }
                if (!On()) {
                    continue;
                }
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    const auto* st = CurStep(i, q);
                    if (!st || st->t != StepT::kActivate) {
                        continue;
                    }
                    for (const auto& f : st->forms) {
                        if (Lookup(f) == base && std::ranges::find(s.seen[q], base->GetFormID()) == s.seen[q].end()) {
                            s.seen[q].push_back(base->GetFormID());
                            s.count[q] = static_cast<std::int32_t>(s.seen[q].size());
                            Progress(i, q, *st);
                            break;
                        }
                    }
                }
            }
        }

        // ---- 0.17.0 #15: Hearthward's own lights glow brighter at night ----
        clock::time_point g_lastLights{};
        struct LightFade
        {
            float base{ 1.0f }, set{ 1.0f };
            bool  init{ false };
        };
        std::unordered_map<RE::NiLight*, LightFade> g_lightFade;
        void NightLights(RE::PlayerCharacter* a_player)
        {
            auto* tes = RE::TES::GetSingleton();
            if (!tes || !Settings::Get().siteDayNight) {
                return;
            }
            const float gain = DayNight::LightGain();
            if (g_lightFade.size() > 512) {
                g_lightFade.clear();
            }
            tes->ForEachReferenceInRange(a_player, 4000.0f, [&](RE::TESObjectREFR* a_ref) {
                auto* light = a_ref ? a_ref->GetBaseObject() : nullptr;
                auto* ligh = light ? light->As<RE::TESObjectLIGH>() : nullptr;
                if (!ligh || !ligh->GetNoFlicker()) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto* file = ligh->GetFile(0);
                if (!file || std::string_view(file->GetFilename()) != kPlugin) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                auto* xl = a_ref->extraList.GetByType<RE::ExtraLight>();
                if (xl && xl->lightData && xl->lightData->light) {
                    auto& fade = xl->lightData->light->GetLightRuntimeData().fade;
                    auto& e = g_lightFade[xl->lightData->light.get()];
                    if (!e.init || std::abs(fade - e.set) > 1e-4f) {
                        e.base = fade;  // first sight, or the engine set it up again: that is the light's own fade
                        e.init = true;
                    }
                    e.set = e.base * gain;
                    fade = e.set;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }

        // ---- 0.17.0 #8: the ledger page snapshot ----
        std::mutex              g_viewLock;
        std::vector<LedgerView> g_view;
        clock::time_point       g_lastView{};
        std::string             SpellName(RE::SpellItem* a_sp)
        {
            const char* n = a_sp ? a_sp->GetName() : nullptr;
            return (n && *n) ? n : "";
        }
        void BuildView()
        {
            std::vector<LedgerView> out;
            auto*                   player = RE::PlayerCharacter::GetSingleton();
            {
                LedgerView h;
                h.title = "Hunter's Camp";
                const auto mask = Bundles::DebugHunterMask();
                h.header = std::format("rank {}, {} upgrade(s) built", Roman(Bundles::DebugHunterRank()), std::popcount(mask));
                h.state = "Its own Hunter's Ledger (Trophy Board) at the camp.";
                out.push_back(std::move(h));
            }
            for (std::size_t i = 0; i < kN; ++i) {
                const auto& d = kSites[i];
                const auto& s = g_s[i];
                const auto  r = RankNow(i);
                LedgerView  v;
                v.title = d.title;
                v.header = std::format("{}, rank {} ({}), {} {}", d.tiers[r], Roman(r), d.ranks[r], s.points, d.points) +
                           (r < 5 ? std::format(" - rank {}: {}", Roman(r + 1), NextRankText(i)) : std::string(" - top rank"));
                Frame      f;
                const bool standing = HostFrame(d, f);
                const bool rested = Rested(d);
                v.state = std::format("{}; {}{}", standing ? "standing" : "packed away", rested ? "rested here: its buffs are active" : "not rested here",
                    UpkeepOn() ? std::format("; comfort {:.0f} ({})", s.comfort, ComfortWord(s.comfort)) : std::string());
                if (rested && player) {
                    auto addSp = [&](RE::SpellItem* a_sp) {
                        if (a_sp && player->HasSpell(a_sp)) {
                            v.buffs.push_back(SpellName(a_sp));
                        }
                    };
                    addSp(Own<RE::SpellItem>(d.baseBuff));
                    for (RE::FormID k = 0; k < 5; ++k) {
                        addSp(Own<RE::SpellItem>(d.block + kOffRank + k));
                    }
                    for (const auto& q : d.quests) {
                        addSp(q.rewardSpell ? Own<RE::SpellItem>(q.rewardSpell) : nullptr);
                    }
                    for (const auto sp : d.upSpell) {
                        addSp(sp ? Own<RE::SpellItem>(sp) : nullptr);
                    }
                    if (d.nightBoost > 1.0f && s.nightMul > 1.0f) {
                        v.buffs.push_back(std::format("after dark: x{:.2f}", s.nightMul));
                    }
                }
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    const auto& qd = d.quests[q];
                    const auto closed = q == 5 ? std::format("opens when {} has joined (rank {})", d.companion.name, Roman(qd.start)) : std::format("opens at rank {}", Roman(qd.start));
                    v.quests.push_back(std::format("{}: {}", qd.name, s.stage[q] == 0 ? closed : s.stage[q] >= 100 ? std::string("done") : StepText(i, q)));
                }
                for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                    const auto& u = d.upgrades[b];
                    if ((s.mask >> b) & 1u) {
                        v.built.emplace_back(u.name);
                    } else {
                        v.next.push_back(std::format("{} (rank {}{}): {}", u.name, Roman(u.rank), u.rank <= r ? ", open" : "", NeedText(u.cost, UpReq(i, b))));
                    }
                }
                if (d.bounties && Settings::Get().siteBounties) {
                    v.extra.push_back(s.bountyLoc ? std::format("Bounty: clear {} ({} gold)", LocName(s.bountyLoc), BountyGold(i, s.bountyFort != 0)) : std::string("Bounty: none taken"));
                    v.extra.push_back(std::format("Bounties paid: {}", s.bountiesDone));
                }
                if (Settings::Get().siteCosmetics) {
                    auto pick = [](const Style* a_st, std::size_t a_n, std::uint8_t a_k) { return (a_k == 0 || a_k > a_n) ? std::string("none") : std::string(a_st[a_k - 1].label); };
                    v.extra.push_back(std::format("Banner: {}, rug: {}{}", pick(kBanners, std::size(kBanners), s.banner), pick(kRugs, std::size(kRugs), s.rug),
                        d.host == 0 ? std::format(", dome: {}", s.dome == 0 || s.dome > std::size(kDomeColours) ? "its own color" : kDomeColours[s.dome - 1].label) : std::string()));
                }
                if (Settings::Get().siteRaids) {  // 0.18.0
                    v.extra.push_back(s.raidOn ? std::format("Raid: {} at the site now!", d.raidLabel) :
                                                 std::format("Raids: {} (last on day {}; at most one every {} days)", d.raidLabel, s.raidDay < 0 ? 0 : s.raidDay, kRaidCooldown));
                }
                if (Settings::Get().siteTrophies) {
                    std::string t;
                    for (const auto k : s.trophies) {
                        if (k > 0 && k <= std::size(kTrophyKinds)) {
                            t += (t.empty() ? "" : ", ") + std::string(kTrophyKinds[k - 1].label);
                        }
                    }
                    v.extra.push_back(std::format("Trophy wall {}/{}: {}", Mounted(s), kTrophySlots, t.empty() ? std::string("empty") : t));
                }
                if (!s.dreamRefs.empty()) {
                    v.extra.push_back("A dream pointed to something nearby.");
                }
                out.push_back(std::move(v));
            }
            if (Settings::Get().siteTrophies) {
                std::string p;
                for (std::size_t k = 0; k < std::size(kTrophyKinds); ++k) {
                    if (g_trophyPending[k] > 0) {
                        p += std::format("{}{} x{}", p.empty() ? "" : ", ", kTrophyKinds[k].label, g_trophyPending[k]);
                    }
                }
                out.front().extra.push_back(std::format("Trophies to mount: {}", p.empty() ? std::string("none") : p));
            }
            std::scoped_lock l(g_viewLock);
            g_view.swap(out);
        }

#include "SiteInstances.inl"
#include "Objectives.inl"

        class Sinks :
            public RE::BSTEventSink<RE::TESActivateEvent>,
            public RE::BSTEventSink<RE::TESDeathEvent>,
            public RE::BSTEventSink<RE::TESHitEvent>,
            public RE::BSTEventSink<RE::TESSpellCastEvent>,
            public RE::BSTEventSink<RE::TESSleepStartEvent>,
            public RE::BSTEventSink<RE::TESSleepStopEvent>,
            public RE::BSTEventSink<RE::TESContainerChangedEvent>
        {
        public:
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
            {
                if (a_event && a_event->objectActivated && a_event->actionRef.get() == RE::PlayerCharacter::GetSingleton()) {
                    const auto id = a_event->objectActivated->GetFormID();
                    QueueMain([id] { OnActivate(id); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*) override
            {
                if (!a_event || !a_event->dead || !a_event->actorDying) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                auto*      killer = a_event->actorKiller.get();
                auto*      player = RE::PlayerCharacter::GetSingleton();
                const bool byPlayer = killer && killer == player;
                auto*      ka = killer ? killer->As<RE::Actor>() : nullptr;
                const bool byAlly = !byPlayer && ka && ka->IsPlayerTeammate();  // 0.25.0: a follower's kill counts for the objectives
                if (byPlayer || byAlly) {
                    const auto id = a_event->actorDying->GetFormID();
                    QueueMain([id, byPlayer] {
                        if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id)) {
                            if (byPlayer) {
                                OnKill(a);
                            }
                            ObjKill(a, byPlayer);
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (a_event && a_event->cause && a_event->target && a_event->cause.get() == RE::PlayerCharacter::GetSingleton() && a_event->source) {
                    ObjHit(a_event->target->GetFormID(), a_event->source);  // locked map; the form lookup is read-only
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event, RE::BSTEventSource<RE::TESSpellCastEvent>*) override
            {
                if (a_event && a_event->object.get() == RE::PlayerCharacter::GetSingleton()) {
                    const auto spell = a_event->spell;
                    QueueMain([spell] { OnCast(RE::TESForm::LookupByID<RE::MagicItem>(spell)); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            // 0.19.0: an upgrade or dedication token crafted at a builder workbench
            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (!a_event || a_event->newContainer != 0x14 || a_event->itemCount <= 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                static const RE::FormID first = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? ::HW::Integrations::LookupFormID(dh, kUpToken, kPlugin) : 0;
                }();
                static const RE::FormID heart = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? ::HW::Integrations::LookupFormID(dh, kHeartToken, kPlugin) : 0;
                }();
                static const RE::FormID baseTok = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? ::HW::Integrations::LookupFormID(dh, BaseData::kToken, kPlugin) : 0;
                }();
                static const RE::FormID baseTok2 = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? ::HW::Integrations::LookupFormID(dh, BaseData::kToken2, kPlugin) : 0;
                }();
                static const RE::FormID decorTok = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? ::HW::Integrations::LookupFormID(dh, kDecorToken, kPlugin) : 0;
                }();
                static const RE::FormID crossTok = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? ::HW::Integrations::LookupFormID(dh, kCrossToken, kPlugin) : 0;
                }();
                if ((decorTok && a_event->baseObj >= decorTok && a_event->baseObj < decorTok + 3 * kN) ||
                    (crossTok && a_event->baseObj >= crossTok && a_event->baseObj < crossTok + kN)) {  // 0.26.0 the building bench
                    const RE::FormID local = a_event->baseObj >= crossTok && crossTok ? kCrossToken + (a_event->baseObj - crossTok) : kDecorToken + (a_event->baseObj - decorTok);
                    const auto       count = a_event->itemCount;
                    logger::info("Sites: bench token {:03X} x{} crafted", local, count);
                    QueueMain([local, count] { OnDecorToken(local, count); });
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (baseTok2 && a_event->baseObj >= baseTok2 && a_event->baseObj < baseTok2 + BaseData::kTokens2) {  // 0.22.0 Walls, Keep
                    const auto tok = BaseData::kTokens + static_cast<std::int32_t>(a_event->baseObj - baseTok2);
                    const auto count = a_event->itemCount;
                    logger::info("Sites: base token {} x{} crafted", tok, count);
                    QueueMain([tok, count] { OnBaseToken(tok, count); });
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (baseTok && a_event->baseObj >= baseTok && a_event->baseObj < baseTok + BaseData::kTokens) {  // 0.21.0 compound work
                    const auto tok = static_cast<std::int32_t>(a_event->baseObj - baseTok);
                    const auto count = a_event->itemCount;
                    logger::info("Sites: base token {} x{} crafted", tok, count);
                    QueueMain([tok, count] { OnBaseToken(tok, count); });
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (heart && a_event->baseObj >= heart && a_event->baseObj < heart + 6) {  // 0.20.0 lair hearts
                    const RE::FormID local = kHeartToken + (a_event->baseObj - heart);
                    const auto       count = a_event->itemCount;
                    logger::info("Sites: lair heart token {:03X} crafted", local);
                    QueueMain([local, count] { OnBenchToken(local, count); });
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (!first || a_event->baseObj < first || a_event->baseObj >= first + (kDedToken + kStyles - kUpToken)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const RE::FormID local = kUpToken + (a_event->baseObj - first);
                if (local >= kUpToken + 12 * kN && local < kDedToken) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto count = a_event->itemCount;
                logger::info("Sites: workbench token {:03X} x{} crafted", local, count);
                QueueMain([local, count] { OnBenchToken(local, count); });
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent*, RE::BSTEventSource<RE::TESSleepStartEvent>*) override
            {
                g_sleepStart = HoursNow();
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent*, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                const float slept = HoursNow() - g_sleepStart;
                QueueMain([slept] {
                    bool atSite = false;
                    for (std::size_t i = 0; i < kN; ++i) {
                        if (PlayerAt(kSites[i], 200.0f)) {
                            OnSleptAt(i, slept);
                            atSite = true;
                        }
                    }
                    atSite = StyleSlept(slept) > 0 || atSite;  // 0.30.0: your camp or base with style pieces placed
                    if (atSite || Bundles::CampStanding(0) || Bundles::CampStanding(4)) {
                        ObjSlept(slept);  // 0.25.0: a night at your sites (lifetime count; the Hunter's and neutral camps count too when standing)
                    }
                    BaseSlept(slept);  // 0.21.0: a base keeps its host's blessing or camp buff
                    FolkSlept(slept);  // 0.23.0 #13: Horse's Rest
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // ---- co-save (HWS1) ----
        template <class T>
        void W(SKSE::SerializationInterface* a_intfc, const T& a_v)
        {
            a_intfc->WriteRecordData(a_v);
        }
        template <class T>
        void R(SKSE::SerializationInterface* a_intfc, T& a_v)
        {
            a_intfc->ReadRecordData(a_v);
        }
        void WIds(SKSE::SerializationInterface* a_intfc, const std::vector<RE::FormID>& a_v)
        {
            W(a_intfc, static_cast<std::uint32_t>(a_v.size()));
            for (const auto id : a_v) {
                W(a_intfc, id);
            }
        }
        void RIds(SKSE::SerializationInterface* a_intfc, std::vector<RE::FormID>& a_v)
        {
            std::uint32_t n = 0;
            R(a_intfc, n);
            a_v.clear();
            for (std::uint32_t k = 0; k < n; ++k) {
                RE::FormID id = 0, fixed = 0;
                R(a_intfc, id);
                if (id && a_intfc->ResolveFormID(id, fixed)) {
                    a_v.push_back(fixed);
                }
            }
        }
        RE::FormID Fix(SKSE::SerializationInterface* a_intfc, RE::FormID a_id)
        {
            RE::FormID n = 0;
            return (a_id && a_intfc->ResolveFormID(a_id, n)) ? n : 0;
        }
        void WState(SKSE::SerializationInterface* a_intfc, const State& s)
        {
            W(a_intfc, s.points), W(a_intfc, s.mask);
            for (std::size_t q = 0; q < kQ; ++q) {  // v3: six quests
                W(a_intfc, s.stage[q]), W(a_intfc, s.count[q]), W(a_intfc, s.since[q]);
                WIds(a_intfc, s.seen[q]);
            }
            const auto& t = s.trail;
            W(a_intfc, t.world);
            for (const auto& p : t.pos) {
                W(a_intfc, p);
            }
            W(a_intfc, t.marker), W(a_intfc, t.foe), W(a_intfc, t.quest), W(a_intfc, t.found), W(a_intfc, t.boosted), W(a_intfc, t.planned);
            for (const auto v : s.provDay) {
                W(a_intfc, v);
            }
            for (const auto v : s.stationAt) {
                W(a_intfc, v);
            }
            W(a_intfc, s.healDay), W(a_intfc, s.loverUntil);
            WIds(a_intfc, s.refs);
            W(a_intfc, s.builtMask), W(a_intfc, s.builtBoard), W(a_intfc, s.builtAt);
            W(a_intfc, s.companion), W(a_intfc, s.npc), W(a_intfc, s.npcQuest), W(a_intfc, s.follow);
            // v2 (0.17.0)
            W(a_intfc, s.comfort), W(a_intfc, s.visitDay), W(a_intfc, s.decayDay), W(a_intfc, s.tidyDay);
            W(a_intfc, s.bountyLoc), W(a_intfc, s.bountyFort), W(a_intfc, s.bountyDay), W(a_intfc, s.bountiesDone);
            W(a_intfc, s.banner), W(a_intfc, s.rug), W(a_intfc, s.dome), W(a_intfc, s.builtCos);
            // v3 (0.18.0)
            W(a_intfc, s.raidDay), W(a_intfc, s.raidOn), W(a_intfc, s.raidWon);
            WIds(a_intfc, s.raiders);
            W(a_intfc, s.trophies);
            W(a_intfc, s.dreamDay), W(a_intfc, s.dreamUntil);
            WIds(a_intfc, s.dreamRefs);
            // v8 (0.23.0)
            W(a_intfc, s.staff), W(a_intfc, s.staffDay), W(a_intfc, s.staffRef);
            W(a_intfc, s.pet), W(a_intfc, s.petDay);
            W(a_intfc, s.guest), W(a_intfc, s.guestKind), W(a_intfc, s.guestDone), W(a_intfc, s.guestDay), W(a_intfc, s.guestUntil);
            // v9 (0.24.0)
            W(a_intfc, s.petKind), W(a_intfc, s.petName), W(a_intfc, s.lightSet), W(a_intfc, s.boxSet), W(a_intfc, s.lookSet), W(a_intfc, s.pieceVar);
            // v10 (0.25.0)
            W(a_intfc, s.rankFloor), W(a_intfc, s.petGiftDay);
            // v11 (0.26.0)
            W(a_intfc, s.decor), W(a_intfc, s.cross);
        }
        void RState(SKSE::SerializationInterface* a_intfc, State& s, std::uint32_t a_version)
        {
            R(a_intfc, s.points), R(a_intfc, s.mask);
            const std::size_t nq = a_version >= 3 ? kQ : 5;
            for (std::size_t q = 0; q < nq; ++q) {
                R(a_intfc, s.stage[q]), R(a_intfc, s.count[q]), R(a_intfc, s.since[q]);
                RIds(a_intfc, s.seen[q]);
            }
            auto& t = s.trail;
            R(a_intfc, t.world);
            for (auto& p : t.pos) {
                R(a_intfc, p);
            }
            R(a_intfc, t.marker), R(a_intfc, t.foe), R(a_intfc, t.quest), R(a_intfc, t.found), R(a_intfc, t.boosted), R(a_intfc, t.planned);
            const std::size_t np = a_version >= 3 ? kProvSlots : 17;
            for (std::size_t k = 0; k < np; ++k) {
                R(a_intfc, s.provDay[k]);
            }
            for (auto& v : s.stationAt) {
                R(a_intfc, v);
            }
            R(a_intfc, s.healDay), R(a_intfc, s.loverUntil);
            RIds(a_intfc, s.refs);
            R(a_intfc, s.builtMask), R(a_intfc, s.builtBoard), R(a_intfc, s.builtAt);
            R(a_intfc, s.companion), R(a_intfc, s.npc), R(a_intfc, s.npcQuest), R(a_intfc, s.follow);
            if (a_version >= 2) {
                R(a_intfc, s.comfort), R(a_intfc, s.visitDay), R(a_intfc, s.decayDay), R(a_intfc, s.tidyDay);
                R(a_intfc, s.bountyLoc), R(a_intfc, s.bountyFort), R(a_intfc, s.bountyDay), R(a_intfc, s.bountiesDone);
                R(a_intfc, s.banner), R(a_intfc, s.rug), R(a_intfc, s.dome), R(a_intfc, s.builtCos);
                s.comfort = std::clamp(s.comfort, kComfortFloor, 100.0f);
                s.bountyLoc = Fix(a_intfc, s.bountyLoc);
            }
            if (a_version >= 3) {
                R(a_intfc, s.raidDay), R(a_intfc, s.raidOn), R(a_intfc, s.raidWon);
                RIds(a_intfc, s.raiders);
                R(a_intfc, s.trophies);
                R(a_intfc, s.dreamDay), R(a_intfc, s.dreamUntil);
                RIds(a_intfc, s.dreamRefs);
            }
            if (a_version >= 8) {
                R(a_intfc, s.staff), R(a_intfc, s.staffDay), R(a_intfc, s.staffRef);
                R(a_intfc, s.pet), R(a_intfc, s.petDay);
                R(a_intfc, s.guest), R(a_intfc, s.guestKind), R(a_intfc, s.guestDone), R(a_intfc, s.guestDay), R(a_intfc, s.guestUntil);
                for (auto& id : s.staffRef) {
                    id = Fix(a_intfc, id);
                }
                s.pet = Fix(a_intfc, s.pet), s.guest = Fix(a_intfc, s.guest);
            }
            if (a_version >= 9) {
                R(a_intfc, s.petKind), R(a_intfc, s.petName), R(a_intfc, s.lightSet), R(a_intfc, s.boxSet), R(a_intfc, s.lookSet), R(a_intfc, s.pieceVar);
                s.petName[s.petName.size() - 1] = '\0';
            }
            if (a_version >= 10) {
                R(a_intfc, s.rankFloor), R(a_intfc, s.petGiftDay);
            }
            if (a_version >= 11) {
                R(a_intfc, s.decor), R(a_intfc, s.cross);
                for (auto& c : s.cross) {
                    c = c > kN ? 0 : c;
                }
            }
            t.marker = Fix(a_intfc, t.marker), t.foe = Fix(a_intfc, t.foe), t.world = Fix(a_intfc, t.world);
            s.companion = Fix(a_intfc, s.companion), s.npc = Fix(a_intfc, s.npc);
        }
#include "Compound.inl"
#include "Folk.inl"
#include "Chain.inl"
#include "ObjectivesSave.inl"
#include "Bench.inl"
#include "Building.inl"
#include "Migration.inl"
#include "BaseBuild.inl"
#include "HomeRaid.inl"
#include "LairHeart.inl"  // 0.34.0
    }

    void Install()
    {
        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESActivateEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESDeathEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESHitEvent>(Sinks::Get());  // 0.25.0: bow / magic kills
        holder->AddEventSink<RE::TESSpellCastEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStartEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStopEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
        std::size_t missing = 0;
        for (const auto& d : kSites) {
            missing += Bound(d.board.base) == nullptr;
            for (RE::FormID r = 0; r < 5; ++r) {
                missing += Own<RE::SpellItem>(d.block + kOffRank + r) == nullptr;
            }
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                missing += QuestOf(d, q) == nullptr;
            }
        }
        missing += Own<RE::SpellItem>(kTrophySpell) == nullptr;  // 0.18.0
        for (RE::FormID k = 0; k < 4; ++k) {
            missing += Own<RE::SpellItem>(kSeasonSpell + k) == nullptr;  // 0.18.1
        }
        missing += Own<RE::TESGlobal>(kSiteHereGlob) == nullptr;
        // 0.19.0: the workbench, its GLOBs and tokens, the unlock quests
        missing += Bound(Form{ kPlugin, 0x874 }) == nullptr;
        for (const RE::FormID g : { kGlobBenchSite, kGlobBenchRank, kGlobFreeSlots, kGlobHasNeutral }) {
            missing += Own<RE::TESGlobal>(g) == nullptr;
        }
        for (RE::FormID k = 0; k < 12; ++k) {
            missing += Own<RE::TESGlobal>(kGlobBenchBuilt + k) == nullptr;
        }
        for (std::int32_t k = 0; k < kStyles; ++k) {
            missing += (Own<RE::TESGlobal>(kGlobUnlocked[k]) == nullptr) + (Own<RE::TESGlobal>(kGlobOwns[k]) == nullptr) +
                       (Own<RE::TESQuest>(kUnlockQuest[k]) == nullptr) + (Bound(Form{ kPlugin, kDedToken + static_cast<RE::FormID>(k) }) == nullptr);
        }
        // 0.20.0: attunement, lair hearts
        missing += (Own<RE::TESGlobal>(kGlobFreeLairs) == nullptr) + (Own<RE::TESGlobal>(kGlobBenchLair) == nullptr);
        for (RE::FormID l = 0; l < 6; ++l) {
            missing += (Own<RE::TESGlobal>(kGlobAttuned + l) == nullptr) + (Own<RE::TESQuest>(kAttuneQuest + l) == nullptr) +
                       (Bound(Form{ kPlugin, kHeartToken + l }) == nullptr);
        }
        for (std::size_t i = 0; i < kN; ++i) {
            for (std::size_t b = 0; b < kSites[i].upgrades.size(); ++b) {
                missing += Bound(Form{ kPlugin, static_cast<RE::FormID>(kUpToken + 12 * i + b) }) == nullptr;
            }
        }
        // 0.21.0: the base anchors, locations, packages, the residents quest, GLOBs and tokens
        for (RE::FormID k = 0; k < static_cast<RE::FormID>(BaseData::kSlots); ++k) {
            missing += (Own<RE::TESObjectREFR>(BaseData::kAnchor + k) == nullptr) + (Own<RE::BGSLocation>(BaseData::kLocation + k) == nullptr);
        }
        missing += Own<RE::TESQuest>(BaseData::kQuest) == nullptr;
        for (const auto g : BaseData::kGlobId) {  // 0.22.0: both blocks
            missing += Own<RE::TESGlobal>(g) == nullptr;
        }
        for (const auto t : BaseData::kTokenId) {
            missing += Bound(Form{ kPlugin, t }) == nullptr;
        }
        missing += Bound(Form{ kPlugin, BaseData::kPortalStone }) == nullptr;  // 0.22.0 #6
        DetectSeasons();
        logger::info("Sites: {} site ledger(s) installed ({} records missing)", kN, missing);
    }

    float SeasonWarmthMul()
    {
        return SeasonNow() == 1 ? kSeasonWarmthMul : 1.0f;  // 0.18.1 #5: winter fires warm more
    }

    void OnGameReady()
    {
        for (auto& s : g_s) {
            s.refreshSpells = true;
            s.verify = true;
            s.domeSent = -1;
            s.nightMul = 1.0f;
            s.wasAt = false;
            s.raidAt = {};
            s.shocked.clear();
            s.lifePhase = -1;
            s.lifeAt = -1.0f;
            s.sayAt = -100.0f;
        }
        g_trophyApplied = -1;
        g_seasonApplied = -1;
        g_siteHere = -1;
        g_lastLocation = 0;
        g_needMigrate = !g_instLoaded;  // 0.19.0: a save from before site instances (or a new game)
        g_questAsked = 0;
        g_attuneAsked = 0;
        g_lastUnlock = {};
        BaseGameReady();  // 0.21.0
    }

    void Tick()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Is3DLoaded()) {
            return;
        }
        const auto now = clock::now();
        if (now - g_lastSlow < 250ms) {
            return;
        }
        g_lastSlow = now;
        if (auto* loc = player->GetCurrentLocation(); (loc ? loc->GetFormID() : 0) != g_lastLocation) {
            g_lastLocation = loc ? loc->GetFormID() : 0;
            OnLocation(loc);
        }
        for (std::size_t i = 0; i < kN; ++i) {
            auto& s = g_s[i];
            BuildUpkeep(i);
            SyncSpells(i);
            StartQuests(i);
            if (On()) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    OnStepTick(i, q);
                }
                TrailUpkeep(i, player);
            }
            ProvisionUpkeep(i);
            UpkeepTick(i);   // 0.17.0 #9
            BountyTick(i);   // 0.17.0 #2
            SyncDome(i);     // 0.17.0 #16
            RaidTick(i, player);       // 0.18.0 #3
            CompanionTick(i, player);  // 0.18.0 #4
            DreamUpkeep(i, player);    // 0.18.0 #12
            if (s.loverUntil > 0.0f && HoursNow() >= s.loverUntil) {
                if (auto* lover = RE::TESForm::LookupByID<RE::SpellItem>(kLoversComfort); lover && player->HasSpell(lover)) {
                    player->RemoveSpell(lover);
                }
                s.loverUntil = 0.0f;
            }
        }
        SyncTrophySpell(player);  // 0.18.0 #7
        SyncSeasonSpell(player);  // 0.18.1 #5
        SyncSiteHere(player);     // 0.18.1 #11
        InstTick(player);         // 0.19.0
        StackTick(player);        // 0.26.0
        if (BasesOn() || !g_bases.empty()) {
            BaseTick(player);     // 0.21.0
        }
        if (InstOn() || !g_portals.empty()) {
            PortalTick(player);   // 0.22.0 #6
        }
        FolkTick(player);         // 0.23.0 #10 #13 #14
        ChainTick(player);        // 0.24.0 linear progression
        MigrationTick(player);    // 0.29.0 camp to base
        BaseBuildTick(player);    // 0.30.0 bases piece by piece, navmesh after moves, style effects
        HomeRaidTick(player);     // 0.31.0 home defense raids
        HeartTick(player);        // 0.34.0 the Ward totem and the Lair Heart
        if (now - g_lastLights >= 2s) {
            g_lastLights = now;
            NightLights(player);  // 0.17.0 #15
        }
        if (now - g_lastView >= 1s) {
            g_lastView = now;
            BuildView();  // 0.17.0 #8
            BuildInstView();
        }
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (g_needMigrate) {  // saved before the first tick after loading an old save: migrate now, so nothing is lost
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                Migrate(player);
            }
        }
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        W(a_intfc, static_cast<std::uint32_t>(kN));
        for (std::size_t i = 0; i < kN; ++i) {
            const auto&            s = g_s[i];
            const std::string_view key = kSites[i].key;
            W(a_intfc, static_cast<std::uint32_t>(key.size()));
            a_intfc->WriteRecordData(key.data(), static_cast<std::uint32_t>(key.size()));
            WState(a_intfc, s);
        }
        W(a_intfc, static_cast<std::uint32_t>(g_trophyPending.size()));  // v3: trophies not yet mounted
        for (const auto v : g_trophyPending) {
            W(a_intfc, v);
        }
        // v4 (0.19.0): site instances; the active instance of a type keeps its State in the sites above
        W(a_intfc, static_cast<std::uint32_t>(g_inst.size()));
        W(a_intfc, g_nextId), W(a_intfc, g_unlocked);
        for (const auto& in : g_inst) {
            W(a_intfc, in.id), W(a_intfc, in.type), W(a_intfc, in.tier), W(a_intfc, in.mode);
            W(a_intfc, static_cast<std::uint32_t>(in.name.size()));
            a_intfc->WriteRecordData(in.name.data(), static_cast<std::uint32_t>(in.name.size()));
            W(a_intfc, in.ws), W(a_intfc, in.pos), W(a_intfc, in.founded);
            const std::uint8_t active = g_active[in.type] == in.id, hasState = in.hasState;
            W(a_intfc, active), W(a_intfc, hasState);
            if (in.hasState) {
                WState(a_intfc, in.st);
            }
        }
        W(a_intfc, g_firstWard), W(a_intfc, g_attuned);  // v5 (0.20.0)
        BaseSave(a_intfc);                                // v6 (0.21.0)
        PortalSave(a_intfc);                              // v7 (0.22.0)
        FolkSave(a_intfc);                                // v8 (0.23.0)
        ObjSave(a_intfc);                                 // v10 (0.25.0)
        StackSave(a_intfc);                               // v11 (0.26.0)
        MigrationSave(a_intfc);                           // v12 (0.29.0)
        BaseBuildSave(a_intfc);                           // v13 (0.30.0)
        HomeRaidSave(a_intfc);                            // v14 (0.31.0)
        CampPointsSave(a_intfc);                          // v15 (0.37.2)
    }

    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type != kRecord) {
            return false;
        }
        if (a_version < 1 || a_version > kVersion) {
            logger::warn("Co-save: HWS1 version {} not understood; skipped", a_version);
            return true;
        }
        g_loadedVersion = a_version;
        std::uint32_t n = 0;
        R(a_intfc, n);
        for (std::uint32_t k = 0; k < n && k < 64; ++k) {
            std::uint32_t len = 0;
            R(a_intfc, len);
            if (len > 64) {
                logger::warn("Co-save: HWS1 site key of {} bytes; record skipped", len);
                return true;
            }
            std::string key(len, '\0');
            a_intfc->ReadRecordData(key.data(), len);
            State s;
            RState(a_intfc, s, a_version);
            bool used = false;
            for (std::size_t i = 0; i < kN; ++i) {
                if (key == kSites[i].key) {
                    g_s[i] = std::move(s);
                    used = true;
                    logger::info("Co-save: HWS1 {} points {} mask {:03X} stages {}/{}/{}/{}/{}, {} refs", key, g_s[i].points, g_s[i].mask, g_s[i].stage[0],
                        g_s[i].stage[1], g_s[i].stage[2], g_s[i].stage[3], g_s[i].stage[4], g_s[i].refs.size());
                    break;
                }
            }
            if (!used) {
                logger::warn("Co-save: HWS1 site {} is not in this build; its state is dropped", key);
            }
        }
        if (a_version >= 3) {
            std::uint32_t nk = 0;
            R(a_intfc, nk);
            for (std::uint32_t k = 0; k < nk && k < 16; ++k) {
                std::int32_t v = 0;
                R(a_intfc, v);
                if (k < g_trophyPending.size()) {
                    g_trophyPending[k] = std::clamp(v, 0, 9);
                }
            }
        }
        if (a_version >= 4) {  // 0.19.0 site instances
            std::uint32_t ni = 0;
            R(a_intfc, ni);
            R(a_intfc, g_nextId), R(a_intfc, g_unlocked);
            g_inst.clear();
            g_active = {};
            for (std::uint32_t k = 0; k < ni && k < 256; ++k) {
                Inst          in;
                std::uint32_t len = 0;
                R(a_intfc, in.id), R(a_intfc, in.type), R(a_intfc, in.tier), R(a_intfc, in.mode);
                R(a_intfc, len);
                if (len > 256) {
                    logger::warn("Co-save: HWS1 site name of {} bytes; instances skipped", len);
                    g_inst.clear();
                    break;
                }
                in.name.assign(len, '\0');
                a_intfc->ReadRecordData(in.name.data(), len);
                R(a_intfc, in.ws), R(a_intfc, in.pos), R(a_intfc, in.founded);
                std::uint8_t active = 0, hasState = 0;
                R(a_intfc, active), R(a_intfc, hasState);
                if (hasState) {
                    RState(a_intfc, in.st, a_version);
                }
                in.hasState = hasState != 0;
                in.ws = Fix(a_intfc, in.ws);
                if (in.type < 0 || in.type >= kTypes) {
                    logger::warn("Co-save: HWS1 site {} of unknown type {} dropped", in.name, in.type);
                    continue;
                }
                if (active) {
                    g_active[in.type] = in.id;
                }
                g_nextId = std::max(g_nextId, in.id + 1);
                g_inst.push_back(std::move(in));
            }
            g_instLoaded = true;
            logger::info("Co-save: HWS1 {} site instance(s), styles unlocked {:X}", g_inst.size(), g_unlocked);
        }
        if (a_version >= 5) {  // 0.20.0
            R(a_intfc, g_firstWard), R(a_intfc, g_attuned);
            logger::info("Co-save: HWS1 First Ward {} casts, attuned {:X}", g_firstWard, g_attuned);
        }
        if (a_version >= 6) {  // 0.21.0
            BaseLoad(a_intfc, a_version);
        }
        if (a_version >= 7) {  // 0.22.0
            PortalLoad(a_intfc);
        }
        if (a_version >= 8) {  // 0.23.0
            FolkLoad(a_intfc);
        }
        if (a_version >= 10) {  // 0.25.0
            ObjLoad(a_intfc);
        }
        if (a_version >= 11) {  // 0.26.0
            StackLoad(a_intfc);
        }
        if (a_version >= 12) {  // 0.29.0 (older saves: the migration is pending and runs at the first tick)
            MigrationLoad(a_intfc);
        }
        if (a_version >= 13) {  // 0.30.0 (older bases keep their prebuilt stages)
            BaseBuildLoad(a_intfc);
        }
        if (a_version >= 14) {  // 0.31.0 (older saves: no raid yet, the first roll a full interval away)
            HomeRaidLoad(a_intfc);
        }
        if (a_version >= 15) {  // 0.37.2
            CampPointsLoad(a_intfc);
        }
        ObjMigrate(a_version);  // v9 and older: ranks and pets you had are kept
        return true;
    }

    void OnDummyHit() { CountStep(StepT::kHits, 10); }
    void OnCaravanTrip() { CountStep(StepT::kTrips, 1); }

    void Revert()
    {
        BaseRevert();  // 0.21.0: before the instances (untie the base cells)
        PortalRevert();
        FolkRevert();
        ObjRevert();  // 0.25.0
        g_stack.clear();  // 0.26.0
        ChainRevert();    // 0.27.0
        MigrationRevert();  // 0.29.0
        BaseBuildRevert();  // 0.30.0
        HomeRaidRevert();   // 0.31.0
        g_inst.clear();
        g_nextId = 1;
        g_unlocked = 0;
        g_firstWard = 0;
        g_attuned = 0;
        g_attuneAsked = 0;
        g_active = {};
        g_instLoaded = false;
        g_loadedVersion = 0;
        g_s = {};
        g_trophyPending = {};
        g_trophyApplied = -1;
        g_lastLocation = 0;
    }

    std::vector<LedgerView> CachedLedger()
    {
        std::scoped_lock l(g_viewLock);
        return g_view;
    }

    std::string StatusText()
    {
        std::string out;
        for (std::size_t i = 0; i < kN; ++i) {
            const auto r = RankNow(i);
            out += std::format("{}{}: rank {} ({}), {} {}, upgrades {:03X}", out.empty() ? "" : "\n", kSites[i].title, Roman(r), kSites[i].ranks[r], g_s[i].points,
                kSites[i].points, g_s[i].mask);
        }
        return out;
    }

    // ---- 0.19.0 site instances ----
    Claim ClaimHost(std::int32_t a_type, std::function<void()> a_resume, std::function<void()> a_cancel, std::string& a_msg)
    {
        if (!InstOn() || a_type < 0 || a_type >= kTypes) {
            return Claim::kGo;
        }
        if (g_testForce) {  // 0.24.3 test mode: a temporary site, no unlock, slot or renown needed (the run never saves)
            if (std::ranges::none_of(g_inst, [a_type](const Inst& in) { return in.type == a_type; })) {
                Create(a_type, IsLairType(a_type) ? 2 : (a_type == 0 ? 0 : 1), {});
            }
            return Claim::kGo;
        }
        if (g_needMigrate) {
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                Migrate(player);
            }
        }
        const auto t = a_type;
        std::vector<std::uint32_t> owned;
        std::string                baseName;
        for (const auto& in : g_inst) {
            if (in.type == t && in.mode != kModePermanent) {  // 0.21.0: a permanent base never packs up into a temporary host
                owned.push_back(in.id);
            } else if (in.type == t) {
                baseName = in.name;
            }
        }
        const bool lair = IsLairType(t);
        const bool slot = FreeSites() > 0 && (!lair || FreeLairs() > 0);
        bool       canNew = slot;
        const auto style = StyleOfType(t);
        if (style >= 0) {
            canNew = slot && owned.empty() && ((g_unlocked >> style) & 1u);  // camps of a style come from dedication
        }
        if (t == 9 || t == 10) {
            canNew = false;  // 0.20.0: the Forgecamp and the Hollow come only from a lair heart (an Arcane Camp at rank III)
        }
        if (owned.empty()) {
            if (canNew) {
                Create(t, lair ? 2 : (t == 0 ? 0 : 1), {});
                return Claim::kGo;
            }
            if (style >= 0 && !((g_unlocked >> style) & 1u)) {
                a_msg = std::format("The {} style is not unlocked yet. Finish \"{}\" (see your journal), then dedicate a camp to it at its builder workbench.",
                    kStyleName[style], kUnlockNames[style]);
                if (Linear() && !StylePrereq(style)) {
                    a_msg += " " + NextStepText();  // 0.24.0: it comes after the style before it on the road
                }
            } else if (t == 9 || t == 10) {
                a_msg = std::format("You hold no {}. Raise one from an Arcane Camp at rank III with a lair heart.", TypeName(t));
            } else {
                a_msg = NoSlotText(lair);
            }
            if (!baseName.empty()) {
                a_msg = std::format("{} is a permanent base now. {}", baseName, a_msg);
            }
            return Claim::kRefuse;
        }
        const bool offerNew = canNew && (t == 0 || lair);
        if (owned.size() == 1 && !offerNew) {
            Activate(owned.front());
            return Claim::kGo;
        }
        auto resume = std::make_shared<std::function<void()>>(std::move(a_resume));
        auto cancel = std::make_shared<std::function<void()>>(std::move(a_cancel));
        g_acts.clear();
        std::vector<std::string> labels;
        for (std::size_t k = 0; k < owned.size() && labels.size() < (offerNew ? 4u : 5u); ++k) {
            const auto id = owned[k];
            labels.push_back(FindInst(id)->name);
            g_acts.push_back([id, resume] {
                Activate(id);
                (*resume)();
            });
        }
        if (offerNew) {
            labels.push_back(lair ? std::format("New {}", TypeName(t)) : std::string("New camp"));
            g_acts.push_back([t, lair, resume] {
                if (FreeSites() <= 0 || (lair && FreeLairs() <= 0)) {
                    Notify(NoSlotText(lair));
                    return;
                }
                Activate(Create(t, lair ? 2 : 0, {}));
                (*resume)();
            });
        }
        labels.emplace_back("Cancel");
        g_acts.push_back([cancel] { (*cancel)(); });
        if (!ShowButtons(std::format("Which {}?", lair ? "lair" : "camp"), labels)) {
            Activate(owned.front());
            return Claim::kGo;
        }
        return Claim::kAsk;
    }
    void OnHostUp(std::int32_t) { InstPositions(); }

    InstancesView CachedInstances()
    {
        std::scoped_lock l(g_instLock);
        return g_instView;
    }
    bool BaseWithin(RE::FormID a_worldspace, const RE::NiPoint3& a_pos, float a_extra)
    {
        return std::ranges::any_of(g_bases, [&](const Base& b) { return b.ws == a_worldspace && Dist2D(b.center, a_pos) < RingOf(b) + a_extra; });
    }
    bool AddonStandingInBases(RE::FormID a_base)
    {
        if (!a_base) {
            return false;
        }
        for (const auto& b : g_bases) {
            const float r = (b.pieceMode ? BD::kRingR[kLastStage] : RingOf(b)) + 300.0f;
            for (const auto id : Arrange::FreeRefsWithin(b.center, r)) {
                auto* ref = Ref(id);
                if (ref && !ref->IsDisabled() && !ref->IsDeleted() && ref->GetBaseObject() && ref->GetBaseObject()->GetFormID() == a_base) {
                    return true;
                }
            }
        }
        return false;
    }
    std::string BasesText() { return BasesTextImpl() + "\n" + PortalsText() + "\n" + FolkText() + "\n" + SleepStackText(); }

    // ---- 0.26.0 the sleep-buff stack ----
    void CarrySleepBuffs(RE::FormID a_new)
    {
        const auto cap = StackCap();
        if (cap <= 1) {
            StackTrim(0);
            return;
        }
        std::vector<std::pair<RE::FormID, float>> cur;
        ModuleCurrents(a_new, &cur);
        std::erase_if(g_stack, [&](const Carried& c) { return c.spell == a_new; });  // the same blessing again: the camp or lair holds it now
        for (const auto& [id, until] : cur) {
            StackAdd(id, until);
        }
        StackTrim(cap - 1);  // room for a_new
        g_stackShow = true;
        logger::info("Sites: sleep stack carries {} blessing(s) beside {:08X} (cap {})", g_stack.size(), a_new, cap);
    }
    bool SleepStackHolds(RE::FormID a_spell)
    {
        return a_spell && std::ranges::any_of(g_stack, [&](const Carried& c) { return c.spell == a_spell; });
    }
    std::string SleepStackText()
    {
        std::vector<std::pair<RE::FormID, float>> all;
        ModuleCurrents(0, &all);
        for (const auto& c : g_stack) {
            all.emplace_back(c.spell, c.until);
        }
        if (all.empty()) {
            return "Rested blessings: none";
        }
        std::string out = std::format("Rested blessings ({} of {}):", all.size(), StackCap());
        for (const auto& [id, until] : all) {
            auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(id);
            out += std::format(" {} ({:.0f} h);", sp ? sp->GetName() : "?", std::max(until - HoursNow(), 0.0f));
        }
        out.pop_back();
        return out;
    }

    void RenamePet(std::uint32_t a_id, std::string a_name)
    {
        QueueMain([a_id, name = std::move(a_name)] {
            auto n = Trim(name);
            if (n.size() > 23) {
                n.resize(23);
            }
            auto* in = FindInst(a_id);
            if (!in) {
                return;
            }
            State* st = in->hasState ? &in->st : nullptr;
            if (const auto si = in->type < kTypes ? kTypeSite[in->type] : -1; si >= 0 && g_active[in->type] == in->id) {
                st = &g_s[static_cast<std::size_t>(si)];
            }
            if (st) {
                st->petName.fill('\0');
                std::memcpy(st->petName.data(), n.data(), n.size());
                st->pet = st->pet;  // a placed pet keeps its old name until it is placed again
                logger::info("Sites: '{}' pet named '{}'", in->name, n);
                BuildInstView();
            }
        });
    }
    void Rename(std::uint32_t a_id, std::string a_name)
    {
        QueueMain([a_id, name = std::move(a_name)] {
            auto n = Trim(name);
            if (n.size() > 40) {
                n.resize(40);
            }
            if (auto* in = FindInst(a_id); in && !n.empty()) {
                logger::info("Sites: '{}' renamed '{}'", in->name, n);
                in->name = n;
                BuildInstView();
            }
        });
    }

#include "TestChecks.inl"
#include "TestSpawn.inl"
#include "TestObjectives.inl"
#include "TestBench.inl"

    // 0.27.0 arrange mode: the ledger sites' pieces (board, upgrades, decor, banner, rug, trophies, the builder
    // workbench) and, at a permanent base, the founding camp's furniture, the beds and the base chest. Since 0.30.0 the
    // base's palisade and stage buildings move too (see ForEachArrangeable below and BaseBuild.inl).
    std::int32_t CampRankNow() { return CampRank(); }
    // 0.37.2 camp points earned at the camp itself (Migration.inl CampEarn): +2 the first time each kind of piece is built, +1 for a sleep of 6 or
    // more game hours (once per game day), +5 when a quest opens a gate (once per gate). They add to the best ledger's points and rank the camp.
    void CampPieceBuilt(std::uint16_t a_piece, const char* a_label)
    {
        if (std::ranges::find(g_camp.builtTypes, a_piece) != g_camp.builtTypes.end()) {
            return;
        }
        g_camp.builtTypes.push_back(a_piece);
        CampEarn(2, std::format("first {} built", a_label ? a_label : "piece"));
    }
    void CampSlept(float a_hoursSlept, float a_gameHours)
    {
        const auto day = static_cast<std::int32_t>(a_gameHours / 24.0f);
        if (a_hoursSlept + 0.05f < 6.0f || day <= g_camp.lastSleepDay) {
            return;
        }
        g_camp.lastSleepDay = day;
        CampEarn(1, "a night's sleep at camp");
    }
    void CampGateOpened(std::uint16_t a_gate, const char* a_what)
    {
        if (std::ranges::find(g_camp.gatesPaid, a_gate) != g_camp.gatesPaid.end()) {
            return;
        }
        g_camp.gatesPaid.push_back(a_gate);
        CampEarn(5, std::format("you {}", a_what ? a_what : "completed a quest"));
    }
    std::string CampPointsLine()  // the Status page
    {
        const auto r = std::clamp(g_camp.rank, 0, 5);
        return std::format("Camp rank {}: {} points{}. Earned by: first {}, sleeping 6+ hours at camp (1 a day), quests that open pieces (5) and your other ledgers.",
            Roman(r), g_camp.points, r >= 5 ? "" : std::format(" (next rank at {})", kRankPoints[r]), "build of each piece (2)");
    }
    bool CraftHomeAt(const RE::NiPoint3& a_pos, RE::FormID a_ws, CraftHome& a_out)
    {
        for (const auto& b : g_bases) {
            if (b.ws == a_ws && Dist2D(a_pos, b.center) <= BaseReach(b)) {
                a_out = CraftHome{ b.ws, b.center, BaseOwner(b), true, BaseName(b) };
                return true;
            }
        }
        Bundles::CampInfo ci;
        if (Bundles::CampFrame(4, ci) && ci.worldspace == a_ws && Dist2D(a_pos, ci.center) <= Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter) {
            a_out = CraftHome{ ci.worldspace, ci.center, Arrange::OwnerId('C', "4"), false, "Your camp" };
            return true;
        }
        return false;
    }
    std::string  RoadNow() { return NextStepText(); }
    std::string  DebugAdvanceRoad()
    {
        const auto k = ChainStep();
        if (k >= RoadLen()) {
            return "The Hearthward Road is already walked.";
        }
        Arrange::Debug().road = std::max(Arrange::Debug().road, static_cast<std::int32_t>(k) + 1);
        logger::info("DEBUG: Hearthward Road step {} ({}) marked done", k, RoadTitle(k));
        return std::format("DEBUG: marked \"{}\" done. {}", RoadTitle(k), NextStepText());
    }
    // 0.53.13 debug quest stage stepper: The Hearthward Road, Home defense and the site ledgers' quests (main thread)
    std::vector<::HW::DebugQuestRow> DebugQuestRows()
    {
        std::vector<::HW::DebugQuestRow> v;
        {
            ::HW::DebugQuestRow r;
            r.key = "road";
            r.name = "The Hearthward Road (hidden quest, follows what you own)";
            auto*      q = Own<RE::TESQuest>(C2B() ? BD::kCampQuest : BD::kMainQuest);
            const auto k = ChainStep();
            r.stage = std::format("step {} of {} (journal stage {}{})", std::min(k + 1, RoadLen()), RoadLen(), q ? static_cast<int>(q->GetCurrentStageID()) : -1,
                Linear() ? "" : ", linear progression off");
            r.ask = RoadNow();
            if (k < RoadLen()) {
                r.next = "mark the step done (the debug road tracker, this save only); the quest stage follows within 2 s. It has no rewards of its own and places nothing";
            }
            v.push_back(std::move(r));
        }
        {
            ::HW::DebugQuestRow r;
            r.key = "raid";
            r.name = "Home defense";
            r.stage = std::format("stage {} (phase {})", g_hr.stage, g_hr.phase);
            if (g_hr.phase == 1) {
                r.ask = std::format("get home before {} arrive ({:.1f} h left)", HR::kKind[g_hr.kind].label, std::max(0.0f, g_hr.warnUntil - HoursNow()));
                r.next = "the raiders arrive now -> stage 20 (HRSpawn: the household is protected, the first wave is placed)";
            } else if (g_hr.phase == 2) {
                r.ask = std::format("drive the raiders off ({} left, {} in a second wave)", g_hr.raiders.size(), g_hr.wave2);
                r.next = "the raid is won -> stage 100 (raiders killed, HRWon: the reward and the household released)";
            } else {
                r.ask = g_hr.stage == 150 ? "repair the wrecked pieces at your workbench" : "no raid now (raids start on their own)";
            }
            v.push_back(std::move(r));
        }
        if (On()) {
            for (std::size_t i = 0; i < std::size(kSites); ++i) {
                const auto& d = kSites[i];
                for (std::int32_t qi = 0; qi < static_cast<std::int32_t>(d.quests.size()); ++qi) {
                    const auto st = g_s[i].stage[qi];
                    if (st < 10 || st >= 100) {
                        continue;  // only the running ones (they open at their site)
                    }
                    ::HW::DebugQuestRow r;
                    r.key = std::format("site:{}:{}", i, qi);
                    r.name = std::format("{}: {}", d.title, d.quests[qi].name);
                    auto* q = QuestOf(d, qi);
                    r.stage = std::format("stage {} (journal {})", st, q ? static_cast<int>(q->GetCurrentStageID()) : -1);
                    const auto* cs = CurStep(i, qi);
                    r.ask = cs ? std::format("{} ({}/{})", cs->objective, g_s[i].count[qi], cs->n) : std::string("?");
                    const bool last = StepIdx(i, qi) + 1 >= static_cast<std::int32_t>(d.quests[qi].steps.size());
                    r.next = last ? "last step done -> stage 100 (Complete: rewards, companion or visitor)" : "step done -> next step (NextStep: its objective, trail or actors start)";
                    v.push_back(std::move(r));
                }
            }
        }
        return v;
    }
    std::string DebugQuestStep(const std::string& a_key, std::int32_t a_alt)
    {
        (void)a_alt;
        std::string line;
        if (a_key == "road") {
            const auto k = ChainStep();
            line = DebugAdvanceRoad();
            line = std::format("DEBUG stage: The Hearthward Road: step {} -> {}: {}", k + 1, std::min(ChainStep() + 1, RoadLen()), line);
        } else if (a_key == "raid") {
            HomeAt h;
            const auto old = g_hr.stage;
            if (g_hr.phase == 0) {
                return "Home defense: no raid is running (they start on their own)";
            }
            if (!HomeFrame(g_hr.homeKind, g_hr.inst, h)) {
                return "Home defense: the home is gone";
            }
            if (g_hr.phase == 1) {
                HRSpawn(h);
                line = std::format("DEBUG stage: Home defense: stage {} -> {}: HRSpawn at {} ({} raiders, {} in a second wave)", old, g_hr.stage, h.name, g_hr.raiders.size(), g_hr.wave2);
            } else {
                std::size_t n = 0;
                for (auto id : g_hr.raiders) {
                    if (auto* a = LiveActor(id)) {
                        ++n;
                        if (a->Is3DLoaded()) {
                            a->KillImmediate();
                        } else {
                            Unplace(id);
                        }
                    }
                }
                g_hr.wave2 = 0;
                HRWon(h);
                line = std::format("DEBUG stage: Home defense: stage {} -> {}: {} raider(s) killed, HRWon at {}", old, g_hr.stage, n, h.name);
            }
        } else if (a_key.starts_with("site:")) {
            std::size_t i = 0;
            std::int32_t qi = 0;
            if (std::sscanf(a_key.c_str(), "site:%zu:%d", &i, &qi) != 2 || i >= std::size(kSites) || qi < 0 || qi >= static_cast<std::int32_t>(kSites[i].quests.size())) {
                return "no such site quest";
            }
            const auto old = g_s[i].stage[qi];
            if (old < 10 || old >= 100) {
                return "that site quest is not running";
            }
            if (const auto* cs = CurStep(i, qi)) {
                g_s[i].count[qi] = std::max(g_s[i].count[qi], cs->n);
            }
            NextStep(i, qi);
            line = std::format("DEBUG stage: {}: {}: stage {} -> {}: {}", kSites[i].title, kSites[i].quests[qi].name, old, g_s[i].stage[qi], g_s[i].stage[qi] >= 100 ? "Complete (rewards)" : "NextStep");
        } else {
            return "unknown quest";
        }
        logger::info("{}", line);
        return line;
    }
    void OpenLedger()
    {
        OpenCampLedger();
    }
    void OpenBuilding(RE::FormID a_bench)
    {
        g_buildBench = a_bench;
        g_buildCatPage = g_buildPiecePage = g_placePage = 0;
        OpenBuilding2();
    }
    // 0.28.0: every catalog piece and material resolves in Skyrim.esm; categories unlock at ranks 0-V; no gold
    std::vector<TestLine> TestCatalog()
    {
        std::vector<TestLine> out;
        std::int32_t          bad = 0, mats = 0;
        std::string           first;
        for (const auto& p : Arrange::Catalog::kPieces) {
            auto* f = CatForm(p.id);
            auto* m = f ? f->As<RE::TESModel>() : nullptr;
            if (!f || !m || !m->GetModel() || !*m->GetModel() || p.cat >= Arrange::Catalog::kCats.size()) {
                ++bad;
                first = first.empty() ? p.label : first;
            }
            for (const auto& c : p.cost) {
                if (c.n) {
                    ++mats;
                    if (!CatForm(c.id) || c.id == kGold) {
                        ++bad;
                        first = first.empty() ? std::string(p.label) + " (material)" : first;
                    }
                }
            }
        }
        out.push_back(Mk(bad == 0 ? "PASS" : "FAIL", "catalog forms resolve",
            std::format("{} pieces, {} material costs, {} bad{}", Arrange::Catalog::kPieces.size(), mats, bad, first.empty() ? "" : ": " + first)));
        const bool ranks = std::ranges::all_of(Arrange::Catalog::kCats, [](const auto& c) { return c.rank >= 0 && c.rank <= 5; });
        const auto r = CampRank();
        out.push_back(Mk(ranks && r >= 0 && r <= 5 ? "PASS" : "FAIL", "camp rank gates", std::format("camp rank {}, {} categories", r, Arrange::Catalog::kCats.size())));
        out.push_back(Mk("INFO", "stash", std::format("{} in the stash, {} built pieces placed", Arrange::StashCount(), Arrange::FreeCount())));
        return out;
    }
    std::vector<TestLine> TestAddons()
    {
        std::vector<TestLine> out;
        const auto camp = CampRank();
        const auto hunt = Bundles::DebugHunterRank();
        out.push_back(Mk(camp >= hunt ? "PASS" : "FAIL", "hunter rank folds into camp standing",
            std::format("camp rank {}, Hunter rank {}, camp ledger points {}", camp, hunt, /*g_camp?*/ 0)));
        // earned style ranks are merged in CampLedgerTick: camp rank is already the best of every ledger and the Hunter's
        out.back().detail = std::format("camp rank {}, Hunter rank {} (earned style ranks become camp standing and unlock add-on recipes)", camp, hunt);
        auto* player = RE::PlayerCharacter::GetSingleton();
        const bool home = Bundles::AtYourCamp(player);
        out.push_back(Mk("INFO", "at your camp or base", home ? "yes" : "not standing in a camp or founded base"));
        auto* dh = RE::TESDataHandler::GetSingleton();
        const char* kPlugin = "Hearthward.esp";
        struct Probe { RE::FormID id; const char* plug; const char* name; };
        const Probe probes[] = {
            { 0xE14, kPlugin, "drying rack" },
            { 0xE67, kPlugin, "fletching bench" },
            { 0xE1B, kPlugin, "weapon rack" },
            { 0x0DB894, "Skyrim.esm", "training dummy" },
            { 0xE15, kPlugin, "blood chalice" },
            { 0xE1C, kPlugin, "hitching post" },
            { 0x0D928D, "Skyrim.esm", "Cat's Eye charm" },
            { 0x0289DA, "Skyrim.esm", "arcane altar" },
        };
        std::int32_t standing = 0, resolved = 0;
        std::string which;
        for (const auto& p : probes) {
            auto* b = dh ? AsBound(::HW::Integrations::LookupForm(dh, p.id, p.plug)) : nullptr;
            if (!b) {
                continue;
            }
            ++resolved;
            if (Bundles::AddonStanding(b)) {
                ++standing;
                which += std::string(which.empty() ? "" : ", ") + p.name;
            }
        }
        out.push_back(Mk(resolved == static_cast<std::int32_t>(std::size(probes)) ? "PASS" : "FAIL", "add-on forms resolve",
            std::format("{}/{} add-on bases found", resolved, std::size(probes))));
        out.push_back(Mk("INFO", "placed add-ons at camp or base", standing ? which : "none standing in this save"));
        if (auto* g = dh ? ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, 0xF33, kPlugin) : nullptr) {  // HW reward Cat's Eye
            out.push_back(Mk("INFO", "Cat's Eye already earned", g->value >= 1.0f ? "yes (power is kept)" : "not yet"));
        }
        // catalog grew by the new add-on pieces
        out.push_back(Mk(Arrange::Catalog::kPieces.size() >= 70 ? "PASS" : "FAIL", "catalog includes style add-ons",
            std::format("{} pieces (62 catalog + extras)", Arrange::Catalog::kPieces.size())));
        return out;
    }
    // 0.34.0: the Ward totem and the Lair Hearts (read-only: forms, catalog, recipes' attunement globals, migration flag)
    std::vector<TestLine> TestSlots()
    {
        std::vector<TestLine> out;
        auto*                 dh = RE::TESDataHandler::GetSingleton();
        const auto&           p0 = Arrange::Catalog::kPieces[0];
        auto*                 bf = dh ? AsBound(::HW::Integrations::LookupForm(dh, p0.id, "Skyrim.esm"sv)) : nullptr;
        out.push_back(Mk(bf && bf->Is(RE::FormType::Furniture) && p0.id == 0x036ED3 ? "PASS" : "FAIL", "the bedroll is the real Bedroll01 furniture (not the flat lay-down marker)",
            bf ? std::format("{:08X} {}", bf->GetFormID(), bf->GetName()) : "missing"));
        for (const auto& l : Arrange::TestSlots()) {
            out.push_back(Mk(l[0] == "PASS" ? "PASS" : l[0] == "SKIP" ? "SKIP" : "FAIL", l[1], l[2]));
        }
        return out;
    }
    // 0.38.0: the Alchemy totem and the garden planters (Arrange Garden.inl)
    std::vector<TestLine> TestGarden()
    {
        std::vector<TestLine> out;
        for (const auto& l : Arrange::TestGarden()) {
            out.push_back(Mk(l[0] == "PASS" ? "PASS" : l[0] == "SKIP" ? "SKIP" : l[0] == "INFO" ? "INFO" : "FAIL", l[1], l[2]));
        }
        return out;
    }
    // 0.47.0 (GGMA-196): retired pelt foundations, the move-mode keys, the camp ledger's dedication data, warmth settings, Predator Vision
    std::vector<TestLine> TestGgma196()
    {
        namespace FM = FoundationMath;
        std::vector<TestLine> out;
        bool                  pelt = true;
        for (int z = 0; z < FM::kSizes; ++z) {
            pelt = pelt && FM::Migrate(FM::TierOf(FM::kPelt, z)) == FM::TierOf(FM::kWood, z);
        }
        out.push_back(Mk(pelt ? "PASS" : "FAIL", "#10 a saved pelt foundation becomes the wood plank one", std::format("all {} sizes {}", FM::kSizes, pelt ? "map to wood" : "WRONG")));
        const auto& st = Settings::Get();
        const bool  keys = !st.arrangeDeleteKeys || (st.arrangeCancel != 0xD3 && st.arrangeCancel != 0x0E && st.arrangeReset != 0xD3 && st.arrangeReset != 0x0E);
        out.push_back(Mk(keys ? "PASS" : "FAIL", "#15 Delete / Backspace are free for deleting a held piece",
            std::format("bMoveDeleteKeys {}, cancel 0x{:02X}, own spot 0x{:02X}", st.arrangeDeleteKeys, st.arrangeCancel, st.arrangeReset)));
        int mats = 0, bad = 0;
        for (const auto& v : kDedMats) {
            for (const auto& m : v) {
                ++mats;
                bad += Bound(Form{ "Skyrim.esm", m.id }) ? 0 : 1;
            }
        }
        bool chain = true;
        for (const auto c : kStyleChain) {
            chain = chain && c < std::size(BaseData::kChainText) && BaseData::kChainText[c] && *BaseData::kChainText[c];
        }
        out.push_back(Mk(bad == 0 && chain ? "PASS" : "FAIL", "#17 the camp ledger's styles: dedication materials resolve, chain text found",
            std::format("{} materials, {} missing; dedication {}", mats, bad, DedicationOn() ? "offered (legacy sites or test mode)" : "off (camp-to-base)")));
        out.push_back(Mk(st.campWarmth && st.campWarmthPerSecond > 0.0f ? "PASS" : "INFO", "#18 gradual camp warmth",
            std::format("bCampWarmth {}, fCampWarmthPerSecond {:.1f}", st.campWarmth, st.campWarmthPerSecond)));
        auto* dh = RE::TESDataHandler::GetSingleton();
        const bool pv = dh && ::HW::Integrations::LookupModByName(dh, "Predator Vision.esp"sv);
        auto*      q = pv ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, 0x000800, "Predator Vision.esp"sv) : nullptr;
        out.push_back(Mk(!pv ? "INFO" : q ? "PASS" : "FAIL", "#4 Predator Vision's quest (SetPowers, thermal toggle)",
            !pv ? std::string("Predator Vision not loaded: the Night-Eye fallback is used") : std::format("quest 0x000800 {}", q ? "found" : "missing")));
        return out;
    }
    // 0.42.0: the Set up Camp rules (Bundles TestPitchRules, CampRules.h)
    std::vector<TestLine> TestPitch()
    {
        std::vector<TestLine> out;
        for (const auto& l : Bundles::TestPitchRules()) {
            out.push_back(Mk(l[0] == "PASS" ? "PASS" : l[0] == "SKIP" ? "SKIP" : l[0] == "INFO" ? "INFO" : "FAIL", l[1], l[2]));
        }
        return out;
    }
    // 0.41.0: the camp well (Arrange TestWell, CampWell.cpp)
    std::vector<TestLine> TestWell()
    {
        std::vector<TestLine> out;
        for (const auto& l : Arrange::TestWell()) {
            out.push_back(Mk(l[0] == "PASS" ? "PASS" : l[0] == "SKIP" ? "SKIP" : l[0] == "INFO" ? "INFO" : "FAIL", l[1], l[2]));
        }
        return out;
    }
    std::vector<TestLine> TestLairHearts()
    {
        std::vector<TestLine> out;
        auto*                 dh = RE::TESDataHandler::GetSingleton();
        std::int32_t          forms = 0, pieces = 0;
        for (std::int32_t l = 0; l < 7; ++l) {
            const auto id = l < 6 ? kHeartForm[l] : kWardForm;
            if (dh && AsBound(::HW::Integrations::LookupForm(dh, id, "Skyrim.esm"sv))) {
                ++forms;
            }
            for (const auto& p : Arrange::Catalog::kPieces) {
                if (p.id == id) {
                    ++pieces;
                    const auto want = l < 6 ? 3 : 2;
                    if (Arrange::Catalog::kCats[p.cat].rank != want) {
                        out.push_back(Mk("FAIL", "lair piece rank", std::format("{} is in {} (rank {}), want rank {}", p.label, Arrange::Catalog::kCats[p.cat].name,
                                                                            Arrange::Catalog::kCats[p.cat].rank, want)));
                    }
                }
            }
        }
        out.push_back(Mk(forms == 7 ? "PASS" : "FAIL", "ward and heart forms resolve", std::format("{}/7", forms)));
        out.push_back(Mk(pieces == 7 ? "PASS" : "FAIL", "ward (rank II) and six hearts (rank III) in the catalog", std::format("{}/7 catalog pieces", pieces)));
        std::int32_t globs = 0;
        for (std::uint32_t l = 0; l < 6; ++l) {
            if (auto* g = Own<RE::TESGlobal>(kGlobAttuned + l); g && g->value == static_cast<float>((g_attuned >> l) & 1u)) {
                ++globs;
            }
        }
        out.push_back(Mk(!C2B() || globs == 6 ? "PASS" : "FAIL", "heart recipes read your attunements", std::format("{}/6 HW_Attuned globals match (mask {:X})", globs, g_attuned)));
        out.push_back(Mk(!C2B() || (g_mig.done & kHeartMigrated) ? "PASS" : "FAIL", "0.34.0 lair migration ran", C2B() ? std::format("done flags {}", g_mig.done) : "bLegacySites=1: skipped"));
        std::string at;
        for (const auto& s : g_heartSites) {
            at += std::format("{}{}: ward {}, heart {}{}", at.empty() ? "" : "; ", s.base ? "base" : "camp", s.wardRef ? "yes" : "no", s.school >= 0 ? kHeartNames[s.school] : "none",
                s.hearts > 1 ? std::format(" ({} hearts: only the first counts)", s.hearts) : "");
        }
        out.push_back(Mk("INFO", "your places", at.empty() ? "no camp or base standing" : at));
        out.push_back(Mk("INFO", "Legacy sites", C2B() ? "off (lairs are add-ons)" : "on (bLegacySites=1: prebuilt lairs as before)"));
        return out;
    }
    std::vector<TestLine> TestMigration()
    {
        std::vector<TestLine> out;
        auto*                 player = RE::PlayerCharacter::GetSingleton();
        auto*                 dh = RE::TESDataHandler::GetSingleton();
        auto*                 ingot = dh ? AsBound(::HW::Integrations::LookupForm(dh, 0x05ACE4, "Skyrim.esm")) : nullptr;  // Iron Ingot
        if (!player || !ingot) {
            out.push_back(Mk("FAIL", "migration setup", "no player or Iron Ingot"));
            return out;
        }
        if (!C2B()) {
            out.push_back(Mk("SKIP", "camp-to-base migration", "bLegacySites=1: the old sites stay"));
            return out;
        }
        // seed every storage the migration will empty with 3 ingots, and teach one lair power to be taken away
        std::vector<RE::TESObjectREFR*> stores;
        std::int32_t                    inStores = 0;
        for (std::size_t i = 0; i < kN; ++i) {
            Frame bf;
            auto* st = Storage(kSites[i]);
            if (!st || BaseFrameFor(kSites[i], bf) || std::ranges::find(stores, st) != stores.end()) {
                continue;
            }
            stores.push_back(st);
            st->AddObjectToContainer(ingot, nullptr, 3, nullptr);
            inStores += ItemsIn(st);
        }
        RE::SpellItem* power = nullptr;
        for (std::size_t i = 0; i < kN && !power; ++i) {
            if (kSites[i].host == 0) {
                power = Lair::PowerFor(kSites[i].key);
            }
        }
        if (power && !player->HasSpell(power)) {
            player->AddSpell(power);
        }
        bool       toChest = false;
        auto*      dest = MigDest(&toChest);
        const auto destBefore = ItemsIn(dest);
        const auto stashBefore = Arrange::StashCount();
        const auto mig = g_mig;
        g_migTest = { CampRank(), StandingOld(), true };
        // force both phases now (the test mode skips the standing-site retirement otherwise)
        g_mig.done = 0;
        MigrateOnce(player);
        RetireStanding(player, true);
        std::int32_t left = 0;
        for (auto* st : stores) {
            left += ItemsIn(st);
        }
        const auto gained = ItemsIn(MigDest()) - destBefore;
        out.push_back(Mk(g_mig.done ? "PASS" : "FAIL", "migration ran", std::format("{} item(s) moved, {} piece(s) stashed, {} power(s), {} bundle(s), {} site(s) retired",
                                                                         g_mig.items - mig.items, g_mig.pieces - mig.pieces, g_mig.powers - mig.powers,
                                                                         g_mig.bundles - mig.bundles, g_mig.retired - mig.retired)));
        out.push_back(Mk(left == 0 ? "PASS" : "FAIL", "retired storage emptied", std::format("{} storage(s) held {} item(s), {} left", stores.size(), inStores, left)));
        // the destination may be the chest of a camp that was itself retired (then the items went on to the player)
        const bool kept = gained >= inStores || (g_mig.items - mig.items) >= inStores;
        out.push_back(Mk(kept ? "PASS" : "FAIL", "no items lost", std::format("{} item(s) were in storage, the {} gained {}, the migration moved {}", inStores,
                                                                     toChest ? "camp chest" : "pack", gained, g_mig.items - mig.items)));
        out.push_back(Mk(!power || !player->HasSpell(power) ? "PASS" : "FAIL", "lair powers taken away", power ? std::format("{:08X}", power->GetFormID()) : "no lair power"));
        out.push_back(Mk(g_migTest.standingBefore == 0 || Arrange::StashCount() > stashBefore ? "PASS" : "FAIL", "pieces kept in the stash",
            std::format("{} site(s) standing before, stash {} -> {}", g_migTest.standingBefore, stashBefore, Arrange::StashCount())));
        return out;
    }
    std::vector<TestLine> TestMigrationAfter()
    {
        std::vector<TestLine> out;
        if (!g_migTest.ran) {
            out.push_back(Mk("SKIP", "migration after", "the migration test did not run"));
            return out;
        }
        const auto standing = StandingOld();
        out.push_back(Mk(standing == 0 ? "PASS" : "FAIL", "old sites retired", std::format("{} standing before, {} now", g_migTest.standingBefore, standing)));
        auto* q = RE::TESForm::LookupByID<RE::TESQuest>(::HW::Integrations::LookupFormID(RE::TESDataHandler::GetSingleton(), BD::kCampQuest, kPlugin));
        out.push_back(Mk(q && C2B() ? "PASS" : "FAIL", "The Hearthward Road is the camp road", q ? std::format("{} stage {}", q->GetFormEditorID(), q->GetCurrentStageID()) : "quest missing"));
        out.push_back(Mk(kVersion >= 12 ? "PASS" : "FAIL", "co-save HWS1 v12+", std::format("writes v{} (camp ledger rank {}, {} points)", kVersion, g_camp.rank, g_camp.points)));
        out.push_back(Mk(CampRank() >= g_migTest.rankBefore ? "PASS" : "FAIL", "camp rank kept", std::format("{} before, {} now", g_migTest.rankBefore, CampRank())));
        return out;
    }
    // ---- 0.30.0 test mode: bases built piece by piece, the navmesh, style effects on placed pieces ----
    namespace
    {
        struct BaseBuildTestState
        {
            bool                         ran{ false };
            std::uint32_t                inst{ 0 };
            std::int32_t                 rankBefore{ 0 };
            int                          navBefore{ 0 };
            int                          navAfterPlace{ 0 };
            std::int32_t                 refreshesBefore{ 0 };
            std::vector<RE::FormID>      placed;
            RE::FormID                   moved{ 0 };
            std::vector<RE::FormID>      walls;
            std::vector<std::pair<std::size_t, std::uint32_t>> masks;  // site, mask before
        };
        BaseBuildTestState g_bbTest;
        std::int32_t       FirstOfRole(std::uint8_t a_role)
        {
            for (std::size_t k = 0; k < Arrange::Catalog::kPieces.size(); ++k) {
                if (Arrange::Catalog::kPieces[k].role == a_role) {
                    return static_cast<std::int32_t>(k);
                }
            }
            return -1;
        }
    }
    // 0.31.2: set the camp up a few seconds before the base build check, so its anchor and the levelled ground are in
    // place when the founding spot is checked (set up in the same call, the spot read "the land here is not loaded")
    bool TestBaseBuildPrep()
    {
        Bundles::CampInfo ci;
        if (!C2B() || Bundles::CampFrame(4, ci)) {
            return false;
        }
        Bundles::DebugSetUpKind(4);
        return true;
    }
    std::vector<TestLine> TestBaseBuild()
    {
        std::vector<TestLine> out;
        g_bbTest = BaseBuildTestState{};
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !C2B()) {
            out.push_back(Mk("SKIP", "base build", "not in camp-to-base mode"));
            return out;
        }
        if (!BasesOn() || FreeBaseSlot() < 0) {
            out.push_back(Mk("SKIP", "base build", "bases switched off or no free base slot"));
            return out;
        }
        Bundles::CampInfo ci;
        if (!Bundles::CampFrame(4, ci)) {
            Bundles::DebugSetUpKind(4);
        }
        out.push_back(Mk(Bundles::CampFrame(4, ci) ? "PASS" : "FAIL", "your camp stands", "the neutral camp at the test spot"));
        if (!Bundles::CampFrame(4, ci)) {
            return out;
        }
        g_bbTest.rankBefore = g_camp.rank;
        g_camp.rank = std::max(g_camp.rank, 5);
        out.push_back(Mk(C2BFoundOffer() ? "PASS" : "FAIL", "the building menu offers founding", std::format("camp rank {}", Roman(CampRank()))));
        const auto spot = CheckSpot(ci.worldspace, ci.center, ci.heading, 0, 2, nullptr, ci.anchor, BD::kTypeTheme[2]);
        if (!spot.ok) {
            out.push_back(Mk("WARN", "found a base here", std::format("the test spot is not allowed: {}", spot.why)));
            g_camp.rank = g_bbTest.rankBefore;
            return out;
        }
        const auto nBefore = g_bases.size();
        const bool founded = FoundFromCamp(2);
        Base*      b = founded && g_bases.size() > nBefore ? &g_bases.back() : nullptr;
        out.push_back(Mk(b ? "PASS" : "FAIL", "camp founded as a base", b ? std::format("{} (Imperial), {} camp pieces handed over", BaseName(*b), b->host.size()) : "FoundFromCamp failed"));
        if (!b) {
            g_camp.rank = g_bbTest.rankBefore;
            return out;
        }
        g_bbTest.ran = true;
        g_bbTest.inst = b->inst;
        out.push_back(Mk(b->pieceMode && b->pieces.empty() ? "PASS" : "FAIL", "no prebuilt stage layout", std::format("piece mode {}, {} prebuilt piece(s)", b->pieceMode, b->pieces.size())));
        out.push_back(Mk(Ref(b->chest) ? "PASS" : "FAIL", "the base has a chest", Ref(b->chest) ? std::format("{:08X}", b->chest) : "none"));
        out.push_back(Mk(!Bundles::CampFrame(4, ci) ? "PASS" : "FAIL", "the camp became the base", "the neutral camp no longer stands on its own"));
        Arrange::SetReach(BaseOwner(*b), BaseReach(*b));
        g_bbTest.navBefore = HW::Navmesh::TestRefreshCount();
        g_bbTest.refreshesBefore = g_bb.refreshes;
        // the structures, in base space: a hall, three tents, eight wall sections with a gate, two towers and a keep
        const auto c = b->center;
        const float h = b->heading;
        auto put = [&](std::int32_t a_role, float a_x, float a_y, float a_yaw) {
            const auto k = FirstOfRole(static_cast<std::uint8_t>(a_role));
            if (k < 0) {
                return RE::FormID{ 0 };
            }
            const auto id = Arrange::PlaceFreeAt(static_cast<std::uint16_t>(k), 0, Local(c, h, a_x, a_y), h + a_yaw);
            if (id) {
                g_bbTest.placed.push_back(id);
                if (a_role == Arrange::Catalog::kRoleWall) {
                    g_bbTest.walls.push_back(id);
                }
            }
            return id;
        };
        put(Arrange::Catalog::kRoleHall, 0.0f, 1100.0f, 0.0f);
        put(Arrange::Catalog::kRoleBuilding, -1100.0f, 0.0f, 1.57f);
        put(Arrange::Catalog::kRoleBuilding, 1100.0f, 0.0f, -1.57f);
        for (int k = 0; k < 8; ++k) {
            const float a = static_cast<float>(k) * 0.785398f;
            put(Arrange::Catalog::kRoleWall, 2600.0f * std::sin(a), 2600.0f * std::cos(a), a + 1.5708f);
        }
        put(Arrange::Catalog::kRoleGate, 2600.0f * std::sin(3.534f), 2600.0f * std::cos(3.534f), 3.534f + 1.5708f);
        put(Arrange::Catalog::kRoleTower, 2300.0f * std::sin(3.85f), 2300.0f * std::cos(3.85f), 0.0f);
        put(Arrange::Catalog::kRoleTower, 2300.0f * std::sin(3.22f), 2300.0f * std::cos(3.22f), 0.0f);
        put(Arrange::Catalog::kRoleKeep, 0.0f, 2000.0f, 0.0f);
        out.push_back(Mk(g_bbTest.placed.size() == 16 ? "PASS" : "FAIL", "structure pieces set down", std::format("{} of 16 (hall, 2 tents, 8 walls, gate, 2 towers, keep)", g_bbTest.placed.size())));
        const auto roles = Arrange::RolesWithin(c, BaseReach(*b));
        out.push_back(Mk(roles[Arrange::Catalog::kRoleWall] >= 8 && roles[Arrange::Catalog::kRoleGate] >= 1 && roles[Arrange::Catalog::kRoleKeep] >= 1 ? "PASS" : "FAIL", "pieces counted by role",
            std::format("walls {}, gates {}, towers {}, keep {}, buildings {}, halls {}", roles[1], roles[2], roles[3], roles[4], roles[5], roles[6])));
        // style effects on placed pieces: one upbuff, one station and one provision upgrade of a retired site
        bool upb = false, sta = false, prv = false;
        for (std::size_t i = 0; i < kN; ++i) {
            Frame f;
            if (HostFrame(kSites[i], f)) {
                continue;
            }
            const auto& d = kSites[i];
            for (std::size_t u = 0; u < d.upgrades.size() && u < 32; ++u) {
                const auto& up = d.upgrades[u];
                bool*       want = up.eff == Eff::kUpbuff ? &upb : up.eff == Eff::kStation ? &sta : up.eff == Eff::kProv && u < 12 ? &prv : nullptr;
                if (!want || *want || up.pieces.empty()) {
                    continue;
                }
                auto* form = Bound(up.pieces.front().base);
                if (!form) {
                    continue;
                }
                const float a = 0.8f + static_cast<float>(g_bbTest.masks.size()) * 0.6f;
                if (Arrange::PlaceFreeAt(Arrange::kFormPiece, form->GetFormID(), Local(c, h, 600.0f * std::sin(a), 600.0f * std::cos(a)), h)) {
                    g_bbTest.masks.emplace_back(i, g_s[i].mask);
                    g_s[i].mask |= 1u << u;
                    *want = true;
                    logger::info("Test: style piece {} of {} ({}) set down", up.name, d.key, form->GetFormID());
                }
            }
        }
        out.push_back(Mk(upb && sta && prv ? "PASS" : "WARN", "style pieces set down", std::format("upgrade buff {}, station {}, provisions {}", upb, sta, prv)));
        PlacedTick();
        std::int32_t on = 0;
        for (const auto& [i, m] : g_bbTest.masks) {
            on += (EffMask(i) & ~m) ? 1 : 0;
        }
        out.push_back(Mk(on == static_cast<std::int32_t>(g_bbTest.masks.size()) && on > 0 ? "PASS" : "FAIL", "placed style pieces take effect", std::format("{} of {} upgrades in effect", on, g_bbTest.masks.size())));
        return out;
    }
    std::vector<TestLine> TestBaseBuildAfter()
    {
        std::vector<TestLine> out;
        auto*                 player = RE::PlayerCharacter::GetSingleton();
        Base*                 b = g_bbTest.ran ? BaseOfInst(g_bbTest.inst) : nullptr;
        if (!b || !player) {
            out.push_back(Mk("SKIP", "base build after", "the base build test did not found a base"));
            return out;
        }
        PieceStageTick(*b);
        out.push_back(Mk(b->stage == kLastStage ? "PASS" : "FAIL", "the base grew to the Keep", std::format("stage {} ({}), {} stage-up(s)", b->stage, BD::kStageName[StageOf(*b)], g_bb.stageUps)));
        std::string road;
        bool        all = true;
        for (std::size_t k = 11; k < BD::kRoad; ++k) {
            all = all && RoadStepDone(k);
            road += std::format("{}{} {}", road.empty() ? "" : ", ", BD::kRoadTitle[k], RoadStepDone(k) ? "done" : "open");
        }
        out.push_back(Mk(all && BD::kRoad == 16 ? "PASS" : "FAIL", "the road's base steps", road));
        const auto refs = BaseRefs(*b);
        const auto inRefs = std::ranges::count_if(g_bbTest.placed, [&](RE::FormID id) { return std::ranges::find(refs, id) != refs.end(); });
        out.push_back(Mk(inRefs == static_cast<std::ptrdiff_t>(g_bbTest.placed.size()) ? "PASS" : "FAIL", "built pieces belong to the base", std::format("{} of {} in the base's objects ({} total)", inRefs, g_bbTest.placed.size(), refs.size())));
        const auto nav = HW::Navmesh::TestRefreshCount();
        g_bbTest.navAfterPlace = nav;
        if (!HW::Navmesh::Enabled()) {
            out.push_back(Mk("SKIP", "navmesh rebuilt after building", "the runtime navmesh is off"));
        } else {
            out.push_back(Mk(nav > g_bbTest.navBefore || g_bb.refreshes > g_bbTest.refreshesBefore ? "PASS" : "FAIL", "navmesh rebuilt after building",
                std::format("{} refresh call(s), {} base refresh(es)", nav - g_bbTest.navBefore, g_bb.refreshes - g_bbTest.refreshesBefore)));
        }
        // move a wall section 300 units out: the navmesh follows
        if (auto* r = g_bbTest.walls.empty() ? nullptr : Ref(g_bbTest.walls.front())) {
            auto       at = r->GetPosition();
            const auto d = at - b->center;
            const float len = std::max(1.0f, std::sqrt(d.x * d.x + d.y * d.y));
            at.x += d.x / len * 300.0f;
            at.y += d.y / len * 300.0f;
            if (Arrange::MoveFreeTo(r->GetFormID(), at)) {
                g_bbTest.moved = r->GetFormID();
            }
        }
        out.push_back(Mk(g_bbTest.moved ? "PASS" : "FAIL", "a wall section moved", g_bbTest.moved ? std::format("{:08X}", g_bbTest.moved) : "none"));
        // style effects: sleeping at home, a station, provisions
        std::int32_t buffs = 0;
        for (const auto& [i, m] : g_bbTest.masks) {
            if (auto* sp = Own<RE::SpellItem>(kSites[i].baseBuff); sp && player->HasSpell(sp)) {
                ++buffs;
            }
        }
        const auto slept = StyleSlept(Settings::Get().sleepMinHours + 1.0f);
        std::int32_t buffsAfter = 0;
        for (const auto& [i, m] : g_bbTest.masks) {
            if (auto* sp = Own<RE::SpellItem>(kSites[i].baseBuff); sp && player->HasSpell(sp)) {
                ++buffsAfter;
            }
        }
        out.push_back(Mk(slept > 0 && buffsAfter > 0 ? "PASS" : "FAIL", "sleeping at your base grants the style blessings", std::format("{} blessing(s) given, {} held before, {} after", slept, buffs, buffsAfter)));
        bool stationOk = false, provOk = false;
        std::string stationWhy = "no station piece placed", provWhy = "no provision piece placed";
        auto* chest = StyleChest();
        for (const auto& [i, m] : g_bbTest.masks) {
            const auto& d = kSites[i];
            for (std::size_t u = 0; u < d.upgrades.size() && u < 32; ++u) {
                if (((m >> u) & 1u) || !((g_s[i].mask >> u) & 1u)) {
                    continue;
                }
                const auto& up = d.upgrades[u];
                if (up.eff == Eff::kStation) {
                    auto* form = Bound(up.pieces.front().base);
                    stationWhy = std::format("{} not found near the base", up.name);
                    for (const auto id : Arrange::FreeRefsWithin(b->center, BaseReach(*b))) {
                        auto* r = Ref(id);
                        if (r && form && r->GetBaseObject() == form) {
                            stationOk = StyleStationActivated(id);
                            stationWhy = std::format("{} ({}) {}", up.name, d.shortName, stationOk ? "used" : "did nothing");
                            break;
                        }
                    }
                } else if (up.eff == Eff::kProv && chest) {
                    const auto before = chest->GetInventoryCounts();
                    std::int32_t n0 = 0;
                    for (const auto& [obj, cnt] : before) {
                        n0 += cnt;
                    }
                    g_s[i].provDay[u] = DayNow() - up.days - 1;
                    ProvisionUpkeep(i);
                    std::int32_t n1 = 0;
                    for (const auto& [obj, cnt] : chest->GetInventoryCounts()) {
                        n1 += cnt;
                    }
                    provOk = n1 > n0;
                    provWhy = std::format("{} ({}): {} item(s) into the base chest", up.name, d.shortName, n1 - n0);
                }
            }
        }
        out.push_back(Mk(stationOk ? "PASS" : "WARN", "a placed station works", stationWhy));
        out.push_back(Mk(provOk ? "PASS" : (chest ? "WARN" : "FAIL"), "placed provisions fill the base chest", chest ? provWhy : "no chest"));
        // the Hunter's Camp upgrades as style pieces
        const auto hus = Bundles::HunterUpgrades();
        std::size_t withForms = 0;
        for (const auto& hu : hus) {
            withForms += Bundles::HunterUpgradeForms(hu.bit).empty() ? 0 : 1;
        }
        out.push_back(Mk(!hus.empty() && withForms == hus.size() ? "PASS" : "FAIL", "Hunter's Camp upgrades offered as style pieces", std::format("{} upgrade(s), {} with pieces (Hunter rank {})", hus.size(), withForms, Bundles::DebugHunterRank())));
        out.push_back(Mk(kVersion >= 13 ? "PASS" : "FAIL", "co-save HWS1 v13+", std::format("writes v{} (base piece mode)", kVersion)));
        return out;
    }
    std::vector<TestLine> TestBaseBuildMoved()
    {
        std::vector<TestLine> out;
        if (!g_bbTest.ran) {
            out.push_back(Mk("SKIP", "base build moved", "the base build test did not found a base"));
            return out;
        }
        if (HW::Navmesh::Enabled()) {
            const auto nav = HW::Navmesh::TestRefreshCount();
            out.push_back(Mk(g_bbTest.moved && nav > g_bbTest.navAfterPlace ? "PASS" : "FAIL", "navmesh rebuilt after a move", std::format("{} refresh call(s) since", nav - g_bbTest.navAfterPlace)));
        } else {
            out.push_back(Mk("SKIP", "navmesh rebuilt after a move", "the runtime navmesh is off"));
        }
        out.push_back(Mk("INFO", "residents moved clear", std::format("{} resident(s) moved off set-down structures this session", g_bb.residentsMoved)));
        for (const auto& [i, m] : g_bbTest.masks) {
            g_s[i].mask = m;
        }
        g_camp.rank = std::max(g_bbTest.rankBefore, 0);
        PlacedTick();
        return out;
    }
#include "TestBaseFlow.inl"  // 0.31.3
#include "TestHomeRaid.inl"  // 0.31.0
    void ForEachArrangeable(const Arrange::Visit& a_fn)
    {
        for (std::size_t i = 0; i < kN; ++i) {
            const auto& s = g_s[i];
            if (s.refs.empty()) {
                continue;
            }
            Frame f;
            if (!HostFrame(kSites[i], f)) {
                continue;
            }
            const auto owner = Arrange::OwnerId('S', kSites[i].key);
            for (const auto id : s.refs) {
                if (auto* r = Ref(id); r && !r->As<RE::Actor>()) {
                    a_fn(id, owner, f.center, f.heading);
                }
            }
        }
        for (const auto& b : g_bases) {
            const auto owner = Arrange::OwnerId('B', std::to_string(b.inst));
            auto       visit = [&](RE::FormID a_id) {
                if (auto* r = Ref(a_id); r && !r->As<RE::Actor>()) {
                    a_fn(a_id, owner, b.center, b.heading);
                }
            };
            for (const auto id : b.host) {
                visit(id);
            }
            for (const auto id : b.bed) {
                visit(id);
            }
            visit(b.chest);
            for (const auto id : b.pieces) {  // 0.30.0: the palisade and stage buildings move too (the navmesh follows, residents are moved clear)
                visit(id);
            }
        }
    }
}

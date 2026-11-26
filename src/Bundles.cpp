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

#include "Bundles.h"
#include "BundleLayouts.h"
#include "ClearGuard.h"
#include "Ground.h"
#include "Lair.h"
#include "Settings.h"
#include "SleepEvent.h"
#include "Warmth.h"
#include "terrain/TerrainTool.h"  // SkyBuild terrain port (GPL-3.0-or-later)

namespace HW::Bundles
{
    namespace
    {
        using clock = std::chrono::steady_clock;
        using BundleLayouts::Piece;
        using Layouts::Role;

        constexpr std::string_view kPlugin = "Renzo-Hearthward.esp"sv;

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
        constexpr KindDef kDefs[kKinds] = {
            { "Hunter", "Hunter's Camp", 0xE00, BundleLayouts::kKitHunter, 0xE40, 0xE20, "Hunter's Rest", BundleLayouts::kHunter, std::size(BundleLayouts::kHunter), 400.0f,
                470.0f, 470.0f, 0.0f, 200.0f, 200.0f, 260.0f },
            { "War", "War Camp", 0xE01, BundleLayouts::kKitWar, 0xE41, 0xE21, "Drilled", BundleLayouts::kWar, std::size(BundleLayouts::kWar), 540.0f, 620.0f, 620.0f, 0.0f, 200.0f, 215.0f, 300.0f },
            { "Roost", "Night Roost", 0xE02, BundleLayouts::kKitRoost, 0xE42, 0xE22, "Night's Repose", BundleLayouts::kRoost, std::size(BundleLayouts::kRoost), 500.0f, 580.0f, 580.0f,
                0.0f, 150.0f, 215.0f, 300.0f },
            { "Caravan", "Nomad's Caravan", 0xE03, BundleLayouts::kKitCaravan, 0xE43, 0, "", BundleLayouts::kCaravan, std::size(BundleLayouts::kCaravan), 560.0f, 640.0f,
                640.0f, -250.0f, 200.0f, 200.0f, 260.0f },
        };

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
            // 0.7.0 favorites: per bundle, 0 = not favorited, 1 = favorited and in your pack, 2 = it left your pack favorited
            // (dropped, used, packed into a camp) and is owed its favorite back; favSlot = its hotkey slot 0-7 or -1.
            std::array<std::uint8_t, kKinds>          fav{};
            std::array<std::int8_t, kKinds>           favSlot{ -1, -1, -1, -1 };
        };
        Persist gp;

        std::mutex  g_statusLock;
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
            auto* form = dh ? dh->LookupForm(a_id, a_plugin) : nullptr;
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

        // ---- Campfire's interactive fire (same path as the lair hearth) ----
        RE::TESBoundObject* CampfireBase()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* fm = dh ? dh->LookupForm(kCampfireBase, kCampfirePlugin) : nullptr;
            return fm && fm->GetFormType() == RE::FormType::Furniture ? static_cast<RE::TESBoundObject*>(fm) : nullptr;
        }
        bool         IsHearth(const Layouts::Item& a_it) { return a_it.editorID && std::string_view(a_it.editorID) == "Campfire01Off"; }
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
        struct PendingDelete
        {
            RE::FormID        id;
            clock::time_point at;
        };
        std::vector<PendingDelete> g_fireCleanup;

        // ---- Simple Hunting Overhaul: faster skinning while you are in a Hunter's Camp ----
        void SkinSpeed(bool a_on)
        {
            if (a_on == gp.skinApplied || f.sho.empty()) {
                return;
            }
            const float mult = Settings::Get().hunterSkinTimeMult;
            if (a_on) {
                gp.skinOrig.clear();
                for (auto* g : f.sho) {
                    gp.skinOrig.emplace_back(g->GetFormID(), g->value);
                    g->value *= mult;
                }
                gp.skinApplied = true;
                Notify(std::format("Hunter's Camp: you skin and butcher {:.0f}% faster here.", (1.0f / mult - 1.0f) * 100.0f));
            } else {
                for (const auto& [id, v] : gp.skinOrig) {
                    if (auto* g = RE::TESForm::LookupByID<RE::TESGlobal>(id)) {
                        g->value = v;
                    }
                }
                gp.skinOrig.clear();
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

        bool Wanted(const Layouts::Item& a_it)
        {
            using O = Layouts::Opt;
            if (IsWarTent(a_it)) {
                return g_warTent == a_it.editorID;
            }
            if (a_it.editorID && std::string_view(a_it.editorID) == "FXfireWithEmbers01_Cheap" && CampfireBase()) {
                return false;  // Campfire's fire makes its own flames once lit
            }
            const int beds = Settings::Get().followerBedrolls;
            if (a_it.opt == O::kBed1) {
                return beds >= 1;
            }
            if (a_it.opt == O::kBed2) {
                return beds >= 2;
            }
            return true;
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
            auto pos = Local(c.center, c.heading, x, y);
            pos.z = c.groundZ + it.z;
            const RE::NiPoint3 angle{ 0.0f, 0.0f, c.heading + yaw * std::numbers::pi_v<float> / 180.0f };
            if (f.trunk && base == f.trunk) {
                // The caravan trunk is one persistent chest that keeps its contents: moved in, never placed or deleted.
                auto* dh = RE::TESDataHandler::GetSingleton();
                auto* trunk = Ref(dh->LookupFormID(kTrunkRef, kPlugin));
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
            auto ref = player->PlaceObjectAtMe(base, false);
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
                player->AddObjectToContainer(f.jerky, nullptr, n, nullptr);
                Notify(std::format("You take {} strip{} of Hunter's Jerky from the rack.", n, n == 1 ? "" : "s"));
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
            auto inv = player->GetInventory([](RE::TESBoundObject& a_obj) { return f.rawMeat.contains(a_obj.GetFormID()); });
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
            if (gp.dummyHits >= s.dummyHitsPerHour) {
                if (!gp.dummyCapTold) {
                    gp.dummyCapTold = true;
                    Notify("You've drilled enough for this hour. Rest your arms and come back later.");
                }
                return;
            }
            player->AddSkillExperience(av, s.dummyXP);
            ++gp.dummyHits;
            if (gp.dummyLastSkill != av) {
                gp.dummyLastSkill = av;
                Notify(std::format("Training dummy: practising {}.", skill));
            }
            if (s.verboseLog) {
                logger::info("Dummy hit: {} +{:.1f} xp (skill {:.0f}, {} of {} this hour)", skill, s.dummyXP, level, gp.dummyHits, s.dummyHitsPerHour);
            }
        }

        // The tent keeps the cold out like a lair's shelter (same warmth backend and top-up rules).
        void TentShelter(RE::PlayerCharacter* a_player, bool a_inCamp)
        {
            auto&       s = Settings::Get();
            const auto& c = g_camps[kWar];
            bool        inside = false;
            if (a_inCamp && c.active && s.instantWarmth) {
                inside = InTent(kWar, a_player->GetPosition(), 0.0f) && Dist2D(a_player->GetPosition(), Local(c.center, c.heading, 0.0f, kDefs[kWar].tentY)) < kTentShelter + 100.0f;
            }
            const auto now = clock::now();
            if (inside && !gp.inTent) {
                Warmth::Restore(true);
                gp.lastTentWarm = now;
                Notify("War Camp: the tent keeps the cold out.");
            } else if (inside && now - gp.lastTentWarm >= std::chrono::milliseconds(static_cast<std::int64_t>(s.warmthTopUpSeconds * 1000.0f))) {
                Warmth::Restore(false);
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
                        Notify("Night Roost: the shelter keeps the sun off you.");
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
        void StowTrunk(bool a_empty);
        void GiveBundle(std::int32_t a_kind)
        {
            if (auto* player = RE::PlayerCharacter::GetSingleton(); player && f.bundle[a_kind]) {
                player->AddObjectToContainer(f.bundle[a_kind], nullptr, 1, nullptr);
            }
        }

        // a_used: the bundle was used from the inventory (or a favorites hotkey) rather than dropped: there's no ref to find.
        void SetUp(std::int32_t a_kind, RE::ObjectRefHandle a_dropped, bool a_used = false)
        {
            auto&       s = Settings::Get();
            auto*       player = RE::PlayerCharacter::GetSingleton();
            const auto& d = kDefs[a_kind];
            auto&       c = g_camps[a_kind];
            auto        dropped = a_dropped.get();
            if (!player) {
                return;
            }
            if (!dropped && !a_used) {
                // No handle in the event: find the bundle that just landed near you (a run-time ref of its base).
                if (auto* pc = player->GetParentCell(); pc && f.bundle[a_kind]) {
                    pc->ForEachReferenceInRange(player->GetPosition(), 700.0f, [&](RE::TESObjectREFR* a_ref) {
                        if (a_ref && a_ref->GetBaseObject() == f.bundle[a_kind] && ClearGuard::IsRuntime(a_ref->GetFormID()) && !a_ref->IsDisabled()) {
                            dropped.reset(a_ref);
                            return RE::BSContainer::ForEachResult::kStop;
                        }
                        return RE::BSContainer::ForEachResult::kContinue;
                    });
                }
                logger::info("{}: dropped bundle ref {} (found near the player)", d.id, dropped ? std::format("{:08X}", dropped->GetFormID()) : "not found");
            }
            auto refuse = [&](const std::string& a_msg) {
                if (dropped) {
                    dropped->Disable();
                    dropped->SetDelete(true);
                }
                GiveBundle(a_kind);
                Notify(a_msg);
            };
            auto* cell = player->GetParentCell();
            if (!cell || cell->IsInteriorCell() || !player->GetWorldspace()) {
                return refuse(std::format("The {} can only be set up outdoors.", d.name));
            }
            if (s.prepareUninstall) {
                return refuse("Hearthward is preparing to be uninstalled (bPrepareUninstall=1): no new camps.");
            }
            if (c.active) {
                return refuse(std::format("Your {} is already standing. Pack it up at its camp kit first.", d.name));
            }
            if (player->IsInCombat() || HostileNear(player, 2000.0f)) {
                return refuse("You can't make camp with enemies this close.");
            }
            if (player->AsActorState()->IsSwimming()) {
                return refuse("You can't make camp in the water.");
            }
            if (player->IsOnMount()) {
                return refuse("Dismount first to make camp.");
            }
            if (s.blockInSettlements && InSettlement(player)) {
                return refuse("There's no room to make camp here. Find open wilderness.");
            }
            const float heading = player->GetAngleZ();
            const auto  ppos = player->GetPosition();
            auto        center = Local(ppos, heading, 0.0f, d.front);
            const auto  ws = player->GetWorldspace()->GetFormID();
            {
                RE::NiPoint3 lc;
                RE::FormID   lws = 0;
                float        lr = 0.0f;
                if (Lair::StandingCenter(lc, lws, lr) && lws == ws && Dist2D(lc, center) < lr + d.clearRadius + 2100.0f) {
                    return refuse("You're too close to your standing lair to make camp here.");
                }
                for (std::int32_t k = 0; k < kKinds; ++k) {
                    if (k != a_kind && g_camps[k].active && g_camps[k].worldspace == ws && Dist2D(g_camps[k].center, center) < kDefs[k].clearRadius + d.clearRadius + 300.0f) {
                        return refuse(std::format("Too close to your {} to make camp here.", kDefs[k].name));
                    }
                }
            }
            // Ground: the median of a probe grid over the levelled disk (cut and fill balance).
            auto*              tes = RE::TES::GetSingleton();
            std::vector<float> ground;
            for (float r = 0.0f; r <= d.flatRadius + 1.0f; r += d.flatRadius / 3.0f) {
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
                ground.push_back(ppos.z);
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
            if (dropped) {
                dropped->Disable();
                dropped->SetDelete(true);
            }
            c = Camp{};
            c.active = true;
            c.worldspace = ws;
            c.center = RE::NiPoint3{ center.x, center.y, groundZ };
            c.heading = heading;
            c.groundZ = groundZ;
            // Clear first, so the new pieces are never caught by it (run-time refs are never cleared anyway).
            if (s.clearObjects) {
                c.flora = Ground::ClearObjects(c.center, d.clearRadius + s.objectClearMarginUnits, groundZ - 512.0f, groundZ + 700.0f, s.maxClearObjectUnits, s.clearLooseItems,
                    nullptr);
            }
            bool leveled = false, grass = false;
            if (s.shapeTerrain || s.clearGrass) {
                c.stroke = SkyBuild::Terrain::NewStroke();
                if (s.shapeTerrain) {
                    SkyBuild::Terrain::FootprintRequest r;
                    r.world = ws;
                    r.x = center.x;
                    r.y = center.y;
                    r.flatRadius = d.flatRadius;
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
                    grass = SkyBuild::Terrain::PaintGrass(ws, center.x, center.y, d.clearRadius, c.stroke, false);
                }
            }
            if (a_kind == kWar) {
                g_warTent = PickWarTent();
                logger::info("War Camp: tent {}", g_warTent);
            }
            int  placed = 0, missing = 0;
            bool prevResolved = true;
            for (std::uint32_t i = 0; i < d.count; ++i) {
                const auto& p = d.pieces[i];
                if (p.alt && prevResolved) {
                    continue;  // the preferred piece before it is standing
                }
                if (!Wanted(p.it)) {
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
            SetGlob(a_kind, 1.0f);
            logger::info("Set up {}: centre ({:.0f},{:.0f},{:.0f}) heading {:.0f}, earthwork {:.0f} ({} probes), placed {} missing {}, cleared {}, ground level {} grass {} (stroke {})",
                d.id, center.x, center.y, groundZ, heading * 180.0f / std::numbers::pi_v<float>, earth, ground.size(), placed, missing, c.flora.size(), leveled, grass, c.stroke);
            Notify(std::format("You set up the {}. Use the camp kit to pack it up.", d.name));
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
            RemovePlaced(c.objects);
            for (const auto id : Ground::RestoreFlora(c.flora)) {
                gp.pending.push_back(id);
            }
            bool grass = false;
            if (c.stroke) {
                SkyBuild::Terrain::QueueRestore(c.stroke);
                grass = SkyBuild::Terrain::PaintGrass(c.worldspace, c.center.x, c.center.y, d.clearRadius, c.stroke, true);
            }
            logger::info("Pack up {}: removed {} pieces, restored {} cleared refs, grass {}, ground restore queued for stroke {}", d.id, c.objects.size(), c.flora.size(), grass,
                c.stroke);
            c = Camp{};
            SetGlob(a_kind, 0.0f);
            GiveBundle(a_kind);
            if (!a_quiet) {
                Notify(std::format("You pack up the {}.", d.name));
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

        // ---- Nomad's Caravan: travel from the hitching post ----
        RE::TESObjectREFR* TrunkRef()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? Ref(dh->LookupFormID(kTrunkRef, kPlugin)) : nullptr;
        }
        void StowTrunk(bool a_empty)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* trunk = TrunkRef();
            auto* marker = dh ? Ref(dh->LookupFormID(kHoldMarker, kPlugin)) : nullptr;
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

        RE::Actor* OwnedHorse(RE::PlayerCharacter* a_player)
        {
            auto horse = a_player->GetInfoRuntimeData().lastRiddenMount.get();
            if (!horse || horse->IsDead() || (f.horseFaction && !horse->IsInFaction(f.horseFaction))) {
                return nullptr;
            }
            return horse.get();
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
            return kwf && kwf->HasKeyword(f.foodRaw) && !f.rawMeat.contains(a_obj->GetFormID());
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
                if (!c.ageOut && DisableCampfireAgeOut(ref)) {
                    c.ageOut = true;
                    logger::info("{}: campfire {:08X} will not age out", kDefs[a_kind].id, ref->GetFormID());
                }
                return;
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

        std::int32_t CampAt(RE::PlayerCharacter* a_player)
        {
            auto* ws = a_player->GetWorldspace();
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

        void FavoritesTick(RE::PlayerCharacter* a_player);
        void Slow()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            FavoritesTick(player);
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
                FireUpkeep(k);
            }
            const auto at = CampAt(player);
            SkinSpeed(at == kHunter && g_camps[kHunter].active);
            if (g_camps[kWar].active) {
                if (at == kWar) {
                    RefreshDisplay();
                }
                TentShelter(player, at == kWar);
            }
            const bool shelter = Settings::Get().roostSunShelter && at == kRoost && InTent(kRoost, player->GetPosition(), 15.0f);
            SunShelter(shelter);
            if (DryingDone() && !gp.dryingAnnounced) {
                gp.dryingAnnounced = true;
                if (at == kHunter) {
                    Notify("The meat on the drying rack has turned to jerky.");
                }
            }
            if (gp.buffSpell && HoursNow() >= gp.buffExpires) {
                ClearSleepBuff();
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
            std::scoped_lock l(g_statusLock);
            g_status = std::move(status);
        }

        // ---- favorites (0.7.0) ----
        // Bundles are ALCH, so they can be favorited and bound to a hotkey. Using or dropping one takes it out of your
        // pack and with it the favorite; when it comes back (packed up, refused, picked up) we put the favorite and,
        // if nothing else took it meanwhile, the hotkey slot back. Sampled once a second.
        RE::InventoryEntryData* PackEntry(RE::InventoryChanges* a_chg, RE::TESBoundObject* a_obj)
        {
            if (!a_chg || !a_chg->entryList || !a_obj) {
                return nullptr;
            }
            for (auto* e : *a_chg->entryList) {
                if (e && e->object == a_obj) {
                    return e;
                }
            }
            return nullptr;
        }
        RE::ExtraHotkey* HotkeyExtra(RE::InventoryEntryData* a_entry)
        {
            if (a_entry && a_entry->extraLists) {
                for (auto* x : *a_entry->extraLists) {
                    if (auto* hk = x ? x->GetByType<RE::ExtraHotkey>() : nullptr) {
                        return hk;
                    }
                }
            }
            return nullptr;
        }
        std::int8_t SlotOf(const RE::ExtraHotkey* a_hk)
        {
            const auto u = a_hk ? a_hk->hotkey.underlying() : std::uint8_t{ 0xFF };
            return u < 8 ? static_cast<std::int8_t>(u) : std::int8_t{ -1 };
        }
        bool SlotTaken(RE::InventoryChanges* a_chg, std::int8_t a_slot, RE::TESBoundObject* a_self)
        {
            if (a_chg && a_chg->entryList) {
                for (auto* e : *a_chg->entryList) {
                    if (!e || e->object == a_self || !e->extraLists) {
                        continue;
                    }
                    for (auto* x : *e->extraLists) {
                        if (auto* hk = x ? x->GetByType<RE::ExtraHotkey>() : nullptr; hk && SlotOf(hk) == a_slot) {
                            return true;
                        }
                    }
                }
            }
            if (auto* mf = RE::MagicFavorites::GetSingleton(); mf && static_cast<std::size_t>(a_slot) < mf->hotkeys.size() && mf->hotkeys[a_slot]) {
                return true;  // a spell or shout holds the slot
            }
            return false;
        }
        void FavoritesTick(RE::PlayerCharacter* a_player)
        {
            if (!Settings::Get().restoreBundleFavorites) {
                return;
            }
            auto*      chg = a_player->GetInventoryChanges();
            auto*      ui = RE::UI::GetSingleton();
            const bool paused = ui && ui->GameIsPaused();  // an inventory or favorites menu is open: look, don't touch
            for (std::int32_t k = 0; k < kKinds; ++k) {
                auto* obj = f.bundle[k];
                auto* e = PackEntry(chg, obj);
                if (!e || e->countDelta <= 0) {
                    if (gp.fav[k] == 1) {
                        gp.fav[k] = 2;  // gone while favorited: owed
                        logger::info("{}: favorited bundle left the pack (slot {}); will refavorite", kDefs[k].id, gp.favSlot[k]);
                    }
                    continue;
                }
                auto* hk = HotkeyExtra(e);
                if (gp.fav[k] == 2 && !hk && !paused) {
                    RE::ExtraDataList* xl = (e->extraLists && !e->extraLists->empty()) ? e->extraLists->front() : nullptr;
                    chg->SetFavorite(e, xl);
                    hk = HotkeyExtra(e);
                    std::string how = hk ? "refavorited" : "could not refavorite";
                    if (hk && gp.favSlot[k] >= 0) {
                        if (!SlotTaken(chg, gp.favSlot[k], obj)) {
                            hk->hotkey = static_cast<RE::ExtraHotkey::Hotkey>(gp.favSlot[k]);
                            how += std::format(", hotkey {}", gp.favSlot[k] + 1);
                        } else {
                            how += std::format(", hotkey {} is taken now", gp.favSlot[k] + 1);
                        }
                    }
                    logger::info("{}: bundle back in the pack: {}", kDefs[k].id, how);
                }
                if (gp.fav[k] == 2 && paused && !hk) {
                    continue;  // still owed; try again when the menu closes
                }
                gp.fav[k] = hk ? 1 : 0;
                gp.favSlot[k] = hk ? SlotOf(hk) : std::int8_t{ -1 };
            }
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
            RE::BSTEventSink<RE::TESEquipEvent>,
            RE::BSTEventSink<RE::TESActivateEvent>,
            RE::BSTEventSink<RE::TESSleepStartEvent>,
            RE::BSTEventSink<RE::TESSleepStopEvent>,
            RE::BSTEventSink<RE::TESHitEvent>
        {
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }
            // Dropping a bundle from the inventory sets up its camp.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (!a_event || a_event->oldContainer != 0x14 || a_event->newContainer != 0 || !Settings::Get().bundlesEnabled) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto kind = KindOfBundle(a_event->baseObj);
                if (kind < 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto dropped = a_event->reference;
                const auto count = a_event->itemCount;
                QueueMain([kind, dropped, count] {
                    SetUp(kind, dropped);
                    for (std::int32_t i = 1; i < count; ++i) {
                        GiveBundle(kind);  // dropped a stack: one camp, the rest back in the pack
                    }
                });
                return RE::BSEventNotifyControl::kContinue;
            }
            // Using a bundle (inventory, favorites menu or hotkey) sets its camp up too. The use already took it out of
            // your pack; every refusal hands it back.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event, RE::BSTEventSource<RE::TESEquipEvent>*) override
            {
                if (!a_event || !a_event->equipped || !a_event->actor || a_event->actor.get() != RE::PlayerCharacter::GetSingleton()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto kind = KindOfBundle(a_event->baseObject);
                if (kind < 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (!Settings::Get().bundlesEnabled) {
                    QueueMain([kind] {
                        GiveBundle(kind);
                        Notify("Camp bundles are turned off in Hearthward's settings.");
                    });
                    return RE::BSEventNotifyControl::kContinue;
                }
                QueueMain([kind] { SetUp(kind, RE::ObjectRefHandle{}, true); });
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
                if (const auto kind = KindOfKit(base); kind >= 0) {
                    if (std::ranges::find(g_camps[kind].objects, id) != g_camps[kind].objects.end()) {
                        QueueMain([kind] { AskPackUp(kind); });
                    }
                } else if (base && base == f.rack && std::ranges::find(g_camps[kHunter].objects, id) != g_camps[kHunter].objects.end()) {
                    QueueMain([] { UseRack(); });
                } else if (base && base == f.chalice && std::ranges::find(g_camps[kRoost].objects, id) != g_camps[kRoost].objects.end()) {
                    QueueMain([] { UseChalice(); });
                } else if (base && base == f.hitch && std::ranges::find(g_camps[kCaravan].objects, id) != g_camps[kCaravan].objects.end()) {
                    QueueMain([] { UsePost(); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            // War Camp training dummy: your melee hits and shield bashes on it teach a little skill.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (!a_event || !a_event->target || !a_event->cause || !f.dummy || !g_camps[kWar].active) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->cause.get() != RE::PlayerCharacter::GetSingleton() || a_event->target->GetBaseObject() != f.dummy) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto id = a_event->target->GetFormID();
                if (std::ranges::find(g_camps[kWar].objects, id) == g_camps[kWar].objects.end()) {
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
                if (gp.sleepKind >= 0 && !f.buff[gp.sleepKind]) {
                    gp.sleepKind = -1;  // the caravan has no after-sleep buff
                }
                gp.sleepStart = HoursNow();
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent*, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                const auto  kind = gp.sleepKind;
                const float slept = HoursNow() - gp.sleepStart;
                gp.sleepKind = -1;
                if (kind < 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const float need = Settings::Get().sleepMinHours;
                logger::info("Sleep in the {}: {:.2f} h (need {:.1f})", kDefs[kind].id, slept, need);
                QueueMain([kind, slept, need] {
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    auto* spell = f.buff[kind];
                    if (!player || !spell) {
                        return;
                    }
                    if (slept + 0.05f < need) {
                        Notify(std::format("You slept {:.1f} hours. Sleep at least {:.0f} in the {} for {}.", slept, need, kDefs[kind].name, kDefs[kind].buffName));
                        return;
                    }
                    ClearSleepBuff();
                    Lair::ClearSleepBuff();
                    player->AddSpell(spell);
                    gp.buffSpell = spell->GetFormID();
                    gp.buffExpires = HoursNow() + Settings::Get().bundleCampBuffHours;
                    Notify(std::format("{}: you wake rested in the {}.", kDefs[kind].buffName, kDefs[kind].name));
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        constexpr std::uint32_t kRecord = 'HWC1';  // camps ('HWB1' is the 0.6.0 blessings record)
        constexpr std::uint32_t kRecordVersion = 5;  // 5 (0.7.0 click-to-use): + bundle favorite/hotkey state; 2 (pass 2): + War Camp display refs per camp; 3 (pass 3): + Night Roost shelter state; 4 (pass 4): + caravan horse rest, Road-Weary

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
            f.glob[k] = dh->LookupForm<RE::TESGlobal>(d.glob, kPlugin);
            f.buff[k] = dh->LookupForm<RE::SpellItem>(d.buff, kPlugin);
            ok += (f.bundle[k] != nullptr) + (f.kit[k] != nullptr) + (f.glob[k] != nullptr) + (f.buff[k] != nullptr);
            total += 4;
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
                f.buff[k] != nullptr, pOk, pReq, missing.empty() ? " - OK" : " - MISSING:" + missing);
        }
        f.rack = Bound(BundleLayouts::kDryingRack, kPlugin);
        f.warRack = Bound(BundleLayouts::kWarRack, kPlugin);
        if (auto* d = RE::TESForm::LookupByID(kCombatDummy); d && d->IsBoundObject()) {
            f.dummy = static_cast<RE::TESBoundObject*>(d);
        }
        logger::info("Bundles: War Camp weapon rack {}, training dummy {}", f.warRack != nullptr, f.dummy != nullptr);
        f.chalice = Bound(BundleLayouts::kChalice, kPlugin);
        f.vampireKw = RE::TESForm::LookupByID<RE::BGSKeyword>(kVampireKw);
        f.bloodPotion = dh->LookupForm<RE::AlchemyItem>(kBloodPotion, kDawnguard);
        f.eclipse = dh->LookupForm<RE::TESGlobal>(kEclipseGlobal, kDawnguard);
        if (dh->LookupModByName(kBV)) {
            for (const auto id : kBVBurn) {
                if (auto* sp = dh->LookupForm<RE::SpellItem>(id, kBV)) {
                    f.bvBurn.push_back(sp);
                }
            }
        }
        logger::info("Bundles: Night Roost chalice {}, vial of blood {}, eclipse global {}, Better Vampires burn abilities {}", f.chalice != nullptr,
            f.bloodPotion != nullptr, f.eclipse != nullptr, f.bvBurn.size());
        f.trunk = Bound(BundleLayouts::kCaravanTrunk, kPlugin);
        f.hitch = Bound(BundleLayouts::kHitchPost, kPlugin);
        f.roadWeary = dh->LookupForm<RE::SpellItem>(kRoadWeary, kPlugin);
        f.horseGlob = dh->LookupForm<RE::TESGlobal>(kCaravanHorseGlob, kPlugin);
        f.horseFaction = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerHorseFaction);
        f.werewolf = RE::TESForm::LookupByID<RE::TESRace>(kWerewolfRace);
        f.vampireLord = dh->LookupForm<RE::TESRace>(kVampireLordRace, kDawnguard);
        for (const auto id : kFeed) {
            if (auto* fm = RE::TESForm::LookupByID(id); fm && fm->IsBoundObject()) {
                f.feed.push_back(static_cast<RE::TESBoundObject*>(fm));
            }
        }
        f.foodRaw = RE::TESForm::LookupByID<RE::BGSKeyword>(kFoodRawKw);
        if (dh->LookupModByName(kSurvival)) {
            f.survExh = dh->LookupForm<RE::TESGlobal>(kSurvExhaustion, kSurvival);
            f.survExhMax = dh->LookupForm<RE::TESGlobal>(kSurvExhaustionMax, kSurvival);
            f.survOn = dh->LookupForm<RE::TESGlobal>(kSurvEnabled, kSurvival);
        }
        auto* trunkRef = Ref(dh->LookupFormID(kTrunkRef, kPlugin));
        logger::info("Bundles: Nomad's Caravan trunk {} (ref {}), hitching post {}, Road-Weary {}, horse global {}, horse faction {}, feed {}, Survival exhaustion {}",
            f.trunk != nullptr, trunkRef != nullptr, f.hitch != nullptr, f.roadWeary != nullptr, f.horseGlob != nullptr, f.horseFaction != nullptr, f.feed.size(),
            f.survExh != nullptr && f.survOn != nullptr);
        f.jerky = dh->LookupForm<RE::AlchemyItem>(kJerky, kPlugin);
        for (const auto id : kVanillaRawMeat) {
            f.rawMeat.insert(id);
        }
        std::size_t survMeat = 0;
        const bool  survival = dh->LookupModByName(kSurvival) != nullptr;
        if (auto* list = survival ? dh->LookupForm<RE::BGSListForm>(kSurvivalRawMeat, kSurvival) : nullptr) {
            list->ForEachForm([&](RE::TESForm* a_form) {
                if (a_form && a_form->GetFormType() == RE::FormType::AlchemyItem) {
                    survMeat += f.rawMeat.insert(a_form->GetFormID()).second;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        // Jerky feeds you in Survival Mode like a medium meal: Update.esm's hunger effect, magnitude copied from a vanilla food.
        std::string jerkyHunger = "no (Survival Mode not loaded)";
        if (auto* hunger = survival ? dh->LookupForm<RE::EffectSetting>(kHungerMedium, "Update.esm") : nullptr; hunger && f.jerky) {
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
        if (dh->LookupModByName(kSHO)) {
            for (RE::FormID id = kSHOFirst; id <= kSHOLast; ++id) {
                if (id == kSHOMin) {
                    continue;
                }
                if (auto* g = dh->LookupForm<RE::TESGlobal>(id, kSHO)) {
                    f.sho.push_back(g);
                }
            }
        }
        logger::info("Bundles: records {}/{}, rack {}, jerky {}, raw meats {} ({} from Survival Mode), jerky hunger {}, SHO skinning globals {}", ok, total, f.rack != nullptr,
            f.jerky != nullptr, f.rawMeat.size(), survMeat, jerkyHunger, f.sho.size());
        g_ok = std::ranges::all_of(f.bundle, [](auto* b) { return b != nullptr; }) && std::ranges::all_of(f.kit, [](auto* b) { return b != nullptr; });
        if (!g_ok) {
            logger::error("Bundles: records missing from {}; camp bundles disabled", kPlugin);
            return;
        }
        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESEquipEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESActivateEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStartEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStopEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESHitEvent>(Sinks::Get());
    }

    void OnGameReady()
    {
        if (!g_ok) {
            return;
        }
        QueueMain([] {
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
                    r.flatRadius = kDefs[k].flatRadius;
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
        for (std::int32_t k = 0; k < kKinds; ++k) {
            a_intfc->WriteRecordData(gp.fav[k]);
            a_intfc->WriteRecordData(gp.favSlot[k]);
        }
    }

    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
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
        if (a_version >= 5) {
            for (std::int32_t k = 0; k < kKinds; ++k) {
                a_intfc->ReadRecordData(gp.fav[k]);
                a_intfc->ReadRecordData(gp.favSlot[k]);
                if (gp.favSlot[k] < -1 || gp.favSlot[k] > 7) {
                    gp.favSlot[k] = -1;
                }
            }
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
        g_travel = Travel{};
        g_options.clear();
        std::scoped_lock l(g_queueLock);
        g_queue.clear();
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

    void ClearSleepBuff()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player) {
            for (auto* b : f.buff) {
                if (b && player->HasSpell(b)) {
                    player->RemoveSpell(b);
                }
            }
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
}

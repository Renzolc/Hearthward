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

#include "Lair.h"
#include "Arrange.h"
#include "Sites.h"
#include "Blessings.h"
#include "Quota.h"
#include "CampingXP.h"
#include "Bundles.h"
#include "ClearGuard.h"
#include "Ground.h"
#include "NavmeshBridge.h"  // 0.16.4: lair navmesh (SkyBuild runtime navmesh port)
#include "DayNight.h"  // 0.17.0: brighter dome at night
#include "Layouts.h"
#include "Settings.h"
#include "Terrain.h"
#include "terrain/TerrainTool.h"  // SkyBuild terrain port (GPL-3.0-or-later)
#include "Unlocks.h"
#include "Warmth.h"

#include "SleepEvent.h"

namespace HW::Lair
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        constexpr std::string_view kPlugin = "Renzo-Hearthward.esp"sv;
        constexpr RE::FormID       kM0Spell = 0x801;
        constexpr RE::FormID       kChestRef = 0x805;
        constexpr RE::FormID       kHoldMarker = 0x806;
        // 0.3.0 lair builder: globals the recipes read, and the tokens they create (see esp/build_esp.py).
        constexpr RE::FormID       kGlobStations = 0x881, kGlobExtras = 0x882, kGlobLights = 0x883, kGlobBeds = 0x884, kGlobShrine = 0x885, kGlobHasWintersun = 0x886;
        constexpr RE::FormID       kTokenBase = 0xA00;
        enum Token : std::uint32_t { kStationsOn, kStationsOff, kExtrasOn, kExtrasOff, kLightsOn, kLightsOff, kBedAdd, kBedRemove, kFirstShrine };
        constexpr std::string_view kWintersun = "Wintersun - Faiths of Skyrim.esp"sv;
        constexpr std::uint32_t    kNoItem = 0xFFFFFFFF;
        constexpr std::uint32_t    kShrineItem = 0xFFFFFFFE;

        struct Def
        {
            const Layouts::Lair* layout{ nullptr };
            RE::EffectSetting*   effect{ nullptr };
            RE::SpellItem*       power{ nullptr };
            RE::SpellItem*       buff{ nullptr };
            RE::TESObjectSTAT*   dome{ nullptr };  // our own dome mesh, shaped to this lair's floor
        };
        std::vector<Def>       g_defs;
        bool                   DeityAvailable(std::int32_t a_i);
        RE::SpellItem*         g_m0Spell{ nullptr };

        struct State
        {
            bool                    active{ false };
            bool                    barrierUp{ false };
            std::int32_t            lair{ -1 };
            RE::FormID              domeRef{ 0 };
            RE::FormID              worldspace{ 0 };
            RE::NiPoint3            center{};
            float                   radius{ 0.0f };       // dome
            float                   hold{ 0.0f };         // dome + hold-off
            float                   clearRadius{ 0.0f };  // footprint + margin
            std::vector<RE::FormID> flora;
            std::vector<RE::FormID> objects;  // refs this lair placed (deleted on dismiss)
            std::vector<std::uint32_t> objectItems;  // layout item index of each placed ref (kShrineItem: centre shrine)
            float                   heading{ 0.0f };
            float                   zOrigin{ 0.0f };
            std::int32_t            shrine{ -1 };      // kDeities index standing in the centre
            std::unordered_map<RE::FormID, RE::NiAVObject*> locked;  // 3D we already keyframed
            RE::NiAVObject*         tinted{ nullptr };  // dome 3D we already tinted
            clock::time_point       lastSlow{};
            RE::FormID              bedRef{ 0 };
            RE::FormID              cookRef{ 0 };
            RE::FormID              campfireRef{ 0 };      // Campfire's interactive fire (not saved: found from objectItems)
            bool                    campfireAgeOut{ false };  // its age-out is switched off
            clock::time_point       lastCampfireCheck{};
            float                   lastUpkeepHours{ 0.0f };
            clock::time_point       brokenUntil{};
            bool                    playerInside{ false };
            bool                    pactWarned{ false };
            clock::time_point       lastWarm{};
            clock::time_point       lastGrass{};
            clock::time_point       lastPushLog{};
            clock::time_point       lastVeilNote{};  // 0.20.0
            clock::time_point       lastToggle{};
            // 0.5.0: SkyBuild terrain port. The stroke names this lair's ground edit and grass clearing.
            std::uint64_t           terrainStroke{ 0 };
            float                   flatRadius{ 0.0f };
            float                   groundZ{ 0.0f };
            float                   ramp{ 0.0f };
        };
        State g;

        // Survives dismiss: cooldown and the one active sleep buff.
        struct Persist
        {
            float      dismissedAtHours{ -1000.0f };
            RE::FormID buffSpell{ 0 };
            float      buffExpiresHours{ 0.0f };
            bool       sleepInLair{ false };
            float      sleepStartHours{ 0.0f };
            std::vector<RE::FormID> pendingEnable;  // 0.5.1: cleared refs to re-enable once their cell is in memory
            std::unordered_set<RE::FormID> owned;    // 0.6.0: every ref a lair placed (dome, pieces, shrine, hearth, chest); never cleared
            std::int32_t sleepLair{ -1 };
        };
        Persist gp;

        // Per-lair builder choices (survive dismiss; co-save 'HWO1').
        struct Options
        {
            bool         stations{ true };
            bool         extras{ true };
            bool         lights{ false };
            std::uint8_t beds{ 0 };
            std::int32_t shrine{ -1 };  // kDeities index; -1: the player's Wintersun deity, else the lair default
        };
        std::array<Options, std::size(Layouts::kLairs)> g_opts{};
        bool                                            g_hasWintersun{ false };

        // 0.0.1/0.0.2 test-lair leftovers from an older save: cleaned up once on load.
        struct Legacy
        {
            RE::FormID              domeRef{ 0 };
            RE::NiPoint3            center{};
            float                   clearRadius{ 0.0f };
            std::vector<RE::FormID> flora;
        };
        std::optional<Legacy> g_legacy;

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

        float Dist2D(const RE::NiPoint3& a, const RE::NiPoint3& b)
        {
            const float dx = a.x - b.x, dy = a.y - b.y;
            return std::sqrt(dx * dx + dy * dy);
        }

        float HoursNow()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetHoursPassed() : 0.0f;
        }

        RE::TESObjectREFR* Ref(RE::FormID a_id)
        {
            return a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr;
        }

        // 0.6.0 hard rule: a lair never disables, hides or moves a ref it placed itself.
        void Own(RE::FormID a_id)
        {
            if (a_id) {
                gp.owned.insert(a_id);
            }
        }
        std::unordered_set<RE::FormID> OwnedSet()
        {
            std::unordered_set<RE::FormID> out = gp.owned;
            for (const auto id : g.objects) {
                out.insert(id);
            }
            for (const auto id : { g.domeRef, g.campfireRef, g.bedRef, g.cookRef }) {
                if (id) {
                    out.insert(id);
                }
            }
            if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                if (const auto chest = dh->LookupFormID(kChestRef, kPlugin)) {
                    out.insert(chest);
                }
            }
            return out;
        }
        // The self-test: zero lair-owned refs may be in the cleared lists. Anything found is taken out and enabled again.
        std::size_t ClearSelfTest(const char* a_when)
        {
            const auto owned = OwnedSet();
            auto bad = ClearGuard::StripOwned(g.flora, owned);
            const auto badPending = ClearGuard::StripOwned(gp.pendingEnable, owned);
            bad.insert(bad.end(), badPending.begin(), badPending.end());
            for (const auto id : bad) {
                if (auto* ref = Ref(id); ref && ref->IsDisabled() && !ref->IsDeleted() && id != g.campfireRef) {
                    ref->Enable(false);
                }
                logger::error("Clear self-test ({}): lair-owned ref {:08X} was in the cleared list - removed and enabled again", a_when, id);
            }
            if (bad.empty()) {
                logger::info("Clear self-test ({}): {} cleared refs, {} pending, {} lair-owned refs checked - 0 lair-owned refs in the cleared list - OK", a_when,
                    g.flora.size(), gp.pendingEnable.size(), owned.size());
            } else {
                logger::error("Clear self-test ({}): FAILED - {} lair-owned ref(s) were in the cleared list (fixed)", a_when, bad.size());
            }
            return bad.size();
        }

        RE::TESObjectREFR* DomeRef() { return Ref(g.domeRef); }

        const Def* Current()
        {
            return (g.lair >= 0 && g.lair < static_cast<std::int32_t>(g_defs.size())) ? &g_defs[g.lair] : nullptr;
        }

        LairSize SizeFor(const Layouts::Lair& a_l)
        {
            auto& s = Settings::Get();
            std::string k(a_l.id);
            std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (const auto it = s.lairs.find(k); it != s.lairs.end()) {
                return it->second;  // ini override
            }
            return LairSize{ a_l.rimRadius / Settings::kUnitsPerMeter, a_l.clearRadius / Settings::kUnitsPerMeter, s.defaults.footprintMarginMeters };
        }

        bool IsAlly(RE::Actor* a_actor, RE::PlayerCharacter* a_player)
        {
            if (!a_actor) {
                return false;
            }
            if (a_actor == a_player || a_actor->IsPlayerTeammate()) {
                return true;
            }
            if (a_actor->IsCommandedActor()) {
                if (auto cmd = a_actor->GetCommandingActor(); cmd && (cmd.get() == a_player || cmd->IsPlayerTeammate())) {
                    return true;
                }
            }
            RE::NiPointer<RE::Actor> mount;
            return a_player->GetMount(mount) && mount.get() == a_actor;
        }

        bool IsHostile(RE::Actor* a_actor, RE::PlayerCharacter* a_player)
        {
            if (!a_actor || a_actor->IsDead() || IsAlly(a_actor, a_player)) {
                return false;
            }
            if (a_actor->IsHostileToActor(a_player)) {
                return true;
            }
            if (auto target = a_actor->GetActorRuntimeData().currentCombatTarget.get()) {
                return target.get() == a_player || target->IsPlayerTeammate();
            }
            return false;
        }

        bool AnyHostileWithin(const RE::NiPoint3& a_center, float a_r)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            bool  found = false;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && IsHostile(a, player) && Dist2D(a->GetPosition(), a_center) < a_r) {
                        found = true;
                        return RE::BSContainer::ForEachResult::kStop;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            return found;
        }

        // 0.1.0 used LookupForm<TESBoundObject>, whose FORMTYPE check never matches a concrete
        // type (STAT, FURN, ACTI...), so every piece came back null. Resolve untyped, then check bound.
        RE::TESBoundObject* LookupBase(const Layouts::Item& a_item)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* form = dh ? dh->LookupForm(a_item.id, a_item.plugin) : nullptr;
            return (form && form->IsBoundObject()) ? static_cast<RE::TESBoundObject*>(form) : nullptr;
        }

        // Startup self-test: every required layout piece must resolve to a bound object of the expected plugin.
        // Optional pieces (Wintersun shrines) are counted separately: they are skipped when Wintersun is absent.
        void SelfTest()
        {
            auto*       dh = RE::TESDataHandler::GetSingleton();
            std::size_t total = 0, ok = 0, optTotal = 0, optOk = 0;
            std::string missing;
            for (const auto& L : Layouts::kLairs) {
                for (std::size_t i = 0; i < L.count; ++i) {
                    const auto& it = L.items[i];
                    const bool  good = it.role == Layouts::Role::kChest ?
                                           (dh && RE::TESForm::LookupByID<RE::TESObjectREFR>(dh->LookupFormID(it.id, it.plugin)) != nullptr) :
                                           LookupBase(it) != nullptr;
                    if (it.optional) {
                        ++optTotal;
                        optOk += good;
                        if (!good) {
                            logger::info("Self-test: {} optional piece {} {:06X} ({}) not available; it will be skipped", L.id, it.plugin, it.id, it.editorID);
                        }
                        continue;
                    }
                    ++total;
                    if (good) {
                        ++ok;
                    } else {
                        logger::error("Self-test: {} piece {} {:06X} ({}) does not resolve", L.id, it.plugin, it.id, it.editorID);
                        missing += std::format("{}{}:{}", missing.empty() ? "" : ", ", L.id, it.editorID);
                    }
                }
            }
            for (const auto& d : g_defs) {
                if (!d.dome) {
                    missing += std::format("{}{}:dome", missing.empty() ? "" : ", ", d.layout->id);
                }
            }
            std::size_t deities = 0, wsn = 0, wsnOk = 0;
            for (std::size_t i = 0; i < std::size(Layouts::kDeities); ++i) {
                const bool good = DeityAvailable(static_cast<std::int32_t>(i));
                if (Layouts::kDeities[i].wintersun) {
                    ++wsn;
                    wsnOk += good;
                } else {
                    deities += good;
                    if (!good) {
                        missing += std::format("{}shrine:{}", missing.empty() ? "" : ", ", Layouts::kDeities[i].key);
                    }
                }
            }
            std::size_t builders = 0, tokens = 0;
            for (const auto& L : Layouts::kLairs) {
                builders += dh && dh->LookupForm(L.builder, kPlugin) != nullptr;
            }
            for (std::uint32_t t = 0; t < kFirstShrine + std::size(Layouts::kDeities); ++t) {
                tokens += dh && dh->LookupForm(kTokenBase + t, kPlugin) != nullptr;
            }
            if (builders != std::size(Layouts::kLairs) || tokens != kFirstShrine + std::size(Layouts::kDeities)) {
                missing += std::format("{}builder records {}/{} tokens {}/{}", missing.empty() ? "" : ", ", builders, std::size(Layouts::kLairs), tokens,
                    kFirstShrine + std::size(Layouts::kDeities));
            }
            logger::info("Self-test: {}/{} layout pieces resolve across {} lairs, optional Wintersun shrines {}/{}, centre shrines: Divines {}/9 Wintersun {}/{}, builders {} tokens {}{}{}",
                ok, total, std::size(Layouts::kLairs), optOk, optTotal, deities, wsnOk, wsn, builders, tokens, missing.empty() ? " - OK" : " - MISSING: ", missing);
        }

        // The Lair Storage chest wears the current lair's chest model (the base form is shared by all lairs).
        void DressChest(RE::TESObjectREFR* a_chest, const Layouts::Lair& a_lair, bool a_reload)
        {
            auto* base = a_chest ? a_chest->GetBaseObject() : nullptr;
            auto* cont = base ? base->As<RE::TESObjectCONT>() : nullptr;  // form-type check, no RTTI
            if (!cont) {
                return;
            }
            static_cast<RE::TESModel*>(cont)->SetModel(a_lair.chestModel);  // virtual: no Address Library ID
            if (a_reload && !a_chest->IsDisabled()) {
                a_chest->Disable();
                a_chest->Enable(false);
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

        RE::NiPoint3 Local(const RE::NiPoint3& a_center, float a_heading, float a_x, float a_y)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            return { a_center.x + a_x * c + a_y * s, a_center.y - a_x * s + a_y * c, a_center.z };
        }


        // ---- 0.3.0: builder options, centre shrine, locking, dome tint ----
        std::int32_t DeityIndex(std::string_view a_key)
        {
            for (std::size_t i = 0; i < std::size(Layouts::kDeities); ++i) {
                if (_stricmp(Layouts::kDeities[i].key, std::string(a_key).c_str()) == 0) {
                    return static_cast<std::int32_t>(i);
                }
            }
            return -1;
        }

        bool DeityAvailable(std::int32_t a_i)
        {
            if (a_i < 0 || a_i >= static_cast<std::int32_t>(std::size(Layouts::kDeities))) {
                return false;
            }
            const auto& d = Layouts::kDeities[a_i];
            auto*       dh = RE::TESDataHandler::GetSingleton();
            auto*       f = dh ? dh->LookupForm(d.id, d.plugin) : nullptr;
            return f && f->IsBoundObject();
        }

        // Best effort: Wintersun gives its worshippers spells named after their deity. Read them from the player.
        std::int32_t PlayerWintersunDeity()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!g_hasWintersun || !player) {
                return -1;
            }
            std::int32_t best = -1;
            std::size_t  bestLen = 0;
            for (auto* spell : player->GetActorRuntimeData().addedSpells) {
                auto* file = spell ? spell->GetFile(0) : nullptr;
                if (!file || file->GetFilename() != kWintersun) {
                    continue;
                }
                std::string name = spell->GetName();
                std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                for (std::size_t i = 0; i < std::size(Layouts::kDeities); ++i) {
                    std::string key = Layouts::kDeities[i].key;
                    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    if (key.starts_with("the ")) {
                        key = key.substr(4);
                    }
                    if (key.size() > bestLen && name.find(key) != std::string::npos) {
                        best = static_cast<std::int32_t>(i);
                        bestLen = key.size();
                    }
                }
                if (best >= 0) {
                    logger::info("Centre shrine: the player's Wintersun deity looks like {} (spell '{}' {:08X})", Layouts::kDeities[best].key, spell->GetName(), spell->GetFormID());
                    return best;
                }
            }
            return -1;
        }

        std::int32_t ShrineFor(std::int32_t a_lair)
        {
            const auto& L = Layouts::kLairs[a_lair];
            if (const auto c = g_opts[a_lair].shrine; DeityAvailable(c)) {
                return c;
            }
            if (const auto w = PlayerWintersunDeity(); DeityAvailable(w)) {
                return w;
            }
            if (const auto d = DeityIndex(L.defaultShrine); DeityAvailable(d)) {
                return d;
            }
            return DeityIndex("Mara");
        }

        // 0.3.3: the lair hearth is Campfire's own interactive campfire (Campfire.esm _Camp_Campfire, the
        // furniture the player builds), placed from its base object so its CampCampfire script initialises the
        // same way as a player-built fire (fuel, lighting, Campfire menu, cooking pot snap). Looked up at run
        // time: no Campfire.esm master. Without Campfire the 0.3.2 hearth (static fire + FX) is used.
        constexpr RE::FormID kCampfireBase = 0x0009F2;
        constexpr auto       kCampfirePlugin = "Campfire.esm";

        RE::TESBoundObject* CampfireBase()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* f = dh ? dh->LookupForm(kCampfireBase, kCampfirePlugin) : nullptr;
            return f && f->GetFormType() == RE::FormType::Furniture ? static_cast<RE::TESBoundObject*>(f) : nullptr;
        }
        bool IsHearthBase(const Layouts::Item& a_it)
        {
            const std::string_view e = a_it.editorID ? a_it.editorID : "";
            return e == "Campfire01Off" || e == "HHFirePit01" || e == "DweClutterBowlShape01";
        }
        bool IsHearthFx(const Layouts::Item& a_it)
        {
            return a_it.editorID && std::string_view(a_it.editorID) == "FXfireWithEmbers01_lite";
        }

        RE::VMHandle HandleOf(RE::TESObjectREFR* a_ref)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            return policy ? policy->GetHandleForObject(a_ref->GetFormType(), a_ref) : 0;
        }

        // A lair's campfire must not "age out" (Campfire deletes an unused fire after 24 game hours).
        bool DisableCampfireAgeOut(RE::TESObjectREFR* a_ref)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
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

        // Campfire's own take-down removes its steam, fuel, embers, ashes, light, sit spots, cook-pot marker and
        // trigger volume, then deletes the fire itself.
        bool CampfireTakeDown(RE::TESObjectREFR* a_ref)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto handle = vm ? HandleOf(a_ref) : 0;
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* args = RE::MakeFunctionArguments();
            return vm->DispatchMethodCall(handle, "CampCampfire", "TakeDown", args, cb);
        }

        struct PendingDelete
        {
            RE::FormID        id;
            clock::time_point at;
        };
        std::vector<PendingDelete> g_campfireCleanup;  // safety net if Campfire's take-down did not delete the fire

        bool Wanted(const Layouts::Item& a_it, const Options& a_o, std::int32_t a_shrine)
        {
            using O = Layouts::Opt;
            if (IsHearthFx(a_it) && CampfireBase()) {
                return false;  // Campfire's fire makes its own flames once lit
            }
            if (a_it.role == Layouts::Role::kPedestal) {
                return a_shrine < 0 || Layouts::kDeities[a_shrine].pedestal;  // floor-standing shrines replace the pedestal
            }
            switch (a_it.opt) {
            case O::kStation:
                return a_o.stations;
            case O::kExtra:
                return a_o.extras;
            case O::kLights:
                return a_o.lights;
            case O::kBed1:
                return a_o.beds >= 1;
            case O::kBed2:
                return a_o.beds >= 2;
            case O::kBed3:
                return a_o.beds >= 3;
            default:
                return true;
            }
        }

        void SetGlobal(RE::FormID a_id, float a_v)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (auto* gl = dh ? dh->LookupForm<RE::TESGlobal>(a_id, kPlugin) : nullptr) {
                gl->value = a_v;
            }
        }

        // The recipes' conditions read these: they always describe the standing lair.
        void PublishGlobals()
        {
            const auto& o = g.lair >= 0 ? g_opts[g.lair] : Options{};
            SetGlobal(kGlobStations, o.stations ? 1.0f : 0.0f);
            SetGlobal(kGlobExtras, o.extras ? 1.0f : 0.0f);
            SetGlobal(kGlobLights, o.lights ? 1.0f : 0.0f);
            SetGlobal(kGlobBeds, static_cast<float>(o.beds));
            SetGlobal(kGlobShrine, static_cast<float>(g.shrine));
            SetGlobal(kGlobHasWintersun, g_hasWintersun ? 1.0f : 0.0f);
        }

        RE::NiPoint3 PiecePos(const Layouts::Lair& a_l, const Layouts::Item& a_it);

        // 0.5.0: level the standing lair's footprint with the SkyBuild terrain port: a flat disk at the floor
        // height plus a ramp, rendered, collided and LAND-height-consistent, saved in the co-save.
        bool QueueGroundLevel()
        {
            if (!g.active || !g.terrainStroke || g.flatRadius <= 0.0f) {
                return false;
            }
            SkyBuild::Terrain::FootprintRequest r;
            r.world = g.worldspace;
            r.x = g.center.x;
            r.y = g.center.y;
            r.flatRadius = g.flatRadius;
            r.height = g.groundZ;
            r.ramp = g.ramp > 0.0f ? g.ramp : Settings::Get().terrainRampUnits;
            r.stroke = g.terrainStroke;
            std::string err;
            if (!SkyBuild::Terrain::QueueLevel(r, err)) {
                logger::warn("Ground level for stroke {} not queued: {}", g.terrainStroke, err);
                return false;
            }
            return true;
        }
        RE::FormID   PlacePiece(std::uint32_t a_item);
        void         PlaceShrine();

        bool g_lairClaimed{ false };  // 0.19.0: Summon resumed after the site choice
        void Summon(std::int32_t a_idx)
        {
            auto& s = Settings::Get();
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* cell = player ? player->GetParentCell() : nullptr;
            const auto& def = g_defs[a_idx];
            const auto& L = *def.layout;
            if (!player || !def.dome) {
                return;
            }
            if (!cell || cell->IsInteriorCell() || !player->GetWorldspace()) {
                Notify(std::format("The {} can only be raised outdoors.", L.name));
                return;
            }
            if (s.prepareUninstall) {
                Notify("Hearthward is preparing to be uninstalled (bPrepareUninstall=1): no new lairs.");
                return;
            }
            if (!s.legacySites && !s.testMode) {  // 0.29.0 camp to base
                Notify(std::format("The {} is retired: your camp grows into a base piece by piece instead.", L.name));
                return;
            }
            if (s.blockInSettlements && InSettlement(player)) {
                Notify("There's no room to raise a lair here. Find open wilderness.");
                return;
            }
            if (const auto now = clock::now(); now < g.brokenUntil) {
                const auto left = std::chrono::duration_cast<std::chrono::seconds>(g.brokenUntil - now).count();
                Notify(std::format("Hearth Broken: the ward will not answer for {}:{:02}.", left / 60, left % 60));
                return;
            }
            const float hoursSince = HoursNow() - gp.dismissedAtHours;
            if (!s.testMode && hoursSince < s.resummonCooldownHours) {
                Notify(std::format("The hearth-ward is still settling. Try again in {:.0f} minutes (game time).", (s.resummonCooldownHours - hoursSince) * 60.0f));
                return;
            }
            const auto  size = SizeFor(L);
            const float domeR = L.rimRadius;
            const float holdR = domeR + Settings::Units(s.holdOutsideMeters);
            const float clearR = L.clearRadius + Settings::Units(size.footprintMarginMeters);
            if (player->IsInCombat() || AnyHostileWithin(player->GetPosition(), holdR)) {
                Notify("You can't raise a lair with enemies this close.");
                return;
            }
            if (Bundles::AnyCampWithin(player->GetWorldspace()->GetFormID(), player->GetPosition(), holdR + 2100.0f)) {
                Notify("Your camp is standing too close. Pack it up or move away to raise a lair.");
                return;
            }
            if (Sites::BaseWithin(player->GetWorldspace()->GetFormID(), player->GetPosition(), holdR + 600.0f)) {  // 0.21.0
                Notify("This is one of your permanent bases. Raise a lair away from its palisade.");
                return;
            }
            if (!g_lairClaimed) {  // 0.19.0 site instances: lair slots, and which of your lairs of this school
                std::string msg;
                const auto  claim = Sites::ClaimHost(
                    5 + a_idx,
                    [a_idx] {
                        g_lairClaimed = true;
                        Summon(a_idx);
                        g_lairClaimed = false;
                    },
                    [] { Notify("The hearth-ward stays quiet."); }, msg);
                if (claim == Sites::Claim::kRefuse) {
                    Notify(msg);
                    return;
                }
                if (claim == Sites::Claim::kAsk) {
                    return;
                }
            }

            // You stand at the entrance; the lair is built in front of you.
            const float  heading = player->GetAngleZ();
            const auto   ppos = player->GetPosition();
            const auto   center = Local(ppos, heading, 0.0f, -L.entranceY);
            auto*        tes = RE::TES::GetSingleton();
            const auto   land = [&](float a_x, float a_y, float& a_out) {
                float h = 0.0f;
                if (tes && tes->GetLandHeight(RE::NiPoint3{ a_x, a_y, ppos.z + 1500.0f }, h) && std::abs(h - ppos.z) < 1500.0f) {
                    a_out = h;
                    return true;
                }
                return false;
            };

            // 0.3.0: the ground is shaped to the floor (Terrain.cpp) instead of the floor being lifted to clear the
            // ground. The floor edge sits at the median ground height, so cut and fill balance; the ground inside the
            // outline is brought to just under the lowest floor surface and blended back over a ramp outside it.
            std::vector<float> ground;
            float              minFloor = L.domeZ;
            float              zOrigin = -std::numeric_limits<float>::infinity();
            float              edgeLow = std::numeric_limits<float>::infinity();
            for (std::size_t i = 0; i < L.probeCount; ++i) {
                const auto& pr = L.probes[i];
                const auto  p = Local(center, heading, pr.x, pr.y);
                float       h = 0.0f;
                minFloor = std::min(minFloor, pr.floorZ);
                if (!land(p.x, p.y, h)) {
                    continue;
                }
                ground.push_back(h);
                zOrigin = std::max(zOrigin, h - pr.floorZ + (pr.edge ? L.lift : 2.0f));
                if (pr.edge) {
                    edgeLow = std::min(edgeLow, h);
                }
            }
            const int probes = static_cast<int>(ground.size());
            if (probes == 0) {
                ground.push_back(ppos.z);
                zOrigin = ppos.z - L.domeZ + L.lift;
                edgeLow = ppos.z;
            }
            float exposed = zOrigin + L.domeZ - edgeLow;
            float earth = 0.0f, groundZ = 0.0f;
            const bool shape = s.shapeTerrain;
            if (shape) {
                std::vector<float> sorted = ground;
                std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
                const float median = sorted[sorted.size() / 2];
                zOrigin = median - L.domeZ + 2.0f;
                groundZ = zOrigin + minFloor - 6.0f;
                for (const float h : ground) {
                    earth = std::max(earth, std::abs(h - groundZ));
                }
                exposed = 2.0f;
                if (s.refuseUnevenGround && earth > s.maxEarthworkUnits) {
                    logger::info("Summon {}: refused, shaping the ground would move up to {:.0f} units of earth (max {:.0f}; {} probes)", L.id, earth, s.maxEarthworkUnits, probes);
                    Notify(std::format("The ground here is too steep for the {}. Find flatter ground.", L.name));
                    return;
                }
            } else if (s.refuseUnevenGround && exposed > s.maxUnevenUnits) {
                logger::info("Summon {}: refused, floor edge would stand {:.0f} units above the lowest ground (max {:.0f}; {} probes)", L.id, exposed, s.maxUnevenUnits, probes);
                Notify(std::format("The ground here is too uneven for the {}. Find flatter ground.", L.name));
                return;
            }

            auto dome = player->PlaceObjectAtMe(def.dome, true);
            if (!dome) {
                Notify("Hearthward: failed to place the lair.");
                return;
            }
            g = State{};
            g.lair = a_idx;
            g.center = RE::NiPoint3{ center.x, center.y, zOrigin + L.domeZ };
            g.radius = domeR;
            g.hold = holdR;
            g.clearRadius = clearR;
            g.heading = heading;
            g.zOrigin = zOrigin;
            dome->SetPosition(g.center);
            dome->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, heading });
            dome->SetScale(L.domeScale);  // force-field sphere: equator just outside the floor outline
            g.domeRef = dome->GetFormID();
            g.worldspace = player->GetWorldspace()->GetFormID();
            g.active = true;
            g.barrierUp = true;
            g.lastUpkeepHours = HoursNow();
            // Clear the footprint first so the new pieces aren't caught by it.
            if (s.clearObjects) {
                // 0.5.1: every placed object whose bounds would intersect the lair (logs, rocks, stumps, bushes,
                // fences, furniture...), not only the named flora/clutter models of 0.3.2.
                // 0.5.2: the whole dome perimeter (dome radius or footprint + margin, whichever is larger), loose items too.
                // Runs once, before any piece is placed; Hearthward's own refs are excluded by ID as well.
                // 0.6.0: the explicit owned set (every ref any lair placed, kept across save/load and re-summons) is
                // built before the clearing and excluded absolutely; the self-test below checks the result.
                Own(g.domeRef);
                const auto keep = OwnedSet();
                g.flora = Ground::ClearObjects(g.center, std::max(g.clearRadius, g.radius) + s.objectClearMarginUnits, g.zOrigin - 512.0f, g.center.z + domeR,
                    s.maxClearObjectUnits, s.clearLooseItems, &keep);
                ClearSelfTest("summon");
            } else {
                g.flora = s.clearFlora ? Ground::ClearFlora(dome.get(), g.clearRadius) : std::vector<RE::FormID>{};
            }
            g.lastGrass = {};
            std::size_t quads = 0, grassGroups = 0;
            if (shape || s.clearGrass) {
                g.terrainStroke = SkyBuild::Terrain::NewStroke();
                g.flatRadius = *std::max_element(L.outline, L.outline + 72) + 16.0f;
                g.groundZ = groundZ;
                g.ramp = s.terrainRampUnits;
                if (shape) {
                    quads = QueueGroundLevel() ? 1 : 0;
                }
                if (s.clearGrass) {
                    grassGroups = SkyBuild::Terrain::PaintGrass(g.worldspace, g.center.x, g.center.y, g.clearRadius, g.terrainStroke, false) ? 1 : 0;
                }
            }

            g.shrine = ShrineFor(a_idx);
            int placed = 0, missing = 0, skipped = 0;
            for (std::uint32_t i = 0; i < L.count; ++i) {
                const auto& it = L.items[i];
                if (!Wanted(it, g_opts[a_idx], g.shrine)) {
                    ++skipped;
                    continue;
                }
                if (PlacePiece(i)) {
                    ++placed;
                } else if (!it.optional) {
                    ++missing;
                } else {
                    ++skipped;
                }
            }
            PlaceShrine();
            PublishGlobals();
            HW::Navmesh::LairRaised(g.objects, g.domeRef, g.center, g.radius, false);  // 0.16.4: navmesh once the pieces have loaded
            logger::info("Summon {}: centre ({:.0f},{:.0f}) floor origin z {:.0f}, dome {:08X} rim z {:.0f} scale {:.3f} (edge {:.0f} above lowest ground, earthwork {:.0f}, {} probes), heading {:.0f}, barrier {:.0f} hold {:.0f} clear {:.0f}; placed {} missing {} not chosen/optional {} flora {}; ground level queued {} grass cleared {} (stroke {})",
                L.id, center.x, center.y, zOrigin, g.domeRef, g.center.z, L.domeScale, exposed, earth, probes, heading * 180.0f / std::numbers::pi_v<float>, g.radius, g.hold,
                g.clearRadius, placed, missing, skipped, g.flora.size(), quads, grassGroups, g.terrainStroke);
            const auto& o = g_opts[a_idx];
            logger::info("Builder options for {}: stations {} decor {} extra lights {} follower beds {} centre shrine {}", L.id, o.stations, o.extras, o.lights, o.beds,
                g.shrine >= 0 ? Layouts::kDeities[g.shrine].key : "none");
            Notify(std::format("The {} rises before you.", L.name));
        }

        RE::NiPoint3 PiecePos(const Layouts::Lair& a_l, const Layouts::Item& a_it)
        {
            auto pos = Local(g.center, g.heading, a_it.x, a_it.y);
            if (a_it.role == Layouts::Role::kStone) {
                float h = g.zOrigin + a_l.domeZ - a_l.lift;
                auto* tes = RE::TES::GetSingleton();
                float lh = 0.0f;
                if (tes && tes->GetLandHeight(RE::NiPoint3{ pos.x, pos.y, g.center.z + 1500.0f }, lh) && std::abs(lh - g.center.z) < 1500.0f) {
                    h = lh;
                }
                pos.z = h + a_it.z;  // standing stones stand on the ground outside the floor
            } else {
                pos.z = g.zOrigin + a_it.z;
            }
            return pos;
        }

        // Place layout item a_item of the standing lair. Returns the ref (0 if it could not be placed).
        RE::FormID PlacePiece(std::uint32_t a_item)
        {
            const auto* def = Current();
            auto*       dome = DomeRef();
            if (!def || !dome) {
                return 0;
            }
            const auto&        L = *def->layout;
            const auto&        it = L.items[a_item];
            const auto         pos = PiecePos(L, it);
            const RE::NiPoint3 angle{ 0.0f, 0.0f, g.heading + it.yaw * std::numbers::pi_v<float> / 180.0f };
            auto*              dh = RE::TESDataHandler::GetSingleton();
            if (it.role == Layouts::Role::kChest) {
                auto* chest = Ref(dh->LookupFormID(kChestRef, kPlugin));
                if (!chest) {
                    return 0;
                }
                DressChest(chest, L, false);
                chest->MoveTo(dome);
                chest->SetPosition(pos);
                chest->SetAngle(angle);
                chest->Disable();
                chest->Enable(false);
                auto* cc = chest->GetParentCell();
                logger::info("Lair Storage moved in ({}): cell {:08X} at ({:.0f},{:.0f},{:.0f})", L.chestModel, cc ? cc->GetFormID() : 0, chest->GetPosition().x,
                    chest->GetPosition().y, chest->GetPosition().z);
                return chest->GetFormID();
            }
            auto*      base = LookupBase(it);
            const bool campfire = IsHearthBase(it) && CampfireBase();
            if (campfire) {
                base = CampfireBase();
            }
            if (!base) {
                if (it.optional) {
                    logger::info("{}: optional {} {:06X} ({}) not loaded; skipped", L.id, it.plugin, it.id, it.editorID);
                } else {
                    logger::warn("{}: {} {:06X} ({}) not found; skipped", L.id, it.plugin, it.id, it.editorID);
                }
                return 0;
            }
            auto ref = dome->PlaceObjectAtMe(base, false);
            if (!ref) {
                return 0;
            }
            ref->SetPosition(campfire ? RE::NiPoint3{ pos.x, pos.y, pos.z - it.z } : pos);  // the campfire stands on the floor
            ref->SetAngle(angle);
            if (it.scale != 1.0f && !campfire) {
                ref->SetScale(it.scale);  // Campfire places its parts for a full-size fire
            }
            if (campfire) {
                g.campfireRef = ref->GetFormID();
                Own(g.campfireRef);
                g.campfireAgeOut = false;
                logger::info("Hearth: {} placed Campfire's interactive campfire {:08X} (Campfire.esm {:06X}) in place of {}", L.id, ref->GetFormID(), kCampfireBase,
                    it.editorID);
            }
            g.objects.push_back(ref->GetFormID());
            Own(ref->GetFormID());
            g.objectItems.push_back(a_item);
            if (it.role == Layouts::Role::kBed) {
                g.bedRef = ref->GetFormID();
            } else if (it.role == Layouts::Role::kCook) {
                g.cookRef = ref->GetFormID();
            }
            return ref->GetFormID();
        }

        const Layouts::Item* PedestalOf(const Layouts::Lair& a_l)
        {
            for (std::size_t i = 0; i < a_l.count; ++i) {
                if (a_l.items[i].role == Layouts::Role::kPedestal) {
                    return &a_l.items[i];
                }
            }
            return nullptr;
        }

        // The centre shrine: a real Divine or Wintersun shrine activator (worship works as anywhere else; the gold
        // prompt is handled by Renzo-Firmament Disable Shrine Cost). On the pedestal, or on the floor in its place.
        void PlaceShrine()
        {
            const auto* def = Current();
            auto*       dome = DomeRef();
            if (!def || !dome || g.shrine < 0) {
                return;
            }
            const auto& L = *def->layout;
            const auto* ped = PedestalOf(L);
            const auto& d = Layouts::kDeities[g.shrine];
            auto*       dh = RE::TESDataHandler::GetSingleton();
            auto*       form = dh ? dh->LookupForm(d.id, d.plugin) : nullptr;
            if (!form || !form->IsBoundObject() || !ped) {
                logger::warn("Centre shrine {} ({} {:06X}) not available", d.key, d.plugin, d.id);
                return;
            }
            float scale = d.scale, z = d.z;
            if (!d.pedestal && d.halfExtent > L.shrineRoom) {
                const float f = L.shrineRoom / d.halfExtent;  // fit the floor space around the centre
                scale *= f;
                z *= f;
            }
            auto ref = dome->PlaceObjectAtMe(static_cast<RE::TESBoundObject*>(form), false);
            if (!ref) {
                return;
            }
            auto pos = Local(g.center, g.heading, ped->x, ped->y);
            pos.z = g.zOrigin + ped->z + z;
            ref->SetPosition(pos);
            ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, g.heading + ped->yaw * std::numbers::pi_v<float> / 180.0f });
            if (scale != 1.0f) {
                ref->SetScale(scale);
            }
            g.objects.push_back(ref->GetFormID());
            Own(ref->GetFormID());
            g.objectItems.push_back(kShrineItem);
            logger::info("Centre shrine: {} ({} {:06X}) {} at scale {:.2f}", d.name, d.plugin, d.id, d.pedestal ? "on the pedestal" : "on the floor", scale);
        }

        void RemoveRef(RE::FormID a_id)
        {
            if (auto* ref = Ref(a_id)) {
                ref->Disable();
                ref->SetDelete(true);
            }
        }

        // Bring the standing lair in line with its options: remove pieces no longer chosen, add newly chosen ones.
        void ApplyOptions()
        {
            const auto* def = Current();
            if (!def || !g.active) {
                return;
            }
            const auto& L = *def->layout;
            const auto& o = g_opts[g.lair];
            if (std::ranges::find(g.objectItems, kNoItem) != g.objectItems.end()) {
                Notify("This lair was raised by an older Hearthward. Pack it up and raise it again to use the builder.");
                PublishGlobals();
                return;
            }
            const auto  want = ShrineFor(g.lair);
            int         added = 0, removed = 0;
            const bool  shrineChanged = want != g.shrine;
            g.shrine = want;
            for (std::size_t k = 0; k < g.objects.size();) {
                const auto item = g.objectItems[k];
                const bool drop = item == kShrineItem ? shrineChanged : (item < L.count && !Wanted(L.items[item], o, g.shrine));
                if (drop) {
                    RemoveRef(g.objects[k]);
                    g.locked.erase(g.objects[k]);
                    g.objects.erase(g.objects.begin() + k);
                    g.objectItems.erase(g.objectItems.begin() + k);
                    ++removed;
                } else {
                    ++k;
                }
            }
            for (std::uint32_t i = 0; i < L.count; ++i) {
                const auto& it = L.items[i];
                if (it.role == Layouts::Role::kChest || !Wanted(it, o, g.shrine) || std::ranges::find(g.objectItems, i) != g.objectItems.end()) {
                    continue;
                }
                added += PlacePiece(i) != 0;
            }
            if (shrineChanged) {
                PlaceShrine();
            }
            PublishGlobals();
            logger::info("Builder: {} now has stations {} decor {} extra lights {} follower beds {} shrine {} ({} added, {} removed)", L.id, o.stations, o.extras, o.lights,
                o.beds, g.shrine >= 0 ? Layouts::kDeities[g.shrine].key : "none", added, removed);
        }

        // A recipe at the lair builder made one of our tokens: record the choice, take the token back, rebuild.
        void OnToken(std::uint32_t a_token, std::int32_t a_count)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (auto* tok = dh ? AsBound(dh->LookupForm(kTokenBase + a_token, kPlugin)) : nullptr; tok && player) {
                player->RemoveItem(tok, a_count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);  // virtual; the count the event reported
            }
            if (!g.active || g.lair < 0) {
                return;
            }
            auto& o = g_opts[g.lair];
            std::string what;
            switch (a_token) {
            case kStationsOn: o.stations = true; what = "Crafting stations set up"; break;
            case kStationsOff: o.stations = false; what = "Crafting stations packed away"; break;
            case kExtrasOn: o.extras = true; what = "Furnishings set out"; break;
            case kExtrasOff: o.extras = false; what = "Furnishings put away"; break;
            case kLightsOn: o.lights = true; what = "Extra lights lit"; break;
            case kLightsOff: o.lights = false; what = "Extra lights snuffed"; break;
            case kBedAdd: o.beds = static_cast<std::uint8_t>(std::min(3, o.beds + 1)); what = std::format("Follower beds: {}", o.beds); break;
            case kBedRemove: o.beds = static_cast<std::uint8_t>(std::max(0, o.beds - 1)); what = std::format("Follower beds: {}", o.beds); break;
            default:
                if (const auto i = static_cast<std::int32_t>(a_token - kFirstShrine); DeityAvailable(i)) {
                    o.shrine = i;
                    what = std::format("The centre shrine now honours {}", Layouts::kDeities[i].key);
                }
                break;
            }
            ApplyOptions();
            if (!what.empty()) {
                Notify(what + ".");
            }
        }

        // Nothing in a lair can be pushed, knocked over or picked up: every piece is a static copy or furniture,
        // and on top of that each piece's collision is switched to keyframed once its 3D exists (shrines and some
        // furniture carry dynamic clutter collision in their meshes).
        // 0.5.2: a placed piece must never stay disabled while its lair stands (whatever disabled it).
        // 0.6.0: the dome keeps the rain and snow out - visual only. The engine draws precipitation as one particle
        // geometry around the camera (Sky::precip, current and fading-out last); while the player stands inside a
        // standing dome both are app-culled every tick, and un-culled the moment they step out, the lair goes, the
        // worldspace changes or the toggle is off. Nothing is written to the weather, the save or any record.
        bool g_weatherCulled{ false };
        // 0.36.5: a crafted ward bubble keeps the rain and snow out too, lair or not. Slots.inl reports every tick whether
        // the player is inside one; a report older than 1.5 s counts as "not inside" (so nothing stays hidden if the camp
        // code stops ticking, e.g. far from the camp or in another worldspace).
        bool              g_bubbleInside{ false };
        clock::time_point g_bubbleSeen{};
        bool              BubbleShelter() { return g_bubbleInside && clock::now() - g_bubbleSeen < std::chrono::milliseconds(1500); }
        void WeatherShield(bool a_on)
        {
            if (!a_on && !g_weatherCulled) {
                return;
            }
            auto* sky = RE::Sky::GetSingleton();
            auto* precip = sky ? sky->precip : nullptr;
            if (precip) {
                for (auto* geo : { precip->currentPrecip.get(), precip->lastPrecip.get() }) {
                    if (geo && geo->GetAppCulled() != a_on) {
                        geo->SetAppCulled(a_on);
                    }
                }
            }
            if (a_on != g_weatherCulled) {
                g_weatherCulled = a_on;
                logger::info("Weather shield: {}", a_on ? "inside a dome or ward bubble, rain and snow hidden" : "off, rain and snow shown again");
            }
        }

        void KeepPiecesEnabled()
        {
            for (const auto id : g.objects) {
                if (auto* ref = Ref(id); ref && id != g.campfireRef && ref->IsDisabled() && !ref->IsDeleted()) {  // Campfire runs its own fire
                    ref->Enable(false);
                    logger::warn("Piece {:08X} was disabled while the lair stands; enabled it again", id);
                }
            }
        }

        void LockPieces()
        {
            if (!Settings::Get().lockObjects) {
                return;
            }
            int now = 0;
            for (const auto id : g.objects) {
                auto* ref = Ref(id);
                auto* obj = ref ? ref->Get3D() : nullptr;
                if (!obj) {
                    continue;
                }
                auto& seen = g.locked[id];
                if (seen == obj) {
                    continue;
                }
                seen = obj;
                ref->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
                ++now;
            }
            if (now && Settings::Get().verboseLog) {
                logger::info("Lock: keyframed {} pieces", now);
            }
        }

        // 0.16.1: the dome is Hearthward's own mesh (meshes\Renzo\Hearthward\HearthwardDome.nif, tools/art/dome.py): four
        // additive effect layers (hex shell with a fresnel rim, aurora curtains, rune band, rune ring) with white textures,
        // so the per-lair colour in the material IS the colour. The DLL tints each layer, scrolls its UVs, fades the dome in
        // when the lair rises and out when it is dismissed, and flashes it when the barrier holds something back.
        // No Tentapalooza or other third-party art; nothing casts light or shadow.
        struct FxLayer
        {
            RE::BSEffectShaderMaterial* mat{ nullptr };
            float                       scale{ 1.0f };   // the layer's own glow (baseColorScale from the mesh)
            float                       scroll{ 0.0f };  // U offset per second
            float                       flashGain{ 1.0f };
        };
        struct DomeFx
        {
            RE::FormID           ref{ 0 };
            RE::NiAVObject*      obj{ nullptr };
            std::vector<FxLayer> layers;
            clock::time_point    born{};        // fade-in start
            clock::time_point    dying{};       // fade-out start (dismissed domes)
            bool                 fadingOut{ false };
            float                r{ 1.0f }, gr{ 1.0f }, b{ 1.0f };  // 0.17.0: the colour shown (own or customised)
        };
        struct DomeColour
        {
            bool  use{ false };
            float r{ 1.0f }, g{ 1.0f }, b{ 1.0f };
        };
        std::unordered_map<std::string, DomeColour> g_domeColour;  // 0.17.0 customization, by lair id
        DomeFx            g_fx;                 // the standing dome
        std::vector<DomeFx> g_fxOut;            // dismissed domes fading out before they are deleted
        float             g_fxFlash{ 0.0f };    // 0..1 target, decays: the barrier held something back
        float             g_fxShown{ 0.0f };    // 0.24.0: the eased value the layers use (no per-tick strobe)
        clock::time_point g_fxLast{};
        constexpr float   kFadeIn = 2.2f, kFadeOut = 1.4f;

        bool CollectFx(DomeFx& a_fx, RE::TESObjectREFR* a_dome, const Layouts::Lair& L)
        {
            auto* obj = a_dome ? a_dome->Get3D() : nullptr;
            if (!obj) {
                return false;
            }
            if (obj == a_fx.obj) {
                return true;
            }
            a_fx.obj = obj;
            a_fx.layers.clear();
            RE::BSVisit::TraverseScenegraphGeometries(obj, [&](RE::BSGeometry* a_geom) {
                auto* prop = a_geom->GetGeometryRuntimeData().shaderProperty.get();
                auto* eff = prop ? netimmerse_cast<RE::BSEffectShaderProperty*>(prop) : nullptr;
                if (!eff || !eff->material) {
                    return RE::BSVisit::BSVisitControl::kContinue;
                }
                eff->SetMaterial(eff->material, true);  // this reference's own copy
                auto*             mat = static_cast<RE::BSEffectShaderMaterial*>(eff->material);
                const std::string name = a_geom->name.c_str();
                FxLayer           l{ mat, mat->baseColorScale, 0.0f, 1.0f };
                if (name == "HW_DomeShell" || name == "HW_DomeShellIn") {  // 0.26.1: outward and inward hex layers scroll together
                    l.scroll = 0.004f, l.flashGain = 1.0f;
                } else if (name == "HW_DomeAurora") {
                    l.scroll = -0.012f, l.flashGain = 0.7f;
                } else if (name == "HW_DomeRunes") {
                    l.scroll = 0.003f, l.flashGain = 0.5f;
                } else if (name == "HW_DomeRing") {
                    l.scroll = -0.003f, l.flashGain = 0.35f;
                }
                mat->baseColor.red = L.domeR;
                mat->baseColor.green = L.domeG;
                mat->baseColor.blue = L.domeB;
                mat->baseColor.alpha = 0.0f;  // the fade brings it up
                a_fx.layers.push_back(l);
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            logger::info("Dome: {} effect layers on {:08X}, colour ({:.2f},{:.2f},{:.2f}), scale {:.3f}", a_fx.layers.size(), a_dome->GetFormID(), L.domeR, L.domeG,
                L.domeB, a_dome->GetScale());
            return true;
        }

        void AnimateFx(DomeFx& a_fx, float a_alpha, float a_flash, float a_t, float a_glow = 1.0f)
        {
            const float breathe = 0.96f + 0.04f * std::sin(a_t * 0.7f);  // 0.24.0: slower, shallower
            for (auto& l : a_fx.layers) {
                l.mat->texCoordOffset[0].x = std::fmod(l.scroll * a_t, 1.0f);
                l.mat->baseColor.red = a_fx.r;  // 0.17.0: customised colour
                l.mat->baseColor.green = a_fx.gr;
                l.mat->baseColor.blue = a_fx.b;
                l.mat->baseColor.alpha = std::clamp(a_alpha * breathe, 0.0f, 1.0f);
                l.mat->baseColorScale = l.scale * a_glow * (1.0f + l.flashGain * a_flash);  // 0.17.0: a_glow = brighter at night
            }
        }

        // Every frame (cheap: four materials). Fade-ins, fade-outs, scrolling and the flash.
        void DomeFxTick()
        {
            const auto  now = clock::now();
            const float dt = g_fxLast.time_since_epoch().count() ? std::min(std::chrono::duration<float>(now - g_fxLast).count(), 0.25f) : 0.0f;
            g_fxLast = now;
            g_fxFlash = std::max(0.0f, g_fxFlash - dt * 0.8f);
            g_fxShown += (g_fxFlash - g_fxShown) * std::min(1.0f, dt * 5.0f);  // 0.24.0: ease in and out
            static const auto t0 = now;
            const float       t = std::chrono::duration<float>(now - t0).count();
            const auto*       def = Current();
            if (g.active && g.domeRef && def) {
                if (g_fx.ref != g.domeRef) {
                    g_fx = DomeFx{ g.domeRef };
                    g_fx.born = now;
                }
                auto* dome = DomeRef();
                if (dome && !dome->IsDisabled() && CollectFx(g_fx, dome, *def->layout)) {
                    const float in = std::clamp(std::chrono::duration<float>(now - g_fx.born).count() / kFadeIn, 0.0f, 1.0f);
                    const auto& L = *def->layout;
                    const auto  it = g_domeColour.find(L.id);
                    const bool  own = it == g_domeColour.end() || !it->second.use;
                    g_fx.r = own ? L.domeR : it->second.r;
                    g_fx.gr = own ? L.domeG : it->second.g;
                    g_fx.b = own ? L.domeB : it->second.b;
                    AnimateFx(g_fx, in * in * (3.0f - 2.0f * in), g_fxShown, t, DayNight::DomeGain());
                } else {
                    g_fx.obj = nullptr;     // disabled (ward broken) or not loaded: fade in again when it comes back
                    g_fx.born = now;
                }
            }
            std::erase_if(g_fxOut, [&](DomeFx& f) {
                auto*       dome = Ref(f.ref);
                const float k = std::chrono::duration<float>(now - f.dying).count() / kFadeOut;
                if (!dome || k >= 1.0f || !dome->Get3D() || dome->Get3D() != f.obj) {
                    if (dome) {
                        dome->Disable();
                        dome->SetDelete(true);
                    }
                    return true;
                }
                AnimateFx(f, (1.0f - k) * (1.0f - k), 0.0f, t);
                return false;
            });
        }

        // Dismiss: a loaded dome fades out first (then is deleted); an unloaded one goes at once.
        void RetireDome(RE::TESObjectREFR* a_dome)
        {
            if (!a_dome) {
                return;
            }
            if (g_fx.ref == a_dome->GetFormID() && g_fx.obj && a_dome->Get3D() == g_fx.obj && !a_dome->IsDisabled()) {
                g_fx.dying = clock::now();
                g_fx.fadingOut = true;
                g_fxOut.push_back(std::move(g_fx));
                g_fx = DomeFx{};
                return;
            }
            a_dome->Disable();
            a_dome->SetDelete(true);
        }

        void FlashDome() { g_fxFlash = std::max(g_fxFlash, 0.6f); }  // 0.24.0: was 1.0 reset every push tick = strobe

        void RemovePlaced(const std::vector<RE::FormID>& a_objects)
        {
            auto* camp = CampfireBase();
            for (const auto id : a_objects) {
                if (auto* ref = Ref(id)) {
                    if (camp && ref->GetBaseObject() == camp && !ref->IsDisabled()) {
                        if (CampfireTakeDown(ref)) {
                            g_campfireCleanup.push_back({ id, clock::now() + 5s });  // it deletes itself; check in 5 s
                            logger::info("Hearth: asked Campfire to take down campfire {:08X}", id);
                            continue;
                        }
                        logger::warn("Hearth: Campfire take-down of {:08X} could not be called; removing it directly", id);
                    }
                    ref->Disable();
                    ref->SetDelete(true);
                }
            }
        }

        void CampfireUpkeep()
        {
            const auto now = clock::now();
            std::erase_if(g_campfireCleanup, [&](const PendingDelete& p) {
                if (now < p.at) {
                    return false;
                }
                if (auto* ref = Ref(p.id); ref && !ref->IsDeleted()) {
                    ref->Disable();
                    ref->SetDelete(true);
                    logger::info("Hearth: campfire {:08X} was still there after its take-down; removed", p.id);
                }
                return true;
            });
            if (!g.active || now - g.lastCampfireCheck < 5s) {
                return;
            }
            g.lastCampfireCheck = now;
            const auto* def = Current();
            auto*       camp = CampfireBase();
            if (!def || !camp) {
                return;
            }
            if (!g.campfireRef) {  // after a load: find it among the placed pieces
                for (std::size_t k = 0; k < g.objects.size() && k < g.objectItems.size(); ++k) {
                    if (g.objectItems[k] < def->layout->count && IsHearthBase(def->layout->items[g.objectItems[k]])) {
                        g.campfireRef = g.objects[k];
                        g.campfireAgeOut = false;
                    }
                }
            }
            auto* ref = g.campfireRef ? Ref(g.campfireRef) : nullptr;
            if (ref && !ref->IsDeleted() && !ref->IsDisabled()) {
                if (!g.campfireAgeOut && DisableCampfireAgeOut(ref)) {
                    g.campfireAgeOut = true;
                    logger::info("Hearth: campfire {:08X} will not age out", ref->GetFormID());
                }
                return;
            }
            // Gone (aged out before the switch took, or removed by Campfire): put a fresh one back.
            for (std::size_t k = 0; k < g.objects.size() && k < g.objectItems.size(); ++k) {
                if (g.objects[k] == g.campfireRef) {
                    const auto item = g.objectItems[k];
                    g.objects.erase(g.objects.begin() + static_cast<std::ptrdiff_t>(k));
                    g.objectItems.erase(g.objectItems.begin() + static_cast<std::ptrdiff_t>(k));
                    g.campfireRef = 0;
                    if (PlacePiece(item)) {
                        logger::info("Hearth: the lair campfire was gone; placed a new one");
                    }
                    break;
                }
            }
        }

        void StowChest()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* chest = Ref(dh->LookupFormID(kChestRef, kPlugin));
            auto* marker = Ref(dh->LookupFormID(kHoldMarker, kPlugin));
            if (chest && marker) {
                chest->MoveTo(marker);
            }
        }

        void Dismiss(bool a_quiet = false)
        {
            const auto* def = Current();
            // Everything goes back the way it was: pieces, flora, grass, ground (heights, render, collision).
            RemovePlaced(g.objects);
            Arrange::OwnerGone(g.center, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 100.0f);  // 0.28.0: built pieces into the stash
            StowChest();
            RetireDome(DomeRef());  // 0.16.1: fades out, then deleted
            ClearSelfTest("dismiss");
            for (const auto id : Ground::RestoreFlora(g.flora)) {
                gp.pendingEnable.push_back(id);
            }
            std::erase_if(gp.owned, [](RE::FormID a_id) { auto* r = Ref(a_id); return !r || r->IsDeleted(); });  // removed pieces; kept: anything still there
            Ground::CullGrass(g.center, g.clearRadius, true);  // instances sunk by 0.1.x/0.2.x builds, if any
            bool grass = false;
            if (g.terrainStroke) {
                // SkyBuild port: take this lair's stroke out of every edited cell (loaded cells are rebuilt, the
                // rest are updated in place; cells left unedited go back to the game's own landscape).
                SkyBuild::Terrain::QueueRestore(g.terrainStroke);
                grass = SkyBuild::Terrain::PaintGrass(g.worldspace, g.center.x, g.center.y, g.clearRadius, g.terrainStroke, true);
            }
            HW::Navmesh::LairDismissed();  // 0.16.4: put the cell's own navmesh back once the ground is restored
            logger::info("Dismiss {}: removed {} pieces, restored {} flora, grass {}, ground restore queued for stroke {} ({})", def ? def->layout->id : "?", g.objects.size(),
                g.flora.size(), grass, g.terrainStroke, SkyBuild::Terrain::Summary());
            const auto broken = g.brokenUntil;
            g = State{};
            g.brokenUntil = broken;
            PublishGlobals();
            g.lastToggle = clock::now();
            gp.dismissedAtHours = HoursNow();
            if (!a_quiet) {
                Notify(def ? std::format("The {} folds away. Lair Storage keeps your things.", def->layout->name) : "Your lair folds away.");
            }
        }

        void Toggle(std::int32_t a_idx)
        {
            const auto now = clock::now();
            if (now - g.lastToggle < 1s) {
                return;
            }
            g.lastToggle = now;
            if (g.active) {
                Dismiss();
            } else {
                Summon(a_idx);
            }
        }

        void ApplyBuff(const Def& a_def)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !a_def.buff) {
                return;
            }
            Sites::CarrySleepBuffs(a_def.buff->GetFormID());  // 0.26.0: earlier blessings stay (up to iSleepBuffStack)
            for (const auto& d : g_defs) {
                if (d.buff && player->HasSpell(d.buff) && !Sites::SleepStackHolds(d.buff->GetFormID())) {
                    player->RemoveSpell(d.buff);
                }
            }
            Bundles::ClearSleepBuff();  // 0.7.0: one Hearthward after-sleep buff at a time (0.26.0: the carried ones stay)
            player->AddSpell(a_def.buff);
            gp.buffSpell = a_def.buff->GetFormID();
            gp.buffExpiresHours = HoursNow() + Settings::Get().buffDurationHours;
            logger::info("Blessing applied: {} ({:08X}) from the {}, has it {}, expires at {:.2f} h", a_def.layout->buffName, gp.buffSpell, a_def.layout->name,
                player->HasSpell(a_def.buff), gp.buffExpiresHours);
            Notify(std::format("{}: you wake rested in the {} ({:.0f} hours).", a_def.layout->buffName, a_def.layout->name, Settings::Get().buffDurationHours));
        }

        void CheckBuffExpiry()
        {
            if (!gp.buffSpell || HoursNow() < gp.buffExpiresHours) {
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* spell = RE::TESForm::LookupByID<RE::SpellItem>(gp.buffSpell);
            if (player && spell && player->HasSpell(spell)) {
                player->RemoveSpell(spell);
                Notify(std::format("{} has faded.", spell->GetName()));
            }
            gp.buffSpell = 0;
        }

        void Upkeep(RE::PlayerCharacter* a_player)
        {
            auto& s = Settings::Get();
            const float now = HoursNow();
            const float hours = now - g.lastUpkeepHours;
            if (hours < 1.0f) {
                return;
            }
            const int whole = static_cast<int>(hours);
            g.lastUpkeepHours += static_cast<float>(whole);
            if (!s.upkeep || g.playerInside) {
                return;
            }
            auto*       av = a_player->AsActorValueOwner();
            const float maxM = av->GetPermanentActorValue(RE::ActorValue::kMagicka);
            const float floor = maxM * s.upkeepFloorPercent / 100.0f;
            const float cur = av->GetActorValue(RE::ActorValue::kMagicka);
            const float want = maxM * s.upkeepPercentPerHour / 100.0f * static_cast<float>(whole);
            const float take = std::min(want, std::max(0.0f, cur - floor));
            if (take > 0.0f) {
                av->DamageActorValue(RE::ActorValue::kMagicka, take);
                if (s.verboseLog) {
                    logger::info("Upkeep: {} game hour(s) away, -{:.1f} Magicka (floor {:.0f})", whole, take, floor);
                }
            }
        }

        void Collapse(RE::Actor* a_cause, RE::Actor* a_target)
        {
            const auto cd = Settings::Get().brokenCooldownSeconds;
            g.barrierUp = false;
            g.brokenUntil = clock::now() + std::chrono::milliseconds(static_cast<std::int64_t>(cd * 1000.0f));
            if (auto* dome = DomeRef()) {
                dome->Disable();
            }
            logger::info("Sanctuary Pact broken: {} hit {} from inside; cooldown {}s",
                a_cause ? a_cause->GetName() : "?", a_target ? a_target->GetName() : "?", cd);
            const auto secs = static_cast<int>(cd);
            Notify(std::format("Hearth Broken: violence from within shattered the ward ({}:{:02}).", secs / 60, secs % 60));
        }

        void Pushback(RE::PlayerCharacter* a_player)
        {
            const float hold = g.hold;
            int         pushed = 0;
            auto*       pl = RE::ProcessLists::GetSingleton();
            if (!pl) {
                return;
            }
            pl->ForEachHighActor([&](RE::Actor* a) {
                if (!a || a->IsInRagdollState() || !IsHostile(a, a_player)) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                const auto pos = a->GetPosition();
                const float d = Dist2D(pos, g.center);
                if (d >= hold) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                float nx = 1.0f, ny = 0.0f;
                if (d > 1.0f) {
                    nx = (pos.x - g.center.x) / d;
                    ny = (pos.y - g.center.y) / d;
                }
                a->SetPosition(RE::NiPoint3{ g.center.x + nx * hold, g.center.y + ny * hold, pos.z }, true);
                ++pushed;
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (pushed) {
                FlashDome();  // 0.16.1: the ward ripples where it holds them
            }
            if (pushed && Settings::Get().verboseLog && clock::now() - g.lastPushLog > 2s) {
                g.lastPushLog = clock::now();
                logger::info("Barrier: held {} hostile(s) at {:.0f} units", pushed, hold);
            }
        }

        void Projectiles(RE::PlayerCharacter* a_player)
        {
            auto& s = Settings::Get();
            auto* tes = RE::TES::GetSingleton();
            auto* dome = DomeRef();
            if (!tes || !dome || (!s.projectileShield && !s.sanctuaryPact)) {
                return;
            }
            // Collect first, act after: killing a projectile can change the cell's reference set.
            std::vector<RE::NiPointer<RE::TESObjectREFR>> found;
            tes->ForEachReferenceInRange(dome, g.radius + 3000.0f, [&](RE::TESObjectREFR* ref) {
                if (ref) {
                    const auto t = static_cast<std::uint32_t>(ref->GetFormType());
                    if (t >= static_cast<std::uint32_t>(RE::FormType::ProjectileMissile) && t <= static_cast<std::uint32_t>(RE::FormType::ProjectileBarrier)) {
                        found.emplace_back(ref);
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            for (auto& ref : found) {
                auto* proj = static_cast<RE::Projectile*>(ref.get());
                auto& rd = proj->GetProjectileRuntimeData();
                if (rd.flags.any(RE::Projectile::Flags::kDestroyed)) {
                    continue;
                }
                auto shooterRef = rd.shooter.get();
                auto* shooter = shooterRef ? shooterRef->As<RE::Actor>() : nullptr;
                if (!shooter) {
                    continue;
                }
                const float dProj = proj->GetPosition().GetDistance(g.center);
                const bool  shooterInside = Dist2D(shooter->GetPosition(), g.center) < g.radius;
                if (s.projectileShield && !shooterInside && dProj < g.radius && IsHostile(shooter, a_player)) {
                    proj->Kill();
                    FlashDome();
                    if (s.verboseLog) {
                        logger::info("Barrier: stopped incoming projectile {:08X} from {}", proj->GetFormID(), shooter->GetName());
                    }
                } else if (s.sanctuaryPact && shooterInside && IsAlly(shooter, a_player) && dProj >= g.radius - 50.0f) {
                    const bool harmless = rd.spell && !rd.spell->IsHostile() && !rd.weaponSource && !rd.ammoSource;
                    if (!harmless) {
                        proj->Kill();
                        logger::info("Sanctuary Pact: outgoing projectile {:08X} from {} fizzled", proj->GetFormID(), shooter->GetName());
                        if (!g.pactWarned) {
                            g.pactWarned = true;
                            Notify("Sanctuary Pact: your attack fizzles at the ward.");
                        }
                    }
                }
            }
        }

        // 0.20.0 school abilities, once a second while the lair stands and its ward is up.
        //   Destruction (Forge ward): hostiles held at the ward's edge burn (fire damage over time).
        //   Illusion (Veil): while you are inside, hostiles further than 20 m from the hollow lose track of you.
        void LairAbilities(RE::PlayerCharacter* a_player)
        {
            const auto* def = Current();
            auto*       pl = RE::ProcessLists::GetSingleton();
            if (!def || !pl || !g.barrierUp) {
                return;
            }
            const std::string_view id = def->layout->id;
            if (id == "Destruction") {
                constexpr float kBurn = 6.0f;  // Health per second
                const float     reach = g.hold + 300.0f;
                int             burned = 0;
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && IsHostile(a, a_player) && Dist2D(a->GetPosition(), g.center) < reach) {
                        a->AsActorValueOwner()->DamageActorValue(RE::ActorValue::kHealth, kBurn);
                        ++burned;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
                if (burned && Settings::Get().verboseLog) {
                    logger::info("Forge ward: {} hostile(s) burned", burned);
                }
            } else if (id == "Illusion" && g.playerInside) {
                constexpr float kVeil = 1400.0f;  // 20 m
                int             lost = 0;
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && a->IsInCombat() && IsHostile(a, a_player) && Dist2D(a->GetPosition(), g.center) > kVeil) {
                        a->StopCombat();
                        ++lost;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
                if (lost) {
                    if (clock::now() - g.lastVeilNote > 30s) {
                        g.lastVeilNote = clock::now();
                        Notify("The veil hides you: they lose your trail.");
                    }
                    if (Settings::Get().verboseLog) {
                        logger::info("Veil: {} hostile(s) lost track of you", lost);
                    }
                }
            }
        }

        void CleanupLegacy()
        {
            if (!g_legacy) {
                return;
            }
            for (const auto id : Ground::RestoreFlora(g_legacy->flora)) {
                gp.pendingEnable.push_back(id);
            }
            Ground::CullGrass(g_legacy->center, g_legacy->clearRadius, true);
            if (auto* dome = Ref(g_legacy->domeRef)) {
                dome->Disable();
                dome->SetDelete(true);
            }
            logger::info("Cleaned up the old M0 test lair from this save (flora {})", g_legacy->flora.size());
            g_legacy.reset();
        }

        // 0.16.3: lair floors are raised 64 units with access stairs, but a summoned lair has no navmesh (Skyrim cannot
        // build one at runtime, and a pre-made one cannot follow a lair placed anywhere). Followers path on the world's
        // navmesh under the floor, so one can end up pressed against the floor's side instead of taking the stairs.
        // While you stand up on the floor, an ally (teammate or your summon, not a mount) that has stayed on the ground
        // below it, inside the barrier and out of combat, for 6 seconds is moved to the top of the stairs: the same kind
        // of catch-up move the game makes for followers left behind. Hostiles never need it (the barrier holds them out).
        void FollowerAssist(RE::PlayerCharacter* a_player, clock::time_point a_now)
        {
            static std::unordered_map<RE::FormID, std::pair<clock::time_point, float>> stuck;
            const auto* def = Current();
            if (!def || !def->layout || !Settings::Get().lairFollowerAssist) {
                stuck.clear();
                return;
            }
            const auto& L = *def->layout;
            const auto  idx = static_cast<std::size_t>(&L - Layouts::kLairs);
            if (idx >= std::size(Layouts::kLairLanding)) {
                return;
            }
            const auto  pp = a_player->GetPosition();
            const float floorTop = g.zOrigin;  // the main floor level (lair-local z 0)
            if (Dist2D(pp, g.center) >= g.radius || pp.z < floorTop - 40.0f) {
                stuck.clear();
                return;
            }
            const auto landing = Local(g.center, g.heading, Layouts::kLairLanding[idx][0], Layouts::kLairLanding[idx][1]);
            std::unordered_map<RE::FormID, std::pair<clock::time_point, float>> next;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (!a || a == a_player || a->IsDead() || a->IsInCombat() || a->IsAMount() || !IsAlly(a, a_player)) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    const auto ap = a->GetPosition();
                    if (Dist2D(ap, g.center) >= g.radius || ap.z > floorTop - 48.0f || ap.z < floorTop - 600.0f || Dist2D(ap, pp) < 150.0f) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    const auto id = a->GetFormID();
                    const auto it = stuck.find(id);
                    if (it == stuck.end() || std::abs(ap.z - it->second.second) > 24.0f) {
                        next[id] = { a_now, ap.z };  // just arrived below, or climbing: start (again)
                    } else if (a_now - it->second.first >= (HW::Navmesh::Installed() ? 15s : 6s)) {
                        // 0.16.4: with the lair's navmesh in place followers walk up on their own; this stays as the fallback
                        a->SetPosition(RE::NiPoint3{ landing.x, landing.y, floorTop + 8.0f }, true);
                        logger::info("Lair {}: follower {:08X} '{}' was stuck {:.0f} below the floor for {} s (navmesh {}); moved to the top of the stairs", L.id, id,
                            a->GetDisplayFullName(), floorTop - ap.z, HW::Navmesh::Installed() ? 15 : 6, HW::Navmesh::Installed() ? "installed" : "not installed");
                    } else {
                        next[id] = it->second;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            stuck = std::move(next);
        }

        void Tick()
        {
            DrainQueue();
            CheckBuffExpiry();
            Unlocks::Tick();
            Blessings::Tick();
            CampfireUpkeep();
            Bundles::Tick();  // 0.7.0 camp bundles
            Sites::Tick();    // 0.10.0 Site Ledgers (lairs and camps; before the no-lair return)
            Arrange::Tick(RE::PlayerCharacter::GetSingleton());  // 0.27.0 arrange mode
            if (!gp.pendingEnable.empty()) {
                static clock::time_point lastPending{};
                if (const auto t = clock::now(); t - lastPending >= 2s) {
                    lastPending = t;
                    auto later = Ground::RestoreFlora(gp.pendingEnable, true);
                    if (later.size() != gp.pendingEnable.size()) {
                        gp.pendingEnable = std::move(later);
                    }
                }
            }
            DomeFxTick();  // 0.16.1: dome fade-in/out, scrolling and flash (runs for fading domes after dismiss too)
            if (!g.active) {
                WeatherShield(BubbleShelter() && Settings::Get().domeBlocksWeather);  // 0.36.5: a ward bubble without a lair
                return;
            }
            auto& s = Settings::Get();
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            Upkeep(player);
            auto* ws = player->GetWorldspace();
            if (!ws || ws->GetFormID() != g.worldspace) {
                g.playerInside = false;
                WeatherShield(BubbleShelter() && s.domeBlocksWeather);
                return;
            }
            const auto now = clock::now();

            if (!g.barrierUp && now >= g.brokenUntil && !AnyHostileWithin(g.center, g.hold)) {
                g.barrierUp = true;
                g.pactWarned = false;
                if (auto* dome = DomeRef()) {
                    dome->Enable(false);
                }
                Notify("The hearth-ward rekindles.");
            }

            const float dPlayer = Dist2D(player->GetPosition(), g.center);
            const bool  inside = dPlayer < g.radius;
            if (s.instantWarmth && inside) {
                if (!g.playerInside) {
                    Warmth::Restore(true);
                    g.lastWarm = now;
                    Notify("Kindled Haven: warmth surrounds you.");
                } else if (now - g.lastWarm >= std::chrono::milliseconds(static_cast<std::int64_t>(s.warmthTopUpSeconds * 1000.0f))) {
                    Warmth::Restore(false);
                    g.lastWarm = now;
                }
            }
            g.playerInside = inside;
            WeatherShield((inside || BubbleShelter()) && s.domeBlocksWeather);

            if (now - g.lastSlow >= 1s) {
                g.lastSlow = now;
                KeepPiecesEnabled();
                LockPieces();
                FollowerAssist(player, now);
                LairAbilities(player);  // 0.20.0
                (void)dPlayer;  // 0.5.0: SkyBuild's terrain update rebuilds edited cells as they stream in
            }

            if (g.barrierUp) {
                Pushback(player);
                Projectiles(player);
            }
        }

        struct PlayerUpdate
        {
            static void thunk(RE::PlayerCharacter* a_this, float a_delta)
            {
                func(a_this, a_delta);
                SkyBuild::Terrain::Update(a_this);
                HW::Navmesh::Update();  // 0.16.4
                Tick();
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };

        struct Sinks :
            RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
            RE::BSTEventSink<RE::TESHitEvent>,
            RE::BSTEventSink<RE::TESSleepStartEvent>,
            RE::BSTEventSink<RE::TESSleepStopEvent>,
            RE::BSTEventSink<RE::TESContainerChangedEvent>
        {
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
            {
                if (!a_event || !a_event->caster || a_event->caster.get() != RE::PlayerCharacter::GetSingleton()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                for (std::int32_t i = 0; i < static_cast<std::int32_t>(g_defs.size()); ++i) {
                    if (g_defs[i].effect && a_event->magicEffect == g_defs[i].effect->GetFormID()) {
                        QueueMain([i] { Toggle(i); });
                        break;
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // 0.1.x queued this work to the next PlayerCharacter::Update, which doesn't run while you sleep:
            // start and stop were both evaluated after waking, so every sleep measured 0 hours. The clock and the
            // in-lair check are read here, when the event fires; only the spell change is queued.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent* a_event, RE::BSTEventSource<RE::TESSleepStartEvent>*) override
            {
                auto*       player = RE::PlayerCharacter::GetSingleton();
                const float now = HoursNow();
                const float dist = (g.active && player) ? Dist2D(player->GetPosition(), g.center) : -1.0f;
                auto*       bed = Ref(g.bedRef);
                const float bedDist = (bed && player) ? player->GetPosition().GetDistance(bed->GetPosition()) : -1.0f;
                gp.sleepInLair = g.active && player && dist >= 0.0f && dist < g.radius;
                gp.sleepStartHours = now;
                gp.sleepLair = gp.sleepInLair ? g.lair : -1;
                CampingXP::OnSleepStart();
                logger::info("Sleep start at {:.2f} h (event {:.2f}->{:.2f} days): lair {} active {}, {:.0f} units from centre (barrier {:.0f}), {:.0f} from the lair bed -> {}",
                    now, a_event ? a_event->startTime : 0.0f, a_event ? a_event->endTime : 0.0f, g.lair, g.active, dist, g.radius, bedDist,
                    gp.sleepInLair ? "counts for the blessing" : "outside any lair, no blessing");
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent* a_event, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                const bool  interrupted = a_event && a_event->interrupted;
                const float now = HoursNow();
                const float slept = now - gp.sleepStartHours;
                const float need = Settings::Get().sleepMinHours;
                logger::info("Sleep stop at {:.2f} h: slept {:.2f} h (need {:.1f}), interrupted {}, in lair {} ({})", now, slept, need, interrupted, gp.sleepInLair, gp.sleepLair);
                if (!gp.sleepInLair) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                gp.sleepInLair = false;
                const auto lair = gp.sleepLair;
                if (lair < 0 || lair >= static_cast<std::int32_t>(g_defs.size())) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                CampingXP::OnShelterSleepStop(g_defs[lair].layout->name);  // 0.7.1: Campfire Camping XP, any length of sleep
                if (slept + 0.05f >= need) {
                    QueueMain([lair] { ApplyBuff(g_defs[lair]); });
                } else {
                    QueueMain([slept, need, lair] {
                        Notify(std::format("You slept {:.1f} hours. Sleep at least {:.0f} inside the {} for {}.", slept, need, g_defs[lair].layout->name, g_defs[lair].layout->buffName));
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // Lair builder: a recipe crafted one of our tokens into the player's inventory.
            RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
            {
                if (!a_event || a_event->newContainer != 0x14 || a_event->itemCount <= 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                static const RE::FormID first = [] {
                    auto* dh = RE::TESDataHandler::GetSingleton();
                    return dh ? dh->LookupFormID(kTokenBase, kPlugin) : 0;
                }();
                if (!first || a_event->baseObj < first || a_event->baseObj >= first + kFirstShrine + std::size(Layouts::kDeities)) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const auto token = a_event->baseObj - first;
                logger::info("Builder: token {} ({:08X}) crafted", token, a_event->baseObj);
                const auto count = a_event->itemCount;
                QueueMain([token, count] { OnToken(token, count); });
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                if (!a_event || !a_event->cause || !a_event->target || !Settings::Get().sanctuaryPact) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                RE::NiPointer<RE::TESObjectREFR> cause = a_event->cause;
                RE::NiPointer<RE::TESObjectREFR> target = a_event->target;
                QueueMain([cause, target] {
                    if (!g.active || !g.barrierUp) {
                        return;
                    }
                    auto* player = RE::PlayerCharacter::GetSingleton();
                    auto* c = cause->As<RE::Actor>();
                    auto* t = target->As<RE::Actor>();
                    if (!c || !t || !IsAlly(c, player) || IsAlly(t, player)) {
                        return;
                    }
                    auto       tgt = t->GetActorRuntimeData().currentCombatTarget.get();
                    const bool hostileTarget = t->IsHostileToActor(player) || (tgt && IsAlly(tgt.get(), player));
                    if (hostileTarget && Dist2D(c->GetPosition(), g.center) < g.radius) {
                        Collapse(c, t);
                    }
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // ---- co-save ----
        constexpr std::uint32_t kRecordLair = 'HWL1';
        constexpr std::uint32_t kRecordPersist = 'HWP1';
        constexpr std::uint32_t kRecordM0 = 'HWM0';
        constexpr std::uint32_t kRecordOptions = 'HWO1';
        constexpr std::uint32_t kRecordGround = 'HWG1';
        constexpr std::uint32_t kRecordOwned = 'HWOR';  // 0.6.0: the lair-owned ref set
        constexpr std::uint32_t kRecordPending = 'HWE1';  // 0.5.1: cleared refs waiting to be re-enabled  // 0.5.0: stroke + footprint of the standing lair's ground edit
        constexpr std::uint32_t kVersion = 1;
        constexpr std::uint32_t kLairVersion = 2;  // 0.3.0: + heading, floor origin, centre shrine, item index per piece

        void WriteIds(SKSE::SerializationInterface* a_intfc, const std::vector<RE::FormID>& a_ids)
        {
            const auto n = static_cast<std::uint32_t>(a_ids.size());
            a_intfc->WriteRecordData(n);
            for (const auto id : a_ids) {
                a_intfc->WriteRecordData(id);
            }
        }
        std::vector<RE::FormID> ReadIds(SKSE::SerializationInterface* a_intfc)
        {
            std::vector<RE::FormID> out;
            std::uint32_t           n = 0;
            a_intfc->ReadRecordData(n);
            for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                RE::FormID id = 0, nid = 0;
                a_intfc->ReadRecordData(id);
                if (a_intfc->ResolveFormID(id, nid)) {
                    out.push_back(nid);
                }
            }
            return out;
        }
        RE::FormID ResolveId(SKSE::SerializationInterface* a_intfc, RE::FormID a_id)
        {
            RE::FormID nid = 0;
            return (a_id && a_intfc->ResolveFormID(a_id, nid)) ? nid : 0;
        }

        void OnSave(SKSE::SerializationInterface* a_intfc)
        {
            for (auto& f : g_fxOut) {  // 0.16.1: a dome still fading out is removed now, so no save keeps it
                if (auto* d = Ref(f.ref)) {
                    d->Disable();
                    d->SetDelete(true);
                }
            }
            g_fxOut.clear();
            if (a_intfc->OpenRecord(kRecordLair, kLairVersion)) {
                const std::uint8_t active = g.active, up = g.barrierUp;
                const auto         now = clock::now();
                const float        cdLeft = g.brokenUntil > now ? std::chrono::duration<float>(g.brokenUntil - now).count() : 0.0f;
                a_intfc->WriteRecordData(active);
                a_intfc->WriteRecordData(up);
                a_intfc->WriteRecordData(g.lair);
                a_intfc->WriteRecordData(g.domeRef);
                a_intfc->WriteRecordData(g.worldspace);
                a_intfc->WriteRecordData(g.center);
                a_intfc->WriteRecordData(g.radius);
                a_intfc->WriteRecordData(g.hold);
                a_intfc->WriteRecordData(g.clearRadius);
                a_intfc->WriteRecordData(cdLeft);
                a_intfc->WriteRecordData(g.bedRef);
                a_intfc->WriteRecordData(g.cookRef);
                a_intfc->WriteRecordData(g.lastUpkeepHours);
                WriteIds(a_intfc, g.flora);
                WriteIds(a_intfc, g.objects);
                a_intfc->WriteRecordData(g.heading);
                a_intfc->WriteRecordData(g.zOrigin);
                a_intfc->WriteRecordData(g.shrine);
                const auto n = static_cast<std::uint32_t>(g.objectItems.size());
                a_intfc->WriteRecordData(n);
                for (const auto i : g.objectItems) {
                    a_intfc->WriteRecordData(i);
                }
            }
            if (a_intfc->OpenRecord(kRecordOptions, kVersion)) {
                const auto n = static_cast<std::uint32_t>(g_opts.size());
                a_intfc->WriteRecordData(n);
                for (const auto& o : g_opts) {
                    const std::uint8_t st = o.stations, ex = o.extras, li = o.lights;
                    a_intfc->WriteRecordData(st);
                    a_intfc->WriteRecordData(ex);
                    a_intfc->WriteRecordData(li);
                    a_intfc->WriteRecordData(o.beds);
                    a_intfc->WriteRecordData(o.shrine);
                }
            }
            if (a_intfc->OpenRecord(kRecordGround, kVersion)) {
                a_intfc->WriteRecordData(g.terrainStroke);
                a_intfc->WriteRecordData(g.flatRadius);
                a_intfc->WriteRecordData(g.groundZ);
                a_intfc->WriteRecordData(g.ramp);
            }
            if (a_intfc->OpenRecord(kRecordPending, kVersion)) {
                WriteIds(a_intfc, gp.pendingEnable);
            }
            if (a_intfc->OpenRecord(kRecordOwned, kVersion)) {
                WriteIds(a_intfc, std::vector<RE::FormID>(gp.owned.begin(), gp.owned.end()));
            }
            SkyBuild::Terrain::SaveAll(a_intfc);
            Bundles::Save(a_intfc);
            Sites::Save(a_intfc);  // 0.10.0 Site Ledgers
            Arrange::Save(a_intfc);  // 0.27.0 arrange mode (HWA1)
            Unlocks::Save(a_intfc);
            Blessings::Save(a_intfc);
            Quota::Save(a_intfc);  // 0.40.0 HWJ1
            if (a_intfc->OpenRecord(kRecordPersist, kVersion)) {
                a_intfc->WriteRecordData(gp.dismissedAtHours);
                a_intfc->WriteRecordData(gp.buffSpell);
                a_intfc->WriteRecordData(gp.buffExpiresHours);
            }
        }

        void OnLoad(SKSE::SerializationInterface* a_intfc)
        {
            std::uint32_t type, version, length;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type == 'HWP1' && length == 4) {  // 0.37.2's Cat's Eye flag (4 bytes); the lairs' own 'HWP1' is 12 bytes
                    Bundles::LoadCatsEyeLegacy(a_intfc, version);
                    continue;
                }
                if (Bundles::LoadRecord(a_intfc, type, version) || Sites::LoadRecord(a_intfc, type, version) || Arrange::LoadRecord(a_intfc, type, version)) {
                    continue;
                }
                if (type == kRecordLair && (version == 1 || version == kLairVersion)) {
                    std::uint8_t active = 0, up = 0;
                    float        cdLeft = 0;
                    State        s;
                    a_intfc->ReadRecordData(active);
                    a_intfc->ReadRecordData(up);
                    a_intfc->ReadRecordData(s.lair);
                    a_intfc->ReadRecordData(s.domeRef);
                    a_intfc->ReadRecordData(s.worldspace);
                    a_intfc->ReadRecordData(s.center);
                    a_intfc->ReadRecordData(s.radius);
                    a_intfc->ReadRecordData(s.hold);
                    a_intfc->ReadRecordData(s.clearRadius);
                    a_intfc->ReadRecordData(cdLeft);
                    a_intfc->ReadRecordData(s.bedRef);
                    a_intfc->ReadRecordData(s.cookRef);
                    a_intfc->ReadRecordData(s.lastUpkeepHours);
                    s.flora = ReadIds(a_intfc);
                    // Pieces whose ref didn't survive are dropped from both lists together.
                    std::vector<RE::FormID> raw;
                    {
                        std::uint32_t n = 0;
                        a_intfc->ReadRecordData(n);
                        for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                            RE::FormID id = 0;
                            a_intfc->ReadRecordData(id);
                            raw.push_back(id);
                        }
                    }
                    std::vector<std::uint32_t> items(raw.size(), kNoItem);
                    if (version == kLairVersion) {
                        a_intfc->ReadRecordData(s.heading);
                        a_intfc->ReadRecordData(s.zOrigin);
                        a_intfc->ReadRecordData(s.shrine);
                        std::uint32_t n = 0;
                        a_intfc->ReadRecordData(n);
                        for (std::uint32_t i = 0; i < n && i < 100000; ++i) {
                            std::uint32_t v = kNoItem;
                            a_intfc->ReadRecordData(v);
                            if (i < items.size()) {
                                items[i] = v;
                            }
                        }
                    }
                    for (std::size_t i = 0; i < raw.size(); ++i) {
                        if (const auto nid = ResolveId(a_intfc, raw[i])) {
                            s.objects.push_back(nid);
                            s.objectItems.push_back(items[i]);
                        }
                    }
                    s.domeRef = ResolveId(a_intfc, s.domeRef);
                    s.worldspace = ResolveId(a_intfc, s.worldspace);
                    s.bedRef = ResolveId(a_intfc, s.bedRef);
                    s.cookRef = ResolveId(a_intfc, s.cookRef);
                    s.active = active && s.domeRef && s.lair >= 0 && s.lair < static_cast<std::int32_t>(g_defs.size());
                    s.barrierUp = up;
                    s.brokenUntil = clock::now() + std::chrono::milliseconds(static_cast<std::int64_t>(cdLeft * 1000.0f));
                    g = std::move(s);
                    logger::info("Co-save (v{}): lair {} active {} barrier {} dome {:08X} pieces {} flora {} shrine {}", version, g.lair, g.active, g.barrierUp, g.domeRef,
                        g.objects.size(), g.flora.size(), g.shrine);
                } else if (type == kRecordOptions && version == kVersion) {
                    std::uint32_t n = 0;
                    a_intfc->ReadRecordData(n);
                    for (std::uint32_t i = 0; i < n && i < 64; ++i) {
                        std::uint8_t st = 1, ex = 1, li = 0, beds = 0;
                        std::int32_t sh = -1;
                        a_intfc->ReadRecordData(st);
                        a_intfc->ReadRecordData(ex);
                        a_intfc->ReadRecordData(li);
                        a_intfc->ReadRecordData(beds);
                        a_intfc->ReadRecordData(sh);
                        if (i < g_opts.size()) {
                            g_opts[i] = Options{ st != 0, ex != 0, li != 0, static_cast<std::uint8_t>(std::min<int>(beds, 3)), sh };
                        }
                    }
                    logger::info("Co-save: builder options for {} lairs", n);
                } else if (type == Unlocks::kRecord) {
                    Unlocks::Load(a_intfc, version);
                } else if (type == Blessings::kRecord) {
                    Blessings::Load(a_intfc, version);
                } else if (Quota::LoadRecord(a_intfc, type, version)) {
                    // 0.40.0 HWJ1: the Alchemy totem's and training dummy's real-time limits
                } else if (type == Terrain::kRecord) {
                    // 0.3.x/0.4.x in-memory ground shaping: nothing to restore (it never reached the save).
                    logger::info("Co-save: skipped the old ground-shaping record (0.5.0 levels the ground again)");
                } else if (type == kRecordOwned && version == kVersion) {
                    for (const auto id : ReadIds(a_intfc)) {
                        gp.owned.insert(id);
                    }
                    logger::info("Co-save: {} lair-owned refs", gp.owned.size());
                } else if (type == kRecordPending && version == kVersion) {
                    gp.pendingEnable = ReadIds(a_intfc);
                    logger::info("Co-save: {} cleared refs still to re-enable", gp.pendingEnable.size());
                } else if (type == kRecordGround && version == kVersion) {
                    a_intfc->ReadRecordData(g.terrainStroke);
                    a_intfc->ReadRecordData(g.flatRadius);
                    a_intfc->ReadRecordData(g.groundZ);
                    a_intfc->ReadRecordData(g.ramp);
                } else if (SkyBuild::Terrain::LoadRecord(a_intfc, type, version, length)) {
                    logger::info("Co-save: terrain {}", SkyBuild::Terrain::Summary());
                } else if (type == kRecordPersist && version == kVersion) {
                    a_intfc->ReadRecordData(gp.dismissedAtHours);
                    a_intfc->ReadRecordData(gp.buffSpell);
                    a_intfc->ReadRecordData(gp.buffExpiresHours);
                    gp.buffSpell = ResolveId(a_intfc, gp.buffSpell);
                } else if (type == kRecordM0 && (version == 1 || version == 2)) {
                    // Older test builds: remember the test dome so it can be removed and its flora restored.
                    std::uint8_t active = 0, up = 0;
                    Legacy       l;
                    RE::FormID   ws = 0;
                    float        radius = 0, hold = 0, cd = 0;
                    a_intfc->ReadRecordData(active);
                    a_intfc->ReadRecordData(up);
                    a_intfc->ReadRecordData(l.domeRef);
                    a_intfc->ReadRecordData(ws);
                    a_intfc->ReadRecordData(l.center);
                    a_intfc->ReadRecordData(radius);
                    if (version == 2) {
                        a_intfc->ReadRecordData(hold);
                        a_intfc->ReadRecordData(l.clearRadius);
                    } else {
                        l.clearRadius = radius;
                    }
                    a_intfc->ReadRecordData(cd);
                    l.flora = ReadIds(a_intfc);
                    l.domeRef = ResolveId(a_intfc, l.domeRef);
                    if (active && l.domeRef) {
                        g_legacy = std::move(l);
                    }
                }
            }
        }

        void OnRevert(SKSE::SerializationInterface*)
        {
            g = State{};
            gp = Persist{};
            g_opts = {};
            g_legacy.reset();
            Terrain::Revert();
            SkyBuild::Terrain::Reset();
            Unlocks::Revert();
            Blessings::Revert();
            Quota::Revert();  // 0.40.0
            Bundles::Revert();
            Sites::Revert();
            Arrange::Revert();  // 0.27.0
        }
    }

    bool Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh) {
            return false;
        }
        g_m0Spell = dh->LookupForm<RE::SpellItem>(kM0Spell, kPlugin);
        g_defs.clear();
        for (const auto& L : Layouts::kLairs) {
            Def d;
            d.layout = &L;
            d.power = dh->LookupForm<RE::SpellItem>(L.power, kPlugin);
            d.effect = (d.power && !d.power->effects.empty() && d.power->effects[0]) ? d.power->effects[0]->baseEffect : nullptr;
            d.buff = dh->LookupForm<RE::SpellItem>(L.buff, kPlugin);
            d.dome = dh->LookupForm<RE::TESObjectSTAT>(L.dome, kPlugin);
            logger::info("Lair {}: power {} effect {} buff {} dome {} pieces {} (barrier {:.0f} units, clear {:.0f}, rim {:.0f} above the floor origin, lift {:.0f})",
                L.id, d.power != nullptr, d.effect != nullptr, d.buff != nullptr, d.dome != nullptr, L.count, L.rimRadius, L.clearRadius, L.domeZ, L.lift);
            g_defs.push_back(d);
        }
        if (std::ranges::any_of(g_defs, [](const Def& d) { return !d.power || !d.effect || !d.dome; })) {
            logger::error("{} not loaded or records missing; Hearthward disabled", kPlugin);
            return false;
        }
        SelfTest();
        Warmth::Detect();
        if (!Unlocks::Install()) {
            logger::error("Unlocks: tome records missing from {}; quest unlocks still work", kPlugin);
        }
        Blessings::Install();
        Bundles::Install();
        Sites::Install();  // 0.10.0 Site Ledgers

        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESMagicEffectApplyEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESHitEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStartEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStopEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());

        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
        PlayerUpdate::func = vtbl.write_vfunc(0xAD, PlayerUpdate::thunk);
        logger::info("Installed: PlayerCharacter::Update hook; magic-effect, hit, sleep and builder (container) sinks");
        return true;
    }

    bool DetachForBase(HW::DetachedHost& a_out)
    {
        if (!g.active) {
            return false;
        }
        const auto* def = Current();
        a_out = HW::DetachedHost{};
        for (const auto id : g.objects) {
            if (id && id != g.domeRef) {
                a_out.objects.push_back(id);
            }
        }
        a_out.flora = g.flora;
        a_out.worldspace = g.worldspace;
        a_out.center = g.center;
        a_out.heading = g.heading;
        a_out.zOrigin = g.zOrigin;
        a_out.radius = g.clearRadius;
        a_out.stroke = g.terrainStroke;
        StowChest();
        RetireDome(DomeRef());
        ClearSelfTest("detach");
        HW::Navmesh::LairDismissed();
        std::erase_if(gp.owned, [](RE::FormID a_id) { auto* r = Ref(a_id); return !r || r->IsDeleted(); });
        logger::info("Detach {}: {} pieces and {} cleared refs handed to a permanent base; ground stroke {} kept", def ? def->layout->id : "?", a_out.objects.size(),
            a_out.flora.size(), a_out.stroke);
        const auto broken = g.brokenUntil;
        g = State{};
        g.brokenUntil = broken;
        PublishGlobals();
        g.lastToggle = clock::now();
        return true;
    }

    void GrantBlessing(std::string_view a_lairId)
    {
        for (const auto& d : g_defs) {
            if (a_lairId == d.layout->id) {
                ApplyBuff(d);
                return;
            }
        }
        logger::warn("GrantBlessing: no lair {}", a_lairId);
    }

    void RunOnMain(std::function<void()> a_fn) { QueueMain(std::move(a_fn)); }

    bool DebugSummon(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= static_cast<std::int32_t>(g_defs.size()) || g.active) {
            return g.active;
        }
        Summon(a_idx);
        logger::info("Test: raised lair {} -> active {}", a_idx, g.active);
        return g.active;
    }

    bool DebugDismiss()
    {
        if (!g.active) {
            return true;
        }
        Dismiss(true);
        gp.dismissedAtHours = -1000.0f;  // the test raises the next lair right away (no re-summon wait)
        g.lastToggle = {};
        logger::info("Test: lair dismissed (quiet)");
        return !g.active;
    }

    void SetBubbleShelter(bool a_inside)
    {
        g_bubbleInside = a_inside;
        g_bubbleSeen = clock::now();
    }

    std::string_view StandingLair()
    {
        const auto* def = g.active ? Current() : nullptr;
        return def ? std::string_view(def->layout->id) : std::string_view{};
    }

    RE::SpellItem* PowerFor(std::string_view a_lairId, std::string* a_name)
    {
        for (const auto& d : g_defs) {
            if (a_lairId == d.layout->id) {
                if (a_name) {
                    *a_name = d.layout->name;
                }
                return d.power;
            }
        }
        return nullptr;
    }

    void OnGameReady(bool a_newGame)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return;
        }
        if (g_m0Spell && player->HasSpell(g_m0Spell)) {
            player->RemoveSpell(g_m0Spell);
            logger::info("Removed the retired M0 test power");
        }
        if (Settings::Get().giveTestPowers) {
            for (const auto& d : g_defs) {
                if (d.power && !player->HasSpell(d.power)) {
                    player->AddSpell(d.power);
                    logger::info("Test mode: gave {}", d.layout->name);
                }
            }
        }
        Unlocks::OnGameReady(a_newGame);
        Blessings::OnGameReady();
        Bundles::OnGameReady();
        Sites::OnGameReady();
        g_hasWintersun = RE::TESDataHandler::GetSingleton()->LookupModByName(kWintersun) != nullptr;
        g.locked.clear();
        g.tinted = nullptr;
        g_fx = DomeFx{};  // 0.16.1: 3D and materials of the old session are gone
        g_fxOut.clear();
        Ground::ClearGrassFilter();  // TickGrass turns it back on (and reloads the grass) if a lair is standing
        QueueMain([] {
            CleanupLegacy();
            for (const auto id : g.objects) {  // 0.6.0: a co-save from 0.5.x has no owned record: the standing lair's refs are owned
                Own(id);
            }
            Own(g.domeRef);
            Own(g.campfireRef);
            ClearSelfTest("load");
            if (Settings::Get().prepareUninstall && g.active) {
                // 0.5.1: put everything back (pieces, cleared objects, grass, ground) so the save can go on without the mod.
                logger::info("Prepare uninstall: packing up the standing lair");
                Dismiss(true);
                Notify("Hearthward: lair packed up and the world restored. Wait a few seconds, save, then uninstall.");
            }
            if (!g.active && !g.flora.empty()) {
                for (const auto id : Ground::RestoreFlora(g.flora)) {  // a save with no standing lair: nothing of the world stays disabled
                    gp.pendingEnable.push_back(id);
                }
                g.flora.clear();
            }
            if (const auto* def = Current(); def && g.active) {
                if (auto* dome = DomeRef()) {
                    if (std::ranges::find(g.objectItems, kNoItem) != g.objectItems.end() || g.objects.empty()) {
                        g.heading = dome->GetAngleZ();  // older co-save: recover the frame from the dome
                        g.zOrigin = dome->GetPositionZ() - def->layout->domeZ;
                    }
                    if (std::abs(dome->GetScale() - def->layout->domeScale) > 1e-3f) {
                        dome->SetScale(def->layout->domeScale);  // 0.2.x domes: same record, now the force-field sphere
                    }
                }
            }
            // 0.5.0 ground: a lair raised by 0.4.x (or saved before its level finished building) is levelled now.
            if (const auto* def = Current(); def && g.active && (Settings::Get().shapeTerrain || Settings::Get().clearGrass)) {
                const auto& L = *def->layout;
                const auto& st = Settings::Get();
                bool        queued = false, grass = false;
                if (!g.terrainStroke) {
                    float minFloor = L.domeZ;
                    for (std::size_t i = 0; i < L.probeCount; ++i) {
                        minFloor = std::min(minFloor, L.probes[i].floorZ);
                    }
                    g.terrainStroke = SkyBuild::Terrain::NewStroke();
                    g.flatRadius = *std::max_element(L.outline, L.outline + 72) + 16.0f;
                    g.groundZ = g.zOrigin + minFloor - 6.0f;
                    g.ramp = st.terrainRampUnits;
                    if (st.clearGrass) {
                        grass = SkyBuild::Terrain::PaintGrass(g.worldspace, g.center.x, g.center.y, g.clearRadius, g.terrainStroke, false);
                    }
                }
                if (st.shapeTerrain && !SkyBuild::Terrain::HasStroke(g.terrainStroke)) {
                    queued = QueueGroundLevel();
                }
                logger::info("Standing {}: ground stroke {}, level queued {}, grass newly cleared {} ({})", L.id, g.terrainStroke, queued, grass,
                    SkyBuild::Terrain::Summary());
            }
            PublishGlobals();
            // The chest's model swap lives in memory only: put the standing lair's chest model back after a load.
            if (const auto* def = Current(); def && g.active) {
                auto* dh = RE::TESDataHandler::GetSingleton();
                if (auto* chest = Ref(dh->LookupFormID(kChestRef, kPlugin))) {
                    DressChest(chest, *def->layout, true);
                    logger::info("Lair Storage model restored for the standing {}", def->layout->id);
                }
            }
            if (Current() && g.active) {
                HW::Navmesh::LairRaised(g.objects, g.domeRef, g.center, g.radius, true);  // 0.16.4: navmesh is not saved; rebuilt for a standing lair
            }
        });
        g.lastGrass = {};
    }

    bool StandingCenter(RE::NiPoint3& a_center, RE::FormID& a_worldspace, float& a_radius)
    {
        if (!g.active) {
            return false;
        }
        a_center = g.center;
        a_worldspace = g.worldspace;
        a_radius = std::max(g.radius, g.clearRadius);
        return true;
    }

    bool StandingFrame(Frame& a_out)
    {
        auto* dome = g.active ? DomeRef() : nullptr;
        if (!dome) {
            return false;
        }
        a_out = Frame{ g.center, g.heading, g.zOrigin, std::max(g.radius, g.clearRadius), g.worldspace, dome };
        return true;
    }

    void SetDomeColour(std::string_view a_lairId, bool a_use, float a_r, float a_g, float a_b)
    {
        g_domeColour[std::string(a_lairId)] = DomeColour{ a_use, a_r, a_g, a_b };  // main thread; read by the per-frame dome animation
    }

    void CurrentSleepBuff(RE::FormID& a_spell, float& a_until)
    {
        a_spell = gp.buffSpell;
        a_until = gp.buffExpiresHours;
    }

    void ClearSleepBuff()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (auto* spell = gp.buffSpell ? RE::TESForm::LookupByID<RE::SpellItem>(gp.buffSpell) : nullptr; spell && player && player->HasSpell(spell) && !Sites::SleepStackHolds(gp.buffSpell)) {
            player->RemoveSpell(spell);
            logger::info("Lair blessing {:08X} replaced by a camp buff", gp.buffSpell);
        }
        gp.buffSpell = 0;
        gp.buffExpiresHours = 0.0f;
    }

    void InstallSerialization()
    {
        auto* s = SKSE::GetSerializationInterface();
        s->SetUniqueID('HWRD');
        s->SetSaveCallback(OnSave);
        s->SetLoadCallback(OnLoad);
        s->SetRevertCallback(OnRevert);
    }

    // 0.27.0 arrange mode: the standing lair's placed pieces (not the dome, Lair Storage or Campfire's fire)
    void ForEachArrangeable(const Arrange::Visit& a_fn)
    {
        const auto* def = Current();
        if (!def || !def->layout) {
            return;
        }
        auto*      fire = CampfireBase();
        const auto owner = Arrange::OwnerId('L', def->layout->id);
        for (const auto id : g.objects) {
            auto* r = Ref(id);
            if (!r || id == g.campfireRef || id == g.domeRef || (fire && r->GetBaseObject() == fire)) {
                continue;
            }
            a_fn(id, owner, g.center, g.heading);
        }
    }
}

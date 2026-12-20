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


#include "Shrines.h"
#include "Arrange.h"
#include "Layouts.h"
#include "Settings.h"
#include <bitset>

namespace HW::Shrines
{
    namespace
    {
        constexpr std::string_view kWS = "Wintersun - Faiths of Skyrim.esp"sv;
        // Wintersun 3.3.0 records (local ids read from the plugin's own EDIDs)
        constexpr RE::FormID kMeditateMult = 0x40530A;   // GLOB WSN_Misc_Global_MeditateMult (TrackerQuest.Pray(): FavorDelta *= it)
        constexpr RE::FormID kFavorBlessing = 0x019BAF;  // GLOB WSN_FavorBlessing_Global (WSN_Sit_Script: a prayer at a shrine)
        constexpr RE::FormID kPrayerMats[] = { 0x00F943, 0x00F948, 0x20F946 };  // FURN WSN_PrayerMat, _Favored, _AtShrine
        // MGEF WSN_Shrine_Effect_WorshipRequest_* (WSN_WorshipRequest_Script, property WSN_DeityID) -> the deity (kDeities key). Deities
        // with no shrine activator of their own (Meridia, Mehrunes Dagon, Boethiah, ...) have no camp shrine: they unlock the mat only.
        struct Req { RE::FormID mgef; const char* key; };
        constexpr Req kRequests[] = {
            { 0x00F94C, "Julianos" }, { 0x019B6F, "Syrabane" }, { 0x065BFA, "Magnus" }, { 0x06AD10, "Jephre" }, { 0x06AD15, "Mara" },
            { 0x065C03, nullptr }, { 0x07F169, "Azura" }, { 0x07F165, "Talos" }, { 0x08E493, "Akatosh" }, { 0x08E49C, "Dibella" },
            { 0x0935AE, "Phynaster" }, { 0x0986CB, nullptr }, { 0x09D7FE, "Vaermina" }, { 0x09D7EA, "Zenithar" }, { 0x09D7EB, nullptr },
            { 0x0C60B1, nullptr }, { 0x0C609B, "Molag Bal" }, { 0x0B1C6F, "Kynareth" }, { 0x0C60AD, nullptr }, { 0x0A2946, "Arkay" },
            { 0x0C60B9, "Sanguine" }, { 0x0C60C8, "Malacath" }, { 0x0F8C19, "Stendarr" }, { 0x0F8C16, nullptr }, { 0x0FDD39, "Peryite" },
            { 0x149E79, "Hircine" }, { 0x0F8C23, "Xarxes" }, { 0x149E7D, "Shor" }, { 0x149E8C, "Hermaeus Mora" }, { 0x428A1C, "Hermaeus Mora" },
            { 0x0E476D, nullptr }, { 0x135A17, "Namira" }, { 0x149E84, "Jyggalag" }, { 0x0F8C0D, "Trinimac" }, { 0x25B909, "Sheogorath" },
            { 0x107FDC, "Sithis" }, { 0x1266D9, nullptr }, { 0x1E1F23, "Satakal" }, { 0x1E1F38, "Tall Papa" }, { 0x1E1F33, "the HoonDing" },
            { 0x1CDB0A, "Sai" }, { 0x1F12BD, "the Old Ways" }, { 0x26AC27, "Baan Dar" }, { 0x1E7054, "Ebonarm" }, { 0x1CDAFE, "Rajhin" },
            { 0x1CDAF8, "Riddle'Thar" }, { 0x1CDAE4, "Morwha" }, { 0x24C5DE, "Leki" }, { 0x24C5E1, nullptr }, { 0x428A19, nullptr },
            { 0x24C5DD, nullptr }, { 0x24C5DC, "Mannimarco" }, { 0x3EBD8F, nullptr }, { 0x3EBD8D, "the Magna-Ge" },
        };
        constexpr std::size_t kDeityCount = std::size(Layouts::kDeities);
        static_assert(kDeityCount <= 64);
        constexpr auto kRestoreDelay = std::chrono::seconds(5);  // Mehrunes' Pray() runs as the sit effect ends
        constexpr auto kBoostMax = std::chrono::minutes(3);       // never left on longer than this (a missed stand-up)

        struct State
        {
            std::bitset<64> unlocked;
            bool            mat{ false };
            bool            boosted{ false };   // the two globals are multiplied now
            float           origMeditate{ 1.0f }, origBlessing{ 0.0f }, mult{ 1.0f };
        };
        State                                    g;
        std::mutex                               g_lock;
        std::unordered_map<RE::FormID, std::int32_t> g_baseDeity;  // shrine activator base -> kDeities index
        std::unordered_map<RE::FormID, std::int32_t> g_reqDeity;   // worship-request MGEF -> kDeities index (-2: a deity without a camp shrine)
        std::unordered_set<RE::FormID>           g_matBases;
        bool                                     g_resolved{ false };
        bool                                     g_restoreDue{ false };
        std::chrono::steady_clock::time_point    g_restoreAt{}, g_boostAt{};

        std::int32_t DeityIndex(std::string_view a_key)
        {
            for (std::size_t i = 0; i < kDeityCount; ++i) {
                if (a_key == Layouts::kDeities[i].key) {
                    return static_cast<std::int32_t>(i);
                }
            }
            return -1;
        }
        void Notify(const std::string& a_msg)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str());
            logger::info("HUD: {}", a_msg);
        }
        RE::TESGlobal* Glob(RE::FormID a_id)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return Integrations::LookupForm<RE::TESGlobal>(dh, a_id, kWS);
        }
        // the form ids, once the data is loaded (the Wintersun ones are looked up raw: a switched-off Wintersun is told by Active())
        void Resolve()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (g_resolved || !dh) {
                return;
            }
            g_resolved = true;
            for (std::size_t i = 0; i < kDeityCount; ++i) {
                const auto& d = Layouts::kDeities[i];
                if (const auto id = dh->LookupFormID(d.id, d.plugin)) {
                    g_baseDeity[id] = static_cast<std::int32_t>(i);
                }
            }
            if (!dh->LookupLoadedModByName(kWS) && !dh->LookupLoadedLightModByName(kWS)) {
                logger::info("Shrines: Wintersun not loaded; camp shrines and the prayer mat stay locked");
                return;
            }
            for (const auto& r : kRequests) {
                if (const auto id = dh->LookupFormID(r.mgef, kWS)) {
                    g_reqDeity[id] = r.key ? DeityIndex(r.key) : -2;
                }
            }
            for (const auto m : kPrayerMats) {
                if (const auto id = dh->LookupFormID(m, kWS)) {
                    g_matBases.insert(id);
                }
            }
            logger::info("Shrines: Wintersun found: {} shrine activators, {} worship-request effects, {} prayer-mat furnitures, MeditateMult {}, FavorBlessing {}",
                g_baseDeity.size(), g_reqDeity.size(), g_matBases.size(), dh->LookupForm<RE::TESGlobal>(kMeditateMult, kWS) != nullptr,
                dh->LookupForm<RE::TESGlobal>(kFavorBlessing, kWS) != nullptr);
        }

        // 0.54.0: Auto-unlock the camp shrine for whichever Wintersun deity the player is actively following
        void Unlock(std::int32_t a_deity, const char* a_how);
        void SyncActiveDeity()
        {
            static auto lastCheck = std::chrono::steady_clock::time_point{};
            const auto now = std::chrono::steady_clock::now();
            if (now - lastCheck < std::chrono::seconds(2)) {
                return;
            }
            lastCheck = now;
            if (!ShrinesOn()) {
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!player || !dh || !dh->LookupModByName(kWS)) {
                return;
            }
            auto* effects = player->AsMagicTarget() ? player->AsMagicTarget()->GetActiveEffectList() : nullptr;
            if (!effects) {
                return;
            }
            for (auto* ae : *effects) {
                if (!ae || !ae->spell || !ae->spell->GetFile(0)) {
                    continue;
                }
                if (std::string_view(ae->spell->GetFile(0)->GetFilename()) != kWS) {
                    continue;
                }
                const std::string_view sname = ae->spell->GetName();
                if (sname.empty()) {
                    continue;
                }
                for (std::size_t i = 0; i < kDeityCount; ++i) {
                    if (!g.unlocked.test(i) && sname.find(Layouts::kDeities[i].key) != std::string_view::npos) {
                        Unlock(static_cast<std::int32_t>(i), "active followed deity");
                    }
                }
            }
        }
        void UnlockMat(const char* a_why)
        {
            if (g.mat || !Settings::Get().wintersunMat) {
                return;
            }
            g.mat = true;
            logger::info("Shrines: the prayer mat is unlocked ({})", a_why);
            Notify("Hearthward: a Prayer mat can now be built at your camp's Builder Workbench (Shrines).");
        }
        void Unlock(std::int32_t a_deity, const char* a_how)
        {
            if (!ShrinesOn()) {
                return;
            }
            std::lock_guard l(g_lock);
            if (a_deity >= 0 && static_cast<std::size_t>(a_deity) < kDeityCount && !g.unlocked.test(static_cast<std::size_t>(a_deity))) {
                g.unlocked.set(static_cast<std::size_t>(a_deity));
                const auto& d = Layouts::kDeities[a_deity];
                logger::info("Shrines: {} unlocked ({})", d.name, a_how);
                Notify(std::format("Hearthward: the {} can now be built at your camp's Builder Workbench (Shrines).", d.name));
            }
            UnlockMat(a_how);
        }

        void BoostOn(RE::TESObjectREFR* a_mat)
        {
            std::lock_guard l(g_lock);
            g_restoreDue = false;
            if (g.boosted) {
                return;
            }
            auto* med = Glob(kMeditateMult);
            auto* bls = Glob(kFavorBlessing);
            if (!med) {
                logger::warn("Shrines: WSN_Misc_Global_MeditateMult not found; the prayer mat cannot boost this prayer");
                return;
            }
            g.mult = std::clamp(Settings::Get().wintersunMatMult, 1.0f, 50.0f);
            g.origMeditate = med->value;
            g.origBlessing = bls ? bls->value : 0.0f;
            med->value = g.origMeditate * g.mult;
            if (bls) {
                bls->value = g.origBlessing * g.mult;
            }
            g.boosted = true;
            g_boostAt = std::chrono::steady_clock::now();
            logger::info("Shrines: praying on the prayer mat {:08X}: MeditateMult {} -> {}, FavorBlessing {} -> {} (x{})", a_mat ? a_mat->GetFormID() : 0, g.origMeditate,
                med->value, g.origBlessing, bls ? bls->value : 0.0f, g.mult);
            Notify(std::format("Praying on your prayer mat: favor x{:g}.", g.mult));
        }
        // put the two globals back (left alone if something else changed them meanwhile, e.g. Wintersun's MCM)
        void BoostOff(const char* a_why)
        {
            std::lock_guard l(g_lock);
            g_restoreDue = false;
            if (!g.boosted) {
                return;
            }
            g.boosted = false;
            auto* med = Glob(kMeditateMult);
            auto* bls = Glob(kFavorBlessing);
            auto  same = [](float a, float b) { return std::abs(a - b) <= 0.001f * std::max(1.0f, std::abs(b)); };
            if (med) {
                if (same(med->value, g.origMeditate * g.mult)) {
                    med->value = g.origMeditate;
                } else {
                    logger::info("Shrines: MeditateMult was changed to {} during the prayer; left as it is", med->value);
                }
            }
            if (bls) {
                if (same(bls->value, g.origBlessing * g.mult)) {
                    bls->value = g.origBlessing;
                } else {
                    logger::info("Shrines: FavorBlessing was changed to {} during the prayer; left as it is", bls->value);
                }
            }
            logger::info("Shrines: prayer-mat boost ended ({}): MeditateMult {}, FavorBlessing {}", a_why, med ? med->value : 0.0f, bls ? bls->value : 0.0f);
        }

        struct Sink :
            RE::BSTEventSink<RE::TESActivateEvent>,
            RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
            RE::BSTEventSink<RE::TESFurnitureEvent>
        {
            static Sink* Get()
            {
                static Sink s;
                return &s;
            }
            static bool IsPlayer(const RE::TESObjectREFR* a_r) { return a_r && a_r == RE::PlayerCharacter::GetSingleton(); }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_e, RE::BSTEventSource<RE::TESActivateEvent>*) override
            {
                if (a_e && IsPlayer(a_e->actionRef.get()) && a_e->objectActivated && ShrinesOn()) {
                    auto* base = a_e->objectActivated->GetBaseObject();
                    if (const auto d = base ? DeityOfBase(base->GetFormID()) : -1; d >= 0) {
                        Unlock(d, "prayed at a shrine");
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_e, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
            {
                if (a_e && IsPlayer(a_e->target.get()) && ShrinesOn()) {
                    if (const auto it = g_reqDeity.find(a_e->magicEffect); it != g_reqDeity.end()) {
                        if (it->second >= 0) {
                            Unlock(it->second, "Wintersun worship request");
                        } else {
                            std::lock_guard l(g_lock);
                            UnlockMat("prayed at a shrine of a deity with no camp shrine");
                        }
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESFurnitureEvent* a_e, RE::BSTEventSource<RE::TESFurnitureEvent>*) override
            {
                if (!a_e || !IsPlayer(a_e->actor.get()) || !a_e->targetFurniture || !Active()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                auto* base = a_e->targetFurniture->GetBaseObject();
                if (!base || !g_matBases.contains(base->GetFormID())) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_e->type.get() == RE::TESFurnitureEvent::FurnitureEventType::kEnter) {
                    {
                        std::lock_guard l(g_lock);
                        UnlockMat("your first prayer");
                    }
                    if (MatOn() && Arrange::PrayerMatUnder(a_e->targetFurniture->GetPosition())) {
                        BoostOn(a_e->targetFurniture.get());
                    }
                } else {
                    std::lock_guard l(g_lock);
                    if (g.boosted) {
                        g_restoreDue = true;
                        g_restoreAt = std::chrono::steady_clock::now() + kRestoreDelay;
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Install()
    {
        Resolve();
        if (auto* src = RE::ScriptEventSourceHolder::GetSingleton()) {
            src->AddEventSink<RE::TESActivateEvent>(Sink::Get());
            src->AddEventSink<RE::TESMagicEffectApplyEvent>(Sink::Get());
            src->AddEventSink<RE::TESFurnitureEvent>(Sink::Get());
        }
    }
    void OnGameReady()
    {
        Resolve();
        if (g.boosted) {
            BoostOff("a save made during a prayer on the mat was loaded");
        }
        logger::info("Shrines: {} of {} camp shrines unlocked, prayer mat {}, Wintersun {}", UnlockedCount(), kDeityCount, g.mat ? "unlocked" : "locked",
            Active() ? "on" : Integrations::Installed(Integrations::Mod::kWintersun) ? "switched off" : "not loaded");
    }
    void Tick()
    {
        SyncActiveDeity();
        bool due = false;
        {
            std::lock_guard l(g_lock);
            const auto now = std::chrono::steady_clock::now();
            due = g.boosted && ((g_restoreDue && now >= g_restoreAt) || now - g_boostAt > kBoostMax || !MatOn());
        }
        if (due) {
            BoostOff("you stood up");
        }
    }
    bool Active() { return Integrations::On(Integrations::Mod::kWintersun); }
    bool ShrinesOn() { return Active() && Settings::Get().wintersunShrines; }
    bool MatOn() { return Active() && Settings::Get().wintersunMat; }
    bool ShrineUnlocked(std::size_t a_deity) { return a_deity < kDeityCount && g.unlocked.test(a_deity); }
    bool MatUnlocked() { return g.mat; }
    std::size_t UnlockedCount() { return g.unlocked.count(); }
    bool  Boosting() { return g.boosted; }
    float BoostMult() { return std::clamp(Settings::Get().wintersunMatMult, 1.0f, 50.0f); }
    std::int32_t DeityOfBase(RE::FormID a_base)
    {
        Resolve();
        const auto it = g_baseDeity.find(a_base);
        return it != g_baseDeity.end() ? it->second : -1;
    }
    bool ShrineGeom(RE::TESForm* a_base, float& a_scale, float& a_z, bool& a_pedestal)
    {
        const auto d = a_base ? DeityOfBase(a_base->GetFormID()) : -1;
        if (d < 0) {
            return false;
        }
        const auto& k = Layouts::kDeities[d];
        a_scale = k.scale;
        a_z = k.z;
        a_pedestal = k.pedestal;
        return true;
    }
    std::string Status()
    {
        std::string names;
        for (std::size_t i = 0; i < kDeityCount; ++i) {
            if (g.unlocked.test(i)) {
                names += std::format("{}{}", names.empty() ? "" : ", ", Layouts::kDeities[i].key);
            }
        }
        return std::format("Camp shrines unlocked: {} of {}{}{}. Prayer mat: {}{}.", UnlockedCount(), kDeityCount, names.empty() ? "" : " (", names.empty() ? "" : names + ")",
            g.mat ? "unlocked" : "locked (pray at any shrine)", g.boosted ? std::format(", boosting this prayer x{:g}", g.mult) : "");
    }
    void UnlockAllForDebug()
    {
        std::lock_guard l(g_lock);
        for (std::size_t i = 0; i < kDeityCount; ++i) {
            g.unlocked.set(i);
        }
        g.mat = true;
        logger::info("Shrines: every camp shrine and the prayer mat unlocked (Mod Support page, debug)");
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        std::lock_guard l(g_lock);
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        const std::uint64_t bits = g.unlocked.to_ullong();
        const std::uint8_t  mat = g.mat ? 1 : 0, boosted = g.boosted ? 1 : 0;
        a_intfc->WriteRecordData(bits);
        a_intfc->WriteRecordData(mat);
        a_intfc->WriteRecordData(boosted);
        a_intfc->WriteRecordData(g.origMeditate);
        a_intfc->WriteRecordData(g.origBlessing);
        a_intfc->WriteRecordData(g.mult);
    }
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        std::lock_guard l(g_lock);
        if (a_version != kVersion) {
            return;
        }
        std::uint64_t bits = 0;
        std::uint8_t  mat = 0, boosted = 0;
        a_intfc->ReadRecordData(bits);
        a_intfc->ReadRecordData(mat);
        a_intfc->ReadRecordData(boosted);
        a_intfc->ReadRecordData(g.origMeditate);
        a_intfc->ReadRecordData(g.origBlessing);
        a_intfc->ReadRecordData(g.mult);
        g.unlocked = std::bitset<64>(bits);
        g.mat = mat != 0;
        g.boosted = boosted != 0;  // OnGameReady puts the globals back
        logger::info("Co-save: {} camp shrines unlocked, prayer mat {}{}", g.unlocked.count(), g.mat ? "unlocked" : "locked", g.boosted ? ", saved during a boosted prayer" : "");
    }
    void Revert()
    {
        std::lock_guard l(g_lock);
        g = State{};
        g_restoreDue = false;
    }
}

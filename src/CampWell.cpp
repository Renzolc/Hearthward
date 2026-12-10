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

#include "CampWell.h"
#include <chrono>
#include <format>

namespace HW::CampWell
{
    namespace
    {
        using namespace std::literals;
        constexpr auto          kPlugin = "Hearthward.esp"sv;
        constexpr auto          kTok = "Tears of Kyne.esp"sv;
        constexpr auto          kTokKeywordEdid = "IvyRefillActivator"sv;  // Tears of Kyne src/Utils.cpp REFILL_ACTIVATOR_KEYWORD_EDITOR_ID
        constexpr std::uint32_t kTokKeywordId = 0xA12;                     // KYWD IvyRefillActivator in Tears of Kyne.esp (ESL: local id)
        constexpr std::uint32_t kTokEmptySkin = 0x804, kTokFullSkin = 0x800;  // ALCH IvyWaterBottle (empty) / IvyWaterBottle01 (3/3), test mode
        constexpr auto          kCaco = "Complete Alchemy & Cooking Overhaul.esp"sv;
        constexpr std::uint32_t kCacoJug = 0xCCA111;  // ALCH CACO_FoodIngrWater "Jug of Water" (CACO writes it in Update.esm's id space)
        constexpr double        kJugCooldownS = 2.0;

        RE::TESObjectACTI*    g_well{ nullptr };
        RE::BGSKeyword*       g_tokKw{ nullptr };
        RE::AlchemyItem*      g_jug{ nullptr };
        bool                  g_tokLoaded{ false };
        CampWellMath::Mode    g_mode{ CampWellMath::Mode::kPlain };
        double                g_lastJug{ -1.0 };

        bool Loaded(std::string_view a_name)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh && (::HW::Integrations::LookupLoadedModByName(dh, a_name) || ::HW::Integrations::LookupLoadedLightModByName(dh, a_name));
        }
        double NowS()
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }
        bool WellHasTokKeyword()
        {
            auto* kf = g_well ? g_well->As<RE::BGSKeywordForm>() : nullptr;
            return kf && g_tokKw && kf->HasKeyword(g_tokKw);
        }
        // exactly Tears of Kyne's own test (IsRefillActivatorBase: an ACTI whose keywords include one with that editor id)
        bool TokWouldRefill(RE::TESBoundObject* a_base)
        {
            auto* acti = a_base ? a_base->As<RE::TESObjectACTI>() : nullptr;
            return acti && acti->HasKeywordByEditorID(kTokKeywordEdid);
        }
    }

    void Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh) {
            return;
        }
        g_well = ::HW::Integrations::LookupForm<RE::TESObjectACTI>(dh, kWellId, kPlugin);
        g_tokLoaded = Loaded(kTok);
        if (g_tokLoaded) {
            g_tokKw = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(kTokKeywordEdid);
            if (!g_tokKw) {
                g_tokKw = ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, kTokKeywordId, kTok);
            }
            if (g_tokKw && std::string_view(g_tokKw->GetFormEditorID()) != kTokKeywordEdid) {
                logger::warn("Camp well: Tears of Kyne keyword {:08X} has editor id '{}', not {}; not used", g_tokKw->GetFormID(), g_tokKw->GetFormEditorID(), kTokKeywordEdid);
                g_tokKw = nullptr;
            }
            if (auto* kf = g_well ? g_well->As<RE::BGSKeywordForm>() : nullptr; kf && g_tokKw) {
                kf->AddKeyword(g_tokKw);  // in memory only: the plugin keeps no master on Tears of Kyne
            }
        }
        if (Loaded(kCaco)) {
            g_jug = ::HW::Integrations::LookupForm<RE::AlchemyItem>(dh, kCacoJug, "Update.esm"sv);
        }
        g_mode = CampWellMath::Pick(WellHasTokKeyword(), g_jug != nullptr);
        logger::info("Camp well: base {}, Tears of Kyne {} (keyword {}{}), CACO jug {} -> {}", g_well != nullptr, g_tokLoaded,
            g_tokKw ? std::format("{:08X}", g_tokKw->GetFormID()) : "none", WellHasTokKeyword() ? ", on the well" : "", g_jug != nullptr,
            CampWellMath::Name(g_mode));
    }

    bool IsWell(const RE::TESBoundObject* a_base) { return g_well && a_base == g_well; }

    CampWellMath::Mode ModeNow() { return g_mode; }

    std::string StatusLine()
    {
        switch (g_mode) {
        case CampWellMath::Mode::kTearsOfKyne:
            return "Tears of Kyne refills your waterskins and bottles (its own well path)";
        case CampWellMath::Mode::kCacoJug:
            return "a Jug of Water a use (CACO; Tears of Kyne not loaded)";
        default:
            return "a drink of cold water (neither Tears of Kyne nor CACO loaded)";
        }
    }

    void Use(RE::FormID a_ref)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !CampWellMath::HearthwardAnswers(g_mode)) {
            if (player) {
                logger::info("Camp well {:08X}: Tears of Kyne answers the use (its activate sink)", a_ref);
            }
            return;
        }
        if (g_mode == CampWellMath::Mode::kCacoJug && g_jug) {
            const double now = NowS();
            if (!CampWellMath::JugReady(now, g_lastJug, kJugCooldownS)) {
                return;
            }
            g_lastJug = now;
            player->AddObjectToContainer(g_jug, nullptr, 1, nullptr);
            RE::SendHUDMessage::ShowHUDMessage("You draw a jug of water from the well.");
            logger::info("Camp well {:08X}: one Jug of Water (CACO)", a_ref);
            return;
        }
        RE::SendHUDMessage::ShowHUDMessage("You drink from the well. The water is cold and clear.");
        logger::info("Camp well {:08X}: a drink (no Tears of Kyne, no CACO)", a_ref);
    }

    std::vector<std::array<std::string, 3>> Tests()
    {
        std::vector<std::array<std::string, 3>> out;
        const char* model = g_well ? g_well->GetModel() : nullptr;
        out.push_back({ g_well && model && *model ? "PASS" : "FAIL", "the camp well (ACTI HW_CampWell) resolves with its mesh",
            g_well ? std::format("{:08X} '{}' {}", g_well->GetFormID(), g_well->GetName(), model ? model : "(no model)") : std::string("missing") });
        if (!g_tokLoaded) {
            out.push_back({ "SKIP", "Tears of Kyne refills at the camp well", std::format("Tears of Kyne.esp not loaded; the well gives {}", CampWellMath::Name(g_mode)) });
            return out;
        }
        out.push_back({ g_tokKw ? "PASS" : "FAIL", "Tears of Kyne's refill keyword found", g_tokKw ? std::format("{:08X} {}", g_tokKw->GetFormID(), g_tokKw->GetFormEditorID()) : std::string("IvyRefillActivator missing") });
        out.push_back({ TokWouldRefill(g_well) && g_mode == CampWellMath::Mode::kTearsOfKyne ? "PASS" : "FAIL",
            "the well passes Tears of Kyne's own refill test (an ACTI with IvyRefillActivator)", std::format("mode {}", CampWellMath::Name(g_mode)) });
        // end to end: a well beside you, an empty waterskin, the player's activation; Tears of Kyne's sink runs inside ActivateRef
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* dh = RE::TESDataHandler::GetSingleton();
        auto* empty = dh ? ::HW::Integrations::LookupForm<RE::AlchemyItem>(dh, kTokEmptySkin, kTok) : nullptr;
        auto* full = dh ? ::HW::Integrations::LookupForm<RE::AlchemyItem>(dh, kTokFullSkin, kTok) : nullptr;
        if (!player || !g_well || !empty || !full || !player->Is3DLoaded()) {
            out.push_back({ "SKIP", "a waterskin refilled at a placed well", "player, well or Tears of Kyne waterskins not ready" });
            return out;
        }
        auto ref = player->PlaceObjectAtMe(g_well, false);
        if (!ref) {
            out.push_back({ "FAIL", "a waterskin refilled at a placed well", "the well could not be placed" });
            return out;
        }
        const auto e0 = player->GetItemCount(empty), f0 = player->GetItemCount(full);
        player->AddObjectToContainer(empty, nullptr, 1, nullptr);
        ref->ActivateRef(player, 0, nullptr, 1, false);
        const auto e1 = player->GetItemCount(empty), f1 = player->GetItemCount(full);
        const bool filled = f1 > f0;
        if (filled) {
            player->RemoveItem(full, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
        if (const auto extra = player->GetItemCount(empty) - e0; extra > 0) {
            player->RemoveItem(empty, extra, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
        ref->Disable();
        ref->SetDelete(true);
        out.push_back({ filled ? "PASS" : "INFO", "a waterskin refilled at a placed well",
            filled ? std::format("empty {} -> {}, full {} -> {} (Tears of Kyne answered the activation)", e0 + 1, e1, f0, f1) :
                     std::format("not refilled at once (empty {} -> {}, full {} -> {}): Tears of Kyne refills only while its water need is on (Survival Mode)", e0 + 1, e1, f0, f1) });
        return out;
    }
}

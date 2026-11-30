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
#include "CampingXP.h"
#include "Settings.h"

namespace HW::CampingXP
{
    namespace
    {
        // Campfire 2026 (ESL) CampfireTentSystem and the globals its _Camp_TentSystem script reads.
        constexpr RE::FormID kTentSystemQuest = 0x000844;  // Campfire.esm CampfireTentSystem
        constexpr RE::FormID kLastSleptDay = 0x000DA5;     // Campfire.esm _Camp_LastSleptDay
        constexpr RE::FormID kGameDay = 0x000037;          // Skyrim.esm GameDay (the tent script's GameDay property)
        constexpr auto       kCampfire = "Campfire.esm"sv;
        constexpr auto       kScript = "_Camp_TentSystem"sv;

        std::atomic<std::int32_t> g_dayAtStart{ -1 };

        template <class T>
        T* Find(RE::FormID a_id, std::string_view a_plugin, std::string_view a_editorID)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* form = dh ? dh->LookupForm<T>(a_id, a_plugin) : nullptr;
            return form ? form : RE::TESForm::LookupByEditorID<T>(a_editorID);
        }
        RE::TESGlobal* GameDay() { return Find<RE::TESGlobal>(kGameDay, "Skyrim.esm"sv, "GameDay"sv); }
        RE::TESGlobal* LastSleptDay() { return Find<RE::TESGlobal>(kLastSleptDay, kCampfire, "_Camp_LastSleptDay"sv); }
        RE::TESQuest*  TentSystem() { return Find<RE::TESQuest>(kTentSystemQuest, kCampfire, "CampfireTentSystem"sv); }

        bool AdvanceCampingSkill(RE::TESQuest* a_quest)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            const auto handle = policy ? policy->GetHandleForObject(a_quest->GetFormType(), a_quest) : 0;
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* args = RE::MakeFunctionArguments();
            return vm->DispatchMethodCall(handle, kScript, "AdvanceCampingSkill"sv, args, cb);
        }
    }

    void OnSleepStart()
    {
        auto* day = GameDay();
        g_dayAtStart = day ? static_cast<std::int32_t>(day->value) : -1;
    }

    void OnShelterSleepStop(std::string_view a_where)
    {
        const auto day = g_dayAtStart.exchange(-1);
        if (!Settings::Get().campingXP || day < 0) {
            return;
        }
        std::string where(a_where);
        SKSE::GetTaskInterface()->AddTask([day, where] {
            auto* last = LastSleptDay();
            auto* quest = TentSystem();
            if (!last || !quest) {
                logger::info("Camping XP: Campfire not found, nothing to award for sleeping in the {}", where);
                return;
            }
            const auto lastDay = static_cast<std::int32_t>(last->value);
            // Campfire's tent compares day-of-month with ">", which stalls for most of a month after a month
            // rolls over; any day other than the last slept one counts here (and resets the shared gate).
            if (day == lastDay) {
                logger::info("Camping XP: already earned for game day {} (slept in the {})", day, where);
                return;
            }
            last->value = static_cast<float>(day);
            const bool ok = AdvanceCampingSkill(quest);
            logger::info("Camping XP: slept in the {} on game day {} (last {}), AdvanceCampingSkill dispatched={}", where, day, lastDay, ok);
        });
    }
}

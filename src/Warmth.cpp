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

#include "Warmth.h"
#include "Settings.h"
#include "Sites.h"

namespace HW::Warmth
{
    namespace
    {
        enum class Kind { kNone, kSMI, kVanillaGlobal };
        Kind             g_kind{ Kind::kNone };
        RE::TESGlobal*   g_coldGlobal{ nullptr };
    }

    const char* Backend()
    {
        switch (g_kind) {
        case Kind::kSMI: return "SurvivalModeImprovedApi.RestoreColdLevel";
        case Kind::kVanillaGlobal: return "Survival_ColdNeedValue global (fallback)";
        default: return "none";
        }
    }

    void Detect()
    {
        if (::HW::Integrations::DllLoaded(L"SurvivalModeImproved.dll")) {
            g_kind = Kind::kSMI;
        } else {
            g_coldGlobal = RE::TESForm::LookupByEditorID<RE::TESGlobal>("Survival_ColdNeedValue"sv);
            g_kind = g_coldGlobal ? Kind::kVanillaGlobal : Kind::kNone;
        }
        logger::info("Warmth backend: {}", Backend());
    }

    void Restore(bool a_entry) { RestoreAmount(Settings::Get().coldRestoreAmount * Sites::SeasonWarmthMul(), a_entry); }  // 0.18.1 #5: winter fires warm more
    void RestoreAmount(float a_amount, bool a_entry)
    {
        const auto amount = a_amount;
        switch (g_kind) {
        case Kind::kSMI:
            {
                // SMI clamps the cold need to [0, max] and refreshes its stage, so a large amount means "fully warm".
                auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
                if (!vm) {
                    return;
                }
                auto* args = RE::MakeFunctionArguments(static_cast<float>(amount));
                RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
                const bool ok = vm->DispatchStaticCall("SurvivalModeImprovedApi"sv, "RestoreColdLevel"sv, args, result);
                if (a_entry || Settings::Get().verboseLog) {
                    logger::info("Warmth: RestoreColdLevel({}) dispatched={}", amount, ok);
                }
                break;
            }
        case Kind::kVanillaGlobal:
            if (g_coldGlobal) {
                const float before = g_coldGlobal->value;
                g_coldGlobal->value = std::max(0.0f, before - amount);
                if (a_entry) {
                    logger::info("Warmth: Survival_ColdNeedValue {} -> {}", before, g_coldGlobal->value);
                }
            }
            break;
        default:
            break;
        }
    }
}

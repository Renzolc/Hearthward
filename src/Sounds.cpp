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


#include "Sounds.h"
#include "Settings.h"

#include <array>
#include <chrono>

namespace HW::Sounds
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        struct Bind
        {
            Cue         cue;
            const char* softPlugin;  // looked up first when that plugin is loaded (empty: skip)
            const char* softEdid;
            const char* vanillaEdid;
            RE::FormID  vanillaId;   // Skyrim.esm local id
            float       volume;
        };

        // Soft forms are Campfire's own markers (SOUN/SNDR). ISC and Audio Overhaul replace vanilla records
        // in place, so the Skyrim.esm IDs already play those packs when they are installed.
        constexpr Bind kBinds[] = {
            { Cue::Setup,     "Campfire.esm", "_Camp_ChopWoodSM",           "NPCHumanWoodChopSD",        0x06C390, 0.85f },
            { Cue::Pack,      "Campfire.esm", "_Camp_GatherBranchesSM",     "DRSSackClose",              0x084D0F, 0.80f },
            { Cue::Place,     "",             "",                           "PHYGenericWoodMediumHSD",  0x03F3E5, 0.75f },
            { Cue::Move,      "",             "",                           "ITMGenericUpSD",           0x03C7BA, 0.70f },
            { Cue::Store,     "",             "",                           "ITMGenericDownSD",         0x03C7B9, 0.70f },
            { Cue::Scrap,     "Campfire.esm", "_Camp_ChopWoodSM",           "NPCHumanWoodChopSD",        0x06C390, 0.75f },
            { Cue::Craft,     "",             "",                           "UISmithingCreateGeneric",  0x10C646, 0.80f },
            { Cue::Unlock,    "Campfire.esm", "_Camp_UISkillsPerkSelect",   "UISkillsPerkSelectASD",     0x0643FE, 0.80f },
            { Cue::Buff,      "Campfire.esm", "_Camp_VisionPowerEnter",     "UISpellLearned",            0x0ECF93, 0.80f },
            { Cue::Ledger,    "",             "",                           "UIQuestUpdate",            0x03C7D1, 0.75f },
            { Cue::RankUp,    "",             "",                           "UISkillIncreaseSD",        0x03C7CF, 0.85f },
            { Cue::MenuOpen,  "Campfire.esm", "_Camp_UISkillsPerkEnter",    "UIMenuBladeOpenSD",         0x03F2BD, 0.70f },
            { Cue::MenuClose, "",             "",                           "UIMenuBladeCloseSD",       0x03F2BF, 0.70f },
            { Cue::Fail,      "",             "",                           "MAGFailSD",                0x03D0D3, 0.70f },
        };

        std::array<clock::time_point, 16> g_last{};
        bool                              g_logged{ false };

        RE::BSISoundDescriptor* AsDesc(RE::TESForm* a_form)
        {
            if (!a_form) {
                return nullptr;
            }
            if (auto* rec = a_form->As<RE::BGSSoundDescriptorForm>()) {
                return rec;
            }
            if (auto* soun = a_form->As<RE::TESSound>(); soun && soun->descriptor) {
                return soun->descriptor;
            }
            return nullptr;
        }

        RE::BSISoundDescriptor* Resolve(const Bind& a_b)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (a_b.softPlugin && *a_b.softPlugin && a_b.softEdid && *a_b.softEdid && dh) {
                if (auto* file = ::HW::Integrations::LookupLoadedModByName(dh, a_b.softPlugin); file) {
                    if (auto* d = AsDesc(RE::TESForm::LookupByEditorID(a_b.softEdid))) {
                        return d;
                    }
                }
            }
            if (a_b.vanillaEdid && *a_b.vanillaEdid) {
                if (auto* d = AsDesc(RE::TESForm::LookupByEditorID(a_b.vanillaEdid))) {
                    return d;
                }
            }
            if (dh && a_b.vanillaId) {
                if (auto* d = AsDesc(::HW::Integrations::LookupForm(dh, a_b.vanillaId, "Skyrim.esm"))) {
                    return d;
                }
            }
            return nullptr;
        }
    }

    void Play(Cue a_cue)
    {
        const auto& st = Settings::Get();
        if (!st.campSounds) {
            return;
        }
        const auto i = static_cast<std::size_t>(a_cue);
        if (i >= g_last.size()) {
            return;
        }
        const auto now = clock::now();
        if (now - g_last[i] < std::chrono::milliseconds(250)) {
            return;
        }
        g_last[i] = now;

        const Bind* bind = nullptr;
        for (const auto& b : kBinds) {
            if (b.cue == a_cue) {
                bind = &b;
                break;
            }
        }
        if (!bind) {
            return;
        }
        auto* desc = Resolve(*bind);
        auto* mgr = RE::BSAudioManager::GetSingleton();
        if (!desc || !mgr) {
            if (!g_logged) {
                logger::warn("Sounds: no descriptor for cue {} ({})", i, bind->vanillaEdid);
            }
            return;
        }
        RE::BSSoundHandle handle;
        if (!mgr->GetSoundHandle(handle, desc) || !handle.IsValid()) {
            // a TESSound / SNDR that GetSoundHandle refused: the form-id play still works for many of them
            if (bind->vanillaId) {
                mgr->Play(bind->vanillaId);
            }
            return;
        }
        const float vol = std::clamp(bind->volume * st.campSoundVolume, 0.0f, 1.0f);
        handle.SetVolume(vol);
        if (auto* p = RE::PlayerCharacter::GetSingleton()) {
            const auto pos = p->GetPosition();
            handle.SetPosition(pos);
        }
        handle.Play();
        if (!g_logged) {
            logger::info("Sounds: camp cues ready (Campfire soft forms {}, volume {:.2f})",
                RE::TESDataHandler::GetSingleton() && ::HW::Integrations::LookupLoadedModByName(RE::TESDataHandler::GetSingleton(), "Campfire.esm") ? "on" : "off",
                st.campSoundVolume);
            g_logged = true;
        }
    }
}

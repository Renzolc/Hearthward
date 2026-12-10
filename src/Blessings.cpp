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

#include "Blessings.h"
#include "Layouts.h"
#include "Settings.h"

namespace HW::Blessings
{
    namespace
    {
        using clock = std::chrono::steady_clock;
        constexpr std::string_view kPlugin = "Hearthward.esp"sv;
        constexpr std::uint32_t    kVersion = 1;
        constexpr std::size_t      kN = std::size(Layouts::kDeities);

        std::array<bool, kN> g_blessed{};
        std::array<RE::TESGlobal*, kN> g_globs{};
        RE::TESGlobal* g_maraLastPrayed{ nullptr };
        bool g_installed{ false };

        std::string Lower(std::string_view a_s)
        {
            std::string out(a_s);
            std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return out;
        }

        // "Blessing of the Magna-Ge" -> the deity whose key (without "the ") is the longest match of the rest.
        std::int32_t DeityIn(std::string_view a_rest)
        {
            const auto rest = Lower(a_rest);
            std::int32_t best = -1;
            std::size_t  bestLen = 0;
            for (std::size_t i = 0; i < kN; ++i) {
                auto key = Lower(Layouts::kDeities[i].key);
                if (key.starts_with("the ")) {
                    key = key.substr(4);
                }
                if (key.size() > bestLen && rest.find(key) != std::string::npos) {
                    best = static_cast<std::int32_t>(i);
                    bestLen = key.size();
                }
            }
            return best;
        }

        std::int32_t DeityAfter(std::string_view a_name, std::string_view a_prefix)
        {
            const auto n = Lower(a_name);
            const auto p = n.find(a_prefix);
            return p == std::string::npos ? -1 : DeityIn(std::string_view(n).substr(p + a_prefix.size()));
        }

        void Publish()
        {
            const bool gate = Settings::Get().gateShrinesByBlessing;
            for (std::size_t i = 0; i < kN; ++i) {
                if (g_globs[i]) {
                    g_globs[i]->value = (!gate || g_blessed[i]) ? 1.0f : 0.0f;
                }
            }
        }

        bool Mark(std::size_t a_i, std::string_view a_how)
        {
            if (a_i >= kN || g_blessed[a_i]) {
                return false;
            }
            g_blessed[a_i] = true;
            logger::info("Blessings: {} counts as blessed ({}) - its centre shrine is now craftable", Layouts::kDeities[a_i].key, a_how);
            return true;
        }

        void Scan(bool a_report)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            bool changed = false;
            if (auto* mt = player->AsMagicTarget()) {
                if (auto* list = mt->GetActiveEffectList()) {
                    for (auto* ae : *list) {
                        auto* spell = ae ? ae->spell : nullptr;
                        if (!spell) {
                            continue;
                        }
                        if (const auto d = DeityAfter(spell->GetName(), "blessing of "); d >= 0) {
                            changed |= Mark(static_cast<std::size_t>(d), std::format("active '{}' {:08X}", spell->GetName(), spell->GetFormID()));
                        }
                    }
                }
            }
            for (auto* spell : player->GetActorRuntimeData().addedSpells) {
                if (!spell) {
                    continue;
                }
                if (const auto d = DeityAfter(spell->GetName(), "follower of "); d >= 0) {
                    changed |= Mark(static_cast<std::size_t>(d), std::format("Wintersun follower spell '{}' {:08X}", spell->GetName(), spell->GetFormID()));
                }
            }
            if (g_maraLastPrayed && !::HW::Integrations::Blocked("Wintersun - Faiths of Skyrim.esp") && g_maraLastPrayed->value > 0.0f) {  // 0.50.0: the Wintersun switch
                if (const auto d = DeityIn("mara"); d >= 0) {
                    changed |= Mark(static_cast<std::size_t>(d), std::format("WSN_Effect_Global_MaraLastPrayed {:.2f}", g_maraLastPrayed->value));
                }
            }
            if (changed || a_report) {
                Publish();
            }
            if (a_report) {
                std::string list;
                for (std::size_t i = 0; i < kN; ++i) {
                    if (g_blessed[i]) {
                        list += (list.empty() ? "" : ", ") + std::string(Layouts::kDeities[i].key);
                    }
                }
                logger::info("Blessings: gating {}; {} of {} deities blessed so far: {}", Settings::Get().gateShrinesByBlessing ? "on" : "off (every shrine craftable)",
                    std::ranges::count(g_blessed, true), kN, list.empty() ? "none" : list);
            }
        }
    }

    void Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        std::size_t found = 0;
        for (std::size_t i = 0; i < kN; ++i) {
            g_globs[i] = dh ? ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kGlobBase + static_cast<RE::FormID>(i), kPlugin) : nullptr;
            found += g_globs[i] != nullptr;
        }
        g_maraLastPrayed = RE::TESForm::LookupByEditorID<RE::TESGlobal>("WSN_Effect_Global_MaraLastPrayed"sv);
        g_installed = true;
        logger::info("Blessings: {} of {} shrine gates found, Wintersun Mara global {}", found, kN, g_maraLastPrayed ? "found" : "not found");
    }

    void OnGameReady()
    {
        if (g_installed) {
            Scan(true);
        }
    }

    void Tick()
    {
        static clock::time_point last{};
        if (!g_installed) {
            return;
        }
        if (const auto t = clock::now(); t - last >= std::chrono::seconds(2)) {
            last = t;
            Scan(false);
        }
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        std::uint32_t n = static_cast<std::uint32_t>(std::ranges::count(g_blessed, true));
        a_intfc->WriteRecordData(n);
        for (std::size_t i = 0; i < kN; ++i) {
            if (!g_blessed[i]) {
                continue;
            }
            const std::string_view key = Layouts::kDeities[i].key;  // by name: survives deity-table changes
            const auto len = static_cast<std::uint16_t>(key.size());
            a_intfc->WriteRecordData(len);
            a_intfc->WriteRecordData(key.data(), len);
        }
    }

    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        if (a_version != kVersion) {
            return;
        }
        std::uint32_t n = 0;
        a_intfc->ReadRecordData(n);
        for (std::uint32_t k = 0; k < n && k < 1000; ++k) {
            std::uint16_t len = 0;
            a_intfc->ReadRecordData(len);
            std::string key(len, '\0');
            if (len) {
                a_intfc->ReadRecordData(key.data(), len);
            }
            for (std::size_t i = 0; i < kN; ++i) {
                if (key == Layouts::kDeities[i].key) {
                    g_blessed[i] = true;
                }
            }
        }
        logger::info("Co-save: {} deities blessed before", std::ranges::count(g_blessed, true));
    }

    void Revert()
    {
        g_blessed.fill(false);
    }

    bool Blessed(std::size_t a_deity)
    {
        return a_deity < kN && (g_blessed[a_deity] || !Settings::Get().gateShrinesByBlessing);
    }
}

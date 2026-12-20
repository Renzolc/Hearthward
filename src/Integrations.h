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
#pragma once
#include <array>
#include <cstdint>
#include <string_view>

// 0.50.0 (Renzo: "hearthward has built in support for various mods i told you about, intergrate that support in the SKSE menu"): one place
// that knows every mod Hearthward works with. Each is found at run time (a plugin by name, an SKSE DLL by its module) and has an on / off
// switch on the Mod Support page ([Integrations] b<Key> in Hearthward.ini, default on). A mod switched off is treated exactly as if it were
// not installed: every Hearthward lookup of its plugin goes through LookupForm / LookupModByName below and finds nothing, and its DLL is
// not seen, so Hearthward falls back to its own default behaviour. Most switches take effect at once; a few (read once when the game
// loads its data or a save) on the next save load, as the page says.
namespace HW::Integrations
{
    enum class Mod : std::uint8_t
    {
        kWintersun,
        kCampfire,
        kSurvivalMode,
        kSurvivalModeImproved,
        kPredatorVision,
        kAHorsesLife,
        kTearsOfKyne,
        kGourmet,
        kCACO,
        kTentapalooza,
        kCraftFromContainers,
        kSeasons,
        kSimpleHunting,
        kBetterVampires,
        kSkyBuild,
        kMissives,  // 0.51.0 (appended)
        kWayshrines,  // 0.53.4 (appended)
        kCloaks,      // 0.55.6 (appended)
        kCount
    };
    constexpr std::size_t kCount = static_cast<std::size_t>(Mod::kCount);

    struct Def
    {
        Mod                               mod;
        const char*                       key;    // the INI key's suffix: [Integrations] b<key>
        const char*                       name;   // as the page shows it
        std::array<const char*, 10>       files;  // plugins (.esp/.esm/.esl) and SKSE DLLs (.dll) that count as this mod
        const char*                       what;   // what Hearthward does with it
        const char*                       off;    // what switching it off means
        bool                              atLoad; // the switch is read when the game loads its data or a save
    };
    const std::array<Def, kCount>& Defs();
    const Def&                     DefOf(Mod a_mod);

    bool Installed(Mod a_mod);  // a plugin of it is loaded, or its DLL is
    bool Enabled(Mod a_mod);    // its switch ([Integrations] b<Key>)
    bool On(Mod a_mod);         // installed and enabled
    std::string_view FoundAs(Mod a_mod);  // the file it was found by ("" none)
    void SetEnabled(Mod a_mod, bool a_on);  // the page: also saved to the INI by the caller (Settings::Save)

    // true when this plugin or DLL belongs to a mod whose switch is off (Hearthward then behaves as if it were not installed)
    bool Blocked(std::string_view a_file) noexcept;

    // the lookups Hearthward makes of other mods' plugins, with the switch applied
    template <class T = RE::TESForm, class DH>
    T* LookupForm(DH* a_dh, RE::FormID a_id, std::string_view a_plugin)
    {
        if (!a_dh || Blocked(a_plugin)) {
            return nullptr;
        }
        if constexpr (std::is_same_v<T, RE::TESForm>) {
            return const_cast<RE::TESDataHandler*>(a_dh)->LookupForm(a_id, a_plugin);
        } else {
            return const_cast<RE::TESDataHandler*>(a_dh)->template LookupForm<T>(a_id, a_plugin);
        }
    }
    template <class DH>
    RE::FormID LookupFormID(DH* a_dh, RE::FormID a_id, std::string_view a_plugin)
    {
        return a_dh && !Blocked(a_plugin) ? const_cast<RE::TESDataHandler*>(a_dh)->LookupFormID(a_id, a_plugin) : 0;
    }
    template <class DH>
    const RE::TESFile* LookupModByName(DH* a_dh, std::string_view a_name)
    {
        return a_dh && !Blocked(a_name) ? const_cast<RE::TESDataHandler*>(a_dh)->LookupModByName(a_name) : nullptr;
    }
    template <class DH>
    const RE::TESFile* LookupLoadedModByName(DH* a_dh, std::string_view a_name)
    {
        return a_dh && !Blocked(a_name) ? const_cast<RE::TESDataHandler*>(a_dh)->LookupLoadedModByName(a_name) : nullptr;
    }
    template <class DH>
    const RE::TESFile* LookupLoadedLightModByName(DH* a_dh, std::string_view a_name)
    {
        return a_dh && !Blocked(a_name) ? const_cast<RE::TESDataHandler*>(a_dh)->LookupLoadedLightModByName(a_name) : nullptr;
    }
    bool DllLoaded(const wchar_t* a_dll);  // an SKSE DLL is loaded and its mod is not switched off

    void LogState();  // the log's "Mod support" lines
}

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


#include "Integrations.h"
#include "Settings.h"

namespace HW::Integrations
{
    namespace
    {
        using M = Mod;
        // what each mod is found by and what Hearthward does with it (README "Requirements" and the code that uses it)
        const std::array<Def, kCount> kDefs{ {
            { M::kWintersun, "Wintersun", "Wintersun - Faiths of Skyrim", { "Wintersun - Faiths of Skyrim.esp" },
                "32 more deities for a lair's centre shrine; camp shrines you unlock by praying at a deity's shrine (Shrines category at the "
                "Builder Workbench); the prayer mat, which multiplies the favor of a prayer said on it.",
                "No Wintersun deities at the lair, the camp shrines and the prayer mat stay locked (built ones stay but act as plain decor), "
                "and no prayer is boosted.", false },
            { M::kCampfire, "Campfire", "Campfire (Complete Camping System)", { "Campfire.esm" },
                "The camp fire is Campfire's (lit by Campfire's own fire system), Campfire's tents and sounds in the camp layouts, Camping skill "
                "XP for sleeping at camp, Campfire's legality warning.",
                "Hearthward's own fire (lit for 1 Firewood), vanilla pieces and sounds, no Camping XP.", false },
            { M::kSurvivalMode, "SurvivalMode", "Survival Mode (Creation Club)", { "ccqdrsse001-survivalmode.esl" },
                "Rest at camp eases Survival exhaustion; cooked camp meat counts as Survival food.", "Rest and food follow the vanilla rules only.", true },
            { M::kSurvivalModeImproved, "SurvivalModeImproved", "Survival Mode Improved", { "SurvivalModeImproved.dll" },
                "Camp and dome warmth use its cold need; the route table's fast travel works with its travel block.",
                "Warmth uses the vanilla Survival cold globals only.", true },
            { M::kPredatorVision, "PredatorVision", "Predator Vision", { "Predator Vision.esp", "Predator Vision - Sense Dead.esp" },
                "Completing the Hunter's Totem (the Hunter's Path) grants Predator Vision's own toggle power (with the cast fix).",
                "The completed Hunter's Totem grants vanilla Night Eye instead.", false },
            { M::kAHorsesLife, "AHorsesLife", "A Horse's Life", { "AHorsesLife.esl" },
                "Its horses count as yours (hitching post, Horse's Rest, route table); its horse feed is a camp supply and feeds the horse on a "
                "route-table trip by trip length.",
                "Only vanilla player horses; the route table uses Hearthward's Horsefeed only.", false },
            { M::kTearsOfKyne, "TearsOfKyne", "Tears of Kyne", { "Tears of Kyne.esp" },
                "The camp well is one of its refill points (waterskins and bottles).", "The well gives a CACO Jug of Water, or just a drink.", true },
            { M::kGourmet, "Gourmet", "Gourmet - A Cooking Overhaul", { "Gourmet.esp" },
                "Its recipes show at the camp's cooking pot; its ingredients are camp supplies (Store all supplies, crafting loans).",
                "Vanilla cooking pot recipes and supplies only.", false },
            { M::kCACO, "CACO", "Complete Alchemy & Cooking Overhaul", { "Complete Alchemy & Cooking Overhaul.esp" },
                "Its recipes and ingredients at camp; the camp well draws a Jug of Water.", "Vanilla recipes and supplies; the well is only a drink.", false },
            { M::kTentapalooza, "Tentapalooza", "Tentapalooza", { "Tentapalooza.esp" },
                "Sleeping in its Conjure Lair or Memory of Spring gives Campfire Camping XP.", "No XP from Tentapalooza's shelters.", true },
            { M::kCraftFromContainers, "CraftFromContainers", "Craft-from-containers mods",
                { "Linked Crafting Storage.esp", "LinkedCraftingStorage.esp", "CraftingInventoryExtender.esp", "Crafting Inventory Extender.esp",
                    "CraftFromContainers.esp", "Craft From Containers.esp", "CraftFromContainers.dll", "CraftingFromContainers.dll", "LinkedCraftingStorage.dll",
                    "CraftingInventoryExtender.dll" },
                "Hearthward leaves crafting from camp storage to that mod (its own borrowing stays off, so nothing is counted twice).",
                "Hearthward's own crafting from camp storage turns on beside it (bCraftFromStorage).", true },
            { M::kSeasons, "Seasons", "Seasons of Skyrim / Seasonal Landscapes", { "po3_SeasonsOfSkyrim.dll", "Seasonal Landscapes.esp" },
                "The seasonal rested effect follows Seasons of Skyrim's season.", "The season comes from the in-game calendar.", true },
            { M::kSimpleHunting, "SimpleHunting", "Simple Hunting Overhaul", { "Simple Hunting Overhaul.esp" },
                "The Hunter's Camp skinning buff shortens its skinning times.", "The buff changes only Hearthward's own skinning.", true },
            { M::kBetterVampires, "BetterVampires", "Better Vampires", { "Better Vampires.esp" },
                "The Night Roost shields you from its sun-burn effects too.", "Only the vanilla vampire sun effects are handled.", true },
            { M::kSkyBuild, "SkyBuild", "SkyBuild", { "SkyBuild.dll" },
                "SkyBuild already rebuilds navmesh, so Hearthward's copy of its navmesh code stays off (it never runs twice).",
                "Hearthward builds lair navmesh itself even with SkyBuild loaded (it may then run twice: leave this on).", true },
            // 0.51.0: Missives (Nexus 17576), found by its plugin; its bounty jobs are found by their quests (src/Missives.cpp)
            { M::kMissives, "Missives", "Missives", { "Missives.esp" },
                "The camp Missive Board (Camp basics at the Builder Workbench): it posts the hold's Missives bounties (kill and hunt jobs) "
                "the way a town board posts its jobs.",
                "The Missive Board recipe is hidden and a built board posts nothing new (jobs already on it stay).", false },
            // 0.53.4: Wayshrines of the Holds (Nexus 35482), found by its plugin; its hold wayshrines' own teleport spells (src/Wayshrine.inl)
            { M::kWayshrines, "Wayshrines", "Wayshrines of the Holds", { "Wayshrines of the Holds.esp" },
                "The camp wayshrine (Camp basics at the Builder Workbench): it travels to the nine hold wayshrines for an Attunement Stone, and "
                "from any hold wayshrine the Hearthward page takes you back to it.",
                "The camp wayshrine recipe is hidden and a built one stays quiet.", false },
            // 0.55.6: Cloaks of Skyrim (Nexus 6369), found by its plugin (standard or No Imperial); camp Spinning Wheel without Fryssa's Guide
            { M::kCloaks, "Cloaks", "Cloaks of Skyrim", { "Cloaks - No Imperial.esp", "Cloaks.esp" },
                "The Spinning Wheel (Crafting at the Builder Workbench); its recipes do not need Fryssa's Guide in your pack.",
                "The Spinning Wheel recipe is hidden and its recipes keep their Fryssa's Guide requirement.", false },
        } };

        std::array<std::string, kCount>       g_found{};    // the file it was found by
        std::array<bool, kCount>              g_scanned{};  // looked for (once the data is loaded)
        std::atomic<std::uint32_t>            g_offMask{ 0 };

        bool IsDll(std::string_view a_f) { return a_f.size() > 4 && (a_f.ends_with(".dll") || a_f.ends_with(".DLL")); }
        bool Same(std::string_view a, std::string_view b)
        {
            return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
        }
        std::wstring Wide(std::string_view a_s) { return std::wstring(a_s.begin(), a_s.end()); }
        void Scan(Mod a_mod)
        {
            const auto i = static_cast<std::size_t>(a_mod);
            auto*      dh = RE::TESDataHandler::GetSingleton();
            if (g_scanned[i] || !dh) {
                return;
            }
            for (const auto* f : kDefs[i].files) {
                if (!f) {
                    break;
                }
                const std::string_view fv{ f };
                bool                   have = false;
                if (IsDll(fv)) {
                    have = REX::W32::GetModuleHandleW(Wide(fv).c_str()) != nullptr;
                    if (!have && a_mod == M::kCraftFromContainers) {  // Storage.inl looks for these on disk as well
                        std::error_code ec;
                        have = std::filesystem::exists(std::filesystem::path("Data/SKSE/Plugins") / f, ec);
                    }
                } else {
                    have = dh->LookupLoadedModByName(fv) || dh->LookupLoadedLightModByName(fv);
                }
                if (have) {
                    g_found[i] = f;
                    break;
                }
            }
            g_scanned[i] = true;
        }
        void Publish()
        {
            std::uint32_t mask = 0;
            const auto&   s = Settings::Get();
            for (std::size_t i = 0; i < kCount; ++i) {
                if (!s.integration[i]) {
                    mask |= 1u << i;
                }
            }
            g_offMask = mask;
        }
    }

    const std::array<Def, kCount>& Defs() { return kDefs; }
    const Def&                     DefOf(Mod a_mod) { return kDefs[static_cast<std::size_t>(a_mod)]; }

    bool Installed(Mod a_mod)
    {
        Scan(a_mod);
        return !g_found[static_cast<std::size_t>(a_mod)].empty();
    }
    bool Enabled(Mod a_mod) { return Settings::Get().integration[static_cast<std::size_t>(a_mod)]; }
    bool On(Mod a_mod) { return Enabled(a_mod) && Installed(a_mod); }
    std::string_view FoundAs(Mod a_mod)
    {
        Scan(a_mod);
        return g_found[static_cast<std::size_t>(a_mod)];
    }
    void SetEnabled(Mod a_mod, bool a_on)
    {
        Settings::Get().integration[static_cast<std::size_t>(a_mod)] = a_on;
        Publish();
        logger::info("Mod support: {} switched {}", DefOf(a_mod).name, a_on ? "on" : "off");
    }

    bool Blocked(std::string_view a_file) noexcept
    {
        auto mask = g_offMask.load(std::memory_order_relaxed);
        if (!mask) {
            static std::once_flag once;  // the INI is read before any lookup; publish its switches on first use
            std::call_once(once, [] { Publish(); });
            mask = g_offMask.load(std::memory_order_relaxed);
            if (!mask) {
                return false;
            }
        }
        for (std::size_t i = 0; i < kCount; ++i) {
            if (!(mask & (1u << i))) {
                continue;
            }
            for (const auto* f : kDefs[i].files) {
                if (!f) {
                    break;
                }
                if (Same(a_file, f)) {
                    return true;
                }
            }
        }
        return false;
    }
    bool DllLoaded(const wchar_t* a_dll)
    {
        if (!a_dll || !REX::W32::GetModuleHandleW(a_dll)) {
            return false;
        }
        std::string n;
        for (const wchar_t* c = a_dll; *c; ++c) {
            n.push_back(static_cast<char>(*c));
        }
        return !Blocked(n);
    }

    void LogState()
    {
        Publish();
        for (const auto& d : kDefs) {
            const bool inst = Installed(d.mod);
            logger::info("Mod support: {}: {}{}", d.name, inst ? std::format("installed ({})", FoundAs(d.mod)) : std::string("not found"),
                Enabled(d.mod) ? "" : ", switched off on the Mod Support page (Hearthward acts as if it were not installed)");
        }
    }
}

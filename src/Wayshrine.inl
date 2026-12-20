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


// 0.53.4 Wayshrines support (GGMA-229; Renzo: a camp wayshrine that travels through the Wayshrines of the Holds network). Wayshrines of the
// Holds (Nexus 35482) is found at run time (Integrations::Mod::kWayshrines, [Integrations] bModWayshrines); nothing of it is a master.
//  * The camp wayshrine (HW_CampWayshrine, a Hearthward activator, since 0.53.9 on the vanilla NocturnalBasin mesh and collision (the pedestal and bowl of the hold wayshrines), with a blue flame) is crafted
//    at the Builder Workbench (Camp basics) while HW_HasWayshrines is 1; it stands on the camp's outer ring (src/RingSlotMath.h).
//  * Using it: travel to any of the nine hold wayshrines. Hearthward casts that wayshrine's own teleport spell from the mod (its own
//    markers, its own arrival), and it costs what a hold wayshrine costs: you need an Attunement Stone or the Attunement Module, and one
//    Attunement Stone is used up. Or receive the Traveler's blessing: the mod's own AC_AltarTravelerBlessing ("Blessing of the Traveler",
//    Wayshrines of the Holds.esp 0x1870E7: stamina regenerates 15% faster and you move 15% faster for 8 hours, and it cures diseases),
//    cast on you exactly as its hold wayshrines cast it (Renzo: "give the same travelers buff"), so it refreshes rather than stacks.
//  * The camp as a destination: standing at any hold wayshrine of the mod (within 15 m), the Hearthward page's "Travel to your camp
//    wayshrine" takes you to your camp's wayshrine for the same price.
        namespace Way
        {
            constexpr const char* kPlugin = "Wayshrines of the Holds.esp";
            constexpr RE::FormID  kStone = 0x00AB4F, kModule = 0x00FC5E, kShrineActi = 0x00AB2F;
            struct Dest { const char* name; RE::FormID spell; };
            constexpr std::array<Dest, 9> kDest{ { { "Whiterun", 0x098F15 }, { "Solitude", 0x0AD333 }, { "Windhelm", 0x0AD339 }, { "Riften", 0x0AD331 },
                { "Markarth", 0x0AD335 }, { "Falkreath", 0x0AD32E }, { "Morthal", 0x0AD32F }, { "Dawnstar", 0x0AD337 }, { "Winterhold", 0x0AD33B } } };
            constexpr float kNearShrine = 1000.0f;
            constexpr RE::FormID kTravelerBlessing = 0x1870E7;  // AC_AltarTravelerBlessing, the hold wayshrines' TempleBlessing
            // Hearthward.esp id, kept stable in esp/build_ids.json (ACTI:HW_CampWayshrine; tests/test_esp_0534.py checks it)
            constexpr RE::FormID kCampWayshrineActi = 0xE17;

            template <class T>
            T* Get(RE::FormID a_id)
            {
                auto* dh = RE::TESDataHandler::GetSingleton();
                return dh && Integrations::On(Integrations::Mod::kWayshrines) ? ::HW::Integrations::LookupForm<T>(dh, a_id, kPlugin) : nullptr;
            }
            RE::TESBoundObject* CampBase()
            {
                auto* dh = RE::TESDataHandler::GetSingleton();
                return dh ? ::HW::Integrations::LookupForm<RE::TESObjectACTI>(dh, kCampWayshrineActi, "Hearthward.esp") : nullptr;
            }
            bool Ready() { return Get<RE::TESObjectMISC>(kStone) && Get<RE::SpellItem>(kDest[0].spell); }
            // the price of one trip: an Attunement Stone or the Module in your pack; a Stone is used up
            bool Pay(RE::PlayerCharacter* a_p)
            {
                auto* stone = Get<RE::TESObjectMISC>(kStone);
                auto* mod = Get<RE::TESObjectMISC>(kModule);
                const auto ns = stone ? CountItem(a_p, stone) : 0;
                const auto nm = mod ? CountItem(a_p, mod) : 0;
                if (ns <= 0 && nm <= 0) {
                    Notify("You need an Attunement Stone (or the Attunement Module) to travel by wayshrine.");
                    return false;
                }
                if (ns > 0) {
                    a_p->RemoveItem(stone, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                }
                return true;
            }
            void TravelTo(std::size_t a_i)
            {
                auto* p = RE::PlayerCharacter::GetSingleton();
                auto* sp = a_i < kDest.size() ? Get<RE::SpellItem>(kDest[a_i].spell) : nullptr;
                if (!p || !sp) {
                    Notify("Wayshrines of the Holds is not active: the wayshrine is quiet.");
                    return;
                }
                if (!Pay(p)) {
                    return;
                }
                logger::info("Wayshrines: camp wayshrine to the {} wayshrine (spell {:08X})", kDest[a_i].name, sp->GetFormID());
                if (auto* mc = p->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)) {
                    mc->CastSpellImmediate(sp, false, p, 1.0f, false, 0.0f, nullptr);
                }
            }
            void Blessing()
            {
                auto* p = RE::PlayerCharacter::GetSingleton();
                auto* sp = Get<RE::SpellItem>(kTravelerBlessing);
                if (!p || !sp) {
                    logger::warn("Wayshrines: Blessing of the Traveler (AC_AltarTravelerBlessing {:06X} in {}) not found: no blessing given", kTravelerBlessing, kPlugin);
                    Notify("The wayshrine's blessing is not there (Wayshrines of the Holds' Blessing of the Traveler was not found).");
                    return;
                }
                if (auto* mc = p->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)) {
                    mc->CastSpellImmediate(sp, false, p, 1.0f, false, 0.0f, p);  // as the hold wayshrines: TempleBlessing.Cast(player, player)
                }
                logger::info("Wayshrines: Blessing of the Traveler ({:08X}) cast from the camp wayshrine", sp->GetFormID());
                Notify("Blessing of the Traveler: you move and recover stamina faster for 8 hours.");
            }
            void ShowPage(std::size_t a_page)
            {
                g_boardActs.clear();
                std::vector<std::string> labels;
                const std::size_t        first = a_page == 0 ? 0 : 5, last = a_page == 0 ? 5 : kDest.size();
                for (std::size_t i = first; i < last; ++i) {
                    labels.emplace_back(kDest[i].name);
                    g_boardActs.push_back([i] { TravelTo(i); });
                }
                labels.emplace_back(a_page == 0 ? "More" : "Back");
                g_boardActs.push_back([a_page] { ShowPage(a_page == 0 ? 1 : 0); });
                ShowButtons("Travel to which hold wayshrine? (uses an Attunement Stone)", labels);
            }
        }
        bool IsCampWayshrine(RE::TESForm* a_base)
        {
            auto* b = Way::CampBase();
            return b && a_base == b;
        }
        void UseWayshrine()
        {
            const bool ready = Way::Ready();
            logger::info("Wayshrines: Camp Wayshrine activated (ready={})", ready);
            if (!ready) {
                Notify("The camp wayshrine needs Wayshrines of the Holds (installed and switched on in Mod Support).");
                return;
            }
            g_boardActs.clear();
            g_boardActs.push_back([] { Way::ShowPage(0); });
            g_boardActs.push_back([] { Way::Blessing(); });
            g_boardActs.push_back([] {});
            ShowButtons("Camp wayshrine", { "Travel", "Receive the Traveler's blessing", "Leave" });
        }

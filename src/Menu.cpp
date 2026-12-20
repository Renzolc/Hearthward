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

#include "Menu.h"
#include "Arrange.h"
#include "Bundles.h"
#include "ThreeTotems.h"
#include "Lair.h"
#include "KeyMap.h"
#include "Layouts.h"
#include "Settings.h"
#include "Sites.h"
#include "Unlocks.h"
#include "Quota.h"
#include "Shrines.h"  // 0.50.0 the Mod Support page
#include "Missives.h"  // 0.51.0
#include "RE/C/CraftingMenu.h"
#include "RE/C/ConstructibleObjectMenu.h"
#include "SKSEMenuFramework.h"  // SKSE Menu Framework 3 API header (LGPL-2.1; third_party/skse-menu-framework)

namespace HW::Menu
{
    namespace
    {
        namespace ImGui = ImGuiMCP;

        std::string g_saved;  // result line of the last save, shown under the buttons

        void Help(const char* a_text)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(?)");
            if (ImGui::IsItemHovered()) {
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
                ImGui::TextUnformatted(a_text);
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
        }
        void Check(const char* a_label, bool& a_v, const char* a_help)
        {
            ImGui::Checkbox(a_label, &a_v);
            Help(a_help);
        }
        void SliderF(const char* a_label, float& a_v, float a_min, float a_max, const char* a_fmt, const char* a_help)
        {
            if (ImGui::SliderFloat(a_label, &a_v, a_min, a_max, a_fmt)) {
                a_v = std::clamp(a_v, a_min, a_max);
            }
            Help(a_help);
        }
        void SliderI(const char* a_label, int& a_v, int a_min, int a_max, const char* a_help)
        {
            if (ImGui::SliderInt(a_label, &a_v, a_min, a_max)) {
                a_v = std::clamp(a_v, a_min, a_max);
            }
            Help(a_help);
        }
        void SaveButtons()
        {
            ImGui::Spacing();
            ImGui::Separator();
            if (ImGui::Button("Save to INI")) {
                g_saved = Settings::Get().Save() ? "Saved to Data/SKSE/Plugins/Hearthward.ini." : "Could not write the INI (see Hearthward.log).";
            }
            ImGui::SameLine();
            if (ImGui::Button("Reload from INI")) {
                Settings::Get().Load();
                g_saved = "Reloaded from the INI.";
            }
            ImGui::TextDisabled("Changes apply now; Save to INI keeps them for the next start-up.");
            if (!g_saved.empty()) {
                ImGui::TextUnformatted(g_saved.c_str());
            }
        }

        // ---- 0.37.2: the settings pages, sorted by what they do for the player (see CHANGELOG 0.37.2 for what moved) ----
        // A distance kept in game units, shown in meters (70 units = 1 m).
        void SliderM(const char* a_label, float& a_units, float a_minM, float a_maxM, const char* a_help)
        {
            float m = a_units / Settings::kUnitsPerMeter;
            if (ImGui::SliderFloat(a_label, &m, a_minM, a_maxM, "%.1f m")) {
                a_units = std::clamp(m, a_minM, a_maxM) * Settings::kUnitsPerMeter;
            }
            Help(a_help);
        }
        void Note(const char* a_text)
        {
            ImGui::TextWrapped("%s", a_text);
        }

        // Hotkeys of the move mode. Every key is rebound by pressing the new one; it works at once (the move mode reads the setting every frame)
        // and is written to the INI the moment it changes.
        struct KeyCtl
        {
            const char* label;
            int Settings::*field;
            int         def;
            const char* help;
        };
        constexpr KeyCtl kKeyCtls[] = {
            { "Move a piece / set it down", &Settings::arrangeKey, 0x25, "Look at a piece of your camp and press it to pick the piece up; it follows your view onto the ground or the foundation. Press it again (or click) to set the piece down. Default K. Off turns moving off. G is used by Wayfarer and RideAlong." },
            { "Put back where it was", &Settings::arrangeCancel, 0xD2, "While holding a piece: cancel and put it back where you picked it up. Default Insert. (Esc also does it.) Delete and Backspace delete the held piece." },
            { "Back to its own spot", &Settings::arrangeReset, 0x35, "While holding a piece: send it back to its own spot in the camp and forget where you had put it (a built piece goes back into the stash). Default /." },
            { "Turn left", &Settings::arrangeTurnLeft, 0x2C, "While holding a piece: turn it one step left (the mouse wheel turns it too). Default Z." },
            { "Turn right", &Settings::arrangeTurnRight, 0x2D, "While holding a piece: turn it one step right. Default X." },
            { "Raise", &Settings::arrangeRaise, 0xC9, "While holding a piece: lift it up (Alt + wheel does it too). Default Page Up." },
            { "Lower", &Settings::arrangeLower, 0xD1, "While holding a piece: lower it. Default Page Down." },
            { "Bring nearer", &Settings::arrangeNearer, 0xC7, "While holding a piece: pull it toward you (Ctrl + wheel does it too). Default Home." },
            { "Push farther", &Settings::arrangeFarther, 0xCF, "While holding a piece: push it away from you. Default End." },
            { "Snap to grid on / off", &Settings::arrangeSnap, 0x30, "While holding a piece: switch the grid and angle snap on or off. Default B." },
            { "Lean with the ground on / off", &Settings::arrangeAlignKey, 0x31, "While holding a small prop: switch leaning with the surface under it on or off. Default N." },
        };
        constexpr std::size_t kKeyCount = std::size(kKeyCtls);
        int         g_keyCapture{ -1 };  // the row waiting for a key press
        std::string g_keyMsg;

        void KeyCodes(int (&a_out)[kKeyCount])
        {
            auto& s = Settings::Get();
            for (std::size_t i = 0; i < kKeyCount; ++i) {
                a_out[i] = s.*(kKeyCtls[i].field);
            }
        }
        // true when a_code was given to row a_i; otherwise g_keyMsg says why not
        bool TryBind(std::size_t a_i, int a_code)
        {
            auto& s = Settings::Get();
            if (a_code != 0) {
                if (const char* why = KeyMap::Reserved(a_code, s.arrangeActivatePlace)) {
                    g_keyMsg = std::format("{} cannot be used: {}.", KeyMap::Name(a_code), why);
                    return false;
                }
            }
            int codes[kKeyCount];
            KeyCodes(codes);
            if (const int other = KeyMap::Conflict(codes, kKeyCount, a_i, a_code); other >= 0) {
                g_keyMsg = std::format("{} is already used for \"{}\". Change that one first.", KeyMap::Name(a_code), kKeyCtls[other].label);
                return false;
            }
            s.*(kKeyCtls[a_i].field) = a_code;
            g_keyMsg = std::format("\"{}\" is now {} (saved).", kKeyCtls[a_i].label, KeyMap::Name(a_code));
            s.Save();
            return true;
        }
        void KeyRow(std::size_t a_i)
        {
            auto&      s = Settings::Get();
            const auto& c = kKeyCtls[a_i];
            ImGui::PushID(static_cast<int>(a_i) + 7000);
            const bool capturing = g_keyCapture == static_cast<int>(a_i);
            const std::string btn = capturing ? std::string("Press a key...") : KeyMap::Name(s.*(c.field));
            if (ImGui::Button((btn + "###key").c_str(), ImGui::ImVec2(130.0f, 0.0f))) {
                g_keyCapture = capturing ? -1 : static_cast<int>(a_i);
                g_keyMsg.clear();
            }
            if (capturing) {
                for (const auto& r : KeyMap::kRows) {
                    if (ImGui::IsKeyPressed(static_cast<ImGui::ImGuiKey>(r.imgui), false)) {
                        if (r.dik == 0x01) {
                            g_keyMsg = "Cancelled.";  // Esc cancels
                        } else {
                            TryBind(a_i, r.dik);
                        }
                        g_keyCapture = -1;
                        break;
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Default")) {
                TryBind(a_i, c.def);
                g_keyCapture = -1;
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Off")) {
                TryBind(a_i, 0);
                g_keyCapture = -1;
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(c.label);
            Help(c.help);
            ImGui::PopID();
        }

        void __stdcall RenderCamp()
        {
            auto& s = Settings::Get();
            Note("Everything about building and arranging your camp. Craft pieces at the Builder Workbench (E on it); pitch and break camp with the Set up / Break Down Camp power. The Camper's Guide book (free at the bench) explains all of it.");
            ImGui::SeparatorText("Hotkeys (move and place)");
            Note("Click a key, then press the new one. Esc cancels. Default puts the original key back, Off unbinds it. A key already used by another control here is refused. Changes work at once and are saved.");
            for (std::size_t i = 0; i < kKeyCount; ++i) {
                KeyRow(i);
            }
            if (ImGui::Button("Reset every key to its default")) {
                g_keyCapture = -1;
                for (std::size_t i = 0; i < kKeyCount; ++i) {
                    Settings::Get().*(kKeyCtls[i].field) = kKeyCtls[i].def;
                }
                g_keyMsg = "Every move key is back to its default (saved).";
                s.Save();
            }
            if (!g_keyMsg.empty()) {
                ImGui::TextColored(ImGui::ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", g_keyMsg.c_str());
            }
            Check("E also sets the piece down, Tab also puts it back", s.arrangeActivatePlace, "Fallout 4 style: while you hold a piece, E (Activate) sets it down and Tab puts it back, besides the keys above. Turn it off to use E or Tab for your own keys. Default: on.");
            Note("Also while holding a piece: left click sets it down, Esc puts it back, the mouse wheel turns it, Alt + wheel raises it, Ctrl + wheel changes its distance, Shift is the fine step. Those are fixed.");
            ImGui::SeparatorText("Building");
            Check("New camps start with only a fire, hides and a bench", s.campBasicOnly, "On: a new camp is a campfire, three hide floors and the Builder Workbench; you craft everything else, and each piece builds itself into its own spot. Off: the older full starter camp. Applies the next time you pitch. Default: on.");
            SliderI("Bedrolls set out for followers", s.followerBedrolls, 0, 2, "Extra bedrolls laid out for your followers when you pitch a camp (0 to 2). Default: 2.");
            if (ImGui::Button("Reset camp layout to default")) {
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([] {
                        const auto n = Arrange::ResetCampLayout();
                        RE::SendHUDMessage::ShowHUDMessage(n ? "Camp layout reset: everything goes back to its own spot." : "Your camp layout is already the default.");
                    });
                }
            }
            Help("Forgets where you moved your camp's pieces: crafted pieces and the fire's hides and bench go back to their own spots now (stand at your camp), and future camps use the default layout.");
            if (ImGui::Button("Re-snap camp")) {  // 0.48.0 (GGMA-197 #6)
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([] {
                        const auto n = Arrange::ResnapCamp();
                        RE::SendHUDMessage::ShowHUDMessage(n ? "Re-snapped: your camp's pieces stand on the surface again." : "Stand at your camp to re-snap it.");
                    });
                }
            }
            Help("Sets every piece of the camp you stand at that stands on the floor onto the surface under it again (raised and leaning pieces keep their height). Pieces you set down are snapped by themselves; this is for a camp that was already floating.");
            // 0.53.5 (Renzo: "add the option to break down hearthward camp from a distance")
            ImGui::SeparatorText("Break down camp (remote)");
            {
                static std::int32_t s_confirm = -1;
                const auto          camps = Bundles::PitchedCamps();
                if (camps.empty()) {
                    ImGui::TextDisabled("No camp is pitched.");
                    s_confirm = -1;
                }
                for (const auto& ci : camps) {
                    ImGui::PushID(ci.kind);
                    const auto dist = ci.meters < 0.0f ? std::string("far away") : ci.meters >= 1000.0f ? std::format("{:.1f} km away", ci.meters / 1000.0f) : std::format("{:.0f} m away", ci.meters);
                    const auto label = std::format("{}: {} ({})", ci.name, ci.where, dist);
                    if (s_confirm == ci.kind) {
                        ImGui::TextColored(ImGui::ImVec4(1.0f, 0.6f, 0.4f, 1.0f), "Break down the %s at %s from here?", ci.name.c_str(), ci.where.c_str());
                        if (ImGui::Button("Yes, break it down")) {
                            const auto kind = ci.kind;
                            s_confirm = -1;
                            if (auto* tasks = SKSE::GetTaskInterface()) {
                                tasks->AddTask([kind] { Bundles::RemoteBreakDown(kind); });
                            }
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("No")) {
                            s_confirm = -1;
                        }
                    } else {
                        ImGui::TextUnformatted(label.c_str());
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Break down camp (remote)")) {
                            s_confirm = ci.kind;
                        }
                    }
                    ImGui::PopID();
                }
            }
            Help("Breaks down a pitched camp wherever you are, exactly as breaking camp there would: its kit, the camp chest and your built pieces come back to you (the built pieces stand again when you pitch), the Missive Board's notes go with the board, and the wolf pup and the Hunter's Totem quests are handled as on a normal break-down. If that place is not loaded, its pieces vanish the next time it loads.");
            // 0.40.0
            ImGui::SeparatorText("Runic Ward Totem");
            Check("Runic Ward brew bonus", s.alchemyTotem, "Potions and poisons brewed at a camp's alchemy lab while your Runic Ward Totem stands gain gold value and Alchemy experience (replaces the retired Alchemy totem). Default: on.");
            SliderI("Gold bonus per brew, at least", s.alchemyTotemGoldMin, 0, 5000, "Each boosted brew gains a random amount of gold between this and the most (in steps of 10). Default: 200.");
            SliderI("Gold bonus per brew, at most", s.alchemyTotemGoldMax, 0, 5000, "Default: 500.");
            SliderI("Experience bonus, lowest tier (%)", s.alchemyTotemXPMinPct, 0, 1000, "Alchemy experience a boosted brew adds, as a share of the brew's own, for the smallest gold roll. Default: 100.");
            SliderI("Experience bonus, highest tier (%)", s.alchemyTotemXPMaxPct, 0, 1000, "The same for the biggest gold roll; tiers in between step by 100%. Default: 500.");
            SliderF("Alchemy experience multiplier", s.alchemyTotemXPMult, 0.0f, 5.0f, "%.2f", "Multiplies the experience bonus; 0 = none. Default: 1.0.");
            SliderI("Boosted brews before it rests", s.alchemyTotemPotions, 0, 100, "How many brews the totem boosts before it rests (0 = no limit). Brews while it rests are ordinary. Default: 5.");
            SliderF("Totem rest (real minutes)", s.alchemyTotemCooldownMinutes, 0.0f, 1440.0f, "%.0f min", "Real-time minutes the totem rests after its last boosted brew. Kept in your save; the clock runs even with the game closed. Default: 30.");
            ImGui::TextWrapped("Now: %s.", Quota::StatusLine(Quota::Kind::kBrew).c_str());
            ImGui::SeparatorText("Route Planning Table");
            Check("Route Planning Table", s.routeTable, "Activating the table with your own horse nearby opens the world map with fast travel allowed, also in Survival Mode. A trip eats one Horsefeed (cooked at any cooking pot) and breaks down the camp you leave. Default: on.");
            Help("The horse's rest between trips, road fatigue and Road-Weary are the Nomad's Caravan settings (Camp Styles page).");
            ImGui::SeparatorText("Sounds");
            Check("Camp sounds", s.campSounds, "A short vanilla (or Campfire, if installed) sound for pitching, packing up, placing, storing, crafting, menus and ranks. Default: on.");
            SliderF("Camp sound volume", s.campSoundVolume, 0.0f, 1.0f, "%.2f", "Overall volume of those sounds: 0 is silent, 1 is each sound's full level. Default: 0.80.");
            SaveButtons();
        }

        void __stdcall RenderWard()
        {
            auto& s = Settings::Get();
            Note("The ward is the bubble around your camp or lair. Its size follows the foundation you build, and its colour is chosen at the Builder Workbench.");
            ImGui::SeparatorText("The barrier");
            SliderF("Keep hostiles this far outside (meters)", s.holdOutsideMeters, 1.0f, 10.0f, "%.1f m", "Hostile creatures and people are held this many meters outside the edge of the ward. Default: 3.0.");
            Check("Block arrows and spells from outside", s.projectileShield, "Arrows, bolts and spells fired at you from outside die at the ward's edge. Default: on.");
            Check("Peace inside the ward (your attacks fizzle)", s.sanctuaryPact, "While you are inside, your own attacks fizzle, so the ward stays a place of rest. If a hit of yours does land on a hostile, the peace is broken and the ward drops (see the next option). Default: on.");
            SliderF("Ward recovery after the peace is broken (seconds, real time)", s.brokenCooldownSeconds, 0.0f, 3600.0f, "%.0f s", "After the peace is broken the ward is down, and you cannot pitch a new one, for this many real-time seconds (not in-game time). Default: 180.0 (3 minutes).");
            Check("Hide rain and snow inside the dome", s.domeBlocksWeather, "A visual touch only: while you stand inside a lair's dome, rain and snow are not drawn. Default: on.");
            SliderF("Camp effects radius (meters)", s.campRadiusMeters, 3.0f, 30.0f, "%.0f m", "How close to your camp's centre you must be for its effects and its after-sleep buff to count. Default: 8.0 meters.");
            SaveButtons();
        }

        void __stdcall RenderRest()
        {
            auto& s = Settings::Get();
            Note("What sleeping at your camp, lair or base gives you. Camp beds also give Rested or Well Rested by tier (see the Camper's Guide).");
            ImGui::SeparatorText("Blessings and buffs");
            SliderF("Sleep needed for a blessing (in-game hours)", s.sleepMinHours, 1.0f, 24.0f, "%.0f h", "Sleep at least this many in-game hours at a lair or camp to receive its blessing. Default: 6.0.");
            SliderF("Lair blessing lasts (in-game hours)", s.buffDurationHours, 1.0f, 240.0f, "%.0f h", "How long a lair's blessing lasts after you sleep (in-game hours). One Hearthward blessing is active at a time. Default: 24.0.");
            SliderF("Camp buff lasts (in-game hours)", s.bundleCampBuffHours, 1.0f, 240.0f, "%.0f h", "How long a camp's after-sleep buff (Hunter's Rest and the others) lasts, in in-game hours. Default: 24.0.");
            Check("Seasonal effect while rested", s.siteSeasons, "One seasonal effect while rested at a site: winter Resist Frost and warmer fires, spring health regeneration, summer stamina regeneration and fuller provisions, autumn carry weight. Uses Seasons of Skyrim's calendar when installed. Default: on.");
            Check("Stronger by night", s.siteDayNight, "The dome and Hearthward's lights glow brighter at night; the Night Roost's buffs are 25% stronger after dark. Default: on.");
            Check("Dreams after a long sleep", s.siteDreams, "Sleeping 6 or more hours at a site may bring a dream of its past; some point to a cache or an ingredient spot nearby. Default: on.");
            Check("Horse's Rest", s.horseRest, "Sleep at a camp or base with your horse within 40 meters and it wakes rested: more stamina and faster stamina regeneration for 12 in-game hours. Default: on.");
            ImGui::SeparatorText("Warmth and skills");
            Check("Warm up inside the dome (Survival Mode)", s.instantWarmth, "Warms you the moment you enter a lair's dome and keeps topping you up while inside. Needs Survival Mode (or Survival Mode Improved); does nothing without it. Default: on.");
            SliderF("Warmth top-up every (seconds, real time)", s.warmthTopUpSeconds, 1.0f, 60.0f, "%.0f s", "How often warmth is topped up inside a dome, in real-time seconds. Default: 5.0.");
            Check("Campfire: Camping skill XP for sleeping at camp", s.campingXP, "Sleeping in a lair or camp advances the Campfire mod's Camping skill like sleeping in a tent (once per in-game day, shared with tents). Needs Campfire. Default: on.");
            SaveButtons();
        }

        void __stdcall RenderLairs()
        {
            auto& s = Settings::Get();
            Note("Lair options: the ward and its Lair Hearts. The ward options are on the Ward and Defense page, the rest effects on Rest and Buffs.");
            ImGui::SeparatorText("Raising a lair");
            SliderF("Wait before raising another (in-game hours)", s.resummonCooldownHours, 0.0f, 48.0f, "%.1f h", "After packing up a lair you wait this many in-game hours before raising one again. Test mode (Advanced and Debug) skips the wait. Default: 1.0.");
            Check("Not inside towns and cities", s.blockInSettlements, "Refuses lairs and camps inside cities, towns and homes. Interiors are always refused. Default: off.");
            Check("Shrines need the blessing first", s.gateShrinesByBlessing, "A deity's shrine appears in the lair builder only after you have received that deity's blessing once. Default: on.");
            ImGui::SeparatorText("The ground under a lair or camp");
            Check("Clear rocks, logs and bushes", s.clearObjects, "Hides logs, rocks, bushes and clutter under a lair or camp; everything comes back when you pack up. Default: on.");
            Check("Clear loose items too", s.clearLooseItems, "Also hides loose items that were placed in the world. Your own drops and quest items are never touched. Default: on.");
            Check("Clear grass", s.clearGrass, "Hides the grass under the footprint; it comes back when you pack up. Default: on.");
            Check("Level the ground", s.shapeTerrain, "Levels the ground under the floor and blends a slope around it; restored when you pack up. Default: on.");
            ImGui::SeparatorText("While you are away");
            Check("Standing lair drains magicka while you are away", s.upkeep, "While you are away from a standing lair it costs a little magicka per in-game hour, never below the floor below. Default: on.");
            SliderF("Drain per in-game hour (% of magicka)", s.upkeepPercentPerHour, 0.0f, 50.0f, "%.1f %%", "Percent of your magicka taken per in-game hour while away. Default: 2.0.");
            SliderF("Never drain below (% of magicka)", s.upkeepFloorPercent, 0.0f, 100.0f, "%.0f %%", "The drain stops at this share of your magicka. Default: 25.0.");
            SaveButtons();
        }

        void __stdcall RenderTypes()
        {
            auto& s = Settings::Get();
            Note("Options for each camp style. Turn settings take effect the next time you pitch the camp.");
            ImGui::SeparatorText("Hunter's Camp");
            SliderF("Skinning time (multiplier)", s.hunterSkinTimeMult, 0.1f, 1.0f, "%.2f", "Simple Hunting Overhaul's skinning times are multiplied by this while you are at the camp (0.5 = twice as fast). Default: 0.5 (half the time).");
            SliderF("Jerky drying time (in-game hours)", s.jerkyHours, 0.5f, 72.0f, "%.1f h", "Raw meat on the drying rack becomes Hunter's Jerky after this many in-game hours. Default: 8.0.");
            SliderI("Drying rack capacity", s.dryingRackCapacity, 1, 50, "How many pieces of raw meat the rack takes at once. Default: 10.");
            SliderF("Lean-to rotation fix (degrees)", s.hunterLeanToYaw, -180.0f, 180.0f, "%.0f", "Turns the lean-to if its open side faces away from the fire (180 turns it the other way). Default: 0.0.");
            ImGui::SeparatorText("War Camp");
            SliderI("Tent style", s.warTentStyle, 0, 1, "0 = Imperial command tent (its snow version in snowy weather), 1 = Nord tent. Default: 0.");
            SliderF("Tent rotation fix (degrees)", s.warTentYaw, -180.0f, 180.0f, "%.0f", "Turns the tent if its door faces away from the fire (180 turns it the other way). Default: 0.0.");
            Check("Show weapons from the rack", s.warRackDisplay, "The first three weapons you put in the weapon rack are laid out on the arms crate beside it. Default: on.");
            SliderF("Training dummy XP per hit", s.dummyXP, 0.0f, 20.0f, "%.1f", "Skill experience for each rewarded hit on the training dummy (a real combat hit gives about 6 to 8). Default: 1.5.");
            SliderI("Training dummy skill limit", s.dummyMaxSkill, 15, 100, "The dummy teaches nothing above this skill level. Default: 50.");
            SliderI("Training dummy hits per in-game hour", s.dummyHitsPerHour, 0, 500, "Rewarded hits per in-game hour; further hits give nothing until the next hour (0 = no hourly limit). Default: 40.");
            SliderI("Training dummy level-ups before it rests", s.dummyLevelUps, 0, 100, "Skill level-ups the dummy can give before it rests (0 = no limit). Default: 5.");
            SliderF("Training dummy rest (real minutes)", s.dummyCooldownMinutes, 0.0f, 1440.0f, "%.0f min", "Real-time minutes the dummy teaches nothing after its last level-up. Kept in your save; the clock runs even with the game closed. Default: 30.");
            ImGui::TextWrapped("Training dummy now: %s.", Quota::StatusLine(Quota::Kind::kDummy).c_str());
            ImGui::SeparatorText("Night Roost");
            Check("Sun shelter for vampires", s.roostSunShelter, "Inside the Night Roost tent the sun cannot hurt a vampire (vanilla and Better Vampires sun effects are held off; they return when you step out). Default: on.");
            SliderF("Tent rotation fix (degrees)", s.roostTentYaw, -180.0f, 180.0f, "%.0f", "Turns the tent and everything in it if the mouth faces away from the camp kit. Default: 0.0.");
            ImGui::SeparatorText("Nomad's Caravan");
            SliderF("Cells travelled per horse feed", s.cellsPerFeed, 1.0f, 30.0f, "%.0f", "One horse feed (wheat, carrot or apple) is used per this many cells travelled, at least one per trip. Default: 6.0.");
            Check("Any vegetable or fruit counts as feed", s.anyFoodAsFeed, "Any raw vegetable or fruit counts as horse feed, not just wheat, carrots and apples. Default: off.");
            Check("Call the horse to the hitching post", s.summonHorseToPost, "If your horse is nearby but not at the hitching post, it comes over when you use the post. Default: off.");
            SliderF("Horse rests between trips (in-game hours)", s.horseCooldownHours, 0.0f, 72.0f, "%.0f h", "How long a horse rests between caravan trips. Default: 24.0.");
            SliderF("Road fatigue (Survival Mode)", s.travelFatigue, 0.0f, 3.0f, "%.2f", "Survival Mode exhaustion added per hour on the road. Default: 0.5.");
            SliderF("Road-Weary lasts (in-game hours)", s.roadWearyHours, 0.0f, 24.0f, "%.0f h", "Without Survival Mode: after a trip you are Road-Weary (stamina regeneration -10%, carry weight -10) for this long. 0 turns it off. Default: 4.0.");
            SliderF("Lean-to rotation fix (degrees)", s.caravanTentYaw, -180.0f, 180.0f, "%.0f", "Turns the caravan lean-to and the bedroll in it. Default: 0.0.");
            SaveButtons();
        }

        // Shelved for now (Settings.h kShelved): the site ledger options. Not registered; the code is kept.
        [[maybe_unused]] void __stdcall RenderSites()
        {
            auto& s = Settings::Get();
            Note("Every camp and lair you own is a site with its own ledger. These options shape how sites grow and what they offer.");
            ImGui::SeparatorText("Sites and slots");
            Check("Every camp and lair is a site", s.siteInstances, "Every camp and lair you own is a site with its own ledger. Slots open with Renown, and every site starts as a neutral camp. Off: camps and lairs work as in version 0.18. Default: on.");
            SliderI("Most sites at once", s.maxSites, 1, 20, "The most site slots Renown can open (1, 2, 3, 5 and 7 at Renown 0, 100, 300, 700 and 1300). Default: 7.");
            SliderI("Most lairs at once", s.maxLairs, 0, 20, "The most lair slots Renown can open (0, 1, 2, 3 and 5 at Renown 0, 100, 300, 700 and 1300). Default: 5.");
            Check("Permanent bases", s.permanentBases, "A rank III lair or styled camp can be founded as a permanent base at its board (Site care > Home): a palisade compound that grows at the Builder Workbench and houses your spouse, children and followers. Default: on.");
            SliderI("Most permanent bases", s.maxPermanent, 0, 3, "How many permanent bases you can hold at once (the plugin has three player-house locations). Default: 3.");
            Check("Bases count as player homes", s.baseLocations, "While you own a base, its cells use one of the plugin's player-house locations, so homes, gifts and AI see it as a home. Default: on.");
            Check("Portal stones", s.portalStones, "Every standing rank V site gets a portal stone. Touch it to link it; a linked stone sends you to any other linked stone that stands right now. Default: on.");
            SliderF("Portal rest (in-game hours)", s.portalCooldownHours, 0.0f, 168.0f, "%.0f h", "After a trip the stones rest this many in-game hours before the next one. Default: 24.0.");
            ImGui::SeparatorText("People and creatures");
            Check("Hired staff", s.siteStaff, "Once the Caravan's Factor works for you, hire a cook, a guard and a smith at any rank III or higher site (Site care > Tend the site). They work while you are away and leave their goods in the site's storage. Default: on.");
            Check("Site companions", s.siteCompanionLife, "Site companions sleep in the beds at night, use the stations by day, talk to you and open a follow-up ledger entry. Default: on.");
            Check("Wanderers", s.siteWanderers, "Themed wanderers (pilgrims, scholars, traders and more) stop by your rank II or higher sites with a small trade and a rumor. Default: on.");
            SliderF("Days between wanderers", s.wandererDays, 1.0f, 14.0f, "%.0f days", "In-game days between wanderers at the same site. Default: 2.0.");
            ImGui::SeparatorText("Upkeep and rewards");
            Check("Study XP grows with the site", s.siteStudyScaled, "Study stations give XP in their own skill: a share of your next level that grows with the site's rank, your level and its comfort. Off: a flat 250. Default: on.");
            Check("War Camp bounties", s.siteBounties, "Contracts on the nearest uncleared bandit camps, forts and Forsworn camps; paid when the place is cleared. Default: on.");
            Check("Sites need tending", s.siteUpkeep, "A site left alone for more than 5 in-game days slowly loses comfort; under 50 its provisions wait and study XP drops. Tend it at the board. Nothing is ever destroyed. Default: on.");
            Check("Trophy wall", s.siteTrophies, "Named foes, dragons and giants leave a trophy. Mount up to 5 at a site's board; rested there, each gives +5 Health (one spell, never stacks). Default: on.");
            Check("Banners, rugs and dome colours", s.siteCosmetics, "Choose them at each site's board (Site care > Customize). Cosmetic only. Default: on.");
            Check("Site recipes", s.siteRecipes, "Each site has its own recipe at its cooking fire or pot once it is rank II (Blessed Bandages, Rune-Etched Plate, Bound Weapon Tuning, Dwemer Gear Repair Kit, camp rations, Tracker's Tea, Ember Tea, Shade Wine, Scholar's Tea). Default: on.");
            SaveButtons();
        }


        // ---- 0.7.2: Debug page (testing only). Off until "Enable debug tools" is ticked; never saved to the INI. ----
        namespace Dbg
        {
            enum class Kind { kSpell, kItem, kBundle };
            struct Entry
            {
                const char* label;
                const char* plugin;
                RE::FormID  id;
                Kind        kind;
                int         count;   // items: how many "Add" gives
                int         bundle;  // camp bundle kind (Kind::kBundle)
                const char* note;
            };
            constexpr const char* kHW = "Hearthward.esp";
            constexpr const char* kTP = "Tentapalooza.esp";

            constexpr Entry kPowers[] = {
                { "Sanctuary of Mara's Mercy", kHW, 0x820, Kind::kSpell, 1, -1, "Restoration lair (lesser power)." },
                { "Bastion of Stone", kHW, 0x821, Kind::kSpell, 1, -1, "Alteration lair (lesser power)." },
                { "Daedric Pocket Lair", kHW, 0x822, Kind::kSpell, 1, -1, "Conjuration lair (lesser power)." },
                { "Dwemer Field Station", kHW, 0x823, Kind::kSpell, 1, -1, "Dwemer lair (lesser power)." },
                { "Elemental Forgecamp", kHW, 0x824, Kind::kSpell, 1, -1, "0.20.0 Destruction lair (lesser power; normally from a lair heart)." },
                { "Veiled Hollow", kHW, 0x825, Kind::kSpell, 1, -1, "0.20.0 Illusion lair (lesser power; normally from a lair heart)." },
                { "Conjure Lair (Tentapalooza)", kTP, 0x0EF5FB, Kind::kSpell, 1, -1, "Tentapalooza's old conjured lair spell." },
                { "Memory of Spring (Tentapalooza)", kTP, 0x121F0C, Kind::kSpell, 1, -1, "Tentapalooza's old conjured spring shelter spell." },
                { "Set up / Break Down Camp", kHW, 0xE60, Kind::kSpell, 1, -1, "Makes camp, or breaks your standing camp (any distance)." },
                { "Break Down Camp (legacy)", kHW, 0xE84, Kind::kSpell, 1, -1, "Old separate power, kept for old saves; removed on load (0.55.3)." },
            };
            constexpr Entry kBundleItems[] = {
                { "Hunter's Camp Field Manual", kHW, 0xE00, Kind::kBundle, 1, 0, "Crafted once: teaches Set up Camp (consumed)." },
            };
            constexpr Entry kItems[] = {
                { "Hunter's Jerky (x5)", kHW, 0xE16, Kind::kItem, 5, -1, "Hunter's Camp drying-rack food." },
                { "Spell Tome: Daedric Pocket Lair", kHW, 0xC00, Kind::kItem, 1, -1, "The tome that teaches the Pocket Lair." },
                { "Spell Tome: Conjure Lair (Tentapalooza)", kTP, 0x0EF605, Kind::kItem, 1, -1, "Tentapalooza's tome." },
                { "Spell Tome: Memory of Spring (Tentapalooza)", kTP, 0x121F10, Kind::kItem, 1, -1, "Tentapalooza's tome." },
            };
            constexpr Entry kBuffs[] = {
                { "Mara's Mercy", kHW, 0x830, Kind::kSpell, 1, -1, "Sanctuary blessing." },
                { "Stoneward Repose", kHW, 0x831, Kind::kSpell, 1, -1, "Bastion blessing." },
                { "Oblivion's Pact", kHW, 0x832, Kind::kSpell, 1, -1, "Pocket Lair blessing." },
                { "Tonal Attunement", kHW, 0x833, Kind::kSpell, 1, -1, "Field Station blessing." },
                { "Kindled Will", kHW, 0x834, Kind::kSpell, 1, -1, "Forgecamp blessing." },
                { "Veil of Quiet", kHW, 0x835, Kind::kSpell, 1, -1, "Hollow blessing." },
                { "Arcane Rest", kHW, 0xCD0, Kind::kSpell, 1, -1, "Arcane Camp buff." },
                { "Hunter's Rest (legacy)", kHW, 0xE20, Kind::kSpell, 1, -1, "Old Hunter's Camp buff, kept for old saves." },
                { "Skinner's Rest (rank 0)", kHW, 0xE70, Kind::kSpell, 1, -1, "Hunter rank 0: skinning only, 24h." },
                { "Tracker (rank 1)", kHW, 0xE71, Kind::kSpell, 1, -1, "Hunter rank 1 buff." },
                { "Hunter (rank 2)", kHW, 0xE72, Kind::kSpell, 1, -1, "Hunter rank 2 buff." },
                { "Stalker (rank 3)", kHW, 0xE73, Kind::kSpell, 1, -1, "Hunter rank 3 buff." },
                { "Warden of the Wild (rank 4)", kHW, 0xE74, Kind::kSpell, 1, -1, "Hunter rank 4 buff." },
                { "Master of the Hunt (rank 5)", kHW, 0xE75, Kind::kSpell, 1, -1, "Hunter rank 5 buff." },
                { "Drilled", kHW, 0xE21, Kind::kSpell, 1, -1, "War Camp buff." },
                { "Night's Repose", kHW, 0xE22, Kind::kSpell, 1, -1, "Night Roost buff." },
                { "Road-Weary", kHW, 0xE23, Kind::kSpell, 1, -1, "Caravan travel debuff." },
            };
            constexpr std::size_t kShrineToken = 0xA08;  // HW_Tok_Shrine_<deity>, in Layouts::kDeities order

            bool                  g_enabled{ false };  // per session, never saved
            std::atomic<bool>     g_refreshQueued{ false };
            std::atomic<long long> g_lastRefresh{ 0 };
            std::mutex            g_lock;
            std::unordered_map<std::uint64_t, int> g_have;  // key plugin-hash ^ id -> spell known (1/0) or item count
            std::string           g_last;                  // last action, shown at the top

            std::uint64_t Key(const Entry& a_e) { return (static_cast<std::uint64_t>(std::hash<std::string_view>{}(a_e.plugin)) << 24) ^ a_e.id; }

            RE::TESForm* Form(const Entry& a_e)
            {
                auto* dh = RE::TESDataHandler::GetSingleton();
                return dh ? ::HW::Integrations::LookupForm(dh, a_e.id, a_e.plugin) : nullptr;
            }

            int ItemCount(RE::PlayerCharacter* a_player, RE::TESForm* a_form)
            {
                auto* chg = a_player->GetInventoryChanges();
                if (!chg || !chg->entryList || !a_form) {
                    return 0;
                }
                for (auto* e : *chg->entryList) {
                    if (e && e->object == a_form) {
                        return std::max(e->countDelta, 0);
                    }
                }
                return 0;
            }

            // Main thread.
            int Have(RE::PlayerCharacter* a_player, const Entry& a_e)
            {
                auto* form = Form(a_e);
                if (!form) {
                    return -1;  // plugin or form missing
                }
                switch (a_e.kind) {
                case Kind::kSpell:
                    return a_player->HasSpell(form->As<RE::SpellItem>()) ? 1 : 0;
                case Kind::kBundle:
                    return Bundles::DebugCount(a_e.bundle);
                default:
                    return ItemCount(a_player, form);
                }
            }

            template <std::size_t N>
            void RefreshList(RE::PlayerCharacter* a_player, const Entry (&a_list)[N], std::unordered_map<std::uint64_t, int>& a_out)
            {
                for (const auto& e : a_list) {
                    a_out[Key(e)] = Have(a_player, e);
                }
            }

            void Run(std::function<void()> a_fn)
            {
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([fn = std::move(a_fn)] {
                        fn();
                        g_lastRefresh = 0;  // show the change straight away
                    });
                }
            }

            void RequestRefresh()
            {
                const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
                if (now - g_lastRefresh.load() < 500 || g_refreshQueued.exchange(true)) {
                    return;
                }
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([] {
                        std::unordered_map<std::uint64_t, int> have;
                        if (auto* player = RE::PlayerCharacter::GetSingleton(); player && player->Is3DLoaded()) {
                            RefreshList(player, kPowers, have);
                            RefreshList(player, kBundleItems, have);
                            RefreshList(player, kItems, have);
                            RefreshList(player, kBuffs, have);
                        }
                        {
                            std::scoped_lock l(g_lock);
                            g_have.swap(have);
                        }
                        g_lastRefresh = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
                        g_refreshQueued = false;
                    });
                } else {
                    g_refreshQueued = false;
                }
            }

            int Cached(const Entry& a_e)
            {
                std::scoped_lock l(g_lock);
                const auto it = g_have.find(Key(a_e));
                return it == g_have.end() ? -2 : it->second;  // -2: not read yet
            }

            void SetLast(std::string a_msg)
            {
                logger::info("Debug menu: {}", a_msg);
                std::scoped_lock l(g_lock);
                g_last = std::move(a_msg);
            }

            // Main thread. Returns true when something changed.
            bool Add(const Entry& a_e)
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* form = Form(a_e);
                if (!player || !form) {
                    return false;
                }
                switch (a_e.kind) {
                case Kind::kSpell:
                    if (auto* spell = form->As<RE::SpellItem>(); spell && !player->HasSpell(spell)) {
                        player->AddSpell(spell);
                        Unlocks::KeepCurrentPowers();
                        return true;
                    }
                    return false;
                case Kind::kBundle:
                    if (Bundles::DebugCount(a_e.bundle) > 0) {
                        return false;
                    }
                    Bundles::DebugGive(a_e.bundle);
                    return true;
                default:
                    if (auto* obj = form->As<RE::TESBoundObject>()) {
                        player->AddObjectToContainer(obj, nullptr, a_e.count, nullptr);
                        return true;
                    }
                    return false;
                }
            }
            bool Remove(const Entry& a_e)
            {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* form = Form(a_e);
                if (!player || !form) {
                    return false;
                }
                switch (a_e.kind) {
                case Kind::kSpell:
                    if (auto* spell = form->As<RE::SpellItem>(); spell && player->HasSpell(spell)) {
                        player->RemoveSpell(spell);
                        return true;
                    }
                    return false;
                case Kind::kBundle:
                    if (Bundles::DebugCount(a_e.bundle) <= 0) {
                        return false;
                    }
                    Bundles::DebugTake(a_e.bundle);
                    return true;
                default:
                    if (auto* obj = form->As<RE::TESBoundObject>(); obj) {
                        if (const auto n = ItemCount(player, form); n > 0) {
                            player->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
                            return true;
                        }
                    }
                    return false;
                }
            }

            template <std::size_t N>
            void Group(const char* a_id, const char* a_title, const Entry (&a_list)[N], const char* a_help)
            {
                ImGui::SeparatorText(a_title);
                ImGui::PushID(a_id);
                if (ImGui::Button("Add all")) {
                    Run([&a_list, a_title] {
                        int n = 0;
                        for (const auto& e : a_list) n += Add(e) ? 1 : 0;
                        SetLast(std::format("{}: added {}", a_title, n));
                    });
                }
                ImGui::SameLine();
                if (ImGui::Button("Remove all")) {
                    Run([&a_list, a_title] {
                        int n = 0;
                        for (const auto& e : a_list) n += Remove(e) ? 1 : 0;
                        SetLast(std::format("{}: removed {}", a_title, n));
                    });
                }
                Help(a_help);
                for (std::size_t i = 0; i < N; ++i) {
                    const auto& e = a_list[i];
                    if (std::string_view(e.plugin) != kHW && Cached(e) == -1) {
                        continue;  // 0.9.2: optional soft-dependency entries (Tentapalooza) only show when that plugin is loaded
                    }
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::SmallButton("Add")) {
                        Run([&e] { SetLast(std::format("{} {}", e.label, Add(e) ? "added" : "not added (already there or missing)")); });
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Remove")) {
                        Run([&e] { SetLast(std::format("{} {}", e.label, Remove(e) ? "removed" : "not removed (not there)")); });
                    }
                    ImGui::SameLine();
                    const int have = Cached(e);
                    std::string state;
                    if (have == -1) {
                        state = " (not loaded)";
                    } else if (have >= 0) {
                        state = e.kind == Kind::kSpell ? (have ? "  [known]" : "") : (have ? std::format("  [x{}]", have) : "");
                    }
                    ImGui::Text("%s%s", e.label, state.c_str());
                    Help(e.note);
                    ImGui::PopID();
                }
                ImGui::PopID();
            }
        }

        // 0.53.13: the quest stage stepper's rows, read on the main thread (every 0.5 s while the section is drawn, at once after a step)
        namespace DbgQ
        {
            std::mutex                       g_lock;
            std::vector<::HW::DebugQuestRow> g_rows;
            std::atomic<long long>           g_at{ 0 };
            std::atomic<bool>                g_queued{ false };
            void Refresh()
            {
                const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
                if (now - g_at.load() < 500 || g_queued.exchange(true)) {
                    return;
                }
                auto* tasks = SKSE::GetTaskInterface();
                if (!tasks) {
                    g_queued = false;
                    return;
                }
                tasks->AddTask([] {
                    std::vector<::HW::DebugQuestRow> rows;
                    if (RE::PlayerCharacter::GetSingleton()) {
                        rows = Bundles::DebugQuestRows();
                        auto more = Sites::DebugQuestRows();
                        rows.insert(rows.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
                    }
                    {
                        std::scoped_lock l(g_lock);
                        g_rows.swap(rows);
                    }
                    g_at = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
                    g_queued = false;
                });
            }
            // main thread: one stage of one quest
            std::string Step(const std::string& a_key, std::int32_t a_alt)
            {
                g_at = 0;
                if (a_key.size() == 3 && a_key.starts_with("hl")) {
                    return Bundles::DebugQuestStep(a_key[2] - '0', a_alt);
                }
                return Sites::DebugQuestStep(a_key, a_alt);
            }
        }

        void __stdcall RenderDebug()
        {
            ImGui::TextWrapped("DEBUG tools for the current camp-to-base progression. Off by default. The camp rank, free-crafting and road-step overrides are kept with this save only (co-save HWD1).");
            ImGui::Checkbox("Enable debug tools", &Dbg::g_enabled);
            if (!Dbg::g_enabled) {
                return;
            }
            {
                std::scoped_lock l(Dbg::g_lock);
                if (!Dbg::g_last.empty()) {
                    ImGui::TextDisabled("Last: %s", Dbg::g_last.c_str());
                }
            }
            auto& s = Settings::Get();
            ImGui::SeparatorText("Camp testing (this save only)");
            {
                const auto dbg = Arrange::Debug();
                ImGui::TextDisabled("Camp rank %d%s. Free crafting: cost %s, rank gates %s.", Sites::CampRankNow(),
                    dbg.rank >= 0 ? " (DEBUG override)" : "", dbg.freeCost ? "OFF (free)" : "on", dbg.freeRank ? "OFF (all open)" : "on");
                ImGui::TextUnformatted("Set camp rank:");
                for (int r = 0; r <= 5; ++r) {
                    ImGui::SameLine();
                    ImGui::PushID(3000 + r);
                    const char* rl[] = { "0", "I", "II", "III", "IV", "V" };
                    if (ImGui::SmallButton(rl[r])) {
                        Dbg::Run([r] {
                            Arrange::Debug().rank = r;
                            Dbg::SetLast(std::format("DEBUG camp rank override {}", r));
                        });
                    }
                    ImGui::PopID();
                }
                if (ImGui::Button("Rank -1")) {
                    Dbg::Run([] {
                        Arrange::Debug().rank = std::max(0, Sites::CampRankNow() - 1);
                        Dbg::SetLast(std::format("DEBUG camp rank override {}", Arrange::Debug().rank));
                    });
                }
                ImGui::SameLine();
                if (ImGui::Button("Rank +1")) {
                    Dbg::Run([] {
                        Arrange::Debug().rank = std::min(5, Sites::CampRankNow() + 1);
                        Dbg::SetLast(std::format("DEBUG camp rank override {}", Arrange::Debug().rank));
                    });
                }
                ImGui::SameLine();
                if (ImGui::Button("Real rank (clear override)")) {
                    Dbg::Run([] {
                        Arrange::Debug().rank = -1;
                        Dbg::SetLast(std::format("camp rank override cleared: rank {}", Sites::CampRankNow()));
                    });
                }
                Help("The camp rank the building menu and The Hearthward Road use. The override is kept with this save until cleared.");
                bool fc = dbg.freeCost, fr = dbg.freeRank;
                if (ImGui::Checkbox("Free crafting (pieces cost nothing)", &fc)) {
                    Dbg::Run([fc] {
                        Arrange::Debug().freeCost = fc;
                        Dbg::SetLast(std::format("DEBUG free crafting {}", fc ? "on" : "off"));
                    });
                }
                if (ImGui::Checkbox("Ignore rank gates (every category open)", &fr)) {
                    Dbg::Run([fr] {
                        Arrange::Debug().freeRank = fr;
                        Dbg::SetLast(std::format("DEBUG rank gates {}", fr ? "ignored" : "back on"));
                    });
                }
                if (ImGui::Button("Give Camp Kit")) {
                    Dbg::Run([] {
                        Bundles::DebugGiveCampKit();
                        Dbg::SetLast("Camp Kit in the pack; Set up Camp granted");
                    });
                }
                ImGui::SameLine();
                if (ImGui::Button("Grant Set up Camp")) {
                    Dbg::Run([] {
                        Bundles::DebugLearnCamp();
                        Dbg::SetLast("learned Set up Camp");
                    });
                }
                ImGui::SameLine();
                if (ImGui::Button("Reset camp to basic")) {
                    Dbg::Run([] {
                        const bool ok = Bundles::DebugResetBasicCamp();
                        Dbg::SetLast(ok ? "camp reset here: the fire, the hides and the bench (crafted pieces removed)" : "camp reset failed (see the log)");
                    });
                }
                Help("Give Camp Kit puts the starter kit in your pack and grants the Set up Camp lesser power. Reset camp to basic breaks camp and makes it again where you stand: only the fire, the hides and the bench. Crafted pieces are removed without a refund (anything stored in them goes to your pack), and the wait after breaking camp is skipped.");
                if (ImGui::Button("Unlock everything")) {
                    Dbg::Run([] {
                        Arrange::Debug().rank = 5;
                        Arrange::Debug().freeRank = true;
                        Arrange::Debug().freeCost = true;
                        Arrange::Debug().road = 20;
                        Dbg::SetLast("DEBUG: camp rank V, every category open, free crafting, Hearthward Road walked");
                    });
                }
            }
            ImGui::SeparatorText("The Hearthward Road");
            {
                ImGui::TextWrapped("%s", Sites::RoadNow().c_str());
                if (ImGui::Button("Complete current road step")) {
                    Dbg::Run([] { Dbg::SetLast(Sites::DebugAdvanceRoad()); });
                }
                Help("Marks the current step of The Hearthward Road done, this save only. It does not place pieces or found a base; it only advances the road tracker.");
            }
            ImGui::SeparatorText("Quest stages (step by step)");
            {
                ImGui::TextWrapped("Check the mod quest by quest. \"Complete this stage\" finishes only the quest's current stage, with the same effects as finishing it in play (journal, objectives, actors placed, the wolf's growth and companion swap, rewards, totem tiers), and stops at the next stage. Each press is logged (Hearthward.log, \"DEBUG stage\"). Progress is this save's.");
                DbgQ::Refresh();
                std::vector<::HW::DebugQuestRow> rows;
                {
                    std::scoped_lock l(DbgQ::g_lock);
                    rows = DbgQ::g_rows;
                }
                if (rows.empty()) {
                    ImGui::TextDisabled("Reading the quests...");
                }
                for (std::size_t i = 0; i < rows.size(); ++i) {
                    const auto& r = rows[i];
                    ImGui::PushID(static_cast<int>(3200 + i));
                    ImGui::Text("%s", r.name.c_str());
                    ImGui::TextDisabled("  %s", r.stage.c_str());
                    ImGui::TextWrapped("  Asks: %s", r.ask.c_str());
                    if (!r.next.empty()) {
                        if (ImGui::Button("Complete this stage")) {
                            Dbg::Run([key = r.key] { Dbg::SetLast(DbgQ::Step(key, 0)); });
                        }
                        Help(("Runs: " + r.next).c_str());
                        for (std::size_t a = 0; a < r.alts.size(); ++a) {
                            ImGui::SameLine();
                            ImGui::PushID(static_cast<int>(a + 1));
                            if (ImGui::Button(r.alts[a].c_str())) {
                                Dbg::Run([key = r.key, alt = static_cast<std::int32_t>(a + 1)] { Dbg::SetLast(DbgQ::Step(key, alt)); });
                            }
                            ImGui::PopID();
                        }
                    } else {
                        ImGui::TextDisabled("  Nothing to complete now.");
                    }
                    ImGui::PopID();
                }
            }
            ImGui::SeparatorText("Hunter's Totem (rank)");
            {
                ImGui::TextDisabled("Totem height %d of 5, Hunter rank %d.", Bundles::DebugTotemLevel(), Bundles::DebugHunterRank());
                for (int lv = 0; lv <= 5; ++lv) {
                    ImGui::PushID(3100 + lv);
                    if (ImGui::Button(std::format("Height {}", lv).c_str())) {
                        Dbg::Run([lv] {
                            Bundles::DebugSetTotemLevel(lv);
                            Dbg::SetLast(std::format("Hunter's Totem height {}", Bundles::DebugTotemLevel()));
                        });
                    }
                    if (lv < 5) {
                        ImGui::SameLine();
                    }
                    ImGui::PopID();
                }
                Help("0.53.0: sets the Hunter's Totem's height (and so the Hunter rank) by mounting the first tiers in the Ledger order and taking the rest down. Quest progress is not changed; this is for testing the totem's look and the rank's add-ons. Old Hunt Points are cleared.");
            }
        }

        // 0.53.12: "Name your wolf", opened by the camp wolf's "I'm going to give you a name." line (and the Hearthward page's button)
        MENU_WINDOW              s_wolfWin = nullptr;
        std::array<char, 33>     s_wolfBuf{};
        void __stdcall RenderWolfName()
        {
            auto* io = ImGui::GetIO();
            const float sw = io ? io->DisplaySize.x : 1280.0f;
            const float sh = io ? io->DisplaySize.y : 720.0f;
            ImGui::SetNextWindowPos(ImGui::ImVec2{ sw * 0.5f, sh * 0.4f }, ImGui::ImGuiCond_Appearing, ImGui::ImVec2{ 0.5f, 0.5f });
            if (ImGui::Begin("Name your wolf##HearthwardWolfName", nullptr, ImGui::ImGuiWindowFlags_NoCollapse | ImGui::ImGuiWindowFlags_AlwaysAutoResize | ImGui::ImGuiWindowFlags_NoSavedSettings)) {
                ImGui::TextUnformatted("The wolf looks up at you. What will you call him?");
                if (ImGui::IsWindowAppearing()) {
                    ImGui::SetKeyboardFocusHere();
                }
                ImGui::SetNextItemWidth(320.0f);
                const bool enter = ImGui::InputText("##wolfname", s_wolfBuf.data(), s_wolfBuf.size(), ImGui::ImGuiInputTextFlags_EnterReturnsTrue);
                if (ImGui::Button("Name him") || enter) {
                    Bundles::NameWolf(s_wolfBuf.data());
                    s_wolfWin->IsOpen = false;
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) {
                    s_wolfWin->IsOpen = false;
                }
                ImGui::TextDisabled("Leave it empty to call him Camp Wolf again.");
            }
            ImGui::End();
        }

        // 0.17.0 #8: every site's ledger on one page (a main-thread snapshot from Sites, refreshed each second)
        void __stdcall RenderLedgers()
        {
            const auto view = Sites::CachedLedger();
            if (view.empty()) {
                ImGui::TextDisabled("Load a save to see the ledgers.");
                return;
            }
            if (const auto inst = Sites::CachedInstances(); inst.on) {  // 0.19.0 site instances
                ImGui::SeparatorText("Your sites");
                ImGui::TextWrapped("%s", inst.header.c_str());
                for (const auto& u : inst.unlocks) {
                    ImGui::BulletText("%s", u.c_str());
                }
                static std::unordered_map<std::uint32_t, std::array<char, 48>> names;
                for (const auto& in : inst.list) {
                    ImGui::PushID(static_cast<int>(in.id) + 10000);
                    auto [it, added] = names.try_emplace(in.id);
                    if (added) {
                        std::snprintf(it->second.data(), it->second.size(), "%s", in.name.c_str());
                    }
                    ImGui::SetNextItemWidth(220.0f);
                    ImGui::InputText("##name", it->second.data(), it->second.size());
                    ImGui::SameLine();
                    if (ImGui::Button("Rename")) {
                        Sites::Rename(in.id, it->second.data());
                    }
                    ImGui::SameLine();
                    ImGui::TextWrapped("%s - %s", in.kind.c_str(), in.state.c_str());
                    if (in.hasPet) {  // 0.24.0: name this site's pet (the kind is picked at the board: Customize > Pet)
                        static std::unordered_map<std::uint32_t, std::array<char, 24>> petNames;
                        auto [pit, padded] = petNames.try_emplace(in.id);
                        if (padded) {
                            std::snprintf(pit->second.data(), pit->second.size(), "%s", in.pet.c_str());
                        }
                        ImGui::SetNextItemWidth(160.0f);
                        ImGui::InputText("##pet", pit->second.data(), pit->second.size());
                        ImGui::SameLine();
                        if (ImGui::Button("Name pet")) {
                            Sites::RenamePet(in.id, pit->second.data());
                        }
                    }
                    ImGui::PopID();
                }
                ImGui::Separator();
            }
            if (const auto hl = Bundles::CachedHunterLedger(); !hl.empty()) {  // 0.52.0
                ImGui::SeparatorText("Hunter's Totem quests");
                ImGui::TextWrapped("%s", hl.c_str());
                ImGui::TextDisabled("Hearthward's three camp totems each grow layer-by-layer (Levels 1-5) through 5 journal quests each.");
                {
                    const auto rIdx = ThreeTotems::RunicCurrentIndex();
                    const auto rProg = ThreeTotems::RunicProgressText(rIdx);
                    ImGui::Text("Runic Ward Totem (Runes of the Ward): Layer %d / 5 — %s", ThreeTotems::RunicLevel(), rProg.c_str());
                    if (rIdx >= 0) {
                        const auto rSt = ThreeTotems::RunicStage(rIdx);
                        if (rSt == 0) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Accept##runic")) {
                                if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([rIdx] { ThreeTotems::AcceptRunicQuest(rIdx); });
                            }
                        } else if (rSt == 20) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Mount Layer##runic")) {
                                if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([rIdx] { ThreeTotems::MountRunicTier(rIdx); });
                            }
                        }
                    }
                    const auto wIdx = ThreeTotems::WayfarerCurrentIndex();
                    const auto wProg = ThreeTotems::WayfarerProgressText(wIdx);
                    ImGui::Text("Wayfarer Totem (Road of the Wayfarer): Layer %d / 5 — %s", ThreeTotems::WayfarerLevel(), wProg.c_str());
                    if (wIdx >= 0) {
                        const auto wSt = ThreeTotems::WayfarerStage(wIdx);
                        if (wSt == 0) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Accept##wayfarer")) {
                                if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([wIdx] { ThreeTotems::AcceptWayfarerQuest(wIdx); });
                            }
                        } else if (wSt == 20) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Mount Layer##wayfarer")) {
                                if (auto* tasks = SKSE::GetTaskInterface()) tasks->AddTask([wIdx] { ThreeTotems::MountWayfarerTier(wIdx); });
                            }
                        }
                    }
                }
                if (const auto acts = Bundles::CachedQuestActions(); !acts.empty()) {  // 0.53.3: were the totem's Quest actions pop-up
                    ImGui::TextUnformatted("Quest actions:");
                    for (const auto& a : acts) {
                        ImGui::SameLine();
                        if (ImGui::Button(a.c_str())) {
                            if (auto* tasks = SKSE::GetTaskInterface()) {
                                tasks->AddTask([a] { Bundles::QuestAction(a); });
                            }
                        }
                    }
                }
                if (Bundles::CachedWolfNameable()) {  // 0.53.12 the camp wolf, your companion
                    static std::array<char, 33> wolfName{};
                    static std::string          shown;
                    if (const auto cur = Bundles::CachedWolfName(); cur != shown) {
                        shown = cur;
                        std::snprintf(wolfName.data(), wolfName.size(), "%s", cur.c_str());
                    }
                    ImGui::TextWrapped("Your wolf (Orphans of the Pack) is a follower: talk to him to have him follow you, wait, carry things (trade) or go back to camp. "
                                       "He takes the animal companion slot, so a follower can come along too.");
                    ImGui::SetNextItemWidth(220.0f);
                    ImGui::InputText("##wolfname", wolfName.data(), wolfName.size());
                    ImGui::SameLine();
                    if (ImGui::Button("Name the wolf")) {
                        Bundles::NameWolf(wolfName.data());
                    }
                }
                if (Bundles::ElsaInstalled()) {  // 0.52.0: Hearthward - Quests.esp
                    ImGui::TextWrapped("Elsa Wolfsong (The Hunter's Apprentice): once her lessons are done she is a follower you can recruit and dismiss by talking to her. "
                                       "She can also be married: wear the Amulet of Mara and ask \"Interested in me, are you?\"; the vanilla courting and Temple of Mara wedding follow. "
                                       "Her look can be swapped for one from your own mods (see the README, Elsa Wolfsong's appearance).");
                }
                ImGui::Separator();
            }
            ImGui::TextWrapped("Rank, rested buffs, quests and upgrades of every Hearthward site. Read-only: build, hand in and tend at each site's board.");
            for (std::size_t i = 0; i < view.size(); ++i) {
                const auto& v = view[i];
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::CollapsingHeader(std::format("{}: {}###site", v.title, v.header).c_str())) {
                    ImGui::TextWrapped("%s", v.state.c_str());
                    auto list = [](const char* a_head, const std::vector<std::string>& a_lines) {
                        if (a_lines.empty()) {
                            return;
                        }
                        ImGui::SeparatorText(a_head);
                        for (const auto& l : a_lines) {
                            ImGui::BulletText("%s", l.c_str());
                        }
                    };
                    list("Active rested buffs", v.buffs);
                    list("Quests", v.quests);
                    list("Built", v.built);
                    list("Still to build", v.next);
                    list("Bounties and looks", v.extra);
                }
                ImGui::PopID();
            }
        }

        // ---- 0.50.0 Mod Support: every mod Hearthward works with, whether it is here, its switch and its own settings ----
        void __stdcall RenderMods()
        {
            Note("Hearthward finds these mods by themselves, with no patches or masters. Switch one off and Hearthward behaves as if it were not installed (its own default), without touching the mod itself.");
            auto& s = Settings::Get();
            const auto& defs = Integrations::Defs();
            for (std::size_t i = 0; i < defs.size(); ++i) {
                const auto& d = defs[i];
                ImGui::PushID(static_cast<int>(i) + 9100);
                ImGui::SeparatorText(d.name);
                const auto found = Integrations::FoundAs(d.mod);
                if (found.empty()) {
                    ImGui::TextDisabled("Not installed.");
                } else {
                    ImGui::TextWrapped("Detected: %.*s", static_cast<int>(found.size()), found.data());
                }
                bool on = Integrations::Enabled(d.mod);
                if (ImGui::Checkbox(d.atLoad ? "Use it (applies on the next save load)" : "Use it", &on)) {
                    Integrations::SetEnabled(d.mod, on);
                    g_saved = s.Save() ? "Saved to Data/SKSE/Plugins/Hearthward.ini." : "Could not write the INI (see Hearthward.log).";
                }
                Help(std::format("With it: {}\n\nSwitched off: {}", d.what, d.off).c_str());
                if (d.mod == Integrations::Mod::kWintersun) {
                    ImGui::BeginDisabled(!Integrations::On(d.mod));
                    Check("Camp shrines (unlocked by praying at a shrine)", s.wintersunShrines,
                        "Pray at a shrine (a Divine's or any Wintersun deity's) and that deity's shrine can be built at camp (Shrines category of the camp crafting menu). The camp shrine is the real shrine: you worship, pray and get blessings there as at any other.");
                    Check("Prayer mat (favor boost)", s.wintersunMat,
                        "Unlocked by your first prayer or first shrine unlock. Pray (Wintersun's prayer) standing on a Hearthward Prayer mat and the favor you gain is multiplied. Off: no boost, the mat is a rug.");
                    SliderF("Prayer mat favor multiplier", s.wintersunMatMult, 1.0f, 50.0f, "x%.0f",
                        "How much more favor a prayer on the Prayer mat gives (default 10). Wintersun's own favor settings are only scaled while you pray on the mat and are put back after.");
                    ImGui::EndDisabled();
                    ImGui::TextWrapped("%s", Shrines::Status().c_str());
                    if (Dbg::g_enabled && Integrations::On(d.mod) && ImGui::Button("DEBUG: unlock every camp shrine and the mat")) {
                        Shrines::UnlockAllForDebug();
                    }
                }
                if (d.mod == Integrations::Mod::kMissives) {  // 0.51.0 the camp Missive Board
                    ImGui::BeginDisabled(!Integrations::On(d.mod));
                    SliderI("Bounty chance (%)", s.missiveChance, 0, 100,
                        "At a refresh, each free bounty job of the camp's hold is posted with this chance (a town board uses Missives' own chances).");
                    SliderI("Most bounties on the board", s.missiveMax, 1, 12, "The camp board never holds more bounty missives than this at once.");
                    SliderF("Refresh every (game days)", s.missiveRefreshDays, 0.1f, 14.0f, "%.1f",
                        "Walk up to the camp Missive Board after this many game days and it posts again.");
                    if (Integrations::On(d.mod) && ImGui::Button("Post bounties at the nearest camp board now")) {
                        Missives::PostNow();
                    }
                    ImGui::EndDisabled();
                    ImGui::TextWrapped("%s", Missives::Status().c_str());
                }
                if (d.mod == Integrations::Mod::kWayshrines && Integrations::On(d.mod)) {  // 0.53.4 the camp wayshrine
                    if (ImGui::Button("Travel to your camp wayshrine (stand at a hold wayshrine; uses an Attunement Stone)")) {
                        if (auto* t = SKSE::GetTaskInterface()) {
                            t->AddTask([] { Bundles::WayshrineToCamp(); });
                        }
                    }
                }
                ImGui::PopID();
            }
            SaveButtons();
        }
        void __stdcall RenderStatus()
        {
            const auto lair = Lair::StandingLair();
            ImGui::Text("Standing lair: %s", lair.empty() ? "none" : std::string(lair).c_str());
            const auto camps = Bundles::CachedStatus();
            ImGui::TextWrapped("Camps: %s", camps.empty() ? "(load a save)" : camps.c_str());
            ImGui::TextDisabled("Hearthward " HW_VERSION_STRING);
            ImGui::SeparatorText("Camp rank and points");
            ImGui::TextWrapped("%s", Sites::CampPointsLine().c_str());
            Note("Rank I at 5 points, II at 15, III at 30, IV at 50, V at 80. Points: 2 for the first time you build each kind of piece, 1 for sleeping at camp 6 hours or more (once a day), 5 for finishing a quest that opens a piece. The bedroll, lean-to, chest, hitching post, cooking pot and tanning rack need no rank.");
            {
                // 0.38.0: Alchemy totems (camp brews worth double) and the garden planters' plots
                const auto garden = Arrange::GardenStatus();
                ImGui::SeparatorText("Alchemy totem and planters");
                if (garden.empty()) {
                    ImGui::TextDisabled("No Alchemy totem or garden planter built yet.");
                }
                for (const auto& l : garden) {
                    ImGui::TextWrapped("%s", l.c_str());
                }
                Note("An Alchemy totem at a site adds 200-500 gold (and as much Alchemy experience) to each potion and poison brewed at that site's camp alchemy lab, 5 brews per 30 real minutes. A planted plot is ready 12 in-game hours after planting, even while the camp is packed up; activate the planter to harvest.");
            }
            if (!kShelved) {
                ImGui::SeparatorText("Your sites");
                Note("Each site's ledger: rank, comfort, what it has and what it needs. Read-only; refreshed every second.");
                RenderLedgers();
            }
        }

        // Test mode, free mode, raw timers and the debug tools. Nothing here is needed for normal play.
        void __stdcall RenderAdvanced()
        {
            auto& s = Settings::Get();
            Note("For testing and fine tuning. Nothing here is needed for normal play.");
            ImGui::SeparatorText("Test and free mode");
            Check("Test mode (no waiting)", s.testMode, "Skips the wait between packing up a camp or lair and raising one again, and the other waiting times that only slow testing down. Turn it off for normal play. Default: off.");
            {
                const auto dbg = Arrange::Debug();
                bool       free = dbg.freeCost && dbg.freeRank;
                if (ImGui::Checkbox("Free mode (pieces cost nothing, nothing is locked)", &free)) {
                    Dbg::Run([free] {
                        Arrange::Debug().freeCost = free;
                        Arrange::Debug().freeRank = free;
                        Dbg::SetLast(std::format("free mode {}", free ? "on: crafting costs nothing and every category and gate is open" : "off"));
                    });
                }
                Help("Crafting at the Builder Workbench costs no materials, and every category and unlock gate (rank, house, quests) is open. Kept with this save only. Default: off.");
            }
            ImGui::SeparatorText("Ground shaping");
            SliderM("Lair ground slope width", s.terrainRampUnits, 1.8f, 14.6f, "How wide the blended ring of levelled ground around a lair is. Default: 5.5 m.");
            SliderM("Camp ground slope width", s.bundleRampUnits, 0.9f, 11.0f, "How wide the blended ring of levelled ground around a camp is. Default: see the INI (about 3 m).");
            ImGui::SeparatorText("Maintenance");
            Check("Detailed log", s.verboseLog, "Writes diagnostics to Documents/My Games/Skyrim Special Edition/SKSE/Hearthward.log. Turn it on when you report a problem. Default: off.");
            Check("Prepare uninstall", s.prepareUninstall, "Save to INI, then load your save: the standing lair and every camp are packed up and the world is put back. Then save and uninstall. Default: off.");
            Note("Pieces are always held in place by the game's own physics lock (INI: [Bundles] bLockObjects) so nothing is knocked over; the move key still picks them up. The Hearthward Road quest line runs quietly in the background and has no options here.");
            ImGui::SeparatorText("Debug tools");
            RenderDebug();
            SaveButtons();
        }
    }

        void RenderCraftDesc()
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME)) {
                return;
            }
            auto menu = ui->GetMenu<RE::CraftingMenu>();
            if (!menu) {
                return;
            }
            auto* sub = menu->GetCraftingSubMenu();
            auto* list = sub ? skyrim_cast<RE::CraftingSubMenus::ConstructibleObjectMenu*>(sub) : nullptr;
            if (!list || list->currentIndex >= list->recipes.size()) {
                return;
            }
            auto* rec = list->recipes[list->currentIndex].constructibleObject;
            RE::TESForm* created = rec ? rec->createdItem : nullptr;
            // 0.47.0 (GGMA-196 #7): the game's currentIndex is not updated when Crafting Categories switches the category, so the
            // card showed the last highlighted piece (the Alchemy lab under Add-ons). Read what the list highlights now (SkyUI's
            // crafting menu: _root.Menu.InventoryLists.itemList.selectedEntry) and show that, or nothing while nothing is highlighted.
            if (auto& mv = menu->uiMovie) {
                RE::GFxValue lst;
                if (mv->GetVariable(&lst, "_root.Menu.InventoryLists.itemList") && lst.IsObject()) {
                    RE::GFxValue e;
                    if (!mv->GetVariable(&e, "_root.Menu.InventoryLists.itemList.selectedEntry") || !e.IsObject()) {
                        return;
                    }
                    RE::GFxValue fid, txt;
                    RE::TESForm* shown = nullptr;
                    if (e.GetMember("formId", &fid) && fid.IsNumber() && fid.GetNumber() > 0.0) {
                        shown = RE::TESForm::LookupByID(static_cast<RE::FormID>(fid.GetNumber()));
                    }
                    if (!shown && e.GetMember("text", &txt) && txt.IsString() && txt.GetString()) {
                        const std::string_view t = txt.GetString();
                        std::size_t best = 0;
                        for (const auto& r : list->recipes) {
                            auto* c = r.constructibleObject ? r.constructibleObject->createdItem : nullptr;
                            const char* n = c ? c->GetName() : nullptr;
                            if (n && *n && t.starts_with(n) && std::string_view(n).size() > best) {
                                shown = c;
                                best = std::string_view(n).size();  // the longest name it starts with (Candelabra / Tall candelabra)
                            }
                        }
                    }
                    created = shown;
                }
            }
            if (!created) {
                return;
            }
            const auto desc = Arrange::KitDescription(created->GetFormID());
            if (desc.empty()) {
                return;
            }
            // 0.36.4: sit this box on the right, above the vanilla item card, so it does not cover
            // the crafting list (left) or the card and its "Requires:" line. On a wider-than-16:9
            // screen (3440x1440) the game's menus stay in a centred 16:9 band; on 16:9 the band is
            // the whole screen. Pivot (1,0) right-aligns the box just in from the band's top-right.
            auto* io = ImGui::GetIO();
            if (!io || io->DisplaySize.x < 1.0f || io->DisplaySize.y < 1.0f) {
                return;
            }
            const float sw = io->DisplaySize.x;
            const float sh = io->DisplaySize.y;
            constexpr float kHudAspect = 16.0f / 9.0f;
            float hudW = sw, hudH = sh, hudX = 0.0f, hudY = 0.0f;
            if (sw / sh > kHudAspect + 0.01f) {
                hudW = sh * kHudAspect;
                hudX = (sw - hudW) * 0.5f;
            } else if (sw / sh < kHudAspect - 0.01f) {
                hudH = sw / kHudAspect;
                hudY = (sh - hudH) * 0.5f;
            }
            const float marginX = std::max(24.0f, hudW * 0.015f);
            const float marginY = std::max(28.0f, hudH * 0.04f);
            const float wrap = std::clamp(ImGui::GetFontSize() * 28.0f, 280.0f, hudW * 0.32f);
            ImGui::SetNextWindowPos(ImGui::ImVec2{ hudX + hudW - marginX, hudY + marginY },
                ImGui::ImGuiCond_Always, ImGui::ImVec2{ 1.0f, 0.0f });
            ImGui::SetNextWindowSizeConstraints(ImGui::ImVec2{ 0.0f, 0.0f }, ImGui::ImVec2{ wrap + 24.0f, hudH * 0.38f });
            ImGui::SetNextWindowBgAlpha(0.72f);
            if (ImGui::Begin("Hearthward piece", nullptr,
                    ImGui::ImGuiWindowFlags_NoTitleBar | ImGui::ImGuiWindowFlags_AlwaysAutoResize | ImGui::ImGuiWindowFlags_NoInputs | ImGui::ImGuiWindowFlags_NoCollapse | ImGui::ImGuiWindowFlags_NoSavedSettings | ImGui::ImGuiWindowFlags_NoMove)) {
                ImGui::TextUnformatted(created->GetName());
                ImGui::Separator();
                ImGui::PushTextWrapPos(wrap);
                ImGui::TextUnformatted(desc.c_str());
                ImGui::PopTextWrapPos();
            }
            ImGui::End();
        }


    bool OpenWolfName(const std::string& a_current)
    {
        if (!s_wolfWin) {
            return false;
        }
        std::snprintf(s_wolfBuf.data(), s_wolfBuf.size(), "%s", a_current.c_str());
        s_wolfWin->IsOpen = true;
        return true;
    }

    void Register()
    {
        if (!SKSEMenuFramework::IsInstalled()) {
            logger::info("SKSE Menu Framework not installed: settings stay INI-only");
            return;
        }
        SKSEMenuFramework::SetSection("Hearthward");
        SKSEMenuFramework::AddSectionItem("Camp and Building", RenderCamp);
        SKSEMenuFramework::AddSectionItem("Ward and Defense", RenderWard);
        SKSEMenuFramework::AddSectionItem("Rest and Buffs", RenderRest);
        SKSEMenuFramework::AddSectionItem("Lairs", RenderLairs);
        SKSEMenuFramework::AddSectionItem("Camp Styles", RenderTypes);
        SKSEMenuFramework::AddSectionItem("Mod Support", RenderMods);  // 0.50.0
        SKSEMenuFramework::AddSectionItem("Status", RenderStatus);
        SKSEMenuFramework::AddSectionItem("Advanced and Debug", RenderAdvanced);
        static auto* s_craftDesc = SKSEMenuFramework::AddHudElement(&RenderCraftDesc);
        (void)s_craftDesc;
        s_wolfWin = SKSEMenuFramework::AddWindow(RenderWolfName, true);  // 0.53.12 (closed until the wolf is asked to take a name)
        logger::info("Registered the SKSE Menu Framework section 'Hearthward' (Camp and Building, Ward and Defense, Rest and Buffs, Lairs, Camp Styles, Mod Support, Status, Advanced and Debug)");
    }
}

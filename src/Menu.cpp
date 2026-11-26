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

#include "Menu.h"
#include "Bundles.h"
#include "Lair.h"
#include "Settings.h"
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
                g_saved = Settings::Get().Save() ? "Saved to Data/SKSE/Plugins/Renzo-Hearthward.ini." : "Could not write the INI (see Renzo-Hearthward.log).";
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

        void __stdcall RenderLairs()
        {
            auto& s = Settings::Get();
            ImGui::SeparatorText("Raising lairs");
            Check("Test mode (no re-summon cooldown)", s.testMode, "Skip the cooldown between packing up a lair and raising one again.");
            SliderF("Re-summon cooldown (game hours)", s.resummonCooldownHours, 0.0f, 48.0f, "%.1f", "Game hours after packing up before a lair can be raised again (when test mode is off).");
            Check("No lairs or camps in settlements", s.blockInSettlements, "Refuse inside cities, towns and homes. Interiors are always refused.");
            Check("Lock placed pieces", s.lockObjects, "Keyframe every placed piece so nothing can be pushed, knocked over or picked up.");
            ImGui::SeparatorText("Barrier");
            SliderF("Hold hostiles outside (m)", s.holdOutsideMeters, 1.0f, 10.0f, "%.1f", "Hostiles are held this far outside the dome edge.");
            Check("Projectile shield", s.projectileShield, "Incoming hostile projectiles die at the dome.");
            Check("Sanctuary pact", s.sanctuaryPact, "Outgoing attacks fizzle; a hit that lands on a hostile breaks the ward.");
            SliderF("Hearth Broken (real seconds)", s.brokenCooldownSeconds, 0.0f, 3600.0f, "%.0f", "No barrier and no re-summon for this long after the pact is broken.");
            Check("Dome hides rain and snow", s.domeBlocksWeather, "Visual only, while you stand inside a dome.");
            ImGui::SeparatorText("Ground (lairs and camps)");
            Check("Clear objects in the footprint", s.clearObjects, "Disable logs, rocks, bushes, clutter... under a lair or camp; all re-enabled on pack-up.");
            Check("Clear loose items too", s.clearLooseItems, "Also hide pre-placed loose world items. Your own drops and quest items are never touched.");
            Check("Clear grass", s.clearGrass, "Hide grass under the footprint; restored on pack-up.");
            Check("Level the ground", s.shapeTerrain, "Level the ground under the floor and blend a ramp around it; restored on pack-up.");
            SliderF("Lair ground ramp (units)", s.terrainRampUnits, 128.0f, 1024.0f, "%.0f", "Width of the blended ground ring around a lair (70 units = 1 m).");
            ImGui::SeparatorText("Rest and warmth");
            Check("Kindled Haven warmth", s.instantWarmth, "Warm on entry to a dome, then keep topping up while inside (Survival Mode Improved).");
            SliderF("Warmth top-up (seconds)", s.warmthTopUpSeconds, 1.0f, 60.0f, "%.0f", "How often warmth is topped up inside a dome.");
            SliderF("Sleep for a blessing (hours)", s.sleepMinHours, 1.0f, 24.0f, "%.0f", "Sleep at least this long in a lair or camp for its buff.");
            SliderF("Lair blessing duration (game hours)", s.buffDurationHours, 1.0f, 240.0f, "%.0f", "One Hearthward buff at a time.");
            Check("Upkeep while away", s.upkeep, "While you're away from a standing lair: a Magicka upkeep, never below the floor.");
            SliderF("Upkeep %/hour", s.upkeepPercentPerHour, 0.0f, 50.0f, "%.1f", "Magicka percent per game hour while away.");
            SliderF("Upkeep floor %", s.upkeepFloorPercent, 0.0f, 100.0f, "%.0f", "Upkeep never takes Magicka below this.");
            ImGui::SeparatorText("Shrines and uninstall");
            Check("Shrines need the blessing first", s.gateShrinesByBlessing, "A deity's centre shrine shows at the lair builder only after you have received that deity's blessing once.");
            Check("Prepare uninstall", s.prepareUninstall, "Save to INI, then load your save: the standing lair and every camp are packed up and the world put back. Then save and uninstall.");
            Check("Detailed log", s.verboseLog, "Diagnostics in Documents/My Games/Skyrim Special Edition/SKSE/Renzo-Hearthward.log.");
            SaveButtons();
        }

        void __stdcall RenderBundles()
        {
            auto& s = Settings::Get();
            ImGui::TextWrapped("Camp bundles are crafted at any tanning rack. Use one from your inventory (or its favorites hotkey), or drop it, to set up its camp in front of you; the camp kit by the entrance packs it back up.");
            ImGui::SeparatorText("All camps");
            Check("Camp bundles enabled", s.bundlesEnabled, "Off: a dropped bundle stays an ordinary item on the ground.");
            Check("Refavorite bundles", s.restoreBundleFavorites, "A favorited bundle is favorited again (on the same hotkey, if it's still free) when it comes back to your pack.");
            SliderI("Follower bedrolls", s.followerBedrolls, 0, 2, "Extra bedrolls set out for followers (next time a camp is set up).");
            SliderF("In-camp radius (m)", s.campRadiusMeters, 3.0f, 30.0f, "%.0f", "Camp effects and the after-sleep buff count within this distance of the camp's centre.");
            SliderF("Camp ground ramp (units)", s.bundleRampUnits, 64.0f, 768.0f, "%.0f", "Width of the blended ground ring around a camp (70 units = 1 m).");
            SliderF("Camp buff duration (game hours)", s.bundleCampBuffHours, 1.0f, 240.0f, "%.0f", "After-sleep camp buffs (Hunter's Rest...) last this long. One Hearthward buff at a time.");
            ImGui::SeparatorText("Hunter's Camp");
            SliderF("Skinning time multiplier", s.hunterSkinTimeMult, 0.1f, 1.0f, "%.2f", "Simple Hunting Overhaul skinning times are multiplied by this while you're in the camp (0.5 = twice as fast).");
            SliderF("Jerky drying time (game hours)", s.jerkyHours, 0.5f, 72.0f, "%.1f", "Raw meat on the drying rack becomes Hunter's Jerky after this long.");
            SliderI("Drying rack capacity", s.dryingRackCapacity, 1, 50, "Pieces of raw meat the rack takes at once.");
            SliderF("Lean-to turn (degrees)", s.hunterLeanToYaw, -180.0f, 180.0f, "%.0f", "Turns the lean-to if its open side faces away from the fire (180 = the other way). Next set-up.");
            ImGui::SeparatorText("War Camp");
            SliderI("Tent style", s.warTentStyle, 0, 1, "0 = Imperial command tent (its snow version in snowy weather), 1 = Nord tent. Next set-up.");
            SliderF("Tent turn (degrees)", s.warTentYaw, -180.0f, 180.0f, "%.0f", "Turns the tent if its door faces away from the fire (180 = the other way). Next set-up.");
            Check("Show weapons from the rack", s.warRackDisplay, "The first three weapons you put in the weapon rack are laid out on the arms crate beside it.");
            SliderF("Training dummy XP per hit", s.dummyXP, 0.0f, 20.0f, "%.1f", "Skill experience for each rewarded hit (a real combat hit gives about 6 to 8).");
            SliderI("Dummy skill cap", s.dummyMaxSkill, 15, 100, "The dummy teaches nothing above this skill level.");
            SliderI("Dummy hits per game hour", s.dummyHitsPerHour, 0, 500, "Rewarded hits per game hour; hits past this give nothing until the next hour.");
            ImGui::SeparatorText("Night Roost");
            Check("Sun shelter", s.roostSunShelter, "Inside the Night Roost tent the sun can't hurt a vampire (vanilla and Better Vampires sun effects are held off; everything comes back when you step out).");
            SliderF("Roost tent turn (degrees)", s.roostTentYaw, -180.0f, 180.0f, "%.0f", "Turns the tent and everything inside it if the mouth faces away from the camp kit (180 = the other way). Next set-up.");
            ImGui::SeparatorText("Nomad's Caravan");
            SliderF("Cells per feed", s.cellsPerFeed, 1.0f, 30.0f, "%.0f", "One horse feed (wheat, carrot or apple) per this many cells travelled, at least one per trip.");
            Check("Any vegetable or fruit is feed", s.anyFoodAsFeed, "Any raw vegetable or fruit counts as horse feed, not just wheat, carrots and apples.");
            Check("Call the horse to the post", s.summonHorseToPost, "If your horse is nearby but not at the hitching post, it comes over when you use the post.");
            SliderF("Horse rest (game hours)", s.horseCooldownHours, 0.0f, 72.0f, "%.0f", "How long a horse rests between trips.");
            SliderF("Road fatigue (Survival)", s.travelFatigue, 0.0f, 3.0f, "%.2f", "Survival Mode exhaustion added per hour on the road.");
            SliderF("Road-Weary hours", s.roadWearyHours, 0.0f, 24.0f, "%.0f", "Without Survival Mode: Road-Weary (Stamina regen -10%, carry weight -10) lasts this long after a trip. 0 = off.");
            SliderF("Lean-to turn (degrees)", s.caravanTentYaw, -180.0f, 180.0f, "%.0f", "Turns the caravan lean-to and the bedroll in it. Next set-up.");
            SaveButtons();
        }

        void __stdcall RenderStatus()
        {
            const auto lair = Lair::StandingLair();
            ImGui::Text("Standing lair: %s", lair.empty() ? "none" : std::string(lair).c_str());
            const auto camps = Bundles::CachedStatus();
            ImGui::TextWrapped("Camps: %s", camps.empty() ? "(load a save)" : camps.c_str());
            ImGui::TextDisabled("Renzo-Hearthward " HW_VERSION_STRING);
        }
    }

    void Register()
    {
        if (!SKSEMenuFramework::IsInstalled()) {
            logger::info("SKSE Menu Framework not installed: settings stay INI-only");
            return;
        }
        SKSEMenuFramework::SetSection("Hearthward");
        SKSEMenuFramework::AddSectionItem("Lairs", RenderLairs);
        SKSEMenuFramework::AddSectionItem("Camp Bundles", RenderBundles);
        SKSEMenuFramework::AddSectionItem("Status", RenderStatus);
        logger::info("Registered the SKSE Menu Framework section 'Hearthward' (Lairs, Camp Bundles, Status)");
    }
}

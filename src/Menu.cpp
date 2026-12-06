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

#include "Menu.h"
#include "Arrange.h"
#include "Bundles.h"
#include "Lair.h"
#include "Layouts.h"
#include "Settings.h"
#include "Sites.h"
#include "Unlocks.h"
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
            Check("Campfire Camping XP for shelter sleep", s.campingXP, "Sleeping in a lair or camp advances Campfire's Camping skill like sleeping in a tent (once per game day, shared with tents).");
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
            ImGui::TextWrapped("Camp bundles are crafted at any tanning rack. Drop one from your inventory to set up its camp in front of you; the camp kit by the entrance packs it back up.");
            ImGui::SeparatorText("All camps");
            Check("Camp bundles enabled", s.bundlesEnabled, "Off: a dropped bundle stays an ordinary item on the ground.");
            SliderI("Follower bedrolls", s.followerBedrolls, 0, 2, "Extra bedrolls set out for followers (next time a camp is set up).");
            SliderF("In-camp radius (m)", s.campRadiusMeters, 3.0f, 30.0f, "%.0f", "Camp effects and the after-sleep buff count within this distance of the camp's centre.");
            SliderF("Camp ground ramp (units)", s.bundleRampUnits, 64.0f, 768.0f, "%.0f", "Width of the blended ground ring around a camp (70 units = 1 m).");
            SliderF("Camp buff duration (game hours)", s.bundleCampBuffHours, 1.0f, 240.0f, "%.0f", "After-sleep camp buffs (Hunter's Rest...) last this long. One Hearthward buff at a time.");
            ImGui::SeparatorText("Site Ledgers (0.17.0)");
            Check("Scaled study XP", s.siteStudyScaled, "Study stations give XP in their own skill: a share of your next level that grows with the site's rank, your level and its comfort. Off: a flat 250.");
            Check("War Camp bounties", s.siteBounties, "Contracts on the nearest uncleared bandit camps, forts and Forsworn camps; paid when the place is cleared.");
            Check("Site upkeep", s.siteUpkeep, "A site left alone for more than 5 days slowly loses comfort; under 50 its provisions wait and study XP drops. Tend it at the board. Nothing is ever destroyed.");
            Check("Day and night", s.siteDayNight, "The dome and Hearthward's lights glow brighter at night; the Night Roost's buffs are 25% stronger after dark.");
            Check("Banners, rugs and dome colours", s.siteCosmetics, "Pick them at each site's board (Site care > Customize). Cosmetic only.");
            ImGui::SeparatorText("Site Ledgers (0.18.0)");
            Check("Raids", s.siteRaids, "Themed attackers sometimes come to an established site while you are there. At the lairs they meet the dome first. Nothing is ever destroyed.");
            SliderF("Raid chance per arrival", s.siteRaidChance, 0.0f, 1.0f, "%.2f", "At most one raid per site every 5 game days.");
            Check("Companion life", s.siteCompanionLife, "Site companions sleep in the beds at night, use the stations by day, talk to you, and open a follow-up ledger entry.");
            Check("Trophy wall", s.siteTrophies, "Named foes, dragons and giants leave a trophy. Mount up to 5 at a site's board; rested there, +5 Health each (one spell, never stacks).");
            Check("Rested dreams", s.siteDreams, "Sleeping 6+ hours at a site may bring a dream of its past; some point to a cache or an ingredient spot nearby.");
            ImGui::SeparatorText("Site Ledgers (0.18.1)");
            Check("Seasons", s.siteSeasons, "One seasonal effect while rested at a site: winter Resist Frost and warmer fires, spring health regen, summer stamina regen and fuller provisions, autumn carry weight. Uses Seasons of Skyrim's month map when installed.");
            Check("Site instances", s.siteInstances, "0.19.0: every camp and lair you own is a site with its own ledger. Slots open with Renown, every site starts as a neutral camp (a Camp Kit at any tanning rack) and is dedicated to a style at its builder workbench once that style's unlock quest is done. Off: the camps and lairs work as in 0.18.");
            SliderI("Most site slots", s.maxSites, 1, 20, "0.19.0: the most site slots Renown can open (1, 2, 3, 5, 7 at Renown 0, 100, 300, 700, 1300).");
            SliderI("Most lair slots", s.maxLairs, 0, 20, "0.19.0: the most lair slots Renown can open (0, 1, 2, 3, 5 at Renown 0, 100, 300, 700, 1300).");
            Check("Permanent bases", s.permanentBases, "0.21.0: a rank III lair or styled camp can be founded as a permanent base at its board (Site care > Home): a palisade compound that grows Hearth, Hall and Wings at the builder workbench and houses your spouse, children and followers.");
            SliderI("Most permanent bases", s.maxPermanent, 0, 3, "0.21.0: permanent bases you can hold at once (the plugin has three player-house locations).");
            Check("Bases are player homes", s.baseLocations, "0.21.0: while you own a base, its cells use one of the plugin's player-house locations (LocTypePlayerHouse), so homes, gifts and AI see it as a home.");
            SliderF("Base tick range (m)", s.baseTickMeters, 100.0f, 1000.0f, "%.0f", "0.21.0: only the base you are this close to runs its checks; the others only keep their books.");
            Check("Portal stones", s.portalStones, "0.22.0: every standing rank V site gets a portal stone. Touch it to link it; a linked stone sends you to any other linked stone that stands right now.");
            SliderF("Portal rest (game hours)", s.portalCooldownHours, 0.0f, 168.0f, "%.0f", "0.22.0: after a trip the stones rest this long before the next one.");
            Check("Linear progression", s.linearProgression, "0.24.0: one guided quest line (The Hearthward Road): each stage unlocks the next, slots follow the chain, refusals name the next step. Off = the old open mode.");
            Check("Hired staff", s.siteStaff, "0.23.0: once the Caravan's Factor works for you, hire a cook, a guard and a smith at any rank III+ site (Site care > Tend the site). They work while you are away and leave their goods in the site's storage.");
            Check("Lair pets", s.sitePets, "0.23.0: a pet idles at each lair, the Night Roost and the Arcane Camp, and comes to greet you.");
            Check("Horse's Rest", s.horseRest, "0.23.0: sleep at a camp or base with your horse within 40 m and it wakes rested: more stamina, faster stamina regeneration for 12 game hours.");
            Check("Wanderers", s.siteWanderers, "0.23.0: themed wanderers (pilgrims, scholars, traders and more) stop by your rank II+ sites with a small trade and a rumor.");
            SliderF("Days between wanderers", s.wandererDays, 1.0f, 14.0f, "%.0f", "0.23.0: game days between wanderers at the same site.");
            Check("Site recipes", s.siteRecipes, "Each site has its own recipe at its cooking fire or pot once it is rank II (Blessed Bandages, Rune-Etched Plate, Bound Weapon Tuning, Dwemer Gear Repair Kit, camp rations, Tracker's Tea, Ember Tea, Shade Wine, Scholar's Tea).");
            ImGui::SeparatorText("Arranging pieces (0.32.1)");
            Check("Live placement", s.arrangeLive, "The held piece follows your crosshair onto what you look at, green where it fits, red where it doesn't (Fallout 4 style). Off: the 0.31 behaviour.");
            Check("Lean with the ground", s.arrangeAlign, "Small props lean with the surface under them; furniture and stations stay upright.");
            SliderF("Most lean (degrees)", s.arrangeMaxTilt, 0.0f, 45.0f, "%.0f", "How far a prop may lean.");
            Check("Green/red tint", s.arrangeTint, "The held piece glows green where it fits and red where it doesn't.");
            SliderF("Steepest ground (degrees)", s.arrangeMaxSlope, 5.0f, 90.0f, "%.0f", "Steeper ground is refused (a raised piece ignores it).");
            SliderF("Fine turn (degrees)", s.arrangeFineStep, 0.1f, 15.0f, "%.1f", "Per wheel notch or Z/X press with Shift held.");
            SliderF("Snap grid (units)", s.arrangeGrid, 0.0f, 256.0f, "%.0f", "B toggles snapping to the site's grid (0 = angle only).");
            SliderF("Snap angle (degrees)", s.arrangeSnapAngle, 0.0f, 90.0f, "%.0f", "B toggles snapping the turn to this step.");
            Check("No collision while held", s.arrangeNoCollision, "The held piece can't shove you, NPCs or loose items; it gets its collision back when set down.");
            Check("Show the controls", s.arrangeHint, "A message with the controls when you pick a piece up.");
            SliderF("Drop distance (units)", s.arrangeDrop, 0.0f, 400.0f, "%.0f", "0.32.1: the held piece drops onto the surface under it when its bottom is this close; higher it floats (red).");
            SliderF("Glide speed", s.arrangeSmooth, 0.0f, 60.0f, "%.0f", "0.32.1: how fast the piece follows the crosshair (per second; 0 = at once).");
            Check("Snap to edges", s.arrangeEdgeSnap, "0.32.1: square up and slide flush against a nearby piece's edge.");
            Check("E sets down, Tab puts back", s.arrangeActivatePlace, "0.32.1: Fallout 4 keys while holding a piece.");
            Check("Place anywhere", s.arrangeFreePlace, "0.32.2: overlapping, inside the ground or a rock, floating and in water are all fine; only too far from the site is refused.");
            SliderF("Sink limit (units)", s.arrangeMaxSink, 0.0f, 1000.0f, "%.0f", "0.32.2: how far Alt+wheel / Page Down may lower a piece into the surface.");
            Check("Workbench opens camp crafting", s.arrangeWorkbenchMenu, "0.32.2: E on a Hearthward workbench opens the camp crafting list.");
            Check("Crafted pieces go into your hands", s.arrangeBuildPlace, "0.32.2: a crafted piece is held at once to be placed (off: it goes to the stash).");
            Check("Basic camp (fire and kit only)", s.campBasicOnly, "0.32.2: a new camp is only the fire and the Camp Kit; craft the rest.");
            Check("Camp fire opens camp crafting", s.campFireMenu, "0.32.2: E on the camp's fire (Campfire mod) asks: camp crafting or tend the fire.");
            Check("Camp sounds", s.campSounds, "0.33.1: a short vanilla (or Campfire, if installed) sound for pitching, packing, placing, storing, scrapping, crafting, menus and ranks.");
            SliderF("Camp sound volume", s.campSoundVolume, 0.0f, 1.0f, "%.2f", "0.33.1: overall volume of those cues (0 = silent, 1 = each cue's full level).");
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
            constexpr const char* kHW = "Renzo-Hearthward.esp";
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
                { "Set up Camp", kHW, 0xE60, Kind::kSpell, 1, -1, "0.8.0: place or pack up the Hunter's Camp." },
            };
            constexpr Entry kBundleItems[] = {
                { "Hunter's Camp Field Manual", kHW, 0xE00, Kind::kBundle, 1, 0, "Crafted once: teaches Set up Camp (consumed)." },
                { "War Camp Bundle", kHW, 0xE01, Kind::kBundle, 1, 1, "Drop it to set the camp up." },
                { "Night Roost Bundle", kHW, 0xE02, Kind::kBundle, 1, 2, "Drop it to set the camp up." },
                { "Nomad's Caravan Bundle", kHW, 0xE03, Kind::kBundle, 1, 3, "Drop it to set the camp up." },
                { "Arcane Camp Bundle", kHW, 0xCCC, Kind::kBundle, 1, 5, "0.20.0: drop it to set the camp up." },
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
                return dh ? dh->LookupForm(a_e.id, a_e.plugin) : nullptr;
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
                ImGui::Checkbox("Test mode (no camp cooldown)", &s.testMode);
                Help("Skips the wait after packing up before Set up Camp will pitch the camp again. Same as the setting on the Lairs page.");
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
                        Dbg::SetLast(ok ? "camp packed up and set up again here: the fire and the Camp Kit (built pieces went to the stash)" : "camp reset failed (see the log)");
                    });
                }
                Help("Give Camp Kit puts the starter kit in your pack and grants the Set up Camp lesser power. Reset camp to basic packs up and pitches the fire and the Camp Kit where you stand.");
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
            ImGui::SeparatorText("Trophy board (Hunt Points)");
            {
                ImGui::TextDisabled("Hunt Points %d.", Bundles::DebugHuntPoints());
                for (const int add : { 10, 50, 200 }) {
                    ImGui::PushID(3100 + add);
                    if (ImGui::Button(std::format("+{} Hunt Points", add).c_str())) {
                        Dbg::Run([add] {
                            Bundles::DebugSetHuntPoints(Bundles::DebugHuntPoints() + add);
                            Dbg::SetLast(std::format("Hunt Points {}", Bundles::DebugHuntPoints()));
                        });
                    }
                    ImGui::SameLine();
                    ImGui::PopID();
                }
                if (ImGui::Button("Hunt Points to 0")) {
                    Dbg::Run([] {
                        Bundles::DebugSetHuntPoints(0);
                        Dbg::SetLast("Hunt Points 0");
                    });
                }
                ImGui::SameLine();
                if (ImGui::Button("Spawn test pelts (3 of each)")) {
                    Dbg::Run([] {
                        Bundles::DebugGivePelts(3);
                        Dbg::SetLast("3 of each pelt added");
                    });
                }
                Help("Offering pelts at a crafted trophy board gives Hunt Points. This is an add-on, not a separate camp type.");
            }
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

        void __stdcall RenderStatus()
        {
            const auto lair = Lair::StandingLair();
            ImGui::Text("Standing lair: %s", lair.empty() ? "none" : std::string(lair).c_str());
            const auto camps = Bundles::CachedStatus();
            ImGui::TextWrapped("Camps: %s", camps.empty() ? "(load a save)" : camps.c_str());
            ImGui::TextDisabled("Renzo-Hearthward " HW_VERSION_STRING);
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
            auto* created = rec ? rec->createdItem : nullptr;
            if (!created) {
                return;
            }
            const auto desc = Arrange::KitDescription(created->GetFormID());
            if (desc.empty()) {
                return;
            }
            ImGui::SetNextWindowBgAlpha(0.72f);
            if (ImGui::Begin("Hearthward piece", nullptr,
                    ImGui::ImGuiWindowFlags_AlwaysAutoResize | ImGui::ImGuiWindowFlags_NoInputs | ImGui::ImGuiWindowFlags_NoCollapse | ImGui::ImGuiWindowFlags_NoSavedSettings)) {
                ImGui::TextUnformatted(created->GetName());
                ImGui::Separator();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
                ImGui::TextUnformatted(desc.data());
                ImGui::PopTextWrapPos();
            }
            ImGui::End();
        }


        // 0.35.0 the workshop HUD, Fallout 4 style: the menu rows across the top, the circle and the actions at the bottom
        void RenderWorkshop()
        {
            const auto v = Arrange::WorkshopSnapshot();
            if (!v.active) {
                return;
            }
            auto*       vp = ImGui::GetMainViewport();
            const float w = vp ? vp->Size.x : 1920.0f, h = vp ? vp->Size.y : 1080.0f;
            const float x0 = vp ? vp->Pos.x : 0.0f, y0 = vp ? vp->Pos.y : 0.0f;
            const ImGui::ImVec4 gold{ 1.0f, 0.82f, 0.35f, 1.0f }, dim{ 0.65f, 0.65f, 0.65f, 1.0f }, white{ 0.95f, 0.95f, 0.92f, 1.0f },
                red{ 1.0f, 0.35f, 0.3f, 1.0f }, green{ 0.45f, 0.95f, 0.45f, 1.0f };
            const auto flags = ImGui::ImGuiWindowFlags_NoTitleBar | ImGui::ImGuiWindowFlags_AlwaysAutoResize | ImGui::ImGuiWindowFlags_NoInputs |
                               ImGui::ImGuiWindowFlags_NoCollapse | ImGui::ImGuiWindowFlags_NoSavedSettings;
            // a row of entries; the selected one bright (gold on the row you are moving along), a window of 9 around it
            auto row = [&](const std::vector<std::string>& a_items, int a_sel, bool a_focus) {
                const int n = static_cast<int>(a_items.size());
                const int from = std::clamp(a_sel - 4, 0, std::max(0, n - 9)), to = std::min(n, from + 9);
                if (from > 0) {
                    ImGui::TextColored(dim, "<");
                    ImGui::SameLine();
                }
                for (int i = from; i < to; ++i) {
                    if (i > from) {
                        ImGui::SameLine(0.0f, 18.0f);
                    }
                    if (i == a_sel) {
                        ImGui::TextColored(a_focus ? gold : white, "[ %s ]", a_items[i].c_str());
                    } else {
                        ImGui::TextColored(dim, "%s", a_items[i].c_str());
                    }
                }
                if (to < n) {
                    ImGui::SameLine();
                    ImGui::TextColored(dim, ">");
                }
            };
            if (v.held.empty()) {
                ImGui::SetNextWindowPos(ImGui::ImVec2(x0 + w * 0.5f, y0 + h * 0.03f), ImGui::ImGuiCond_Always, ImGui::ImVec2(0.5f, 0.0f));
                ImGui::SetNextWindowBgAlpha(0.78f);
                if (ImGui::Begin("Hearthward workshop", nullptr, flags)) {
                    row(v.folders, v.folder, v.level == 0);
                    ImGui::Separator();
                    row(v.cats, v.cat, v.level == 1);
                    ImGui::Separator();
                    std::vector<std::string> tiles;
                    for (const auto& t : v.tiles) {
                        tiles.push_back(t.stored ? std::format("{} x{}", t.label, t.stored) : t.label);
                    }
                    row(tiles, v.item, v.level == 2);
                    if (v.item >= 0 && v.item < static_cast<int>(v.tiles.size())) {
                        const auto& t = v.tiles[v.item];
                        ImGui::Separator();
                        ImGui::TextColored(white, "%s", t.label.c_str());
                        if (t.stored) {
                            ImGui::TextColored(green, "%u stored: builds for free", static_cast<unsigned>(t.stored));
                        } else if (t.cost.empty()) {
                            ImGui::TextColored(green, "No materials needed");
                        } else {
                            for (const auto& c : t.cost) {
                                ImGui::TextColored(t.afford ? white : red, "  %s", c.c_str());
                            }
                        }
                        if (t.locked) {
                            ImGui::TextColored(red, "Locked: needs %s", t.lock.c_str());
                        }
                        if (!t.desc.empty()) {
                            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34.0f);
                            ImGui::TextColored(dim, "%s", t.desc.c_str());
                            ImGui::PopTextWrapPos();
                        }
                    }
                }
                ImGui::End();
            }
            ImGui::SetNextWindowPos(ImGui::ImVec2(x0 + w * 0.5f, y0 + h * 0.97f), ImGui::ImGuiCond_Always, ImGui::ImVec2(0.5f, 1.0f));
            ImGui::SetNextWindowBgAlpha(0.7f);
            if (ImGui::Begin("Hearthward workshop status", nullptr, flags)) {
                ImGui::TextColored(gold, "%s", v.area.c_str());
                ImGui::SameLine(0.0f, 16.0f);
                ImGui::TextColored(white, "Build circle %.0f m (you: %.0f m from its centre)", v.radiusM, v.distM);
                if (v.budget > 0) {  // 0.35.1 the size bar, Fallout 4 style
                    ImGui::SameLine(0.0f, 16.0f);
                    const float frac = static_cast<float>(v.pieces) / static_cast<float>(v.budget);
                    ImGui::TextColored(frac > 1.0f ? red : white, "Size");
                    ImGui::SameLine();
                    ImGui::ProgressBar(std::min(frac, 1.0f), ImGui::ImVec2(160.0f, 0.0f), std::format("{} / {}", v.pieces, v.budget).c_str());
                }
                if (!v.held.empty()) {
                    if (v.heldOk) {
                        ImGui::TextColored(green, "%s: fits", v.held.c_str());
                    } else {
                        ImGui::TextColored(red, "%s: %s", v.held.c_str(), v.heldWhy.c_str());
                    }
                    ImGui::TextColored(dim, "E place   Hold LMB/RMB turn (Shift slow)   Wheel distance   Alt+wheel/PgUp/PgDn height   Tab cancel");
                } else if (!v.hover.empty()) {
                    ImGui::TextColored(white, "%s", v.hover.c_str());
                    ImGui::SameLine(0.0f, 16.0f);
                    ImGui::TextColored(gold, "%s", v.hoverKeys.c_str());
                } else {
                    ImGui::TextColored(dim, "Left/Right or wheel: along the row   Up/Down: rows   E/Enter/click: pick   Tab: back   T: workbench storage   V or Esc: leave");
                }
                if (!v.prompt.empty()) {
                    ImGui::TextColored(gold, "%s", v.prompt.c_str());
                }
                if (!v.outside.empty()) {
                    ImGui::TextColored(red, "%s", v.outside.c_str());
                }
            }
            ImGui::End();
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
        SKSEMenuFramework::AddSectionItem("Site Ledgers", RenderLedgers);  // 0.17.0
        SKSEMenuFramework::AddSectionItem("Status", RenderStatus);
        SKSEMenuFramework::AddSectionItem("Debug", RenderDebug);  // 0.7.2
        static auto* s_craftDesc = SKSEMenuFramework::AddHudElement(&RenderCraftDesc);
        (void)s_craftDesc;
        static auto* s_workshop = SKSEMenuFramework::AddHudElement(&RenderWorkshop);  // 0.35.0
        (void)s_workshop;
        logger::info("Registered the SKSE Menu Framework section 'Hearthward' (Lairs, Camp Bundles, Site Ledgers, Status, Debug)");
    }
}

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
#include "Arrange.h"
#include "BaseTypes.h"
#include "DebugQuests.h"
#include <cstdint>
#include <string>
#include <vector>
// 0.7.0 camp bundles: non-magic items crafted at any tanning rack. Drop one to set up its camp in front of
// you; the camp kit (a sack by the entrance) packs it back into the bundle. No barrier, no power.

namespace HW::Bundles
{
    void Install();      // kDataLoaded, after the lairs
    void OnGameReady();  // kPostLoadGame / kNewGame
    void Tick();         // every PlayerCharacter::Update (main thread)

    void Save(SKSE::SerializationInterface* a_intfc);
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    // 0.37.2 wrote the Cat's Eye flag as a 4-byte 'HWP1' (the lairs' own persist record is 12 bytes): the dispatcher passes that one here
    void LoadCatsEyeLegacy(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version);
    void Revert();

    // 0.14.0 Site Ledgers: the standing camp of a kind (1 War, 2 Roost, 3 Caravan) as a frame for the site's own pieces.
    struct CampInfo
    {
        RE::FormID         worldspace{ 0 };
        RE::NiPoint3       center{};
        float              heading{ 0.0f };
        float              groundZ{ 0.0f };
        float              radius{ 0.0f };     // the levelled disk
        RE::TESObjectREFR* anchor{ nullptr };  // a loaded camp piece (null while the camp's cell is not loaded)
    };
    bool CampFrame(std::int32_t a_kind, CampInfo& a_out);  // main thread; false unless that camp is standing
    // 0.31.5 test mode: the standing camp's refs by base/editor ID, and the placement checks (status, name, detail)
    struct TestPiece { RE::FormID ref; RE::FormID base; std::string editor; bool bench; };
    std::vector<TestPiece>                 TestCampPieces(std::int32_t a_kind);
    std::vector<std::array<std::string, 3>> TestPlacement(std::int32_t a_kind);  // main thread
    std::vector<std::array<std::string, 3>> TestPitchRules();  // 0.42.0, main thread: where and when Set up Camp is allowed (CampRules.h)
    std::vector<std::array<std::string, 3>> TestReplaceCamp();  // 0.31.6, main thread: pack the neutral camp and pitch it again where you stand
    // 0.21.0 permanent bases: hand a standing camp's refs to a base (its kit bundle comes back to you) and forget them.
    bool DetachForBase(std::int32_t a_kind, HW::DetachedHost& a_out, bool a_allowNeutral = false);  // 0.30.0: the neutral camp too (camp-to-base founding)
    void GrantCampBuff(std::int32_t a_kind);  // the camp's after-sleep buff (one Hearthward sleep buff at a time)

    bool        AnyCampWithin(RE::FormID a_worldspace, const RE::NiPoint3& a_pos, float a_radius);
    void        CurrentSleepBuff(RE::FormID& a_spell, float& a_until);  // 0.26.0: the camp buff from the last sleep (0 none), game hours it ends
    void        ClearSleepBuff();  // one Hearthward after-sleep buff at a time: a lair blessing replaces a camp buff
    std::string StatusText();      // main thread
    std::string CachedStatus();
    bool        ElsaInstalled();  // 0.52.0: Hearthward - Quests.esp is loaded
    std::string CachedHunterLedger();  // 0.52.0: the Hunter's Ledger (quests, counts, rewards); empty when the quests are off
    std::vector<std::string> CachedQuestActions();  // 0.53.3: the Hunter's Totem quests' actions (the wolf's), for the Quests page
    bool        CachedWolfNameable();          // 0.53.12: the camp wolf is your companion (Orphans of the Pack done, Hearthward - Quests.esp)
    std::string CachedWolfName();              // 0.53.12: the name you gave it ("" = Camp Wolf)
    void        NameWolf(std::string a_name);  // 0.53.12: from any thread; "" gives back "Camp Wolf"
    void        QuestAction(const std::string& a_label);  // main thread: run one of them
    struct PitchedCamp  // 0.53.5 a pitched camp, for the Hearthward page's remote break-down
    {
        std::int32_t kind{ -1 };
        std::string  name;    // the camp ("Hunter's Camp", "basic camp")
        std::string  where;   // its location and hold, as last seen there
        float        meters{ -1.0f };  // from you (-1: another worldspace or an interior)
    };
    std::vector<PitchedCamp> PitchedCamps();             // any thread
    void                  RemoteBreakDown(std::int32_t a_kind);  // main thread: the same break-down as by hand, from anywhere
    void        WayshrineToCamp();  // 0.53.4 main thread: from a hold wayshrine (Wayshrines of the Holds) to the camp wayshrine

    // 0.7.2 debug menu (main thread). a_kind: 0 Hunter, 1 War, 2 Roost, 3 Caravan.
    void         DebugGive(std::int32_t a_kind);   // one bundle into the pack (none if you already carry one)
    void         DebugGiveCampKit();               // 0.33.1: the starter Camp Kit, and Set up Camp
    void         DebugTake(std::int32_t a_kind);   // take every bundle of that kind out of the pack without setting a camp up
    std::int32_t DebugCount(std::int32_t a_kind);  // bundles of that kind in the pack

    // 0.8.0 Hunter upgrades (main thread). DebugSetHunterTier also applies the 24h rested buff and rebuilds a standing camp.
    void          DebugLearnCamp();
    void          DebugSetHunterTier(std::int32_t a_tier);  // 0-5
    void          DebugSpawnWolf();
    bool          DebugSetUpKind(std::int32_t a_kind);                                   // 0.24.3 test mode: Set up a camp of that kind at the player (true if standing)
    bool          DebugSetUpHunter();                                                    // Dev harness: Set up Camp at the player (true if standing)
    bool          DebugCampLocal(float a_lx, float a_ly, RE::NiPoint3& a_world, float& a_heading);  // camp-local (units) -> world; z = camp ground
    std::string   DebugBuffReport();
    std::int32_t  DebugHunterRank();
    std::int32_t  DebugTotemLevel();                     // 0.53.0 debug menu (replaced the Hunt Points setter)
    void          DebugSetTotemLevel(std::int32_t a_level);  // 0-5: mounts the first tiers in the Ledger order
    std::vector<::HW::DebugQuestRow> DebugQuestRows();                               // 0.53.13: the Hunter's Ledger quests, stage by stage
    std::string                      DebugQuestStep(std::int32_t a_q, std::int32_t a_alt);  // 0.53.13: complete quest a_q's current stage (alt: a branch)
    bool          DebugResetBasicCamp();                 // pack up the neutral camp and set it up again at the player (fire and kit)
    std::uint32_t DebugHunterMask();

    // 0.19.0 site instances (main thread). Kinds 0 Hunter, 1 War, 2 Roost, 3 Caravan, 4 the neutral camp, 5 Arcane (0.20.0).
    bool         CampStanding(std::int32_t a_kind);
    void         CatsEyeTotemTakenDown();  // 0.37.2: the Cat's Eye totem was taken down at the bench (not packed up): its power goes
    void         RefitCamp();
    void         CampStones(bool a_hide);  // 0.37.4: hide / show the base campfire's round stones (the stone fire pit stands round it)
    RE::Actor*   FindPlayerHorse(RE::PlayerCharacter* a_player);  // 0.37.4: your horse (last ridden, remembered, owned, or the nearest tame one)
    void         GroundKeep();  // 0.37.4: a camp's clearing and levelling are kept for a while (late cells, late refs); logged
    bool         CampfireAt(RE::NiPoint3& a_pos);  // 0.37.3: where the basic camp's campfire stands (false: none)  // 0.37.3: the foundation changed size: level and clear the ground to its new radius
    // 0.44.0 the campfire moves (Arrange's move key on it): which camp's fire a ref is, where a camp's fire stands, its
    // flat radius, and laying the fire again at its (moved) spot (taken down and laid again, so its flames and light come too)
    bool         CampfireKindOf(RE::FormID a_ref, std::int32_t& a_kind);
    bool         CampfireAtKind(std::int32_t a_kind, RE::NiPoint3& a_pos);
    float        CampFlatRadius(std::int32_t a_kind);
    bool         RelayCampfire(std::int32_t a_kind);
    RE::TESObjectREFR*      CampfireRef();                              // 0.48.0 the basic camp's fire
    std::vector<RE::FormID> CampfireParts(RE::TESObjectREFR* a_fire);  // 0.48.0 Campfire's own refs for it (fuel, flames, light)
    // 0.46.0 without Campfire: the basic camp's fire is laid cold (no flames) unless bAutoLightCampfire=1; lighting it costs one
    // Firewood, from camp storage first, then your pack (the Set up Camp power at the camp, or the Supplies Chest, offers it)
    bool         VanillaFireCold();   // main thread: the basic camp stands, Campfire is not installed and its fire has no flames
    bool         LightVanillaFire();  // main thread: true if lit
    std::int32_t LiftCamp(float a_delta);  // 0.37.0: the basic camp's pieces up or down onto a new foundation top (the fire laid again); how many moved
    std::int32_t HunterPoints();
    bool         HunterLearned();
    void         DedicateNeutral(std::int32_t a_kind);  // a style dedication: pack the neutral camp away (no Camp Kit back) and pitch a_kind's camp here
    void         PackUpNoReturn(std::int32_t a_kind);   // 0.20.0: pack a standing camp away without giving its bundle back (a lair conversion)

    void ForEachArrangeable(const Arrange::Visit& a_fn);  // 0.27.0 arrange mode (main thread)

    // 0.29.0 camp to base (main thread): retire a standing styled camp (its containers, the caravan trunk too, empty
    // into your pack; no bundle back); the neutral camp's chest (null unless it stands); a crafted item's recipe
    // materials back into your pack (never gold); styled bundles in your pack refunded and removed.
    bool               RetireCamp(std::int32_t a_kind, std::int32_t& a_items);
    RE::TESObjectREFR* NeutralChest();
    // 0.30.0: the Hunter's Camp upgrades as style pieces
    struct HuntUp
    {
        std::int32_t bit{ 0 };
        std::int32_t rank{ 0 };
        std::string  name;
        std::string  brief;
        bool         built{ false };
        std::string  need;  // materials and kills still missing ("" when it can be built)
    };
    std::vector<HuntUp>     HunterUpgrades();
    bool                    BuildHunterUpgrade(std::int32_t a_bit, std::string& a_msg);  // takes materials and kills; true when built now
    std::vector<RE::FormID> HunterUpgradeForms(std::int32_t a_bit);                      // base forms of its layout pieces
    void                    InstallPreyCalm();  // 0.53.7 Orphans of the Pack: passive wildlife no longer flees from you (HunterLedger.inl)
    void                    GrantHunterRest();  // the Hunter's rested buff (slept at your camp with Hunter pieces placed)
    bool                    AtYourCamp(RE::PlayerCharacter* a_player);  // 0.33.1: standing camp or a founded base
    bool                    AddonStanding(RE::TESBoundObject* a_base);  // a built add-on of this form stands at a camp or base
    std::int32_t       RefundRecipe(RE::TESBoundObject* a_item, std::int32_t a_count, std::string& a_what);
    std::int32_t       RetireBundles(std::string& a_log, bool a_giveKit);
}

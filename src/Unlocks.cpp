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

#include "Unlocks.h"
#include "Lair.h"
#include "Settings.h"

#include <random>

namespace HW::Unlocks
{
    namespace
    {
        using clock = std::chrono::steady_clock;

        constexpr std::string_view kPlugin = "Hearthward.esp"sv;
        constexpr RE::FormID       kTome = 0xC00;          // BOOK HW_SpellTomePocketLair
        constexpr RE::FormID       kTomeList = 0xC01;      // LVLI HW_LItemTomePocketLair
        constexpr RE::FormID       kTomeChanceNone = 0xC02;  // GLOB: 100 = vendors never stock it, 0 = they do
        constexpr std::uint32_t    kVersion = 1;

        struct QuestRule
        {
            const char*   lair;      // Layouts id
            const char*   plugin;
            RE::FormID    quest;     // file-local
            std::uint16_t stage;     // its last stage
            const char*   questName;
        };
        constexpr QuestRule kQuestRules[] = {
            { "Restoration", "Skyrim.esm", 0x0211D5, 200, "The Book of Love" },
            { "Alteration", "Skyrim.esm", 0x0D0755, 200, "Alteration Ritual Spell" },
            { "Dwemer", "Dawnguard.esm", 0x005817, 255, "Lost to the Ages" },
        };
        constexpr const char* kTomeLair = "Conjuration";

        // Court wizards and the College's Conjuration vendor (merchant chest bases, Skyrim.esm).
        constexpr std::pair<RE::FormID, const char*> kVendorChests[] = {
            { 0x098BA2, "Phinis Gestor" }, { 0x0A298A, "Farengar" }, { 0x0A2989, "Sybille Stentor" }, { 0x0A2988, "Wylandriah" },
            { 0x0A2987, "Madena" }, { 0x0A3F1B, "Wuunferth" }, { 0x09438A, "Calcelmo" },
        };
        constexpr RE::FormID kNecromancerFaction = 0x034B74;
        constexpr RE::FormID kNecroClass = 0x0C969F;  // CombatMageNecro

        struct Power
        {
            std::string    lair;
            std::string    name;
            RE::SpellItem* spell{ nullptr };
            RE::TESQuest*  quest{ nullptr };  // null for the tome power
            const QuestRule* rule{ nullptr };
        };
        std::vector<Power> g_powers;
        RE::TESObjectBOOK* g_tome{ nullptr };
        RE::TESGlobal*     g_chanceNone{ nullptr };
        RE::TESFaction*    g_necroFaction{ nullptr };
        RE::TESClass*      g_necroClass{ nullptr };
        RE::SpellItem*     g_tomePower{ nullptr };

        // Co-save state
        bool          g_migrated{ false };   // this save has had its unearned powers taken back (or never needed it)
        std::uint32_t g_pendingRelock{ 0 };  // bit per power: take back once that lair is packed up

        std::atomic<bool> g_checkNow{ false };
        bool              g_ready{ false };
        clock::time_point g_lastCheck{};
        std::mt19937      g_rng{ std::random_device{}() };

        void Notify(const std::string& a_msg)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str());
            logger::info("HUD: {}", a_msg);
        }

        // GetStageDone through the engine's own condition function: works after the quest has stopped.
        bool StageDone(RE::TESQuest* a_quest, std::uint16_t a_stage, RE::PlayerCharacter* a_player)
        {
            RE::TESConditionItem cond;
            cond.data.functionData.function = RE::FUNCTION_DATA::FunctionID::kGetStageDone;
            cond.data.functionData.params[0] = a_quest;
            cond.data.functionData.params[1] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(a_stage));
            cond.data.comparisonValue.f = 1.0f;
            cond.data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kEqualTo;
            cond.data.object = RE::CONDITIONITEMOBJECT::kSelf;
            RE::ConditionCheckParams params(a_player, a_player);
            return cond.IsTrue(params);
        }

        bool ForceUnlock(const std::string& a_lair)
        {
            const auto& s = Settings::Get();
            if (a_lair == "Dwemer" && s.unlockDwemerWithoutDawnguard && !::HW::Integrations::LookupModByName(RE::TESDataHandler::GetSingleton(), "Dawnguard.esm")) {
                return true;
            }
            std::string k = a_lair;
            std::ranges::transform(k, k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s.forceUnlock.contains(k);
        }

        bool QuestEarned(const Power& a_p, RE::PlayerCharacter* a_player)
        {
            if (ForceUnlock(a_p.lair)) {
                return true;
            }
            if (!a_p.quest) {
                return false;
            }
            return a_p.quest->IsCompleted() || StageDone(a_p.quest, a_p.rule->stage, a_player);
        }

        void Grant(const Power& a_p, RE::PlayerCharacter* a_player, const char* a_why)
        {
            if (!Settings::Get().legacySites) {  // 0.29.0 camp to base: the prebuilt lairs are retired, their powers are no longer taught
                logger::info("Unlocks: {} not taught ({}): lairs are retired (bLegacySites=0)", a_p.name, a_why);
                return;
            }
            a_player->AddSpell(a_p.spell);
            logger::info("Unlocks: learned {} ({})", a_p.name, a_why);
            Notify(std::format("You can now raise the {}. (Lesser power learned)", a_p.name));
        }

        // Take back powers this save holds without having earned them (all four came free in test builds).
        void Migrate(RE::PlayerCharacter* a_player)
        {
            const auto standing = Lair::StandingLair();
            std::vector<std::string> taken;
            for (std::size_t i = 0; i < g_powers.size(); ++i) {
                const auto& p = g_powers[i];
                if (!p.spell || !a_player->HasSpell(p.spell)) {
                    continue;
                }
                if (QuestEarned(p, a_player)) {
                    logger::info("Unlocks: {} kept (already earned)", p.name);
                    continue;
                }
                if (standing == p.lair) {
                    g_pendingRelock |= 1u << i;
                    logger::info("Unlocks: {} will be taken back once the standing lair is packed up", p.name);
                    continue;
                }
                a_player->RemoveSpell(p.spell);
                taken.push_back(p.lair);
                logger::info("Unlocks: relocked {} (needs {})", p.name, p.rule ? p.rule->questName : "the Spell Tome: Daedric Pocket Lair");
            }
            g_migrated = true;
            if (!taken.empty() || g_pendingRelock) {
                std::string list;
                for (const auto& t : taken) {
                    list += (list.empty() ? "" : ", ") + t;
                }
                Notify(std::format("Hearthward: lair powers are now earned. Relocked: {}{}", list.empty() ? "none yet" : list,
                    g_pendingRelock ? " (your standing lair's power goes once it is packed up)" : ""));
            }
        }

        void UpdateVendorGate(RE::PlayerCharacter* a_player)
        {
            if (!g_chanceNone) {
                return;
            }
            const bool  known = g_tomePower && a_player->HasSpell(g_tomePower);
            const float skill = a_player->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kConjuration);
            const float want = (!known && skill >= Settings::Get().tomeVendorSkill) ? 0.0f : 100.0f;
            if (g_chanceNone->value != want) {
                g_chanceNone->value = want;
                logger::info("Unlocks: vendors {} the Pocket Lair tome (Conjuration {:.0f}, power known {})", want == 0.0f ? "now stock" : "no longer stock", skill, known);
            }
        }

        void Check()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->Is3DLoaded()) {
                return;
            }
            const auto& s = Settings::Get();
            if (!g_migrated) {
                if (s.relockUnearnedPowers && !s.giveTestPowers) {
                    Migrate(player);
                } else {
                    g_migrated = true;  // keep what this save has (bRelockUnearnedPowers=0 or test powers)
                }
            }
            const auto standing = Lair::StandingLair();
            for (std::size_t i = 0; i < g_powers.size(); ++i) {
                const auto& p = g_powers[i];
                if (!p.spell) {
                    continue;
                }
                if (g_pendingRelock & (1u << i)) {
                    if (standing != p.lair) {
                        g_pendingRelock &= ~(1u << i);
                        if (!QuestEarned(p, player) && player->HasSpell(p.spell)) {
                            player->RemoveSpell(p.spell);
                            logger::info("Unlocks: relocked {} now that it is packed up", p.name);
                            Notify(std::format("The {} must now be earned again.", p.name));
                        }
                    }
                    continue;
                }
                if (!player->HasSpell(p.spell) && QuestEarned(p, player)) {
                    Grant(p, player, p.rule ? p.rule->questName : "INI force unlock");
                }
            }
            UpdateVendorGate(player);
        }

        class Sinks :
            public RE::BSTEventSink<RE::TESQuestStageEvent>,
            public RE::BSTEventSink<RE::TESDeathEvent>
        {
        public:
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESQuestStageEvent* a_event, RE::BSTEventSource<RE::TESQuestStageEvent>*) override
            {
                if (a_event) {
                    for (const auto& p : g_powers) {
                        if (p.quest && p.quest->GetFormID() == a_event->formID) {
                            logger::info("Unlocks: {} reached stage {}", p.rule->questName, a_event->stage);
                            g_checkNow = true;
                        }
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*) override
            {
                if (!a_event || !a_event->dead || !a_event->actorDying || !g_tome) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                auto* victim = a_event->actorDying->As<RE::Actor>();
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (!victim || !player || victim == player || victim->IsPlayerTeammate()) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                auto*      base = victim->GetActorBase();
                const bool necro = (g_necroFaction && victim->IsInFaction(g_necroFaction)) || (base && g_necroClass && base->npcClass == g_necroClass);
                if (!necro) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if ((g_tomePower && player->HasSpell(g_tomePower)) || player->GetItemCount(g_tome) > 0) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                const float roll = std::uniform_real_distribution<float>(0.0f, 100.0f)(g_rng);
                if (roll < Settings::Get().tomeDropChance) {
                    victim->AddObjectToContainer(g_tome, nullptr, 1, nullptr);
                    logger::info("Unlocks: necromancer {:08X} '{}' carries the Pocket Lair tome (roll {:.2f} < {:.2f})", victim->GetFormID(), victim->GetName(), roll,
                        Settings::Get().tomeDropChance);
                } else if (Settings::Get().verboseLog) {
                    logger::info("Unlocks: necromancer {:08X} '{}' dropped no tome (roll {:.2f})", victim->GetFormID(), victim->GetName(), roll);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    bool Install()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        g_powers.clear();
        for (const auto& rule : kQuestRules) {
            Power p;
            p.lair = rule.lair;
            p.rule = &rule;
            p.spell = Lair::PowerFor(rule.lair, &p.name);
            if (auto* f = ::HW::Integrations::LookupForm(dh, rule.quest, rule.plugin)) {
                p.quest = f->As<RE::TESQuest>();
            }
            logger::info("Unlocks: {} <- {} ({} {:06X}, stage {}): quest {}", p.name, rule.questName, rule.plugin, rule.quest, rule.stage,
                p.quest ? std::format("{:08X} {}", p.quest->GetFormID(), p.quest->GetFormEditorID()) : "not found");
            g_powers.push_back(std::move(p));
        }
        {
            Power p;
            p.lair = kTomeLair;
            p.spell = Lair::PowerFor(kTomeLair, &p.name);
            g_tomePower = p.spell;
            g_powers.push_back(std::move(p));
        }
        g_tome = ::HW::Integrations::LookupForm<RE::TESObjectBOOK>(dh, kTome, kPlugin);
        g_chanceNone = ::HW::Integrations::LookupForm<RE::TESGlobal>(dh, kTomeChanceNone, kPlugin);
        g_necroFaction = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, kNecromancerFaction, "Skyrim.esm");
        g_necroClass = ::HW::Integrations::LookupForm<RE::TESClass>(dh, kNecroClass, "Skyrim.esm");
        auto* list = ::HW::Integrations::LookupForm<RE::TESLevItem>(dh, kTomeList, kPlugin);
        if (g_chanceNone) {
            g_chanceNone->value = 100.0f;
        }
        int added = 0;
        if (list) {
            for (const auto& [id, who] : kVendorChests) {
                auto* chest = ::HW::Integrations::LookupForm<RE::TESObjectCONT>(dh, id, "Skyrim.esm");
                if (chest && chest->AddObjectToContainer(list, 1, nullptr)) {
                    ++added;
                } else {
                    logger::warn("Unlocks: {}'s merchant chest {:06X} not found", who, id);
                }
            }
        }
        logger::info("Unlocks: tome {} list {} gate {} necromancer faction {} class {}; tome list added to {} vendor chests", g_tome != nullptr, list != nullptr,
            g_chanceNone != nullptr, g_necroFaction != nullptr, g_necroClass != nullptr, added);
        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESQuestStageEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESDeathEvent>(Sinks::Get());
        return g_tome && list && g_chanceNone;
    }

    void OnGameReady(bool a_newGame)
    {
        if (a_newGame) {
            g_migrated = true;  // a new character starts with nothing to take back
            g_pendingRelock = 0;
        }
        if (Settings::Get().giveTestPowers) {
            g_migrated = true;
        }
        g_ready = true;
        g_checkNow = true;
        logger::info("Unlocks: game ready (new {}, migrated {}, pending relock {:#x})", a_newGame, g_migrated, g_pendingRelock);
    }

    void Tick()
    {
        if (!g_ready) {
            return;
        }
        const auto now = clock::now();
        if (!g_checkNow && now - g_lastCheck < 2s) {
            return;
        }
        g_checkNow = false;
        g_lastCheck = now;
        Check();
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (a_intfc->OpenRecord(kRecord, kVersion)) {
            const std::uint8_t m = g_migrated ? 1 : 0;
            a_intfc->WriteRecordData(m);
            a_intfc->WriteRecordData(g_pendingRelock);
        }
    }

    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        if (a_version != kVersion) {
            return;
        }
        std::uint8_t m = 0;
        a_intfc->ReadRecordData(m);
        a_intfc->ReadRecordData(g_pendingRelock);
        g_migrated = m != 0;
        logger::info("Co-save: unlocks migrated {} pending relock {:#x}", g_migrated, g_pendingRelock);
    }

    void Revert()
    {
        g_migrated = false;
        g_pendingRelock = 0;
        g_ready = false;
    }

    void KeepCurrentPowers()
    {
        if (!g_migrated) {
            g_migrated = true;
            logger::info("Unlocks: debug menu gave a power; this save keeps the powers it has (no relock)");
        }
    }
}

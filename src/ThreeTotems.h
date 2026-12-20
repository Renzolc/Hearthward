// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Renzo
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>
#include "Integrations.h"

namespace HW::ThreeTotems
{
    inline constexpr std::uint32_t kRunicRecord = 'HWRW';
    inline constexpr std::uint32_t kWayfarerRecord = 'HWWF';
    inline constexpr std::uint32_t kVersion = 2;  // v2 (0.55.0): 5 real journal quests + 5 visual layers each; v1 loads cleanly

    inline constexpr const char* kPlugin = "Hearthward.esp";

    // Interactive ACTI FormIDs (0.55.0) — STAT 0xF81 / 0xF88 remain in ESP for existing-save backwards compatibility
    inline constexpr std::uint32_t kRunicWardTotemActi = 0x9FCu;
    inline constexpr std::uint32_t kWayfarerTotemActi = 0x9FEu;

    // 5 real QUST FormIDs in Hearthward.esp for Runic Ward Totem ("Runes of the Ward")
    inline constexpr std::array<std::uint32_t, 5> kRunicQuestIds{
        0x803u, 0x816u, 0x826u, 0x8AEu, 0xDA5u
    };
    // 5 real QUST FormIDs in Hearthward.esp for Wayfarer Totem ("Road of the Wayfarer")
    inline constexpr std::array<std::uint32_t, 5> kWayfarerQuestIds{
        0x9D4u, 0x9D5u, 0x9DAu, 0x9DBu, 0x9FBu
    };

    inline constexpr std::array<const char*, 5> kRunicTierNames{
        "Awakened Stone",
        "Herbalist's Circle",
        "Arcane Conduit",
        "Sanctum of Sigils",
        "Archmage's Wardstone"
    };
    inline constexpr std::array<const char*, 5> kRunicUnlockNames{
        "Alchemy Lab, Ward Anchor, Brew Mastery I",
        "Garden Planters, Brew Mastery II",
        "Arcane & Staff Enchanters, Ward Bubble",
        "Lair Hearts, Brew Mastery III",
        "Full Ward Mastery & +500g Twin Brews"
    };
    inline constexpr std::array<const char*, 5> kRunicLevelNames{
        "Awakened Stone (Alchemy Lab, Ward Anchor, Brew Mastery I)",
        "Herbalist's Circle (Garden Planters, Brew Mastery II)",
        "Arcane Conduit (Arcane & Staff Enchanters, Ward Bubble)",
        "Sanctum of Sigils (Lair Hearts, Brew Mastery III)",
        "Archmage's Wardstone (Full Ward Mastery & +500g Twin Brews)"
    };
    inline constexpr std::array<const char*, 5> kRunicObjectives{
        "Brew 3 potions or harvest 3 ingredients",
        "Harvest 6 ingredients or brew 3 potions",
        "Enchant 2 items or brew 4 potions",
        "Defeat 3 magical/undead foes or brew 4 potions",
        "Brew 5 potions, enchant 2 items, or slay a dragon/dragon priest"
    };

    inline constexpr std::array<const char*, 5> kWayfarerTierNames{
        "Milestone Lit",
        "Tinker's Bench",
        "Bounty & Road",
        "Waystone Network",
        "Master Wayfarer"
    };
    inline constexpr std::array<const char*, 5> kWayfarerUnlockNames{
        "Hitching Post & Wayfarer Storage",
        "Smithing & Tanning Stations, Route Table",
        "Camp Missives Board, Shrines & Lanterns",
        "Camp Wayshrine, Halls & Walls",
        "Wayfarer's Stride Capstone"
    };
    inline constexpr std::array<const char*, 5> kWayfarerLevelNames{
        "Milestone Lit (Hitching Post & Wayfarer Storage)",
        "Tinker's Bench (Smithing & Tanning Stations, Route Table)",
        "Bounty & Road (Camp Missives Board, Shrines & Lanterns)",
        "Waystone Network (Camp Wayshrine, Halls & Walls)",
        "Master Wayfarer (Wayfarer's Stride Capstone)"
    };
    inline constexpr std::array<const char*, 5> kWayfarerObjectives{
        "Build 3 camp pieces or craft 3 items",
        "Craft or temper 5 items",
        "Discover 3 locations or craft 6 supplies/camp pieces",
        "Camp in 2 holds, discover 4 locations, or build 5 camp structures",
        "Discover 6 locations or craft 8 items"
    };

    // Legacy thresholds kept for v1 co-save migration
    inline constexpr std::array<std::int32_t, 5> kRunicThresholds{ 0, 3, 6, 10, 15 };
    inline constexpr std::array<std::int32_t, 5> kWayfarerThresholds{ 0, 4, 9, 15, 22 };

    struct State
    {
        bool                          runicBuilt{ false };
        std::int32_t                  runicCount{ 0 };     // lifetime runic actions
        std::int32_t                  runicLevel{ 0 };     // 0..5 mounted visual layers
        std::array<std::int32_t, 5>   runicStage{};        // 0 = unstarted, 10 = active, 20 = ready to mount, 100 = mounted
        std::array<std::int32_t, 5>   runicProgA{};        // primary counter for tier i
        std::array<std::int32_t, 5>   runicProgB{};        // alternate counter for tier i
        std::array<std::int32_t, 5>   runicProgC{};        // second alternate counter (Q5 dragon/priest)

        bool                          wayfarerBuilt{ false };
        std::int32_t                  wayfarerCount{ 0 };  // lifetime wayfarer actions
        std::int32_t                  wayfarerLevel{ 0 };  // 0..5 mounted visual layers
        std::array<std::int32_t, 5>   wayfarerStage{};     // 0, 10, 20, 100
        std::array<std::int32_t, 5>   wayfarerProgA{};     // primary counter for tier i
        std::array<std::int32_t, 5>   wayfarerProgB{};     // alternate counter for tier i
        std::array<std::int32_t, 5>   wayfarerProgC{};     // second alternate counter (Q4 camp builds)
        std::unordered_set<RE::FormID> campedHolds{};      // distinct holds camped in during Q4
    };

    inline State g_state{};

    using ShowButtonsFn = std::function<void(const std::string&, const std::vector<std::string>&, std::vector<std::function<void()>>)>;
    using SyncVisualsFn = std::function<void()>;

    inline SyncVisualsFn g_syncVisuals{};

    inline void SetSyncVisualsCallback(SyncVisualsFn a_fn) { g_syncVisuals = std::move(a_fn); }

    inline void RequestVisualSync()
    {
        if (g_syncVisuals) {
            g_syncVisuals();
        }
    }

    inline std::int32_t ComputeLevelV1(bool a_built, std::int32_t a_count, const std::array<std::int32_t, 5>& a_thresh)
    {
        if (!a_built) {
            return 0;
        }
        std::int32_t lv = 1;
        for (std::int32_t i = 1; i < 5; ++i) {
            if (a_count >= a_thresh[static_cast<std::size_t>(i)]) {
                lv = i + 1;
            }
        }
        return lv;
    }

    inline std::int32_t RunicLevel() { return g_state.runicLevel; }
    inline std::int32_t RunicCount() { return g_state.runicCount; }
    inline std::int32_t WayfarerLevel() { return g_state.wayfarerLevel; }
    inline std::int32_t WayfarerCount() { return g_state.wayfarerCount; }

    // Active (lowest unmounted) quest index 0..4, or -1 if all 5 mounted
    inline std::int32_t RunicCurrentIndex()
    {
        for (std::int32_t i = 0; i < 5; ++i) {
            if (g_state.runicStage[static_cast<std::size_t>(i)] < 100) {
                return i;
            }
        }
        return -1;
    }
    inline std::int32_t WayfarerCurrentIndex()
    {
        for (std::int32_t i = 0; i < 5; ++i) {
            if (g_state.wayfarerStage[static_cast<std::size_t>(i)] < 100) {
                return i;
            }
        }
        return -1;
    }

    inline std::int32_t RunicStage(std::int32_t a_idx)
    {
        return (a_idx >= 0 && a_idx < 5) ? g_state.runicStage[static_cast<std::size_t>(a_idx)] : 0;
    }
    inline std::int32_t WayfarerStage(std::int32_t a_idx)
    {
        return (a_idx >= 0 && a_idx < 5) ? g_state.wayfarerStage[static_cast<std::size_t>(a_idx)] : 0;
    }

    inline std::int32_t RunicNextTarget()
    {
        const auto idx = RunicCurrentIndex();
        if (idx < 0) return 5;
        static constexpr std::array<std::int32_t, 5> kNeed{ 3, 6, 2, 3, 5 };
        return kNeed[static_cast<std::size_t>(idx)];
    }
    inline std::int32_t WayfarerNextTarget()
    {
        const auto idx = WayfarerCurrentIndex();
        if (idx < 0) return 5;
        static constexpr std::array<std::int32_t, 5> kNeed{ 3, 5, 3, 2, 6 };
        return kNeed[static_cast<std::size_t>(idx)];
    }

    inline std::string RunicProgressText(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return "Complete (5/5)";
        const auto i = static_cast<std::size_t>(a_idx);
        if (g_state.runicStage[i] >= 100) return "Mounted";
        if (g_state.runicStage[i] == 20) return "Ready to mount at the Runic Ward Totem";
        if (g_state.runicStage[i] == 0) return "Not started (examine Runic Ward Totem)";
        switch (a_idx) {
        case 0: return std::format("Brewed {}/3 potions or harvested {}/3 ingredients", g_state.runicProgA[i], g_state.runicProgB[i]);
        case 1: return std::format("Harvested {}/6 ingredients or brewed {}/3 potions", g_state.runicProgA[i], g_state.runicProgB[i]);
        case 2: return std::format("Enchanted {}/2 items or brewed {}/4 potions", g_state.runicProgA[i], g_state.runicProgB[i]);
        case 3: return std::format("Defeated {}/3 magical/undead foes or brewed {}/4 potions", g_state.runicProgA[i], g_state.runicProgB[i]);
        case 4: return std::format("Brewed {}/5 potions, enchanted {}/2 items, or slain {}/1 dragon/priest", g_state.runicProgA[i], g_state.runicProgB[i], g_state.runicProgC[i]);
        default: return "";
        }
    }

    inline std::string WayfarerProgressText(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return "Complete (5/5)";
        const auto i = static_cast<std::size_t>(a_idx);
        if (g_state.wayfarerStage[i] >= 100) return "Mounted";
        if (g_state.wayfarerStage[i] == 20) return "Ready to mount at the Wayfarer Totem";
        if (g_state.wayfarerStage[i] == 0) return "Not started (examine Wayfarer Totem)";
        switch (a_idx) {
        case 0: return std::format("Built {}/3 camp pieces or crafted {}/3 items", g_state.wayfarerProgA[i], g_state.wayfarerProgB[i]);
        case 1: return std::format("Crafted or tempered {}/5 items", g_state.wayfarerProgA[i]);
        case 2: return std::format("Discovered {}/3 locations or crafted {}/6 supplies/camp pieces", g_state.wayfarerProgA[i], g_state.wayfarerProgB[i]);
        case 3: return std::format("Camped in {}/2 holds, discovered {}/4 locations, or built {}/5 structures", g_state.wayfarerProgA[i], g_state.wayfarerProgB[i], g_state.wayfarerProgC[i]);
        case 4: return std::format("Discovered {}/6 locations or crafted {}/8 items", g_state.wayfarerProgA[i], g_state.wayfarerProgB[i]);
        default: return "";
        }
    }

    inline void Revert()
    {
        g_state = State{};
    }

    inline void Notify(const std::string& a_msg)
    {
        RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str());
        logger::info("ThreeTotems: {}", a_msg);
    }

    // ---- Real Skyrim journal quest helpers (matching HunterLedger.inl's Papyrus VM dispatch) ----
    inline RE::TESQuest* LookupQuest(std::uint32_t a_localId)
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        return dh ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, a_localId, kPlugin) : nullptr;
    }

    // 0.55.2: chain Quest VM calls sequentially (SetCurrentStageID -> SetObjectiveCompleted -> SetObjectiveDisplayed -> SetActive),
    // matching HunterLedger.inl NativeThen so SetObjectiveDisplayed never fires before SetCurrentStageID settles.
    class QuestStepCb : public RE::BSScript::IStackCallbackFunctor
    {
    public:
        QuestStepCb(std::shared_ptr<std::atomic<bool>> a_fired, std::function<void()> a_next)
            : m_fired(std::move(a_fired)), m_next(std::move(a_next)) {}
        void operator()(RE::BSScript::Variable) override
        {
            if (!m_fired->exchange(true) && m_next) {
                auto fn = m_next;
                if (auto* t = SKSE::GetTaskInterface()) {
                    t->AddTask([fn] { fn(); });
                }
            }
        }
        bool CanSave() const override { return false; }
        void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}
    private:
        std::shared_ptr<std::atomic<bool>> m_fired;
        std::function<void()>              m_next;
    };

    template <class... Args>
    inline void DispatchQuestThen(RE::TESQuest* a_q, const char* a_fn, std::function<void()> a_next, Args... a_args)
    {
        if (!a_q) {
            if (a_next) a_next();
            return;
        }
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
        const auto handle = policy ? policy->GetHandleForObject(a_q->GetFormType(), a_q) : 0;
        RE::BSTSmartPointer<RE::BSScript::Object> obj;
        if (handle && !vm->FindBoundObject(handle, "Quest", obj)) {
            if (vm->CreateObject("Quest", obj) && obj) {
                vm->BindObject(obj, handle, false);
            }
        }
        if (!obj) {
            logger::warn("ThreeTotems: Quest.{} on {:08X}: no VM object", a_fn, a_q->GetFormID());
            if (a_next) a_next();
            return;
        }
        auto fired = std::make_shared<std::atomic<bool>>(false);
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new QuestStepCb(fired, a_next));
        auto* args = RE::MakeFunctionArguments(std::forward<Args>(a_args)...);
        const bool ok = vm->DispatchMethodCall(obj, a_fn, args, cb);
        if (!ok) {
            logger::warn("ThreeTotems: Quest.{} on {:08X} was not dispatched", a_fn, a_q->GetFormID());
            if (!fired->exchange(true) && a_next) a_next();
            return;
        }
        if (a_next) {
            std::thread([fired, a_next] {
                std::this_thread::sleep_for(std::chrono::milliseconds(4000));
                if (!fired->exchange(true)) {
                    if (auto* t = SKSE::GetTaskInterface()) {
                        t->AddTask([a_next] { a_next(); });
                    }
                }
            }).detach();
        }
    }

    inline void SyncJournalQuest(std::uint32_t a_localId, std::int32_t a_stage)
    {
        auto* q = LookupQuest(a_localId);
        if (!q || a_stage < 10) return;
        if ((q->IsCompleted() || q->IsStopped()) && a_stage < 100) {
            q->Reset();
        }
        if (!q->IsRunning() && a_stage < 100) {
            const bool started = q->Start();
            logger::info("ThreeTotems: quest {:08X} ({}) started for journal: {} (running {})",
                q->GetFormID(), q->GetFormEditorID(), started, q->IsRunning());
        }
        auto finishObjectives = [a_localId, a_stage]() {
            auto* q2 = LookupQuest(a_localId);
            if (!q2) return;
            if (a_stage == 10) {
                DispatchQuestThen(q2, "SetObjectiveDisplayed", [a_localId]() {
                    if (auto* q3 = LookupQuest(a_localId)) {
                        DispatchQuestThen(q3, "SetActive", nullptr, true);
                    }
                }, 10, true, true);
            } else if (a_stage == 20) {
                DispatchQuestThen(q2, "SetObjectiveCompleted", [a_localId]() {
                    if (auto* q3 = LookupQuest(a_localId)) {
                        DispatchQuestThen(q3, "SetObjectiveDisplayed", [a_localId]() {
                            if (auto* q4 = LookupQuest(a_localId)) {
                                DispatchQuestThen(q4, "SetActive", nullptr, true);
                            }
                        }, 20, true, true);
                    }
                }, 10, true);
            } else if (a_stage >= 100) {
                DispatchQuestThen(q2, "SetObjectiveCompleted", [a_localId]() {
                    if (auto* q3 = LookupQuest(a_localId)) {
                        DispatchQuestThen(q3, "SetObjectiveCompleted", [a_localId]() {
                            if (auto* q4 = LookupQuest(a_localId); q4 && !q4->IsCompleted()) {
                                DispatchQuestThen(q4, "CompleteQuest", nullptr);
                            }
                        }, 20, true);
                    }
                }, 10, true);
            }
        };
        if (q->GetCurrentStageID() < static_cast<std::uint16_t>(a_stage)) {
            DispatchQuestThen(q, "SetCurrentStageID", finishObjectives, static_cast<std::int32_t>(a_stage));
        } else {
            finishObjectives();
        }
    }

    // ---- 3D layer visibility (SetAppCulled on HW_RW_Tier_1..5 / HW_WF_Tier_1..5 and HW_Crown_0..5) ----
    inline void SyncTotemVisuals(RE::TESObjectREFR* a_ref, bool a_isRunic)
    {
        if (!a_ref || a_ref->IsDeleted() || a_ref->IsDisabled()) {
            return;
        }
        auto* root = a_ref->Get3D();
        if (!root) {
            return;
        }
        const std::int32_t level = std::clamp(std::max(1, a_isRunic ? g_state.runicLevel : g_state.wayfarerLevel), 1, 5);  // 0.55.2: Tier 1 shows as soon as it is placed
        const char* prefix = a_isRunic ? "HW_RW_Tier_" : "HW_WF_Tier_";
        auto setNode = [&](const std::string& a_name, bool a_show) {
            if (auto* n = root->GetObjectByName(a_name)) {
                if (n->GetFlags().any(RE::NiAVObject::Flag::kHidden) == a_show) {
                    n->SetAppCulled(!a_show);
                }
            }
        };
        for (std::int32_t k = 1; k <= 5; ++k) {
            setNode(std::format("{}{}", prefix, k), k <= level);
        }
        for (std::int32_t k = 0; k <= 5; ++k) {
            setNode(std::format("HW_Crown_{}", k), k == level);
        }
    }

    inline void SyncAllVisuals(const std::vector<RE::TESObjectREFR*>& a_runicRefs,
                               const std::vector<RE::TESObjectREFR*>& a_wayfarerRefs)
    {
        for (auto* r : a_runicRefs) {
            SyncTotemVisuals(r, true);
        }
        for (auto* r : a_wayfarerRefs) {
            SyncTotemVisuals(r, false);
        }
    }

    // ---- Quest Lifecycle: Accept, Ready (stage 20), Mount (stage 100 + visual layer growth) ----
    inline void AcceptRunicQuest(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return;
        const auto i = static_cast<std::size_t>(a_idx);
        if (g_state.runicStage[i] != 0) return;
        g_state.runicBuilt = true;
        g_state.runicStage[i] = 10;
        g_state.runicProgA[i] = 0;
        g_state.runicProgB[i] = 0;
        g_state.runicProgC[i] = 0;
        SyncJournalQuest(kRunicQuestIds[i], 10);
        Notify(std::format("Runes of the Ward ({}): {}.", kRunicTierNames[i], kRunicObjectives[i]));
    }

    inline void AcceptWayfarerQuest(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return;
        const auto i = static_cast<std::size_t>(a_idx);
        if (g_state.wayfarerStage[i] != 0) return;
        g_state.wayfarerBuilt = true;
        g_state.wayfarerStage[i] = 10;
        g_state.wayfarerProgA[i] = 0;
        g_state.wayfarerProgB[i] = 0;
        g_state.wayfarerProgC[i] = 0;
        if (a_idx == 3) {
            g_state.campedHolds.clear();
        }
        SyncJournalQuest(kWayfarerQuestIds[i], 10);
        Notify(std::format("Road of the Wayfarer ({}): {}.", kWayfarerTierNames[i], kWayfarerObjectives[i]));
    }

    inline void MarkRunicReady(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return;
        const auto i = static_cast<std::size_t>(a_idx);
        if (g_state.runicStage[i] != 10) return;
        g_state.runicStage[i] = 20;
        SyncJournalQuest(kRunicQuestIds[i], 20);
        Notify(std::format("Runes of the Ward ({}): ready - examine the Runic Ward Totem to mount Layer {}/5.",
            kRunicTierNames[i], a_idx + 1));
    }

    inline void MarkWayfarerReady(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return;
        const auto i = static_cast<std::size_t>(a_idx);
        if (g_state.wayfarerStage[i] != 10) return;
        g_state.wayfarerStage[i] = 20;
        SyncJournalQuest(kWayfarerQuestIds[i], 20);
        Notify(std::format("Road of the Wayfarer ({}): ready - examine the Wayfarer Totem to mount Layer {}/5.",
            kWayfarerTierNames[i], a_idx + 1));
    }

    inline void MountRunicTier(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return;
        const auto i = static_cast<std::size_t>(a_idx);
        g_state.runicBuilt = true;
        g_state.runicStage[i] = 100;
        if (g_state.runicLevel < a_idx + 1) {
            g_state.runicLevel = a_idx + 1;
        }
        SyncJournalQuest(kRunicQuestIds[i], 100);
        RequestVisualSync();
        Notify(std::format("Runic Ward Totem (Layer {}/5 - {}): {} unlocked!",
            g_state.runicLevel, kRunicTierNames[i], kRunicUnlockNames[i]));
    }

    inline void MountWayfarerTier(std::int32_t a_idx)
    {
        if (a_idx < 0 || a_idx >= 5) return;
        const auto i = static_cast<std::size_t>(a_idx);
        g_state.wayfarerBuilt = true;
        g_state.wayfarerStage[i] = 100;
        if (g_state.wayfarerLevel < a_idx + 1) {
            g_state.wayfarerLevel = a_idx + 1;
        }
        SyncJournalQuest(kWayfarerQuestIds[i], 100);
        RequestVisualSync();
        Notify(std::format("Wayfarer Totem (Layer {}/5 - {}): {} unlocked!",
            g_state.wayfarerLevel, kWayfarerTierNames[i], kWayfarerUnlockNames[i]));
    }

    // ---- In-world activation (matches Hunter's Totem interaction pattern) ----
    inline void UseRunicTotem(const ShowButtonsFn& a_showButtons)
    {
        g_state.runicBuilt = true;
        RequestVisualSync();
        const auto idx = RunicCurrentIndex();
        if (idx < 0) {
            Notify("The Runic Ward Totem stands complete: 5 of 5 layers.");
            return;
        }
        const auto st = g_state.runicStage[static_cast<std::size_t>(idx)];
        if (st == 20) {
            MountRunicTier(idx);
            const auto next = RunicCurrentIndex();
            if (next >= 0 && g_state.runicStage[static_cast<std::size_t>(next)] == 0 && a_showButtons) {
                const auto ni = static_cast<std::size_t>(next);
                const auto title = std::format("Runic Ward Totem (Layer {}/5)\n\nNext tier - {}: {}.\nUnlocks: {}.",
                    g_state.runicLevel, kRunicTierNames[ni], kRunicObjectives[ni], kRunicUnlockNames[ni]);
                a_showButtons(title, { "Accept", "Not now" }, { [next] { AcceptRunicQuest(next); }, [] {} });
            }
            return;
        }
        if (st == 0) {
            if (a_showButtons) {
                const auto i = static_cast<std::size_t>(idx);
                const auto title = std::format("Runic Ward Totem (Layer {}/5)\n\n{}: {}.\nUnlocks: {}.",
                    g_state.runicLevel, kRunicTierNames[i], kRunicObjectives[i], kRunicUnlockNames[i]);
                a_showButtons(title, { "Accept", "Not now" }, { [idx] { AcceptRunicQuest(idx); }, [] {} });
            } else {
                AcceptRunicQuest(idx);
            }
            return;
        }
        Notify(std::format("Runes of the Ward ({}): {}.",
            kRunicTierNames[static_cast<std::size_t>(idx)], RunicProgressText(idx)));
    }

    inline void UseWayfarerTotem(const ShowButtonsFn& a_showButtons)
    {
        g_state.wayfarerBuilt = true;
        RequestVisualSync();
        const auto idx = WayfarerCurrentIndex();
        if (idx < 0) {
            Notify("The Wayfarer Totem stands complete: 5 of 5 layers.");
            return;
        }
        const auto st = g_state.wayfarerStage[static_cast<std::size_t>(idx)];
        if (st == 20) {
            MountWayfarerTier(idx);
            const auto next = WayfarerCurrentIndex();
            if (next >= 0 && g_state.wayfarerStage[static_cast<std::size_t>(next)] == 0 && a_showButtons) {
                const auto ni = static_cast<std::size_t>(next);
                const auto title = std::format("Wayfarer Totem (Layer {}/5)\n\nNext tier - {}: {}.\nUnlocks: {}.",
                    g_state.wayfarerLevel, kWayfarerTierNames[ni], kWayfarerObjectives[ni], kWayfarerUnlockNames[ni]);
                a_showButtons(title, { "Accept", "Not now" }, { [next] { AcceptWayfarerQuest(next); }, [] {} });
            }
            return;
        }
        if (st == 0) {
            if (a_showButtons) {
                const auto i = static_cast<std::size_t>(idx);
                const auto title = std::format("Wayfarer Totem (Layer {}/5)\n\n{}: {}.\nUnlocks: {}.",
                    g_state.wayfarerLevel, kWayfarerTierNames[i], kWayfarerObjectives[i], kWayfarerUnlockNames[i]);
                a_showButtons(title, { "Accept", "Not now" }, { [idx] { AcceptWayfarerQuest(idx); }, [] {} });
            } else {
                AcceptWayfarerQuest(idx);
            }
            return;
        }
        Notify(std::format("Road of the Wayfarer ({}): {}.",
            kWayfarerTierNames[static_cast<std::size_t>(idx)], WayfarerProgressText(idx)));
    }

    // ---- Gameplay Progress Hooks ----
    inline void OnPotionBrewed(std::int32_t a_delta = 1)
    {
        if (a_delta <= 0) return;
        g_state.runicCount += a_delta;
        const auto idx = RunicCurrentIndex();
        if (idx < 0) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.runicStage[i] != 10) return;
        switch (idx) {
        case 0:  // Q1: brew 3 potions (progA) or harvest 3 ingredients (progB)
            g_state.runicProgA[i] += a_delta;
            if (g_state.runicProgA[i] >= 3) MarkRunicReady(0);
            break;
        case 1:  // Q2: harvest 6 ingredients (progA) or brew 3 potions (progB)
            g_state.runicProgB[i] += a_delta;
            if (g_state.runicProgB[i] >= 3) MarkRunicReady(1);
            break;
        case 2:  // Q3: enchant 2 items (progA) or brew 4 potions (progB)
            g_state.runicProgB[i] += a_delta;
            if (g_state.runicProgB[i] >= 4) MarkRunicReady(2);
            break;
        case 3:  // Q4: defeat 3 magical/undead foes (progA) or brew 4 potions (progB)
            g_state.runicProgB[i] += a_delta;
            if (g_state.runicProgB[i] >= 4) MarkRunicReady(3);
            break;
        case 4:  // Q5: brew 5 potions (progA), enchant 2 items (progB), or slay dragon/priest (progC)
            g_state.runicProgA[i] += a_delta;
            if (g_state.runicProgA[i] >= 5) MarkRunicReady(4);
            break;
        default: break;
        }
    }

    inline void OnIngredientHarvested(std::int32_t a_delta = 1)
    {
        if (a_delta <= 0) return;
        g_state.runicCount += a_delta;
        const auto idx = RunicCurrentIndex();
        if (idx < 0) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.runicStage[i] != 10) return;
        if (idx == 0) {
            g_state.runicProgB[i] += a_delta;
            if (g_state.runicProgB[i] >= 3) MarkRunicReady(0);
        } else if (idx == 1) {
            g_state.runicProgA[i] += a_delta;
            if (g_state.runicProgA[i] >= 6) MarkRunicReady(1);
        }
    }

    inline void OnItemEnchanted(std::int32_t a_delta = 1)
    {
        if (a_delta <= 0) return;
        g_state.runicCount += a_delta;
        const auto idx = RunicCurrentIndex();
        if (idx < 0) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.runicStage[i] != 10) return;
        if (idx == 2) {
            g_state.runicProgA[i] += a_delta;
            if (g_state.runicProgA[i] >= 2) MarkRunicReady(2);
        } else if (idx == 4) {
            g_state.runicProgB[i] += a_delta;
            if (g_state.runicProgB[i] >= 2) MarkRunicReady(4);
        }
    }

    inline bool ContainsCI(std::string_view a_hay, std::string_view a_needle)
    {
        if (a_needle.empty() || a_hay.size() < a_needle.size()) return false;
        for (std::size_t i = 0; i + a_needle.size() <= a_hay.size(); ++i) {
            bool ok = true;
            for (std::size_t j = 0; j < a_needle.size(); ++j) {
                if (std::tolower(static_cast<unsigned char>(a_hay[i + j])) !=
                    std::tolower(static_cast<unsigned char>(a_needle[j]))) {
                    ok = false;
                    break;
                }
            }
            if (ok) return true;
        }
        return false;
    }

    inline void OnEnemyKilled(RE::TESObjectREFR* a_ref)
    {
        auto* actor = a_ref ? a_ref->As<RE::Actor>() : nullptr;
        if (!actor) return;
        const auto idx = RunicCurrentIndex();
        if (idx != 3 && idx != 4) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.runicStage[i] != 10) return;

        auto* race = actor->GetRace();
        const std::string_view rName = race && race->GetFullName() ? race->GetFullName() : "";
        const std::string_view rEdid = race && race->GetFormEditorID() ? race->GetFormEditorID() : "";
        const std::string_view aName = actor->GetName() ? actor->GetName() : "";

        if (idx == 4) {
            const bool isDragonOrPriest =
                ContainsCI(rName, "dragon") || ContainsCI(rEdid, "dragon") ||
                ContainsCI(aName, "dragon priest") || ContainsCI(rEdid, "dragonpriest");
            if (isDragonOrPriest) {
                g_state.runicProgC[i] += 1;
                if (g_state.runicProgC[i] >= 1) MarkRunicReady(4);
            }
            return;
        }
        // idx == 3: magical or undead foes (draugr, mages, spriggans, atronachs, vampires, skeletons, wispmothers, necromancers)
        const bool isUndead = actor->HasKeywordString("ActorTypeUndead");
        const bool isMagic =
            ContainsCI(rName, "draugr") || ContainsCI(rName, "spriggan") || ContainsCI(rName, "atronach") ||
            ContainsCI(rName, "skeleton") || ContainsCI(rName, "wisp") || ContainsCI(rName, "vampire") ||
            ContainsCI(rName, "ghost") || ContainsCI(rName, "lich") ||
            ContainsCI(rEdid, "draugr") || ContainsCI(rEdid, "spriggan") || ContainsCI(rEdid, "atronach") ||
            ContainsCI(aName, "mage") || ContainsCI(aName, "necromancer") || ContainsCI(aName, "conjurer") ||
            ContainsCI(aName, "warlock") || ContainsCI(aName, "pyromancer") || ContainsCI(aName, "cryomancer") ||
            ContainsCI(aName, "electromancer") || ContainsCI(aName, "hagraven");
        if (isUndead || isMagic) {
            g_state.runicProgA[i] += 1;
            if (g_state.runicProgA[i] >= 3) MarkRunicReady(3);
        }
    }

    inline void OnCampPieceBuilt(std::string_view a_label)
    {
        if (a_label == "Ward totem") {
            g_state.runicBuilt = true;
            RequestVisualSync();
            if (g_state.runicLevel == 0 && g_state.runicStage[0] == 0) {
                Notify("Runic Ward Totem placed - examine it to begin Runes of the Ward.");
            }
            return;
        }
        if (a_label == "Wayfarer totem") {
            g_state.wayfarerBuilt = true;
            RequestVisualSync();
            if (g_state.wayfarerLevel == 0 && g_state.wayfarerStage[0] == 0) {
                Notify("Wayfarer Totem placed - examine it to begin Road of the Wayfarer.");
            }
            return;
        }
        g_state.wayfarerCount += 1;
        const auto idx = WayfarerCurrentIndex();
        if (idx < 0) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.wayfarerStage[i] != 10) return;
        if (idx == 0) {
            g_state.wayfarerProgA[i] += 1;
            if (g_state.wayfarerProgA[i] >= 3) MarkWayfarerReady(0);
        } else if (idx == 2) {
            g_state.wayfarerProgB[i] += 1;
            if (g_state.wayfarerProgB[i] >= 6) MarkWayfarerReady(2);
        } else if (idx == 3) {
            g_state.wayfarerProgC[i] += 1;
            if (g_state.wayfarerProgC[i] >= 5) MarkWayfarerReady(3);
        }
    }

    inline void OnItemCraftedOrTempered(std::int32_t a_delta = 1)
    {
        if (a_delta <= 0) return;
        g_state.wayfarerCount += a_delta;
        const auto idx = WayfarerCurrentIndex();
        if (idx < 0) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.wayfarerStage[i] != 10) return;
        if (idx == 0) {
            g_state.wayfarerProgB[i] += a_delta;
            if (g_state.wayfarerProgB[i] >= 3) MarkWayfarerReady(0);
        } else if (idx == 1) {
            g_state.wayfarerProgA[i] += a_delta;
            if (g_state.wayfarerProgA[i] >= 5) MarkWayfarerReady(1);
        } else if (idx == 2) {
            g_state.wayfarerProgB[i] += a_delta;
            if (g_state.wayfarerProgB[i] >= 6) MarkWayfarerReady(2);
        } else if (idx == 4) {
            g_state.wayfarerProgB[i] += a_delta;
            if (g_state.wayfarerProgB[i] >= 8) MarkWayfarerReady(4);
        }
    }

    inline void OnLocationDiscovered()
    {
        g_state.wayfarerCount += 1;
        const auto idx = WayfarerCurrentIndex();
        if (idx < 0) return;
        const auto i = static_cast<std::size_t>(idx);
        if (g_state.wayfarerStage[i] != 10) return;
        if (idx == 2) {
            g_state.wayfarerProgA[i] += 1;
            if (g_state.wayfarerProgA[i] >= 3) MarkWayfarerReady(2);
        } else if (idx == 3) {
            g_state.wayfarerProgB[i] += 1;
            if (g_state.wayfarerProgB[i] >= 4) MarkWayfarerReady(3);
        } else if (idx == 4) {
            g_state.wayfarerProgA[i] += 1;
            if (g_state.wayfarerProgA[i] >= 6) MarkWayfarerReady(4);
        }
    }

    inline void OnCampHoldVisited(RE::FormID a_holdId)
    {
        if (!a_holdId) return;
        const auto idx = WayfarerCurrentIndex();
        if (idx != 3 || g_state.wayfarerStage[3] != 10) return;
        if (g_state.campedHolds.insert(a_holdId).second) {
            g_state.wayfarerProgA[3] = static_cast<std::int32_t>(g_state.campedHolds.size());
            if (g_state.wayfarerProgA[3] >= 2) MarkWayfarerReady(3);
        }
    }

    // Legacy compatibility wrappers
    inline void OnRunicTotemBuilt() { OnCampPieceBuilt("Ward totem"); }
    inline void OnWayfarerTotemBuilt() { OnCampPieceBuilt("Wayfarer totem"); }
    inline void OnRunicProgress(std::int32_t a_delta = 1) { OnPotionBrewed(a_delta); }
    inline void OnWayfarerProgress(std::int32_t a_delta = 1) { OnItemCraftedOrTempered(a_delta); }
    inline void OnPiecePlaced(std::string_view a_label) { OnCampPieceBuilt(a_label); }

    inline void SetRunicLevelDebug(std::int32_t a_level)
    {
        a_level = std::clamp(a_level, 0, 5);
        g_state.runicBuilt = a_level > 0;
        g_state.runicLevel = a_level;
        for (std::int32_t i = 0; i < 5; ++i) {
            g_state.runicStage[static_cast<std::size_t>(i)] = (i < a_level) ? 100 : 0;
            g_state.runicProgA[static_cast<std::size_t>(i)] = 0;
            g_state.runicProgB[static_cast<std::size_t>(i)] = 0;
            g_state.runicProgC[static_cast<std::size_t>(i)] = 0;
        }
        RequestVisualSync();
    }

    inline void SetWayfarerLevelDebug(std::int32_t a_level)
    {
        a_level = std::clamp(a_level, 0, 5);
        g_state.wayfarerBuilt = a_level > 0;
        g_state.wayfarerLevel = a_level;
        for (std::int32_t i = 0; i < 5; ++i) {
            g_state.wayfarerStage[static_cast<std::size_t>(i)] = (i < a_level) ? 100 : 0;
            g_state.wayfarerProgA[static_cast<std::size_t>(i)] = 0;
            g_state.wayfarerProgB[static_cast<std::size_t>(i)] = 0;
            g_state.wayfarerProgC[static_cast<std::size_t>(i)] = 0;
        }
        g_state.campedHolds.clear();
        RequestVisualSync();
    }

    inline void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc) {
            return;
        }
        if (a_intfc->OpenRecord(kRunicRecord, kVersion)) {
            const std::uint8_t built = g_state.runicBuilt ? 1 : 0;
            a_intfc->WriteRecordData(built);
            a_intfc->WriteRecordData(g_state.runicCount);
            a_intfc->WriteRecordData(g_state.runicLevel);
            for (std::size_t i = 0; i < 5; ++i) {
                a_intfc->WriteRecordData(g_state.runicStage[i]);
                a_intfc->WriteRecordData(g_state.runicProgA[i]);
                a_intfc->WriteRecordData(g_state.runicProgB[i]);
                a_intfc->WriteRecordData(g_state.runicProgC[i]);
            }
        }
        if (a_intfc->OpenRecord(kWayfarerRecord, kVersion)) {
            const std::uint8_t built = g_state.wayfarerBuilt ? 1 : 0;
            a_intfc->WriteRecordData(built);
            a_intfc->WriteRecordData(g_state.wayfarerCount);
            a_intfc->WriteRecordData(g_state.wayfarerLevel);
            for (std::size_t i = 0; i < 5; ++i) {
                a_intfc->WriteRecordData(g_state.wayfarerStage[i]);
                a_intfc->WriteRecordData(g_state.wayfarerProgA[i]);
                a_intfc->WriteRecordData(g_state.wayfarerProgB[i]);
                a_intfc->WriteRecordData(g_state.wayfarerProgC[i]);
            }
            const std::uint32_t nHolds = static_cast<std::uint32_t>(g_state.campedHolds.size());
            a_intfc->WriteRecordData(nHolds);
            for (const auto h : g_state.campedHolds) {
                a_intfc->WriteRecordData(h);
            }
        }
    }

    inline bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_ver)
    {
        if (a_type == kRunicRecord) {
            std::uint8_t built = 0;
            if (!a_intfc->ReadRecordData(built) || !a_intfc->ReadRecordData(g_state.runicCount) || !a_intfc->ReadRecordData(g_state.runicLevel)) {
                return true;
            }
            g_state.runicBuilt = built != 0;
            if (a_ver <= 1) {
                // Backwards compatibility: existing v1 saves keep every unlocked level mounted & visible
                g_state.runicLevel = ComputeLevelV1(g_state.runicBuilt, g_state.runicCount, kRunicThresholds);
                for (std::int32_t i = 0; i < 5; ++i) {
                    g_state.runicStage[static_cast<std::size_t>(i)] = (i < g_state.runicLevel) ? 100 : 0;
                    g_state.runicProgA[static_cast<std::size_t>(i)] = 0;
                    g_state.runicProgB[static_cast<std::size_t>(i)] = 0;
                    g_state.runicProgC[static_cast<std::size_t>(i)] = 0;
                }
            } else {
                for (std::size_t i = 0; i < 5; ++i) {
                    a_intfc->ReadRecordData(g_state.runicStage[i]);
                    a_intfc->ReadRecordData(g_state.runicProgA[i]);
                    a_intfc->ReadRecordData(g_state.runicProgB[i]);
                    a_intfc->ReadRecordData(g_state.runicProgC[i]);
                }
                g_state.runicLevel = std::clamp(g_state.runicLevel, 0, 5);
            }
            return true;
        }
        if (a_type == kWayfarerRecord) {
            std::uint8_t built = 0;
            if (!a_intfc->ReadRecordData(built) || !a_intfc->ReadRecordData(g_state.wayfarerCount) || !a_intfc->ReadRecordData(g_state.wayfarerLevel)) {
                return true;
            }
            g_state.wayfarerBuilt = built != 0;
            if (a_ver <= 1) {
                // Backwards compatibility: existing v1 saves keep every unlocked level mounted & visible
                g_state.wayfarerLevel = ComputeLevelV1(g_state.wayfarerBuilt, g_state.wayfarerCount, kWayfarerThresholds);
                for (std::int32_t i = 0; i < 5; ++i) {
                    g_state.wayfarerStage[static_cast<std::size_t>(i)] = (i < g_state.wayfarerLevel) ? 100 : 0;
                    g_state.wayfarerProgA[static_cast<std::size_t>(i)] = 0;
                    g_state.wayfarerProgB[static_cast<std::size_t>(i)] = 0;
                    g_state.wayfarerProgC[static_cast<std::size_t>(i)] = 0;
                }
                g_state.campedHolds.clear();
            } else {
                for (std::size_t i = 0; i < 5; ++i) {
                    a_intfc->ReadRecordData(g_state.wayfarerStage[i]);
                    a_intfc->ReadRecordData(g_state.wayfarerProgA[i]);
                    a_intfc->ReadRecordData(g_state.wayfarerProgB[i]);
                    a_intfc->ReadRecordData(g_state.wayfarerProgC[i]);
                }
                g_state.campedHolds.clear();
                std::uint32_t nHolds = 0;
                if (a_intfc->ReadRecordData(nHolds)) {
                    for (std::uint32_t k = 0; k < nHolds && k < 64; ++k) {
                        RE::FormID h = 0;
                        if (a_intfc->ReadRecordData(h) && h) {
                            g_state.campedHolds.insert(h);
                        }
                    }
                }
                g_state.wayfarerLevel = std::clamp(g_state.wayfarerLevel, 0, 5);
            }
            return true;
        }
        return false;
    }
}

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

// Hearthward - 0.9.0 Hunter's Ledger: the Hunter's Camp quests Q1-Q5 (included by Bundles.cpp, inside its
// anonymous namespace, so it shares the camp state).
//
// Progress lives in HWK2 (co-save) and is the source of truth. The ESP's QUST records (0xF00-0xF04, no scripts)
// mirror it in the journal: stages, log entries and objectives are set through the vanilla Quest natives
// (SetCurrentStageID / SetObjectiveDisplayed / SetObjectiveCompleted) on a VM object bound to the quest form, and
// aliases are filled with TESQuest::ForceRefIntoAlias for compass markers. Everything is driven by activators,
// message boxes and event sinks: no keys, no dialogue, no player lines.
// 0.53.0: the Hunter's Totem (every camp has one) offers the quests one at a time in a fixed order and grows a tier for each
// finished quest. Nothing is handed in anywhere: the pelt offerings, Hunt Points from pelts and the Trophy Board are gone;
// the steps that asked for pelts are hunts now (counted from TESDeathEvent: your kills and your followers').

        constexpr RE::FormID kQuest0 = 0xF00;  // Q1..Q5 = 0xF00..0xF04
        constexpr RE::FormID kSneakBowPerk = 0xF08, kQuestBuffs = 0xF20, kRewardGlob0 = 0xF30, kRewardCatsEye = 0xF33;
        constexpr RE::FormID kCatsEyeFallback = 0x866;  // 0.48.0 GLOB HW_CatsEyeFallback (esp/build_ids.json; tests/test_esp_0480.py checks it)
        // Predator Vision (Gopher): human lesser-power toggle "Hunters Predator Vision". Soft dependency — not a master.
        constexpr std::string_view kPredatorVisionPlugin = "Predator Vision.esp"sv;
        constexpr RE::FormID kPVThermalToggle = 0x019928;  // SPEL HuntersThermalVision (Predator Vision)
        constexpr RE::FormID kPVNightToggle = 0x019927;    // SPEL HuntersNightvision (Night Eye): 0.37.1 the totem grants both

        constexpr RE::FormID kClawTree = 0xF48, kGreymantle = 0xF50, kWhiteStag = 0xF51;  // 0.53.0: the two pelt MISCs (0xF40, 0xF41) are gone
        constexpr RE::FormID kWolfRace = 0x01320A, kSabreRace = 0x013200, kSnowySabreRace = 0x013202;  // WolfRace, SabreCatRace, SabreCatSnowyRace
        constexpr RE::FormID kIronArrow = 0x01397D, kHunterNordF = 0x0BFB48, kAnimalKw = 0x013798, kPlayerFaction = 0x000DB1;
        constexpr std::int8_t kTrophyGreymantle = 18, kTrophyStag = 19;
        // 0.52.0 the Trophy Rack and the Ledger rewards (esp/build_esp.py ledger_rewards(); count globals in esp/build_ids.json)
        constexpr RE::FormID kFriendOfWildSpell = 0x9F9;  // 0.53.8 HW_FriendOfTheWild (ability)
        constexpr RE::FormID kSabresBiteSpell = 0xF85;    // 0.53.14 HW_SabresBite (ability, display only: shows the perk Sabre's Bite in Active Effects)
        constexpr RE::FormID kPredatorVisionSpell = 0xEB5; // 0.53.18 HW_PredatorVision (ability, display only: shows the Hunter's Path Predator Vision reward in Active Effects)
        constexpr RE::FormID kRackBase = 0xF0F, kSabresBitePerk = 0xF09, kGhostStepSpell = 0xF0B, kStagBlessingSpell = 0xF0C, kStagVigorSpell = 0xF0E;
        constexpr RE::FormID kLQPup = 0xDA8, kLQGrow = 0xDBA, kLQWolves = 0xDD1, kLQSkins = 0xDD4, kLQHits = 0xDD5;
        constexpr RE::FormID kWolfFaction = 0x03E691;
        // Elsa Wolfsong, the apprentice (esp/build_quests_esp.py: "Hearthward - Quests.esp", master Skyrim.esm only)
        constexpr std::string_view kQuestsPlugin = "Hearthward - Quests.esp"sv;
        constexpr RE::FormID       kElsaNPC = 0x800, kElsaLineGlob = 0x804;
        enum RackSlot : std::uint8_t
        {
            kSlotOrphans = 0,
            kSlotBeast,
            kSlotWhiteStag,
            kSlotSabreCat,
            kSlotApprentice,
            kSlotQuestCount,  // 5..10: the totem tablets (no totem quests yet: dormant and hidden)
        };
        constexpr const char* kSlotNames[11] = { "Orphans", "Beast", "WhiteStag", "SabreCat", "Apprentice", "TotemHearth", "TotemWard", "TotemAlchemy",
            "TotemForge", "TotemAncestors", "TotemWanderer" };  // HWK1 mask bits set by the quests (shown with the trophy wall)
        constexpr float       kUnitsPerM = 70.0f;
        constexpr std::int32_t kTotemHunts = 5;  // 0.53.14 the Hunter's Path: animals hunted before the Hunter's Totem comes to the camp
        constexpr const char*  kTotemIntroText =
            "The Hunter's Totem\n\n"
            "Just north of your camp stands a carved totem that was not there before: weathered wood and stone, bound with old hide, "
            "the marks of hunters long gone cut into it. The spirits of the hunt have watched the beasts you brought down, and they have come to see what you are.\n\n"
            "This is the Hunter's Path. Use the totem: it sets you one hunt at a time, and every trophy you mount on it raises it a tier "
            "and grants a lasting reward. It will stand with your camp wherever you pitch it.";

        struct Ledger
        {
            std::array<std::uint16_t, 6> stage{};  // [1..5]
            // Q1 Orphans of the Pack
            std::int32_t pupFeeds{ 0 }, growFeeds{ 0 }, lastFeedDay{ -1 };
            // Q2 Beast of the Hunt
            std::int32_t                q2Wolves{ 0 };
            RE::FormID                  q2World{ 0 };
            std::array<RE::NiPoint3, 4> q2Pos{};  // trees 0-2, lair 3
            std::array<RE::FormID, 3>   trees{};
            RE::FormID                  beast{ 0 };
            std::uint8_t                beastBoosted{ 0 };
            // Q3 The White Stag
            RE::FormID   stag{ 0 };
            std::int32_t stagDay{ -1 };
            float        stalk{ 0.0f };
            // Q5 The Hunter's Apprentice
            RE::FormID   apprentice{ 0 };
            std::int32_t skins{ 0 }, hits{ 0 }, lastProvDay{ -1 }, lastPeltWeek{ -1 };
            // rewards (mirrored into the HW_Reward* globals the ESP conditions read)
            std::uint8_t packBond{ 0 }, ghostStep{ 0 }, stagReward{ 0 }, catsEye{ 0 }, lore{ 0 };
            std::uint8_t wolfBuffed{ 0 };
            // 0.52.0 the Trophy Rack, 0.53.0 the Hunter's Totem ('HWK3'): mounted trophies (the totem's tiers), the sabre cats hunted,
            // the wolf truce set by us; 0.53.0 (HWK3 v2): the animals hunted to win the apprentice over
            std::uint16_t mounted{ 0 };
            std::uint8_t  q4Sabre{ 0 }, q4Snowy{ 0 }, orphansSet{ 0 }, elsaReady{ 0 };
            std::int32_t  appKills{ 0 };
            // 0.53.14 ('HWK4'): the Hunter's Totem comes to the camp after 5 animals hunted (Hunter's Path), and its first-sighting popup
            std::int32_t  totemHunts{ 0 };     // animals hunted by you or a follower (counted up to kTotemHunts)
            std::uint8_t  totemUnlocked{ 0 };  // the totem has come (or the save had it already)
            std::uint8_t  totemIntro{ 0 };     // the popup explaining the totem was shown (once per save)
            // not saved
            bool                           totemLoaded{ false };  // HWK4 was in this save (else: decided once from what the save has)
            bool                           totemDecided{ false };
            clock::time_point              totemSeenAt{};         // the totem's 3D first seen loaded at camp this session (popup waits 3 s)
            bool                           rackLoaded{ false };  // HWK3 was in this save (else: an older save, auto-mounted once)
            bool                           rackChecked{ false };
            bool                           orphansSession{ false };
            bool                           rackEnsured{ false };
            std::unordered_set<RE::FormID> questWolves;  // quest-alias wolves taken out of WolfFaction this session
            bool         shadowing{ false };
            bool         askedStag{ false };
            RE::FormID   lastCorpse{ 0 };
            clock::time_point lastCorpseAt{};
            std::unordered_set<RE::FormID> skinned;  // corpses already counted for lesson 1
        };
        Ledger g_q;

        std::int32_t DayNow() { return static_cast<std::int32_t>(std::floor(HoursNow() / 24.0f)); }
        float        HourNow()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? std::fmod(cal->GetHoursPassed(), 24.0f) : 12.0f;
        }
        template <class T>
        T* Own(RE::FormID a_local)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* f = dh ? ::HW::Integrations::LookupForm(dh, a_local, kPlugin) : nullptr;  // 0.31.1: As<> (LookupForm<T> fails for TESBoundObject)
            return f ? f->As<T>() : nullptr;
        }
        RE::TESQuest* QuestOf(std::int32_t a_q) { return Own<RE::TESQuest>(kQuest0 + static_cast<RE::FormID>(a_q - 1)); }
        RE::Actor*    LiveActor(RE::FormID a_id)
        {
            auto* a = a_id ? RE::TESForm::LookupByID<RE::Actor>(a_id) : nullptr;
            return (a && !a->IsDead() && !a->IsDeleted()) ? a : nullptr;
        }
        bool Rested()
        {
            return gp.buffSpell != 0 && HoursNow() < gp.buffExpires &&
                std::ranges::any_of(f.hunterBuff, [&](RE::SpellItem* sp) { return sp && sp->GetFormID() == gp.buffSpell; });
        }
        bool QuestsOn() { return Settings::Get().hunterQuests; }
        bool IsAnimal(RE::Actor* a_actor)
        {
            auto* kw = RE::TESForm::LookupByID<RE::BGSKeyword>(kAnimalKw);
            return a_actor && kw && a_actor->HasKeyword(kw);
        }
        bool IsHide(RE::FormID a_base)
        {
            if (std::ranges::find(kHides, a_base) != std::end(kHides)) {
                return true;
            }
            auto* obj = RE::TESForm::LookupByID(a_base);
            auto* kwf = obj ? obj->As<RE::BGSKeywordForm>() : nullptr;
            return kwf && f.animalHideKw && kwf->HasKeyword(f.animalHideKw);
        }

        // ---- the vanilla Quest natives through the VM (journal mirror only; failures are logged, progress is ours) ----
        template <class... Args>
        bool Native(RE::TESForm* a_form, const char* a_class, const char* a_fn, Args... a_args)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!a_form || !policy) {
                return false;
            }
            const auto handle = policy->GetHandleForObject(a_form->GetFormType(), a_form);
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!vm->FindBoundObject(handle, a_class, obj) || !obj) {
                if (!vm->CreateObject(a_class, obj) || !obj) {
                    logger::warn("Ledger: no VM object for {:08X} ({})", a_form->GetFormID(), a_class);
                    return false;
                }
                vm->BindObject(obj, handle, false);
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* args = RE::MakeFunctionArguments(std::forward<Args>(a_args)...);
            const bool ok = vm->DispatchMethodCall(obj, a_fn, args, cb);
            if (!ok) {
                logger::warn("Ledger: {}.{} on {:08X} was not dispatched", a_class, a_fn, a_form->GetFormID());
            }
            return ok;
        }
        bool HasObjective(std::int32_t a_q, std::uint16_t a_idx)
        {
            static constexpr std::uint16_t kObj[6][7] = { {}, { 10, 20, 30, 40, 50 }, { 10, 20, 30, 40, 50, 60 }, { 10, 20, 30, 40 }, { 10, 20 }, { 10, 20, 30, 40 } };
            return a_idx > 0 && std::ranges::find(kObj[a_q], a_idx) != std::end(kObj[a_q]);
        }
        // 0.53.1: a Ledger quest is started natively (TESQuest::Start, at once, on the main thread) before its stage is set.
        // Up to 0.53.0 the quest was left to start by itself from Papyrus Quest.SetCurrentStageID. On a stopped quest that call
        // waits in the game's quest start-up queue, and in a big load order that queue backs up (dozens of Creation Club start-up
        // quests were waiting in the same place), so the call sat suspended and the quest never ran: no journal entry, no
        // objective, no counts, and the wolf's alias (its compass marker) was never filled because the quest was not running.
        bool EnsureRunning(std::int32_t a_q)
        {
            auto* q = QuestOf(a_q);
            if (!q) {
                return false;
            }
            if (q->IsRunning()) {
                return true;
            }
            const bool started = q->Start();
            logger::info("Ledger: Q{} ({}) started for the journal: {} (running {})", a_q, q->GetFormEditorID(), started, q->IsRunning());
            return q->IsRunning();
        }
        // 0.53.5 (Renzo, Dec 15 5:31 PM: "Orphans of the Pack accepted" but no journal entry, nothing tracked, no marker on the pup).
        // The journal, the HUD's objective lines and the compass marker list the objectives the PLAYER holds (PlayerCharacter
        // objectives, filled by the engine when Quest.SetObjectiveDisplayed runs), not the objective's own state. 0.53.3 wrote that
        // state (dormant -> displayed) straight onto the quest right after dispatching SetObjectiveDisplayed, so when the Papyrus call ran
        // the objective already read "displayed" and the call did nothing: the player never got the objective, so no journal entry and
        // no marker. Before that (0.53.2) the stage and the objective were dispatched as separate calls; SetCurrentStageID waits for its
        // stage, so SetObjectiveDisplayed could run before the quest had settled and was dropped the same way.
        // Now: no native state writes. The calls run in order, each after the previous one returned: SetCurrentStageID, then
        // SetObjectiveCompleted for the earlier objectives, SetObjectiveDisplayed(current, force), then SetActive (tracked). Whether the
        // player then holds the objective is checked and logged ("Ledger: ... in the journal").
        class QuestStepDone : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            QuestStepDone(std::shared_ptr<std::atomic<bool>> a_fired, std::function<void()> a_next) : m_fired(std::move(a_fired)), m_next(std::move(a_next)) {}
            void operator()(RE::BSScript::Variable) override
            {
                if (!m_fired->exchange(true) && m_next) {
                    auto fn = m_next;
                    QueueMain([fn] { fn(); });
                }
            }
            bool CanSave() const override { return false; }
            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

        private:
            std::shared_ptr<std::atomic<bool>> m_fired;
            std::function<void()>              m_next;
        };
        // a Quest native through the VM; a_next runs on the main thread once it has returned (or after 4 s, logged, if it never does)
        template <class... Args>
        bool NativeThen(RE::TESQuest* a_q, const char* a_fn, std::function<void()> a_next, Args... a_args)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            const auto handle = a_q && policy ? policy->GetHandleForObject(a_q->GetFormType(), a_q) : 0;
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (handle && !vm->FindBoundObject(handle, "Quest", obj)) {
                if (vm->CreateObject("Quest", obj) && obj) {
                    vm->BindObject(obj, handle, false);
                }
            }
            if (!obj) {
                logger::warn("Ledger: Quest.{} on {:08X}: no VM object", a_fn, a_q ? a_q->GetFormID() : 0);
                if (a_next) {
                    a_next();
                }
                return false;
            }
            auto fired = std::make_shared<std::atomic<bool>>(false);
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new QuestStepDone(fired, a_next));
            auto*      args = RE::MakeFunctionArguments(std::forward<Args>(a_args)...);
            const bool ok = vm->DispatchMethodCall(obj, a_fn, args, cb);
            const std::string what = std::format("{}.{}", a_q->GetFormEditorID(), a_fn);
            if (!ok) {
                logger::warn("Ledger: {} was not dispatched", what);
                if (!fired->exchange(true) && a_next) {
                    a_next();
                }
                return false;
            }
            std::thread([fired, a_next, what] {
                std::this_thread::sleep_for(4000ms);
                if (!fired->exchange(true)) {
                    QueueMain([a_next, what] {
                        logger::warn("Ledger: {} had not returned after 4 s; going on", what);
                        if (a_next) {
                            a_next();
                        }
                    });
                }
            }).detach();
            return true;
        }
        // the player holds this objective (what the journal, the HUD and the compass show)
        bool InJournal(RE::TESQuest* a_q, std::uint16_t a_idx)
        {
            auto* p = RE::PlayerCharacter::GetSingleton();
            if (!p || !a_q) {
                return false;
            }
            for (const auto& o : p->GetPlayerRuntimeData().objectives) {
                if (o.Objective && o.Objective->ownerQuest == a_q && o.Objective->index == a_idx) {
                    return true;
                }
            }
            return false;
        }
        void RefillAliases(std::int32_t a_q);
        void WhenRunning(std::int32_t a_q, std::function<void()> a_fn, int a_tries)
        {
            auto* q = QuestOf(a_q);
            if (!q || q->IsRunning() || a_tries <= 0) {
                if (q && !q->IsRunning()) {
                    logger::warn("Ledger: Q{} ({}) still not running after 10 s; showing it anyway", a_q, q->GetFormEditorID());
                }
                a_fn();
                return;
            }
            std::thread([a_q, a_fn, a_tries] {
                std::this_thread::sleep_for(250ms);
                QueueMain([a_q, a_fn, a_tries] { WhenRunning(a_q, a_fn, a_tries - 1); });
            }).detach();
        }
        void JournalShow(std::int32_t a_q, const char* a_why)
        {
            auto*      q = QuestOf(a_q);
            const auto s = g_q.stage[a_q];
            if (!q || s < 10) {
                return;
            }
            if ((q->IsCompleted() || q->IsStopped()) && s < 100) {
                logger::info("Ledger: Q{} ({}) was {} at stage {}; reset to run again", a_q, q->GetFormEditorID(), q->IsCompleted() ? "completed" : "stopped", q->GetCurrentStageID());
                q->Reset();
            }
            for (auto* o : q->objectives) {  // undo 0.53.3's direct writes, or SetObjectiveDisplayed sees "already displayed" and does nothing
                if (o && o->state.get() != RE::QUEST_OBJECTIVE_STATE::kDormant && !InJournal(q, o->index)) {
                    o->state = RE::QUEST_OBJECTIVE_STATE::kDormant;
                }
            }
            EnsureRunning(a_q);
            RefillAliases(a_q);
            logger::info("Ledger: Q{} ({}) to the journal ({}): stage {} -> {}", a_q, q->GetFormEditorID(), a_why, q->GetCurrentStageID(), s);
            auto objectives = [a_q, s] {
                auto* q = QuestOf(a_q);
                if (!q) {
                    return;
                }
                for (std::uint16_t i = 10; i < s; i += 10) {
                    if (HasObjective(a_q, i)) {
                        Native(q, "Quest", "SetObjectiveCompleted", static_cast<std::int32_t>(i), true);
                    }
                }
                if (!HasObjective(a_q, s)) {
                    return;
                }
                NativeThen(q, "SetObjectiveDisplayed", [a_q, s] {
                    auto* q = QuestOf(a_q);
                    if (!q) {
                        return;
                    }
                    NativeThen(q, "SetActive", [a_q, s] {
                        auto* q = QuestOf(a_q);
                        logger::info("Ledger: Q{} ({}) objective {} in the journal: {}; running {}, stage {}, tracked {}", a_q, q ? q->GetFormEditorID() : "?", s,
                            q && InJournal(q, s), q && q->IsRunning(), q ? q->GetCurrentStageID() : 0, q && q->IsActive());
                    }, true);
                }, static_cast<std::int32_t>(s), true, true);
            };
            // Start() can leave the quest starting for a moment (aliases filling); objectives shown before it runs are dropped
            WhenRunning(a_q, [a_q, s, objectives] {
                auto* q = QuestOf(a_q);
                if (q && q->GetCurrentStageID() < s) {
                    NativeThen(q, "SetCurrentStageID", objectives, static_cast<std::int32_t>(s));
                } else {
                    objectives();
                }
            }, 40);
        }
        void Alias(std::int32_t a_q, std::uint32_t a_alias, RE::TESObjectREFR* a_ref)
        {
            if (auto* q = QuestOf(a_q); q && a_ref && g_q.stage[a_q] >= 10 && EnsureRunning(a_q)) {
                q->ForceRefIntoAlias(a_alias, a_ref);
            }
        }
        std::vector<RE::TESObjectREFR*> RackRefs();
        // 0.53.7 (Renzo, 7:35 PM: "add a quest marker for the white stag"): the White Stag's "Stag" alias (0) holds the stag while it is out,
        // else the camp's Hunter's Totem (the spawn area: it comes at dawn 80-150 m from camp). Every objective of the quest points at it.
        void StagMarkerSync()
        {
            const auto s = g_q.stage[3];
            auto*      q = QuestOf(3);
            if (!q || !QuestsOn() || s < 10 || s >= 100 || !q->IsRunning()) {
                return;
            }
            RE::TESObjectREFR* want = nullptr;
            if (auto* stag = LiveActor(g_q.stag); stag && !stag->IsDeleted() && !stag->IsDisabled()) {
                want = stag;
            } else {
                const auto racks = RackRefs();
                want = racks.empty() ? nullptr : racks.front();
            }
            RE::TESObjectREFR* have = nullptr;
            {
                RE::BSReadLockGuard l(q->aliasAccessLock);
                if (const auto it = q->refAliasMap.find(0); it != q->refAliasMap.end()) {
                    have = it->second.get().get();
                }
            }
            if (want && have != want) {
                q->ForceRefIntoAlias(0, want);
                logger::info("Ledger: White Stag marker -> {:08X} ({})", want->GetFormID(), want == Ref(g_q.stag) ? "the stag" : "the camp's Hunter's Totem");
            }
        }
        void RefillAliases(std::int32_t a_q)  // 0.53.5: a quest reset or restarted gets its marker target back
        {
            if (a_q == 3) {
                StagMarkerSync();  // 0.53.7
            }
            if (a_q == 1 && g_hunter.wolfRef) {
                if (auto* w = RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef); w && !w->IsDeleted()) {
                    if (auto* q = QuestOf(1); q && q->IsRunning()) {
                        q->ForceRefIntoAlias(0, w);
                    }
                }
            }
        }
        void Advance(std::int32_t a_q, std::uint16_t a_stage)
        {
            const auto prev = g_q.stage[a_q];
            if (a_stage <= prev) {
                return;
            }
            g_q.stage[a_q] = a_stage;
            logger::info("Ledger: Q{} stage {} -> {}", a_q, prev, a_stage);
            if (!QuestOf(a_q)) {
                logger::warn("Ledger: Q{} has no quest record (Hearthward.esp 0x{:03X}); the journal cannot show it", a_q, kQuest0 + a_q - 1);
                return;
            }
            EnsureRunning(a_q);  // 0.53.1: start it here, never through SetCurrentStageID (see EnsureRunning)
            JournalShow(a_q, "advance");  // 0.53.5
        }
        void PublishLedger()
        {
            const float v[6] = { static_cast<float>(g_q.packBond), static_cast<float>(g_q.ghostStep), static_cast<float>(g_q.stagReward),
                static_cast<float>(g_q.catsEye), static_cast<float>(g_q.lore), static_cast<float>(g_hunter.wolfFollow) };
            for (RE::FormID i = 0; i < 6; ++i) {
                if (auto* g = Own<RE::TESGlobal>(kRewardGlob0 + i)) {
                    g->value = v[i];
                }
            }
        }

        // 0.52.0: the live x/y counts in the journal (objective text "<Global=HW_LQ_...>", QTGL on the quest)
        void ShowCount(std::int32_t a_q, RE::FormID a_glob, std::int32_t a_value, std::uint16_t a_obj, bool a_refresh = true)
        {
            auto* g = Own<RE::TESGlobal>(a_glob);
            if (!g) {
                return;
            }
            g->value = static_cast<float>(a_value);
            auto* q = QuestOf(a_q);
            if (!q || !q->IsRunning()) {
                return;
            }
            Native(q, "Quest", "UpdateCurrentInstanceGlobal", g);
            if (a_refresh && g_q.stage[a_q] == a_obj) {
                Native(q, "Quest", "SetObjectiveDisplayed", static_cast<std::int32_t>(a_obj), true, true);
            }
        }
        void PublishCounts()
        {
            ShowCount(1, kLQPup, g_q.pupFeeds, 10, false), ShowCount(1, kLQGrow, g_q.growFeeds, 40, false);
            ShowCount(2, kLQWolves, std::min(g_q.q2Wolves, 8), 10, false);
            ShowCount(5, kLQSkins, g_q.skins, 20, false), ShowCount(5, kLQHits, std::min(g_q.hits, 20), 30, false);
        }

        // 0.53.1: once per game load, bring the journal up to the progress the co-save holds (a quest accepted under 0.53.0 never
        // started, so it is missing from the journal): accepted quests are started, set to their stage, and the current
        // objective is shown again. Quests that were never accepted are left alone (they only start from the Hunter's Totem).
        void JournalSync()
        {
            if (!QuestsOn()) {
                return;
            }
            for (std::int32_t i = 1; i <= 5; ++i) {
                const auto s = g_q.stage[i];
                auto*      q = QuestOf(i);
                if (s < 10 || s >= 100 || !q) {
                    continue;
                }
                // 0.53.5: accepted but not in the journal (not running, behind its stage, or the player does not hold its objective): shown again
                if (q->IsRunning() && q->GetCurrentStageID() >= s && (!HasObjective(i, s) || InJournal(q, s))) {
                    continue;
                }
                logger::info("Ledger: journal sync Q{} ({}): running {}, stage {} of {}, objective held {}", i, q->GetFormEditorID(), q->IsRunning(), q->GetCurrentStageID(), s,
                    InJournal(q, s));
                JournalShow(i, "load repair");
            }
        }

        // ---- placement helpers ----
        bool GroundAt(float a_x, float a_y, float a_nearZ, float& a_z)
        {
            auto* tes = RE::TES::GetSingleton();
            float h = 0.0f;
            if (tes && tes->GetLandHeight(RE::NiPoint3{ a_x, a_y, a_nearZ + 1500.0f }, h) && std::abs(h - a_nearZ) < 2500.0f) {
                a_z = h;
                return true;
            }
            return false;
        }
        RE::NiPoint3 Toward(const RE::NiPoint3& a_from, float a_angle, float a_dist) { return { a_from.x + a_dist * std::cos(a_angle), a_from.y + a_dist * std::sin(a_angle), a_from.z }; }
        float        RandAngle() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) * 2.0f * std::numbers::pi_v<float>; }
        RE::TESObjectREFR* PlaceAt(RE::TESBoundObject* a_base, const RE::NiPoint3& a_pos, bool a_persist)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !a_base) {
                return nullptr;
            }
            auto ref = player->PlaceObjectAtMe(a_base, a_persist);
            if (!ref) {
                return nullptr;
            }
            ref->SetPosition(a_pos);
            return ref.get();
        }
        void Unplace(RE::FormID& a_id)
        {
            if (auto* r = Ref(a_id); r && !r->IsDeleted()) {
                r->Disable();
                r->SetDelete(true);
            }
            a_id = 0;
        }
        void Calm(RE::Actor* a_actor)
        {
            if (auto* pf = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerFaction)) {
                a_actor->AddToFaction(pf, 0);
            }
            a_actor->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 0.0f);
            if (a_actor->IsHostileToActor(RE::PlayerCharacter::GetSingleton())) {
                a_actor->StopCombat();
            }
        }
        // 0.53.6 (Renzo, 7:10 and 7:20 PM: "make the pup essential also dont make anything hostile towards it", "make it so the pup isnt hostile"):
        // the camp wolf (pup and grown) is essential and protected, is not hostile itself, and whatever has it as a combat target is called off.
        // 0.53.11 (Renzo, Dec 16, 2:25 PM: "the wolf pup is attacking me again"): the cause was the EncWolf record itself. Its AI data has
        // Aggro Radius Behavior on (warn/attack 2000, attack 1500): an actor with it attacks any Neutral or Enemy that comes inside the attack
        // radius whatever its Aggression, and Aggression is already 0 on EncWolf, so 0.53.6's "Aggression 0" changed nothing. Only Cowardly
        // (0.53.6, Confidence 0: cowardly actors never fight) kept it from attacking, and 0.53.8 went back to Average so it would stop running
        // off. Aggro radius is a base-record setting, not an actor value, so a reference edit cannot turn it off. The camp wolf now has its own
        // record, HW_CampWolf (Hearthward.esp 0xC4F, an EncWolf copy): no aggro radius, Aggression 0, Confidence Foolhardy (never flees),
        // Helps Allies, essential, in PlayerFaction / DunPlayerAllyFaction (Ally of the player) / CreatureFriendFaction / PredatorFriendFaction,
        // in no wolf, predator or creature faction. A camp wolf from an older save (an EncWolf reference) is swapped for one at load.
        void KeepWolfNearCamp(RE::Actor* a_wolf);
        inline std::atomic<RE::FormID> g_campWolfId{ 0 };  // 0.53.8: the camp wolf, for the flee hook
        constexpr RE::FormID kPredatorFaction = 0x02E893, kBanditFaction = 0x01BCC0, kBanditFriendFaction = 0x044EF6, kPredatorFriendFaction = 0x0D263E,
                             kCreatureFriendFaction = 0x0D25A6, kPlayerFollowerFaction = 0x084D1B, kCreatureFaction = 0x000013,
                             kSprigganPredatorFaction = 0x03E093, kDunPlayerAllyFaction = 0x05A1A4, kCurrentFollowerFaction = 0x05C84E;
        constexpr RE::FormID kCampWolf = 0xC4F;  // 0.53.11: HW_CampWolf (esp/build_esp.py camp_wolf_subs)
        RE::TESNPC* CampWolfBase()
        {
            static bool warned = false;
            if (auto* n = Own<RE::TESNPC>(kCampWolf)) {
                return n;
            }
            if (!warned) {
                warned = true;
                logger::warn("Camp wolf: HW_CampWolf (Hearthward.esp 0xC4F) not found; the camp wolf falls back to EncWolf");
            }
            return f.encWolf;
        }
        // 0.53.12 (Renzo, Dec 16, 2:32 PM: "the camp wolf turns into an actual follower, with follow me lines, trade lines, and dismiss lines",
        // "you also get an option to name him"): once Orphans of the Pack is done the grown wolf is HW_CampWolfCompanion ("Hearthward -
        // Quests.esp" 0x901): HW_CampWolf on HW_CampWolfRace, a WolfRace copy that can be talked to (vanilla DogCompanionRace is the same kind
        // of copy of DogRace). Its lines are clones of the vanilla dog-companion INFOs (dismiss, trade, follow, wait, "I need you to do
        // something"), and "Follow me. I need your help." calls DialogueFollowerScript.SetAnimal, so it takes the vanilla animal follower slot:
        // follower frameworks see it, and Elsa or another follower can still come along. "I'm going to give you a name." opens a naming window
        // (SKSE Menu Framework); the name is saved in the co-save ('HWWN') and put back whenever Hearthward places or names the wolf. The pup
        // stays HW_CampWolf: it cannot be talked to and is fed by activating it, as before. Without Hearthward - Quests.esp the companion is
        // the 0.53.7 one (activate it, or the Hearthward page, to have it walk with you or stay).
        constexpr RE::FormID kWolfMateRace = 0x900, kWolfMateNPC = 0x901, kWolfNamedGlob = 0x906,
                             kWolfInfoRecruit = 0x910, kWolfInfoRefuse = 0x911, kWolfInfoDismiss = 0x912,
                             kWolfInfoFollow = 0x914, kWolfInfoWait = 0x915, kWolfInfoName = 0x917;
        constexpr RE::FormID kElsaInfoDismiss = 0x818, kElsaInfoRecruit = 0x890, kElsaInfoCampTrade = 0x892;
        inline clock::time_point g_elsaHomeAt{};
        inline bool              g_elsaTradePending = false;
        constexpr RE::FormID kDialogueFollowerQuest = 0x0750BA;  // DialogueFollower (DialogueFollowerScript: SetAnimal, DismissAnimal)
        inline clock::time_point g_wolfMateCallAt{};          // our last SetAnimal / DismissAnimal: the faction sync waits a few seconds after it
        inline clock::time_point g_wolfHomeAt{};              // a dismissed wolf away from the camp goes home (disabled; back at its den when you are)
        inline bool              g_wolfNamePending = false;   // the naming line was said: the window opens once the dialogue has closed
        RE::TESForm* QuestsForm(RE::FormID a_local)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? ::HW::Integrations::LookupForm(dh, a_local, kQuestsPlugin) : nullptr;
        }
        void SyncWolfNamedGlob()
        {
            if (auto* g = QuestsForm(kWolfNamedGlob); g && g->As<RE::TESGlobal>()) {
                g->As<RE::TESGlobal>()->value = g_hunter.wolfName.empty() ? 0.0f : 1.0f;
            }
        }
        RE::TESNPC* WolfMateBase()
        {
            auto* f2 = QuestsForm(kWolfMateNPC);
            return f2 ? f2->As<RE::TESNPC>() : nullptr;
        }
        bool        WolfMateStage() { return g_q.stage[1] >= 100 && WolfMateBase() != nullptr; }
        RE::TESNPC* WantedWolfBase() { return WolfMateStage() ? WolfMateBase() : CampWolfBase(); }  // the pup and the grown wolf before the reward: HW_CampWolf
        bool        IsWolfMate(RE::Actor* a_wolf) { return a_wolf && WolfMateBase() && a_wolf->GetActorBase() == WolfMateBase(); }
        bool        InFollowerFaction(RE::Actor* a_actor)
        {
            auto* cf = RE::TESForm::LookupByID<RE::TESFaction>(kCurrentFollowerFaction);
            return a_actor && cf && a_actor->IsInFaction(cf) && a_actor->GetFactionRank(cf, false) >= 0;
        }
        std::string WolfDisplayName()
        {
            if (g_q.stage[1] < 50) {
                return "Wolf Pup";
            }
            return g_hunter.wolfName.empty() ? std::string("Camp Wolf") : WolfNameMath::Normalize(g_hunter.wolfName);
        }
        bool CallFollowerScript(const char* a_fn, RE::Actor* a_arg)
        {
            auto*      q = RE::TESForm::LookupByID<RE::TESQuest>(kDialogueFollowerQuest);
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto*      policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            const auto handle = q && policy ? policy->GetHandleForObject(q->GetFormType(), q) : 0;
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* args = a_arg ? RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(a_arg)) : RE::MakeFunctionArguments();
            return vm->DispatchMethodCall(handle, "DialogueFollowerScript"sv, a_fn, args, cb);
        }
        void WolfJoin(RE::Actor* a_wolf)
        {
            if (!a_wolf) {
                return;
            }
            g_hunter.wolfFollow = 1;
            g_wolfMateCallAt = clock::now();
            g_wolfHomeAt = {};
            if (a_wolf->IsDisabled()) {
                a_wolf->Enable(false);
            }
            if (CallFollowerScript("SetAnimal", a_wolf)) {
                logger::info("Camp wolf: {:08X} follows you (DialogueFollowerScript.SetAnimal, the animal follower slot)", a_wolf->GetFormID());
            } else {
                a_wolf->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
                logger::warn("Camp wolf: DialogueFollowerScript.SetAnimal could not be called; {:08X} walks with you as a teammate only", a_wolf->GetFormID());
            }
        }
        void WolfLeave(RE::Actor* a_wolf)
        {
            g_hunter.wolfFollow = 0;
            g_wolfMateCallAt = clock::now();
            g_wolfHomeAt = clock::now() + 8s;
            if (!a_wolf) {
                return;
            }
            if (InFollowerFaction(a_wolf) && CallFollowerScript("DismissAnimal", nullptr)) {
                logger::info("Camp wolf: {:08X} dismissed (DialogueFollowerScript.DismissAnimal)", a_wolf->GetFormID());
            }
            a_wolf->GetActorRuntimeData().boolBits.reset(RE::Actor::BOOL_BITS::kPlayerTeammate);
        }
        bool IsCampWolfBase(RE::Actor* a_wolf)
        {
            auto* base = WantedWolfBase();  // 0.53.12: the companion record once the reward is earned
            return !base || base == f.encWolf || (a_wolf && a_wolf->GetActorBase() == base);
        }
        // An older save's camp wolf (placed from EncWolf, with its aggro radius) is replaced, where it stands, by a HW_CampWolf reference.
        RE::Actor* SwapToCampWolf(RE::Actor* a_old)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* base = WantedWolfBase();
            if (!a_old || !player || IsCampWolfBase(a_old) || !a_old->Is3DLoaded()) {
                return a_old;
            }
            auto ref = player->PlaceObjectAtMe(base, true);
            auto* w = ref ? ref->As<RE::Actor>() : nullptr;
            if (!w) {
                return a_old;
            }
            const auto oldId = a_old->GetFormID();
            const bool mate = a_old->IsPlayerTeammate();
            const std::string name = a_old->GetDisplayFullName() ? a_old->GetDisplayFullName() : "";
            w->SetPosition(a_old->GetPosition(), true);
            w->SetScale(a_old->GetScale());
            if (g_q.stage[1] >= 10) {
                w->SetDisplayName(WolfDisplayName(), true);  // 0.53.12: its name, if you gave it one
            } else if (!name.empty()) {
                w->SetDisplayName(name, true);
            }
            if (mate && !IsWolfMate(w)) {
                w->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
            }
            a_old->StopCombat();
            RE::FormID oid = oldId;
            Unplace(oid);
            g_hunter.wolfRef = w->GetFormID();
            g_campWolfId = w->GetFormID();
            if (g_q.stage[1] >= 10) {
                Alias(1, 0, w);
            }
            logger::info("Camp wolf: {:08X} replaced by {:08X} ({})", oldId, w->GetFormID(),
                IsWolfMate(w) ? "HW_CampWolfCompanion: the companion you can talk to" : "HW_CampWolf: no aggro radius, essential");
            if (IsWolfMate(w) && g_hunter.wolfFollow) {
                WolfJoin(w);  // 0.53.12: a wolf that was walking with you is now a real follower
            }
            return w;
        }
        bool FightsUs(RE::Actor* a_wolf, RE::Actor* a_target)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!a_target) {
                return false;
            }
            if (a_target == player || a_target->IsPlayerTeammate()) {
                return true;
            }
            if (auto* cf = RE::TESForm::LookupByID<RE::TESFaction>(kCurrentFollowerFaction); cf && a_target->IsInFaction(cf)) {
                return true;
            }
            return false;
        }
        void GuardPup(RE::Actor* a_pup, bool a_scan)
        {
            if (!a_pup || a_pup->IsDeleted() || a_pup->IsDead(false)) {
                return;
            }
            if (!IsCampWolfBase(a_pup)) {
                a_pup = SwapToCampWolf(a_pup);  // 0.53.11 (an EncWolf reference from an older save)
            }
            g_campWolfId = a_pup->GetFormID();
            static int s_logs = 0;  // 0.53.11: these lines printed every second in 0.53.10; now the first 20 of each run
            const bool log = s_logs < 20;
            auto& rt = a_pup->GetActorRuntimeData();
            if (!rt.boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential) || !rt.boolFlags.all(RE::Actor::BOOL_FLAGS::kProtected)) {
                rt.boolFlags.set(RE::Actor::BOOL_FLAGS::kEssential, RE::Actor::BOOL_FLAGS::kProtected);
                if (log) {
                    ++s_logs;
                    logger::info("Pup: {:08X} is essential and protected (the flags were off; base {})", a_pup->GetFormID(), IsCampWolfBase(a_pup) ? "HW_CampWolf" : "EncWolf");
                }
            }
            if (rt.boolFlags.any(RE::Actor::BOOL_FLAGS::kAngryWithPlayer, RE::Actor::BOOL_FLAGS::kAttackOnSight)) {
                rt.boolFlags.reset(RE::Actor::BOOL_FLAGS::kAngryWithPlayer, RE::Actor::BOOL_FLAGS::kAttackOnSight);
                if (log) {
                    ++s_logs;
                    logger::info("Pup: {:08X} was angry with you / attack-on-sight; cleared", a_pup->GetFormID());
                }
            }
            int added = 0, removed = 0;
            for (const auto id : { kPlayerFaction, kDunPlayerAllyFaction, kCreatureFriendFaction, kPredatorFriendFaction }) {
                if (auto* fa = RE::TESForm::LookupByID<RE::TESFaction>(id); fa && !a_pup->IsInFaction(fa)) {
                    a_pup->AddToFaction(fa, 0);
                    ++added;
                }
            }
            for (const auto id : { kWolfFaction, kPredatorFaction, kBanditFaction, kCreatureFaction, kSprigganPredatorFaction }) {
                if (auto* fa = RE::TESForm::LookupByID<RE::TESFaction>(id); fa && a_pup->IsInFaction(fa)) {
                    Native(a_pup, "Actor", "RemoveFromFaction", fa);
                    ++removed;
                }
            }
            if (g_hunter.wolfFollow && g_q.stage[1] >= 100 && !a_pup->IsPlayerTeammate() && !IsWolfMate(a_pup)) {  // 0.53.7 (0.53.12: a talkable wolf is the follower alias's)
                a_pup->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
            }
            if (added || removed) {
                logger::info("Pup: {:08X} joined {} friend/ally faction(s), left {} wolf/predator/creature/bandit faction(s)", a_pup->GetFormID(), added, removed);
            }
            {
                static RE::FormID s_ranked = 0;  // once per reference and run: the player is its Ally (relationship rank 3)
                if (s_ranked != a_pup->GetFormID()) {
                    s_ranked = a_pup->GetFormID();
                    Native(a_pup, "Actor", "SetRelationshipRank", static_cast<RE::Actor*>(RE::PlayerCharacter::GetSingleton()), static_cast<std::int32_t>(3));
                }
            }
            auto* av = a_pup->AsActorValueOwner();
            // 0.53.8 (Renzo, Dec 16, 10:08 AM: "the wolf keeps running away from the camp, keep him near"): not Cowardly. 0.53.11: Foolhardy (4,
            // never flees), as on HW_CampWolf; with no aggro radius and Aggression 0 it never starts a fight. A Calm or Frenzy effect on it
            // changes these for a while; they are put back once a second.
            if (av->GetActorValue(RE::ActorValue::kAggression) != 0.0f || av->GetActorValue(RE::ActorValue::kConfidence) != 4.0f) {
                av->SetActorValue(RE::ActorValue::kAggression, 0.0f);  // Unaggressive
                av->SetActorValue(RE::ActorValue::kConfidence, 4.0f);  // Foolhardy: never flees
                if (log) {
                    ++s_logs;
                    logger::info("Pup: {:08X} aggression 0 (unaggressive), confidence 4 (foolhardy, never flees)", a_pup->GetFormID());
                }
            }
            {
                // 0.55.9: refresh camp wolf 3D once per loaded ref when ADogsLife.esp is present so already-equipped dog armor renders
                static RE::FormID s_wolf3dRef{ 0 };
                if (a_pup->Get3D() && s_wolf3dRef != a_pup->GetFormID()) {
                    if (auto* dh = RE::TESDataHandler::GetSingleton(); dh && ::HW::Integrations::LookupModByName(dh, "ADogsLife.esp")) {
                        s_wolf3dRef = a_pup->GetFormID();
                        a_pup->Update3DModel();
                        logger::info("Camp wolf: refreshed 3D model on {:08X} for ADogsLife gear display", a_pup->GetFormID());
                    }
                }
            }
            KeepWolfNearCamp(a_pup);
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto  tgtPtr = rt.currentCombatTarget.get();
            auto* tgt = tgtPtr.get();
            // a fight with a wild animal or a bandit is left alone (it defends itself and you); one with you or a follower is stopped
            if (a_pup->IsInCombat() && (FightsUs(a_pup, tgt) || (player && a_pup->IsHostileToActor(player)))) {
                a_pup->StopCombat();
                static int s_fights = 0;
                if (s_fights++ < 20 || s_fights % 60 == 0) {
                    logger::info("Pup: {:08X} was in combat with {} {:08X} ({} time(s) this run); stopped", a_pup->GetFormID(), tgt ? tgt->GetDisplayFullName() : "nobody",
                        tgt ? tgt->GetFormID() : 0, s_fights);
                }
            }
            if (!a_scan) {
                return;
            }
            const auto self = a_pup->GetHandle();
            int        called = 0;
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (a && a != a_pup && !a->IsDead(false) && a->GetActorRuntimeData().currentCombatTarget == self && FightsUs(a_pup, a)) {
                        a->StopCombat();  // a follower after the camp wolf
                        ++called;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            if (called) {
                logger::info("Pup: {} of your follower(s) called off the pup", called);
            }
        }
        // 0.52.0: the Ledger runs at the Hunter's Camp if one stands (older saves), else at your camp (every site's basic camp)
        std::int32_t LKind() { return g_camps[kHunter].active ? kHunter : kNeutral; }
        RE::NiPoint3 CampPoint(float a_x, float a_y)
        {
            const auto  k = LKind();
            const auto& c = g_camps[k];
            if (k == kNeutral) {  // the basic camp's own spots: clear of the shelter, the chest, the bench and the Trophy Rack
                const bool left = a_x < 0.0f;
                a_x = left ? -230.0f : 260.0f;
                a_y = left ? 250.0f : -170.0f;
            }
            auto p = Local(c.center, c.heading, a_x, a_y);
            p.z = c.groundZ + 2.0f + (k == kNeutral ? Arrange::FoundationLift(Arrange::OwnerId('C', "4")) : 0.0f);
            return p;
        }
        RE::TESObjectREFR* CampRef(RE::TESBoundObject* a_base) { return a_base ? Ref(PieceRef(kHunter, a_base->GetFormID())) : nullptr; }
        bool PlayerAtCamp(RE::PlayerCharacter* a_player, float a_extra = 0.0f)
        {
            const auto  k = LKind();
            const auto& c = g_camps[k];
            const auto  ws = PlaceOf(a_player);
            return c.active && ws && ws->GetFormID() == c.worldspace && Dist2D(a_player->GetPosition(), c.center) < kDefs[k].clearRadius + a_extra;
        }
        bool HasFood(RE::PlayerCharacter* a_player, RE::TESBoundObject*& a_food)
        {
            a_food = nullptr;
            if (f.jerky && CountItem(a_player, f.jerky) > 0) {
                a_food = f.jerky;
                return true;
            }
            auto inv = a_player->GetInventory([](RE::TESBoundObject& a_obj) { return IsRawMeat(&a_obj); });
            for (const auto& [obj, data] : inv) {
                if (data.first > 0) {
                    a_food = obj;
                    return true;
                }
            }
            return false;
        }

        // ---- Q1 Orphans of the Pack ----
        float PupDistance() { return (g_q.pupFeeds <= 0 ? 25.0f : g_q.pupFeeds == 1 ? 15.0f : 8.0f) * kUnitsPerM; }  // 0.53.1: was 50/25/10 m
        // 0.54.0: Soft runtime integration with A Dog's Life (ADogsLife.esp) — zero hard master.
        // Registers Hearthward's wolf companion base/race/voice into A Dog's Life's official extension lists
        // (ADLFormAdditionalDogs, ADLFormDogTypes, ADLFormExtraVoices, ADLFormRaces, ADLKeywordDogCompanion).
        // Only grants the vanilla recruit faction (0x0009A7B2) & affinity once Orphans of the Pack reaches stage >= 100
        // so A Dog's Life never interferes with early quest phases.
        void SettleWolf(bool a_follow);
        bool IsManagedByADogsLife(RE::Actor* a_wolf)
        {
            if (!a_wolf) {
                return false;
            }
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh || !::HW::Integrations::LookupModByName(dh, "ADogsLife.esp")) {
                return false;
            }
            auto* curFac = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, 0x00AA16u, "ADogsLife.esp");  // ADLCurrentDogFaction
            return curFac && a_wolf->IsInFaction(curFac);
        }
        void SyncWolfWithADogsLife(RE::Actor* a_wolf)
        {
            static bool listsWired = false;
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh || !::HW::Integrations::LookupModByName(dh, "ADogsLife.esp")) {
                return;
            }
            auto* addDogs = ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, 0x149AB1u, "ADogsLife.esp");   // ADLFormAdditionalDogs
            auto* dogTypes = ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, 0x130594u, "ADogsLife.esp");  // ADLFormDogTypes
            auto* extraVoices = ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, 0x1D7741u, "ADogsLife.esp"); // ADLFormExtraVoices
            auto* adlRaces = ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, 0x19AAFCu, "ADogsLife.esp");  // ADLFormRaces
            auto* dogKw = ::HW::Integrations::LookupForm<RE::BGSKeyword>(dh, 0x158DB2u, "ADogsLife.esp");      // ADLKeywordDogCompanion
            if (!listsWired) {
                listsWired = true;
                auto addUnique = [](RE::BGSListForm* list, RE::TESForm* form) {
                    if (!list || !form) {
                        return;
                    }
                    if (!list->HasForm(form)) {
                        list->AddForm(form);
                    }
                };
                for (auto* base : { a_wolf ? a_wolf->GetActorBase() : nullptr, WolfMateBase() }) {
                    if (!base) {
                        continue;
                    }
                    addUnique(addDogs, base);
                    addUnique(dogTypes, base);
                    if (auto* vt = base->voiceType) {
                        addUnique(extraVoices, vt);
                    }
                    if (auto* rc = base->race) {
                        addUnique(adlRaces, rc);
                    }
                    if (dogKw) {
                        base->AddKeyword(dogKw);
                    }
                }
                logger::info("Camp wolf: registered with A Dog's Life extension lists (ADogsLife.esp)");
            }
            if (a_wolf) {
                // 0.55.8: Horse & faction peace runs unconditionally in EnsureWolfHorsePeace() below
                if (g_q.stage[1] >= 100) {
                    if (auto* recruitFac = RE::TESForm::LookupByID<RE::TESFaction>(0x0009A7B2u)) {
                        if (!a_wolf->IsInFaction(recruitFac)) {
                            a_wolf->AddToFaction(recruitFac, 0);
                        }
                    }
                    if (auto* rel = RE::BGSRelationship::GetRelationship(a_wolf->GetActorBase(), RE::PlayerCharacter::GetSingleton()->GetActorBase())) {
                        if (rel->level.get() < RE::BGSRelationship::RELATIONSHIP_LEVEL::kConfidant) {
                            rel->level = RE::BGSRelationship::RELATIONSHIP_LEVEL::kConfidant;
                        }
                    }
                }
            }
        }
        // 0.55.8: Unconditional mutual peace between the camp wolf and all horses (vanilla + A Horse's Life .esl/.esp).
        // Strips hostile predator/wolf factions from both base and live instance, allies with horse factions, and aborts
        // combat in BOTH directions (wolf -> horse AND horse -> wolf).
        bool IsHorseActor(RE::Actor* a_act)
        {
            if (!a_act) {
                return false;
            }
            if (const auto* horseKw = RE::TESForm::LookupByID<RE::BGSKeyword>(0x00026110u); horseKw && a_act->HasKeyword(horseKw)) {
                return true;
            }
            for (const RE::FormID fid : { 0x00028E9Fu, 0x00068D78u }) {  // HorseFaction, PlayerHorseFaction
                if (const auto* fac = RE::TESForm::LookupByID<RE::TESFaction>(fid); fac && a_act->IsInFaction(fac)) {
                    return true;
                }
            }
            if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                for (const char* plug : { "AHorsesLife.esl", "AHorsesLife.esp" }) {
                    if (::HW::Integrations::LookupModByName(dh, plug)) {
                        for (const RE::FormID lid : { 0x000007u, 0x000072u, 0x000008u }) {  // AHLCurrentHorses, AHLWildHorse, AHLPotentialHorses
                            if (const auto* fac = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, lid, plug); fac && a_act->IsInFaction(fac)) {
                                return true;
                            }
                        }
                    }
                }
            }
            return false;
        }
        void EnsureWolfHorsePeace(RE::Actor* a_wolf)
        {
            if (!a_wolf) {
                return;
            }
            a_wolf->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAggression, 0.0f);  // Unaggressive
            a_wolf->AsActorValueOwner()->SetActorValue(RE::ActorValue::kAssistance, 1.0f);  // Helps Allies
            // Remove hostile predator/wolf/creature factions on BOTH base and live actor instance
            constexpr std::array<RE::FormID, 4> kHostileFacs{ 0x00028E9Bu, 0x00043599u, 0x0003E691u, 0x00000013u };
            if (auto* avBase = a_wolf->GetActorBase()) {
                for (auto& rank : avBase->factions) {
                    if (rank.faction && std::ranges::find(kHostileFacs, rank.faction->GetFormID()) != kHostileFacs.end()) {
                        rank.rank = -1;
                    }
                }
            }
            for (const RE::FormID fid : kHostileFacs) {
                if (auto* fac = RE::TESForm::LookupByID<RE::TESFaction>(fid); fac && a_wolf->IsInFaction(fac)) {
                    a_wolf->AddToFaction(fac, -1);
                }
            }
            // Add friendly + horse factions (vanilla + A Horse's Life .esl/.esp)
            for (const RE::FormID fid : { 0x00000DB1u, 0x0005A1A4u, 0x00028E9Fu, 0x00068D78u, 0x000D25A6u, 0x000D263Eu }) {
                if (auto* fac = RE::TESForm::LookupByID<RE::TESFaction>(fid); fac && !a_wolf->IsInFaction(fac)) {
                    a_wolf->AddToFaction(fac, 0);
                }
            }
            if (auto* dh = RE::TESDataHandler::GetSingleton()) {
                for (const char* plug : { "AHorsesLife.esl", "AHorsesLife.esp" }) {
                    if (::HW::Integrations::LookupModByName(dh, plug)) {
                        for (const RE::FormID lid : { 0x000007u, 0x000072u, 0x0001E6u, 0x000069u, 0x00000Bu, 0x000008u }) {
                            if (auto* fac = ::HW::Integrations::LookupForm<RE::TESFaction>(dh, lid, plug); fac && !a_wolf->IsInFaction(fac)) {
                                a_wolf->AddToFaction(fac, 0);
                            }
                        }
                    }
                }
            }
            // Abort combat: wolf -> horse
            if (a_wolf->IsInCombat()) {
                if (auto tgt = a_wolf->GetActorRuntimeData().currentCombatTarget.get(); tgt && IsHorseActor(tgt.get())) {
                    a_wolf->StopCombat();
                    a_wolf->GetActorRuntimeData().currentCombatTarget.reset();
                    tgt->StopCombat();
                    tgt->GetActorRuntimeData().currentCombatTarget.reset();
                }
            }
            // Abort combat: horse -> wolf (scan nearby high-process actors)
            if (auto* pl = RE::ProcessLists::GetSingleton()) {
                const auto wp = a_wolf->GetPosition();
                for (const auto& h : pl->highActorHandles) {
                    auto act = h.get();
                    if (!act || act.get() == a_wolf || act->IsDead() || act->GetPosition().GetDistance(wp) > 3000.0f) {
                        continue;
                    }
                    if (!IsHorseActor(act.get())) {
                        continue;
                    }
                    if (act->IsInCombat()) {
                        if (auto tgt = act->GetActorRuntimeData().currentCombatTarget.get(); tgt && tgt.get() == a_wolf) {
                            act->StopCombat();
                            act->GetActorRuntimeData().currentCombatTarget.reset();
                            a_wolf->StopCombat();
                            a_wolf->GetActorRuntimeData().currentCombatTarget.reset();
                            static int s_horseStopLog = 0;
                            if (s_horseStopLog++ < 15) {
                                logger::info("Camp wolf: stopped horse {:08X} from attacking camp wolf {:08X}", act->GetFormID(), a_wolf->GetFormID());
                            }
                        }
                    }
                }
            }
        }
        // 0.55.8: keep the camp wolf genuinely idle on the Dog bed once placed (BOOL_FLAGS::kMovementBlocked halts Skyrim's wander/sandbox AI),
        // or at its camp hearth/tree-line spot. Un-restrains only when actively following the player away from camp.
        constexpr float kWolfLeash = 60.0f;
        constexpr float kWolfBedLeash = 18.0f;
        void KeepWolfNearCamp(RE::Actor* a_wolf)
        {
            auto& c = g_camps[LKind()];
            if (!a_wolf || !c.active || g_q.stage[1] < 10 || !a_wolf->Is3DLoaded()) {
                return;
            }
            SyncWolfWithADogsLife(a_wolf);
            EnsureWolfHorsePeace(a_wolf);
            if (g_q.stage[1] == 50) {
                SettleWolf(false);  // 0.54.0: auto-complete saves stuck at legacy follow-vs-stay stage 50
                return;
            }
            RE::NiPoint3 bedPos;
            const bool   hasBed = g_q.stage[1] >= 20 && Arrange::DogBedPos(bedPos);
            auto*        player = RE::PlayerCharacter::GetSingleton();
            const bool   playerAwayFromCamp = player && c.center.GetDistance(player->GetPosition()) > 1200.0f;
            if (g_hunter.wolfFollow || (g_q.stage[1] >= 100 && IsManagedByADogsLife(a_wolf) && (!hasBed || playerAwayFromCamp))) {
                if (a_wolf->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kMovementBlocked)) {
                    a_wolf->GetActorRuntimeData().boolFlags.reset(RE::Actor::BOOL_FLAGS::kMovementBlocked);
                }
                if (a_wolf->AsActorValueOwner()->GetActorValue(RE::ActorValue::kSpeedMult) < 50.0f) {
                    a_wolf->AsActorValueOwner()->SetActorValue(RE::ActorValue::kSpeedMult, 100.0f);
                }
                return;
            }
            RE::NiPoint3 home;
            if (g_q.stage[1] < 20) {  // stage 10: stationary near camp tree line
                const float a = c.heading + std::numbers::pi_v<float> * 0.5f;
                home = Toward(c.center, a + 0.4f * static_cast<float>(g_q.pupFeeds), PupDistance());
                if (!GroundAt(home.x, home.y, c.groundZ, home.z)) {
                    home.z = c.groundZ;
                }
            } else if (hasBed) {  // stage 20+: rest directly on the built Dog bed
                home = bedPos;
            } else {
                home = CampPoint(-135.0f, 165.0f);
            }
            const auto p = a_wolf->GetPosition();
            if (a_wolf->GetParentCell() && a_wolf->GetParentCell()->IsInteriorCell() && c.center.GetDistance(p) > 20000.0f) {
                return;
            }
            if (a_wolf->IsInCombat()) {
                a_wolf->StopCombat();
                a_wolf->GetActorRuntimeData().currentCombatTarget.reset();
            }
            const float leash = hasBed ? kWolfBedLeash : kWolfLeash;
            const float d = Dist2D(p, home);
            if (d > leash) {
                a_wolf->SetPosition(home, true);
                const float face = std::atan2(c.center.x - home.x, c.center.y - home.y);
                a_wolf->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, face });
                static int logged = 0;
                if (logged++ < 20) {
                    logger::info("Camp wolf: {:08X} seated idle on {} ({:.0f} u from spot)", a_wolf->GetFormID(), hasBed ? "Dog bed" : "camp spot", d);
                }
            }
            a_wolf->StopMoving(0.0f);
            if (!a_wolf->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kMovementBlocked)) {
                a_wolf->GetActorRuntimeData().boolFlags.set(RE::Actor::BOOL_FLAGS::kMovementBlocked);
            }
        }
        float WolfScale()
        {
            const auto s = g_q.stage[1];
            if (s >= 100 || s >= 50) {
                return 1.0f;
            }
            if (s >= 40) {
                return 0.45f + 0.55f * static_cast<float>(g_q.growFeeds) / 5.0f;
            }
            return 0.45f;
        }
        void PlaceQuestWolf()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto& c = g_camps[LKind()];
            if (!player || !c.active || !CampWolfBase() || g_q.stage[1] < 10) {
                return;
            }
            auto* w = LiveActor(g_hunter.wolfRef);
            if (w && !IsCampWolfBase(w)) {  // 0.53.11: an EncWolf camp wolf from an older save
                const auto follow = g_hunter.wolfFollow;
                auto* nw = SwapToCampWolf(w);
                if (nw == w) {  // not loaded: placed fresh below
                    RE::FormID oid = g_hunter.wolfRef;
                    Unplace(oid);
                    g_hunter.wolfRef = 0;
                    w = nullptr;
                } else {
                    w = nw;
                }
                g_hunter.wolfFollow = follow;
            }
            RE::NiPoint3 pos;
            if (g_q.stage[1] < 20) {  // still wary: at the tree line, closer every day it is fed
                const float a = c.heading + std::numbers::pi_v<float> * 0.5f;  // behind the camp
                pos = Toward(c.center, a + 0.4f * static_cast<float>(g_q.pupFeeds), PupDistance());
                if (!GroundAt(pos.x, pos.y, c.groundZ, pos.z)) {
                    pos.z = c.groundZ;
                }
            } else if (!Arrange::DogBedPos(pos)) {
                pos = CampPoint(-120.0f, 200.0f);  // the den (or Dog bed once built)
            }
            if (!w) {
                auto ref = player->PlaceObjectAtMe(CampWolfBase(), true);  // 0.53.11: HW_CampWolf, not EncWolf
                w = ref ? ref->As<RE::Actor>() : nullptr;
                if (!w) {
                    return;
                }
                g_hunter.wolfRef = w->GetFormID();
                g_hunter.wolfFollow = 0;
            } else if (!g_hunter.wolfFollow) {
                w->MoveTo(player);
            }
            if (!g_hunter.wolfFollow) {
                w->SetPosition(pos, true);
            }
            w->Enable(false);
            w->SetScale(WolfScale());
            w->SetDisplayName(WolfDisplayName(), true);  // 0.53.12: the name you gave it, else Camp Wolf (Wolf Pup while young)
            Calm(w);
            GuardPup(w, false);
            g_hunter.wolfStage = g_q.stage[1] >= 100 ? 4 : g_q.stage[1] >= 40 ? 3 : g_q.stage[1] >= 20 ? 2 : 1;
            Alias(1, 0, w);
            const auto wp = w->GetPosition();
            auto*      q1 = QuestOf(1);
            logger::info("Ledger: quest wolf {:08X} at ({:.0f},{:.0f},{:.0f}), {:.0f} from the camp centre, {:.0f} from you; stage {}, scale {:.2f}, quest running {}",
                w->GetFormID(), wp.x, wp.y, wp.z, Dist2D(wp, c.center), Dist2D(wp, player->GetPosition()), g_q.stage[1], WolfScale(), q1 && q1->IsRunning());
        }
        // 0.53.13: each stage completion is a named function, so the debug stage stepper runs exactly what play runs
        void PupTrustWon()
        {
            Notify("The pup creeps into camp and eats from your hand. Sleep at camp with it close by.");
            Advance(1, 30);  // 0.52.0: no wolf den needed (stage 20 is skipped)
        }
        void WolfGrown()
        {
            Notify("The wolf is fully grown and belongs to your pack.");
            SettleWolf(false);
        }
        void FeedWolf()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* w = LiveActor(g_hunter.wolfRef);
            const auto s = g_q.stage[1];
            if (!player || !w || !(s == 10 || s == 40)) {
                Notify("There's no hungry wolf at the camp.");
                return;
            }
            const auto today = DayNow();
            if (g_q.lastFeedDay == today) {
                Notify("The wolf has eaten today. Come back tomorrow.");
                return;
            }
            RE::TESBoundObject* food = nullptr;
            if (!HasFood(player, food)) {
                Notify("You need raw meat or Hunter's Jerky to feed the wolf.");
                return;
            }
            player->RemoveItem(food, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            g_q.lastFeedDay = today;
            if (s == 10) {
                ++g_q.pupFeeds;
                ShowCount(1, kLQPup, std::min(g_q.pupFeeds, 3), 10);
                if (g_q.pupFeeds >= 3) {
                    PupTrustWon();
                } else {
                    Notify(std::format("You leave {} for the pup. It comes a little closer ({}/3 days).", food->GetName(), g_q.pupFeeds));
                }
            } else {
                ++g_q.growFeeds;
                ShowCount(1, kLQGrow, std::min(g_q.growFeeds, 5), 40);
                if (g_q.growFeeds >= 5) {
                    WolfGrown();
                } else {
                    Notify(std::format("The young wolf eats and grows ({}/5 days).", g_q.growFeeds));
                }
            }
            PlaceQuestWolf();
        }
        // 0.53.7: the companion toggle after the quest (the Hearthward page and the wolf's actions)
        void SetWolfFollow(bool a_follow)
        {
            if (auto* mw = LiveActor(g_hunter.wolfRef); mw && IsWolfMate(mw)) {  // 0.53.12: the real follower
                if (a_follow) {
                    WolfJoin(mw);
                    if (auto* pl = RE::PlayerCharacter::GetSingleton(); pl && !mw->Is3DLoaded()) {
                        mw->MoveTo(pl);  // from the Hearthward page while he is far away: he comes to you
                    }
                } else {
                    WolfLeave(mw);
                }
                PublishLedger();
                Notify(a_follow ? "The wolf walks with you." : "The wolf heads back to camp.");
                return;
            }
            g_hunter.wolfFollow = a_follow ? 1 : 0;
            if (auto* w = LiveActor(g_hunter.wolfRef)) {
                if (a_follow) {
                    w->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
                } else {
                    w->GetActorRuntimeData().boolBits.reset(RE::Actor::BOOL_BITS::kPlayerTeammate);
                }
                GuardPup(w, false);
            }
            logger::info("Ledger: the camp wolf {}", a_follow ? "walks with you" : "stays at camp");
            Notify(a_follow ? "The wolf walks with you." : "The wolf stays at camp.");
        }
        void SettleWolf(bool a_follow)
        {
            g_hunter.wolfFollow = a_follow ? 1 : 0;  // 0.53.7: the grown wolf can always walk with you (part of the reward)
            if (auto* w = LiveActor(g_hunter.wolfRef)) {
                if (g_hunter.wolfFollow) {
                    w->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
                } else {
                    w->GetActorRuntimeData().boolBits.reset(RE::Actor::BOOL_BITS::kPlayerTeammate);
                }
            }
            g_q.packBond = 1;  // 0.52.0: "Orphans of the Pack earned" (Pack Bond's stats are gone; the camp wolf stays)
            Advance(1, 100);
            PlaceQuestWolf();  // 0.53.12: now the companion record (HW_CampWolfCompanion), when Hearthward - Quests.esp is installed
            if (auto* mw = LiveActor(g_hunter.wolfRef); mw && IsWolfMate(mw)) {
                if (a_follow && !InFollowerFaction(mw) && clock::now() - g_wolfMateCallAt > 2s) {  // not already joined by the swap
                    WolfJoin(mw);
                } else if (!a_follow) {
                    g_hunter.wolfFollow = 0;
                }
            }
            PublishLedger();
            SyncWolfWithADogsLife(LiveActor(g_hunter.wolfRef));
            Notify("The wolf is grown and bonded to your camp. Build a Dog bed for it to rest on, or talk to it with A Dog's Life for full companion commands.");
        }
        // 0.52.0: Pack Bond (+50 Health, +0.25 attack damage on the camp wolf while you were rested) is retired. A save that has it
        // applied right now takes it back once; the wolf itself stays.
        void PackBondUpkeep()
        {
            if (!g_q.wolfBuffed) {
                return;
            }
            if (auto* w = LiveActor(g_hunter.wolfRef)) {
                w->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kHealth, -50.0f);
                w->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kAttackDamageMult, -0.25f);
                logger::info("Ledger: Pack Bond retired; the camp wolf's +50 Health / +0.25 attack damage taken back");
            }
            g_q.wolfBuffed = 0;
        }

        // ---- Q2 Beast of the Hunt ----
        void PlanBeastTrail()
        {
            auto*       player = RE::PlayerCharacter::GetSingleton();
            const auto& c = g_camps[LKind()];
            auto*       ws = player ? player->GetWorldspace() : nullptr;
            if (!player || !ws) {
                return;
            }
            const auto  origin = c.active ? c.center : player->GetPosition();
            const float a = RandAngle();
            g_q.q2World = ws->GetFormID();
            g_q.q2Pos[0] = Toward(origin, a, 150.0f * kUnitsPerM);
            g_q.q2Pos[1] = Toward(g_q.q2Pos[0], a + 0.5f, 50.0f * kUnitsPerM);
            g_q.q2Pos[2] = Toward(g_q.q2Pos[1], a - 0.4f, 50.0f * kUnitsPerM);
            g_q.q2Pos[3] = Toward(g_q.q2Pos[2], a, 40.0f * kUnitsPerM);
            for (auto& p : g_q.q2Pos) {
                p.z = origin.z;
            }
        }
        void PlaceTree(std::int32_t a_i)
        {
            if (g_q.trees[a_i] && Ref(g_q.trees[a_i])) {
                return;
            }
            if (auto* t = PlaceAt(Own<RE::TESBoundObject>(kClawTree), g_q.q2Pos[a_i], true)) {
                g_q.trees[a_i] = t->GetFormID();
                Alias(2, static_cast<std::uint32_t>(a_i), t);
            }
        }
        void FoundTree(std::int32_t a_i)
        {
            static constexpr const char* kHint[3] = { "Deep claw marks, and grey hair caught in the bark. The trail goes on.",
                "Fresh marks, higher up. Greymantle is big.", "The bark is shredded. Its lair can't be far." };
            Notify(kHint[a_i]);
            Advance(2, static_cast<std::uint16_t>(30 + 10 * a_i));
            if (a_i < 2) {
                PlaceTree(a_i + 1);
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto  pos = g_q.q2Pos[3];
            if (player && !GroundAt(pos.x, pos.y, player->GetPosition().z, pos.z)) {
                pos.z = player->GetPosition().z;
            }
            if (auto* b = PlaceAt(Own<RE::TESBoundObject>(kGreymantle), pos, true)) {
                g_q.beast = b->GetFormID();
                g_q.beastBoosted = 0;
                Alias(2, 3, b);
            }
        }
        void BeastUpkeep(RE::PlayerCharacter* a_player)
        {
            const auto s = g_q.stage[2];
            if (s < 20 || s > 50) {
                return;
            }
            auto* ws = a_player->GetWorldspace();
            if (!ws || ws->GetFormID() != g_q.q2World) {
                return;
            }
            if (s < 50) {
                const auto i = static_cast<std::int32_t>((s - 20) / 10);
                PlaceTree(i);
                auto* t = Ref(g_q.trees[i]);
                if (!t) {
                    return;
                }
                const float d = Dist2D(a_player->GetPosition(), t->GetPosition());
                if (d < 80.0f * kUnitsPerM && !t->extraList.HasType(RE::ExtraDataType::kTextDisplayData)) {
                    float z = 0.0f;  // the cell is loaded now: put the stump on the ground
                    if (GroundAt(t->GetPositionX(), t->GetPositionY(), a_player->GetPositionZ(), z)) {
                        t->SetPosition(RE::NiPoint3{ t->GetPositionX(), t->GetPositionY(), z - 6.0f });
                    }
                    t->SetDisplayName("Claw-marked Stump", true);  // also marks "grounded"
                }
                if (d < 6.0f * kUnitsPerM) {
                    FoundTree(i);
                }
                return;
            }
            if (auto* b = LiveActor(g_q.beast); b && !g_q.beastBoosted && b->Is3DLoaded()) {
                auto*       av = b->AsActorValueOwner();
                const float base = av->GetBaseActorValue(RE::ActorValue::kHealth);
                av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kHealth, base * 2.0f);  // about 3x a wolf
                g_q.beastBoosted = 1;
                Notify("A huge grey wolf watches you from the brush.");
            }
        }

        // ---- Q3 The White Stag ----
        bool ClearDawn()
        {
            const float h = HourNow();
            auto*       sky = RE::Sky::GetSingleton();
            auto*       w = sky ? sky->currentWeather : nullptr;
            return h >= 5.0f && h < 8.0f && w && w->data.flags.any(RE::TESWeather::WeatherDataFlag::kPleasant);
        }
        void StagLeaves(const char* a_msg)
        {
            Unplace(g_q.stag);
            g_q.stalk = 0.0f;
            g_q.askedStag = false;
            if (a_msg) {
                Notify(a_msg);
            }
        }
        void MoveStagAway(RE::PlayerCharacter* a_player, RE::Actor* a_stag)
        {
            const auto  pp = a_player->GetPosition();
            const auto  sp = a_stag->GetPosition();
            const float a = std::atan2(sp.y - pp.y, sp.x - pp.x) + (static_cast<float>(std::rand() % 61) - 30.0f) * 0.0175f;
            auto        np = Toward(sp, a, 25.0f * kUnitsPerM);
            if (GroundAt(np.x, np.y, sp.z, np.z)) {
                a_stag->SetPosition(np, true);
            }
        }
        // the white stag appears at the first of these distances (m) from you that has ground under it (0.53.13: shared with the debug stepper)
        bool PlaceStagNear(RE::PlayerCharacter* a_player, std::initializer_list<float> a_meters)
        {
            for (const float m : a_meters) {
                auto p = Toward(a_player->GetPosition(), RandAngle(), m * kUnitsPerM);
                if (GroundAt(p.x, p.y, a_player->GetPositionZ(), p.z)) {
                    if (auto* r = PlaceAt(Own<RE::TESBoundObject>(kWhiteStag), p, true)) {
                        g_q.stag = r->GetFormID();
                        g_q.stagDay = DayNow();
                        g_q.stalk = 0.0f;
                        if (auto* a = r->As<RE::Actor>()) {
                            Calm(a);
                        }
                        Alias(3, 0, r);
                        Notify("At the edge of sight, something white moves between the trees.");
                        return true;
                    }
                    return false;
                }
            }
            return false;
        }
        void StagStalked()
        {
            Notify("The stag stops in a quiet glade.");
            Advance(3, 30);
        }
        void StagSpared()
        {
            g_q.stagReward = 1;
            StagLeaves("The white stag bounds into the trees. Record it on the Hunter's Totem for Stag's Blessing.");
            Advance(3, 100);
            PublishLedger();
        }
        void StagHuntChosen()
        {
            Notify("You raise your bow.");
            Advance(3, 40);
        }
        void OnStagChoice(std::uint8_t a_button);
        void StagUpkeep(RE::PlayerCharacter* a_player)
        {
            StagMarkerSync();  // 0.53.7: keeps the marker on the stag, or on the camp while it is away (also repairs an existing save)
            const auto s = g_q.stage[3];
            if (s < 10 || s >= 100) {
                return;
            }
            auto* stag = LiveActor(g_q.stag);
            if (!stag && g_q.stag) {
                g_q.stag = 0;
            }
            if (!stag) {
                // it comes back on a later clear dawn near camp (also after it bolted, slipped away or was lost in the glade)
                if (g_q.stagDay == DayNow() || !ClearDawn() || !PlayerAtCamp(a_player, 300.0f * kUnitsPerM) || a_player->GetParentCell() == nullptr ||
                    a_player->GetParentCell()->IsInteriorCell()) {
                    return;
                }
                PlaceStagNear(a_player, { 150.0f, 120.0f, 100.0f, 80.0f });
                return;
            }
            const float d = Dist2D(a_player->GetPosition(), stag->GetPosition());
            if (s == 10 && d < 50.0f * kUnitsPerM) {
                Advance(3, 20);
            }
            if (g_q.stage[3] == 20) {
                if (!ClearDawn() && HourNow() >= 8.0f) {
                    StagLeaves("The sun is up. The white stag has slipped away; look again another dawn.");
                    return;
                }
                if (d < 40.0f * kUnitsPerM) {
                    const bool sneaking = a_player->AsActorState()->IsSneaking();
                    const bool seen = stag->RequestDetectionLevel(a_player) > 0;
                    if (d < 20.0f * kUnitsPerM && (!sneaking || seen)) {
                        StagLeaves("The white stag bolts. It may return another dawn.");
                        return;
                    }
                    if (sneaking) {
                        const float before = g_q.stalk;
                        g_q.stalk += 1.0f;
                        if ((before < 20.0f && g_q.stalk >= 20.0f) || (before < 40.0f && g_q.stalk >= 40.0f)) {
                            MoveStagAway(a_player, stag);
                            Notify("The stag moves on, unhurried. Follow it.");
                        }
                        if (g_q.stalk >= 60.0f) {
                            StagStalked();
                        }
                    }
                }
                return;
            }
            if (g_q.stage[3] == 30 && d < 8.0f * kUnitsPerM && !g_q.askedStag && !RE::UI::GetSingleton()->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME)) {
                g_q.askedStag = true;
                RE::MessageBoxMenu::Create("The white stag lifts its head and looks at you.", OnStagChoice, 0, 4, 10, "Spare it", "Hunt it", "Not yet");
            } else if (g_q.stage[3] == 30 && d > 15.0f * kUnitsPerM) {
                g_q.askedStag = false;
            }
        }
        void OnStagChoice(std::uint8_t a_button)
        {
            if (a_button == 0) {
                QueueMain([] { StagSpared(); });
            } else if (a_button == 1) {
                QueueMain([] { StagHuntChosen(); });
            }
        }

        // ---- Q5 The Hunter's Apprentice ----
        void Shadow(bool a_on)
        {
            auto* a = LiveActor(g_q.apprentice);
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!a || !player || a_on == g_q.shadowing) {
                return;
            }
            g_q.shadowing = a_on;
            if (a_on) {
                Native(a, "Actor", "KeepOffsetFromActor", static_cast<RE::Actor*>(player), -120.0f, -180.0f, 0.0f, 0.0f, 0.0f, 0.0f, 300.0f, 150.0f);
            } else {
                Native(a, "Actor", "ClearKeepOffsetFromActor");
            }
        }
        RE::TESNPC* ElsaBase()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* f2 = dh ? ::HW::Integrations::LookupForm(dh, kElsaNPC, kQuestsPlugin) : nullptr;
            return f2 ? f2->As<RE::TESNPC>() : nullptr;
        }
        bool IsElsa(RE::Actor* a_actor) { return a_actor && ElsaBase() && a_actor->GetActorBase() == ElsaBase(); }
        // 0.52.0: once her lessons are done Elsa can be recruited through the vanilla follower framework (her own dialogue,
        // "Hearthward - Quests.esp"; recruit and dismiss call DialogueFollowerScript, so Nether's Follower Framework and similar mods see it)
        void ElsaFollowerReady(RE::Actor* a_elsa)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* potential = RE::TESForm::LookupByID<RE::TESFaction>(0x05C84D);
            if (!a_elsa || !player || !potential || !IsElsa(a_elsa)) {
                return;
            }
            if (!a_elsa->IsInFaction(potential)) {
                a_elsa->AddToFaction(potential, 0);
            }
            // marriageable once the apprenticeship is complete (vanilla PotentialMarriageFaction; the Amulet of Mara and the rest of the
            // courting flow are the vanilla INFOs' own conditions, cloned for her in Hearthward - Quests.esp)
            if (auto* marriage = RE::TESForm::LookupByID<RE::TESFaction>(0x019809); marriage && !a_elsa->IsInFaction(marriage)) {
                a_elsa->AddToFaction(marriage, 0);
            }
            Native(a_elsa, "Actor", "SetRelationshipRank", static_cast<RE::Actor*>(player), static_cast<std::int32_t>(3));
            a_elsa->SetDisplayName("Elsa Wolfsong", true);
            if (!g_q.elsaReady) {
                g_q.elsaReady = 1;
                logger::info("Ledger: Elsa Wolfsong {:08X} can be recruited", a_elsa->GetFormID());
            }
        }
        // a lesson line in her own voice (HW_ElsaLesson, the line picked by HW_ElsaLine)
        void ElsaSay(std::int32_t a_line)
        {
            auto* a = LiveActor(g_q.apprentice);
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* g = dh ? ::HW::Integrations::LookupForm(dh, kElsaLineGlob, kQuestsPlugin) : nullptr;
            auto* topic = dh ? ::HW::Integrations::LookupForm(dh, kElsaLineGlob + 1, kQuestsPlugin) : nullptr;
            if (!a || !IsElsa(a) || !g || !topic || !g->As<RE::TESGlobal>() || !a->Is3DLoaded()) {
                return;
            }
            g->As<RE::TESGlobal>()->value = static_cast<float>(a_line);
            Native(a, "ObjectReference", "Say", topic->As<RE::TESTopic>(), static_cast<RE::Actor*>(nullptr), false);
        }
        // 0.52.0 / 0.53.15: Elsa's recruit topic sits under HW_ElsaDialogue (bypasses DialogueFavorGeneric's VoicesFollowerAll quest filter)
        // and calls DialogueFollowerScript.SetFollower; her camp trade opens her inventory; dismiss schedules her return to camp when away.
        void ElsaTopicEnd(RE::FormID a_info, RE::Actor* a_speaker)
        {
            if (!a_speaker || !IsElsa(a_speaker)) {
                return;
            }
            auto id = [](RE::FormID a_local) {
                auto* f2 = QuestsForm(a_local);
                return f2 ? f2->GetFormID() : 0;
            };
            if (a_info == id(kElsaInfoRecruit)) {
                g_elsaHomeAt = {};
                if (a_speaker->IsDisabled()) {
                    a_speaker->Enable(false);
                }
                if (CallFollowerScript("SetFollower", a_speaker)) {
                    logger::info("Elsa Wolfsong: {:08X} follows you (DialogueFollowerScript.SetFollower)", a_speaker->GetFormID());
                } else {
                    a_speaker->GetActorRuntimeData().boolBits.set(RE::Actor::BOOL_BITS::kPlayerTeammate);
                    logger::warn("Elsa Wolfsong: SetFollower could not be called; {:08X} set as teammate", a_speaker->GetFormID());
                }
            } else if (a_info == id(kElsaInfoCampTrade)) {
                g_elsaTradePending = true;
                logger::info("Elsa Wolfsong: camp trade requested");
            } else if (a_info == id(kElsaInfoDismiss)) {
                g_elsaHomeAt = clock::now() + 8s;
                logger::info("Elsa Wolfsong: {:08X} dismissed; will return to camp if away", a_speaker->GetFormID());
            } else {
                logger::info("Elsa Wolfsong: line {:08X} finished", a_info);
            }
        }
        void PlaceApprentice()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !g_camps[LKind()].active || g_q.stage[5] < 10) {
                return;
            }
            auto* a = LiveActor(g_q.apprentice);
            if (a && ElsaBase() && !IsElsa(a)) {  // 0.52.0: an older save's nameless apprentice makes way for Elsa
                a->Disable();
                a->SetDelete(true);
                a = nullptr;
                g_q.apprentice = 0;
            }
            if (a && a->IsPlayerTeammate()) {
                return;  // she follows you: left where she is
            }
            if (!a) {
                auto* base = ElsaBase() ? ElsaBase() : RE::TESForm::LookupByID<RE::TESNPC>(kHunterNordF);
                auto  ref = base ? player->PlaceObjectAtMe(base, true) : nullptr;
                a = ref ? ref->As<RE::Actor>() : nullptr;
                if (!a) {
                    return;
                }
                g_q.apprentice = a->GetFormID();
                g_q.shadowing = false;
            } else {
                a->MoveTo(player);
            }
            a->SetPosition(CampPoint(-140.0f, 150.0f), true);
            a->Enable(false);
            if (!IsElsa(a)) {
                a->SetDisplayName(g_q.stage[5] >= 100 ? "Journeyman Hunter" : "Apprentice Hunter", true);
            }
            Calm(a);
            if (g_q.stage[5] >= 100) {
                ElsaFollowerReady(a);
            }
            Alias(5, 0, a);
            if (g_q.stage[5] == 20) {
                Shadow(true);
            }
        }
        void LoreUpkeep(RE::PlayerCharacter* a_player)
        {
            if (!LoreOn() || !g_camps[kHunter].active) {
                return;
            }
            auto* chest = CampRef(f.hunterChest);
            const auto today = DayNow();
            if (!chest || HourNow() < 6.0f || g_q.lastProvDay == today) {
                return;
            }
            g_q.lastProvDay = today;
            std::string what = "20 iron arrows";
            if (auto* arrows = BoundID(kIronArrow)) {
                chest->AddObjectToContainer(arrows, nullptr, 20, nullptr);
            }
            if (Rested() && f.jerky) {
                chest->AddObjectToContainer(f.jerky, nullptr, 2, nullptr);
                what += " and Hunter's Provisions";
            }
            // 0.53.0: no weekly pelts any more (lastPeltWeek stays in the co-save layout, unused)
            if (PlayerAtCamp(a_player)) {
                Notify(std::format("Your apprentice left {} in the Hunter's Chest.", what));
            }
        }

        // ---- shared triggers ----
        // 0.53.0: the quests are offered at the Hunter's Totem one at a time, in the Ledger order (bottom to top of the totem), and
        // never start by themselves (Accept / Not now). Nothing is handed in: a finished quest's trophy goes up when you use the totem.
        constexpr const char* kQuestName[6] = { "", "Orphans of the Pack", "Beast of the Hunt", "The White Stag", "The Sabre Cat Pair", "The Hunter's Apprentice" };
        bool Offerable(std::int32_t a_q);     // the next quest in the order, not started (defined with the Hunter's Totem)
        void StartApprenticeLessons();        // Q5 stage 10 -> 20 (4 animals hunted)
        void FinishApprentice();              // Q5 stage 40 -> 100 (a wolf taken down with her watching)
        // 0.53.13: the stage completions the event handlers below run (and the debug stage stepper)
        void PupNightDone()
        {
            Notify("The pup slept by the den all night. It pads after you as you wake.");
            Advance(1, 40);
        }
        void BeastSlain()
        {
            g_q.ghostStep = 1;
            g_hunter.mask |= (1u << kTrophyGreymantle);  // an old Hunter's Camp's trophy wall
            Advance(2, 100);
            PublishLedger();
            Notify("Greymantle is dead. Use the Hunter's Totem at camp to mount its head and learn Ghost Step.");
            for (auto& t : g_q.trees) {
                Unplace(t);
            }
        }
        void StagSlain()
        {
            g_q.stagReward = 2;
            g_hunter.mask |= (1u << kTrophyStag);
            Advance(3, 110);
            PublishLedger();
            Notify("The white stag is yours. Use the Hunter's Totem at camp to mount its skull for White Stag's Vigor.");
        }
        void WolvesHunted()
        {
            PlanBeastTrail();
            Advance(2, 20);
            PlaceTree(0);
            Notify("Eight wolves, every one of them scarred by something bigger. Greymantle's trail starts at a claw-marked stump near camp.");
        }
        void SabrePairDone()
        {
            Advance(4, 20);
            Notify("The sabre-cat pair is complete. Use the Hunter's Totem at camp to mount their teeth.");
        }
        void SkinLessonDone()
        {
            Advance(5, 30);
            ElsaSay(2);
            Notify("\"I think I've got it.\" Next lesson: the bow. Archery targets or live game, with her watching.");
            PlaceApprentice();
        }
        void RangeLessonDone()
        {
            Shadow(false);
            ElsaSay(3);
            Advance(5, 40);
            Notify("\"Good grouping.\" Last lesson: take down a wolf with her close by. She'll make her first quiver from it.");
        }
        void LedgerCheck()
        {
            if (!QuestsOn()) {
                return;
            }
            if (g_q.stage[1] == 20) {  // an older save waiting for the wolf den: no den is needed any more
                Advance(1, 30);
                PlaceQuestWolf();
            }
        }
        void LedgerOnSetUp()
        {
            if (!QuestsOn()) {
                return;
            }
            LedgerCheck();
            if (g_q.stage[1] >= 10) {
                PlaceQuestWolf();
            }
            PlaceApprentice();
        }
        void LedgerOnPackUp()
        {
            Shadow(false);
            if (auto* a = LiveActor(g_q.apprentice)) {
                a->Disable();
            }
        }
        void LedgerOnSleep(float a_slept)
        {
            if (!QuestsOn()) {
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (g_q.stage[1] == 30 && a_slept >= 6.0f) {
                if (auto* w = LiveActor(g_hunter.wolfRef); w && player && Dist2D(w->GetPosition(), player->GetPosition()) < 30.0f * kUnitsPerM) {
                    PupNightDone();
                }
            }
            LedgerCheck();
        }
        // a_byPlayer: you or a follower killed it (the hunts count only those)
        void LedgerOnDeath(RE::TESObjectREFR* a_dead, bool a_byPlayer)
        {
            if (!a_dead) {
                return;
            }
            const auto id = a_dead->GetFormID();
            if (id == g_q.beast && g_q.stage[2] == 50) {  // 0.53.0: no pelt to hand in; the head goes up on the totem
                BeastSlain();
                return;
            }
            if (id == g_q.stag && g_q.stage[3] >= 20 && g_q.stage[3] < 100) {
                StagSlain();
                return;
            }
            auto* a = a_dead->As<RE::Actor>();
            if (!a_byPlayer || !a || !QuestsOn() || id == g_hunter.wolfRef || g_q.questWolves.contains(id)) {
                return;
            }
            if (!g_q.totemUnlocked && IsAnimal(a)) {  // 0.53.14: the Hunter's Totem comes after 5 animals hunted
                ++g_q.totemHunts;
                logger::info("Hunter's Path: animal {:08X} hunted ({}/{})", id, std::min(g_q.totemHunts, kTotemHunts), kTotemHunts);
                if (g_q.totemHunts >= kTotemHunts) {
                    TotemUnlock("5 animals hunted");
                }
            }
            auto*      race = a->GetRace();
            const auto rid = race ? race->GetFormID() : 0;
            if (g_q.stage[2] == 10 && rid == kWolfRace) {  // Beast of the Hunt: 8 wolves (they were 8 wolf pelts)
                ++g_q.q2Wolves;
                ShowCount(2, kLQWolves, std::min(g_q.q2Wolves, 8), 10);
                if (g_q.q2Wolves >= 8) {
                    WolvesHunted();
                } else {
                    Notify(std::format("Beast of the Hunt: {}/8 wolves.", g_q.q2Wolves));
                }
            }
            if (g_q.stage[4] == 10 && (rid == kSabreRace || rid == kSnowySabreRace)) {  // the pair: one of each (they were two pelts)
                const bool snowy = rid == kSnowySabreRace;
                auto&      got = snowy ? g_q.q4Snowy : g_q.q4Sabre;
                if (!got) {
                    got = 1;
                    if (g_q.q4Sabre && g_q.q4Snowy) {
                        SabrePairDone();
                    } else {
                        Notify(snowy ? "A snowy sabre cat. Now its tawny mate: a sabre cat." : "A sabre cat. Now its white mate: a snowy sabre cat.");
                    }
                }
            }
            if (g_q.stage[5] == 10 && IsAnimal(a)) {  // the apprentice: 4 animals hunted (it was 3 bear pelts and 4 kills spent)
                ++g_q.appKills;
                if (g_q.appKills >= 4) {
                    StartApprenticeLessons();
                } else {
                    Notify(std::format("The Hunter's Apprentice: {}/4 animals hunted.", g_q.appKills));
                }
            }
            if (g_q.stage[5] == 40 && rid == kWolfRace) {  // her first quiver: a wolf taken down with her watching (it was jerky and a wolf pelt)
                auto* elsa = LiveActor(g_q.apprentice);
                auto* pc = RE::PlayerCharacter::GetSingleton();
                if (elsa && pc && elsa->GetPosition().GetDistance(pc->GetPosition()) <= 30.0f * kUnitsPerM) {
                    FinishApprentice();
                } else {
                    Notify("Your apprentice is too far away to see it. Take down a wolf with her close by.");
                }
            }
        }
        // A hide arrived from a dead animal (looted, or Simple Hunting Overhaul's skinning).
        void LedgerOnSkinned(RE::FormID a_corpse)
        {
            if (g_q.stage[5] != 20 || !a_corpse || g_q.skinned.contains(a_corpse)) {
                return;
            }
            auto* a = LiveActor(g_q.apprentice);
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!a || !player || Dist2D(a->GetPosition(), player->GetPosition()) > 10.0f * kUnitsPerM) {
                Notify("Your apprentice is too far away to see how you skin it.");
                return;
            }
            g_q.skinned.insert(a_corpse);
            ++g_q.skins;
            ShowCount(5, kLQSkins, std::min(g_q.skins, 3), 20);
            if (g_q.skins >= 3) {
                SkinLessonDone();
            } else {
                Notify(std::format("Your apprentice watches closely ({}/3).", g_q.skins));
            }
        }
        void LedgerOnRangeHit()
        {
            if (g_q.stage[5] != 30) {
                return;
            }
            auto* elsa = LiveActor(g_q.apprentice);
            auto* pc = RE::PlayerCharacter::GetSingleton();
            if (!elsa || !pc || elsa->GetPosition().GetDistance(pc->GetPosition()) > 30.0f * kUnitsPerM) {
                return;  // 0.52.0: she has to see it
            }
            ++g_q.hits;
            ShowCount(5, kLQHits, std::min(g_q.hits, 20), 30);
            if (g_q.hits >= 20) {
                RangeLessonDone();
            } else if (g_q.hits % 5 == 0) {
                Notify(std::format("Range practice: {}/20 hits.", g_q.hits));
            }
        }
        bool LedgerOnActivate(RE::TESObjectREFR* a_ref)
        {
            if (!a_ref) {
                return false;
            }
            const auto id = a_ref->GetFormID();
            for (std::int32_t i = 0; i < 3; ++i) {
                if (id == g_q.trees[i] && g_q.stage[2] == 20 + 10 * i) {
                    QueueMain([i] { FoundTree(i); });
                    return true;
                }
            }
            return false;
        }
        // ---- Cat's Eye (0.37.2) ----
        // The Cat's Eye totem grants night sight for good once it has been built at your camp: packing the camp up does not take it back
        // (the totem stands again when you pitch), only taking the totem down at the Builder Workbench does. 'built' is kept in the co-save
        // ('HWP1'), it is not read from whether the totem's reference stands right now. A save from before this version that has the totem
        // standing is picked up the first time it is seen.
        //   Predator Vision (Gopher, "Predator Vision.esp") present: the totem does what the mod's MCM cheats "Give character Night Vision" and
        //   "Give character Predator Vision" do. Read from the plugin: the MCM script (HuntersVisionSkyUIConfigMenuScript) holds the globals
        //   HunterCheatNV 0x01FA1D and HunterCheatThermal 0x01FA1E as HuntersNightvisionAlways / HuntersThermalVisionAlways, and the mod's
        //   maintenance script (HuntersVisionMaintainanceScript) holds the same two globals beside the spells HuntersNightvision 0x019927 and
        //   HuntersThermalVision 0x019928. The totem sets the two globals to 1 (what the checkboxes store) and puts the two spells in the
        //   spell book (the state the maintenance script keeps them in), so the mod's own hotkeys, image spaces and brightness settings work.
        //   A cheat the player had ticked already is never touched. Taking the totem down sets back only what the totem set.
        //   Absent: only plain night vision, the vanilla Night Eye lesser power (PowerKhajiitNightEye 0x0AA01D, Night Eye for 60 s).
        constexpr std::string_view kPVPlugin = "Predator Vision.esp"sv;
        constexpr RE::FormID       kPVCheatNV = 0x01FA1D, kPVCheatThermal = 0x01FA1E, kNightEyePower = 0x0AA01D;
        struct CatsEyeState
        {
            bool built{ false };        // the totem has been built and not taken down
            bool setNV{ false };        // the totem set HunterCheatNV (it was 0)
            bool setThermal{ false };   // the totem set HunterCheatThermal (it was 0)
            bool addedNightEye{ false };  // the totem gave the vanilla Night Eye power
            bool grantedNV{ false };      // 0.47.0: the totem has granted it once; from then on Predator Vision's MCM manages the global
            bool grantedThermal{ false };
        } g_catsEye;
        // 0.47.0 (GGMA-196 #4) Predator Vision's own scripts, on its quest GophersHuntersVisionQuest (0x000800): HuntersVisionScript
        // (activateThermalVision(Actor, Bool) toggles thermal sight, isThermalVisionOn()) and HuntersVisionMaintainanceScript
        // (SetPowers(): puts the powers where the mod's settings want them, as its load does). Called through the VM; nothing is
        // called without the plugin.
        RE::VMHandle PVQuestHandle()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* q = dh && ::HW::Integrations::LookupModByName(dh, kPVPlugin) ? ::HW::Integrations::LookupForm<RE::TESQuest>(dh, 0x000800, kPVPlugin) : nullptr;
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
            if (!q || !policy) {
                return 0;
            }
            const auto h = policy->GetHandleForObject(RE::TESQuest::FORMTYPE, q);
            return h == policy->EmptyHandle() ? 0 : h;
        }
        // 0.48.1 (Renzo's save, 12:50 PM): HuntersVisionScript.OnInit is stuck on native calls (Actor.GetRace, Actor.HasSpell) from when
        // Predator Vision was first set up in that save, so every call to that script queues for ever (41 threads stuck) and
        // DispatchMethodCall still returns true. A call now carries a completion callback; if one has not returned within 5 s Predator
        // Vision is marked frozen for this save: no more calls are made (the cast fallback, Cat's Eye SetPowers) and it is logged once.
        std::atomic<bool> g_pvFrozen{ false };
        std::atomic<bool> g_pvFrozenLogged{ false };
        class PVDoneCallback : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            PVDoneCallback(std::shared_ptr<std::atomic<bool>> a_done, std::function<void()> a_fn) :
                m_done(std::move(a_done)), m_fn(std::move(a_fn)) {}
            void operator()(RE::BSScript::Variable) override
            {
                m_done->store(true);
                if (m_fn) {
                    auto fn = m_fn;
                    QueueMain([fn] { fn(); });
                }
            }
            bool CanSave() const override { return false; }
            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

        private:
            std::shared_ptr<std::atomic<bool>> m_done;
            std::function<void()>              m_fn;
        };
        // dispatched (true) does NOT mean it ran: a_onDone runs on the main thread only once the call has returned
        bool PVCall(const char* a_script, const char* a_fn, RE::BSScript::IFunctionArguments* a_args, std::function<void()> a_onDone = {})
        {
            if (g_pvFrozen.load()) {
                delete a_args;
                logger::info("Predator Vision: {}.{} skipped (HuntersVisionScript never finished initializing in this save)", a_script, a_fn);
                return false;
            }
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto h = vm ? PVQuestHandle() : 0;
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!h || !vm->FindBoundObject(h, a_script, obj) || !obj) {
                delete a_args;
                logger::info("Predator Vision: {}.{} not called ({} is not bound to GophersHuntersVisionQuest)", a_script, a_fn, a_script);
                return false;
            }
            auto done = std::make_shared<std::atomic<bool>>(false);
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb(new PVDoneCallback(done, std::move(a_onDone)));
            const bool ok = vm->DispatchMethodCall(h, a_script, a_fn, a_args, cb);
            if (ok) {
                const std::string what = std::format("{}.{}", a_script, a_fn);
                std::thread([done, what] {
                    std::this_thread::sleep_for(5000ms);
                    if (!done->load() && !g_pvFrozen.exchange(true)) {
                        QueueMain([what] {
                            if (!g_pvFrozenLogged.exchange(true)) {
                                logger::warn("Predator Vision's HuntersVisionScript never finished initializing in this save; calls skipped ({} had not returned after 5 s)", what);
                            }
                        });
                    }
                }).detach();
            }
            return ok;
        }
        class PVBoolCallback : public RE::BSScript::IStackCallbackFunctor
        {
        public:
            explicit PVBoolCallback(std::function<void(bool)> a_fn) :
                m_fn(std::move(a_fn)) {}
            void operator()(RE::BSScript::Variable a_result) override
            {
                const bool v = a_result.IsBool() && a_result.GetBool();
                auto       fn = m_fn;
                QueueMain([fn, v] { fn(v); });
            }
            bool CanSave() const override { return false; }
            void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

        private:
            std::function<void(bool)> m_fn;
        };
#ifdef GetObject
#    undef GetObject  // windows.h: BSScript::Variable::GetObject
#endif
        RE::SpellItem* PredatorToggle();
        RE::SpellItem* NightToggle();
        RE::TESGlobal* PVGlobal(RE::FormID a_id);
        bool g_pvSetPowersDue{ false };
        clock::time_point g_pvLoadLogAt{};
        // ---- 0.48.0 (GGMA-197 #7) the two powers, read and logged ----
        // Predator Vision's state is read synchronously from its scripts' variables (HuntersVisionScript.HuntersVisionIMOD ->
        // HuntersVisionIMODScript.nightVisionOn / thermalVisionOn, HuntersVisionScript.GophersThermalVisionActive), not through a
        // queued call: 0.47.0 read the state "before" a cast asynchronously, after the power's own script could already have run,
        // and then toggled thermal sight back off as "unchanged". Since 0.48.0 Renzo-Predator Vision Fix (its loose
        // huntersthermalactivationscript.pex) is not needed: Hearthward does what that fix did.
        RE::BSTSmartPointer<RE::BSScript::Object> PVObject(const char* a_script)
        {
            auto*      vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            const auto h = vm ? PVQuestHandle() : 0;
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!h || !vm->FindBoundObject(h, a_script, obj)) {
                return {};
            }
            return obj;
        }
        struct PVState
        {
            bool known{ false };      // the scripts were found and read
            bool nv{ false };         // HuntersVisionIMODScript.nightVisionOn
            bool thermal{ false };    // HuntersVisionIMODScript.thermalVisionOn
            int  thermalGlob{ -1 };   // GophersThermalVisionActive
            bool dispelCheck{ false };  // HuntersVisionDispelEffect (017372) is on you: its end switches the vision off
            int  cheatNV{ -1 }, cheatThermal{ -1 };
            bool hasNV{ false }, hasThermal{ false };
            std::string nightEye;     // other active MagicNightEye effects (each can dispel the check)
        };
        RE::EffectSetting* PVDispelEffect()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh && ::HW::Integrations::LookupModByName(dh, kPVPlugin) ? ::HW::Integrations::LookupForm<RE::EffectSetting>(dh, 0x017372, kPVPlugin) : nullptr;
        }
        bool PVBoolVar(const RE::BSTSmartPointer<RE::BSScript::Object>& a_o, const char* a_name, bool& a_out)
        {
            const auto* v = a_o ? a_o->GetProperty(a_name) : nullptr;
            if (!v || !v->IsBool()) {
                return false;
            }
            a_out = v->GetBool();
            return true;
        }
        PVState PVRead()
        {
            PVState s;
            auto* p = RE::PlayerCharacter::GetSingleton();
            if (auto hv = PVObject("HuntersVisionScript")) {
                if (const auto* v = hv->GetProperty("HuntersVisionIMOD"); v && v->IsObject()) {
                    if (auto imod = v->GetObject()) {
                        s.known = PVBoolVar(imod, "nightVisionOn", s.nv) && PVBoolVar(imod, "thermalVisionOn", s.thermal);
                    }
                }
            }
            if (auto* gl = RE::TESForm::LookupByEditorID<RE::TESGlobal>("GophersThermalVisionActive")) {
                s.thermalGlob = static_cast<int>(gl->value);
            }
            if (auto* g = PVGlobal(kPVCheatNV)) {
                s.cheatNV = static_cast<int>(g->value);
            }
            if (auto* g = PVGlobal(kPVCheatThermal)) {
                s.cheatThermal = static_cast<int>(g->value);
            }
            if (p) {
                auto* nt = NightToggle();
                auto* th = PredatorToggle();
                s.hasNV = nt && p->HasSpell(nt);
                s.hasThermal = th && p->HasSpell(th);
                auto*      dispel = PVDispelEffect();
                const auto kwNightEye = RE::TESForm::LookupByID<RE::BGSKeyword>(0x0AD7C6);
                if (auto* mt = p->AsMagicTarget()) {
                    if (auto* list = mt->GetActiveEffectList()) {
                        for (auto* ae : *list) {
                            auto* base = ae && ae->effect ? ae->effect->baseEffect : nullptr;
                            if (!base) {
                                continue;
                            }
                            const bool live = !(ae->flags.any(RE::ActiveEffect::Flag::kInactive) || ae->flags.any(RE::ActiveEffect::Flag::kDispelled));
                            if (base == dispel && live) {
                                s.dispelCheck = true;
                            } else if (live && kwNightEye && base->HasKeyword(kwNightEye)) {
                                s.nightEye += std::format("{}{} [{:08X}] from {}{}", s.nightEye.empty() ? "" : ", ", base->GetName(), base->GetFormID(),
                                    ae->spell ? ae->spell->GetName() : "?", base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kDispelWithKeywords) ? " (dispels by keyword)" : "");
                            }
                        }
                    }
                }
            }
            return s;
        }
        std::string PVText(const PVState& a_s)
        {
            if (!a_s.known) {
                return "Predator Vision's scripts not readable";
            }
            return std::format("night vision {}, thermal {} (GophersThermalVisionActive {}), dispel check {}, powers NV {} thermal {}, cheats NV {} thermal {}, other Night Eye effects: {}",
                a_s.nv ? "on" : "off", a_s.thermal ? "on" : "off", a_s.thermalGlob, a_s.dispelCheck ? "on" : "off", a_s.hasNV ? "known" : "missing",
                a_s.hasThermal ? "known" : "missing", a_s.cheatNV, a_s.cheatThermal, a_s.nightEye.empty() ? "none" : a_s.nightEye);
        }
        void PVLogState(const char* a_when)
        {
            if (!PVQuestHandle()) {
                return;
            }
            logger::info("Predator Vision state ({}): {}", a_when, PVText(PVRead()));
        }
        // a power was cast: its state now (before its effect's script runs: the cast event comes first), 2 s later (after it), and
        // 4 s later (anything that switched it off again, e.g. a Night Eye effect dispelling the check). If nothing changed by 2 s
        // the power is done for it: activateThermalVision / activateNightVision(player, true), as the power's own script calls them.
        std::atomic<int> g_pvCastSeq{ 0 };
        void PVCast(bool a_thermal)
        {
            const auto before = PVRead();
            const int  seq = ++g_pvCastSeq;
            const char* name = a_thermal ? "Hunters Predator Vision" : "Hunters Nightvision";
            logger::info("Predator Vision: {} cast; before: {}", name, PVText(before));
            std::thread([a_thermal, before, seq, name] {
                std::this_thread::sleep_for(2000ms);
                QueueMain([a_thermal, before, seq, name] {
                    const auto after = PVRead();
                    const bool was = a_thermal ? before.thermal : before.nv, now = a_thermal ? after.thermal : after.nv;
                    logger::info("Predator Vision: {} +2 s: {}", name, PVText(after));
                    if (!before.known || !after.known || seq != g_pvCastSeq.load()) {
                        return;  // unreadable, or cast again meanwhile: nothing is done for it
                    }
                    if (now != was) {
                        logger::info("Predator Vision: {} worked by itself ({} -> {})", name, was ? "on" : "off", now ? "on" : "off");
                    } else if (Settings::Get().pvCastFix) {
                        auto* p = RE::PlayerCharacter::GetSingleton();
                        if (g_pvFrozen.load()) {
                            logger::info("Predator Vision: {} changed nothing; Hearthward's call is skipped (HuntersVisionScript never finished initializing in this save)", name);
                        } else {
                            // 0.48.1: "switched on" is said only after the call has returned and the flag has really flipped
                            const bool ok = p && PVCall("HuntersVisionScript", a_thermal ? "activateThermalVision" : "activateNightVision",
                                                    RE::MakeFunctionArguments(static_cast<RE::Actor*>(p), true), [a_thermal, was, name] {
                                                        const auto st = PVRead();
                                                        const bool is = a_thermal ? st.thermal : st.nv;
                                                        logger::info("Predator Vision: {} call returned; {} is now {}{}", name, a_thermal ? "thermal sight" : "night vision",
                                                            is ? "on" : "off", is != was ? " (switched by Hearthward)" : " (unchanged: the call did nothing)");
                                                    });
                            logger::info("Predator Vision: {} changed nothing (its effect's script did not run or failed); {} {} dispatched to switch it {}", name,
                                a_thermal ? "thermal sight" : "night vision", ok ? "call" : "call not", was ? "off" : "on");
                        }
                    } else {
                        logger::info("Predator Vision: {} changed nothing; bPredatorVisionCastFix=0, left as it is", name);
                    }
                    std::thread([name, seq] {
                        std::this_thread::sleep_for(2000ms);
                        QueueMain([name, seq] {
                            if (seq == g_pvCastSeq.load()) {
                                logger::info("Predator Vision: {} +4 s: {}", name, PVText(PVRead()));
                            }
                        });
                    }).detach();
                });
            }).detach();
        }
        void PVThermalCast() { PVCast(true); }
        void PVNightCast() { PVCast(false); }
        // 0.48.0: the two powers' effects (019925 night vision, 019926 thermal) carry "No Recast" in Predator Vision.esp; Renzo-Predator
        // Vision Fix cleared it on the thermal one. It is cleared on both here, at data load, in memory only.
        void PVClearNoRecast()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh || !::HW::Integrations::LookupModByName(dh, kPVPlugin)) {
                return;
            }
            for (const RE::FormID id : { 0x019925u, 0x019926u }) {
                if (auto* e = ::HW::Integrations::LookupForm<RE::EffectSetting>(dh, id, kPVPlugin)) {
                    const bool had = e->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kNoRecast);
                    e->data.flags.reset(RE::EffectSetting::EffectSettingData::Flag::kNoRecast);
                    logger::info("Predator Vision: {} ({:08X}) No Recast {}", e->GetName(), e->GetFormID(), had ? "cleared" : "already clear");
                }
            }
        }
        bool g_stagSenseLogged{ false };
        // 0.45.0: every Predator Vision form is confirmed, not trusted by its local id alone: it must come from the plugin, have the
        // right type and, where the game keeps an editor id (globals always; spells with powerofthree's Tweaks), the right editor id;
        // a spell without one is matched by its name. A form that fails is skipped and logged once.
        bool PVNameIs(RE::TESForm* a_form, std::string_view a_edid, std::string_view a_name)
        {
            if (!a_form) {
                return false;
            }
            const std::string_view ed = a_form->GetFormEditorID() ? a_form->GetFormEditorID() : "";
            if (!ed.empty()) {
                return ed == a_edid;
            }
            const std::string_view nm = a_form->GetName() ? a_form->GetName() : "";
            return a_name.empty() || nm == a_name;
        }
        template <class T>
        T* PVForm(RE::FormID a_id, std::string_view a_plugin, std::string_view a_edid, std::string_view a_name)
        {
            static std::set<std::string> s_warned;
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh || !::HW::Integrations::LookupModByName(dh, a_plugin)) {
                return nullptr;
            }
            auto* f = ::HW::Integrations::LookupForm<T>(dh, a_id, a_plugin);
            if (f && PVNameIs(f, a_edid, a_name)) {
                return f;
            }
            if (s_warned.insert(std::string(a_edid)).second) {
                logger::warn("Predator Vision: {} ({:06X} in {}) {}; that part of the integration is skipped", a_edid, a_id, a_plugin,
                    f ? "has another editor id or name" : "not found");
            }
            return nullptr;
        }
        RE::SpellItem* PredatorToggle() { return PVForm<RE::SpellItem>(kPVThermalToggle, kPredatorVisionPlugin, "HuntersThermalVision", "Hunters Predator Vision"); }
        RE::SpellItem* NightToggle() { return PVForm<RE::SpellItem>(kPVNightToggle, kPredatorVisionPlugin, "HuntersNightvision", "Hunters Nightvision"); }
        RE::TESGlobal* PVGlobal(RE::FormID a_id)
        {
            return PVForm<RE::TESGlobal>(a_id, kPVPlugin, a_id == kPVCheatNV ? "HunterCheatNV" : "HunterCheatThermal", "");
        }
        // 0.45.0 Sense Dead ("Predator Vision - Sense Dead.esp", master Predator Vision.esp): it has no global or power of its own; it
        // overrides Predator Vision's GophersThermalVisionSpell (00182B) to add Detect Undead / Machine-Daedra effects. So it is "on"
        // whenever Predator Vision's thermal sight is on. Present = the plugin is loaded and that spell's winning record carries an
        // effect from it (checked by file, not assumed).
        constexpr std::string_view kSenseDeadPlugin = "Predator Vision - Sense Dead.esp"sv;
        bool SenseDeadPresent()
        {
            static int s_known = -1;
            if (s_known >= 0) {
                return s_known == 1;
            }
            s_known = 0;
            auto* dh = RE::TESDataHandler::GetSingleton();
            const auto* file = dh ? ::HW::Integrations::LookupModByName(dh, kSenseDeadPlugin) : nullptr;
            auto* sp = file ? PVForm<RE::SpellItem>(0x00182B, kPredatorVisionPlugin, "GophersThermalVisionSpell", "Thermal Vision") : nullptr;
            if (sp) {
                for (auto* e : sp->effects) {
                    if (e && e->baseEffect && e->baseEffect->GetFile(0) == file) {
                        s_known = 1;
                        break;
                    }
                }
            }
            logger::info("Predator Vision: Sense Dead {}", s_known ? "found (its undead/daedra sense rides on thermal sight)" : file ? "loaded but its effects were not found" : "not installed");
            return s_known == 1;
        }
        // Hunter's Camp rested with the Stag's Blessing (the white stag spared): thermal sight, and with it Sense Dead, while the rest
        // buff lasts. Only when Sense Dead is installed; without it the blessing gives what it always did.
        bool StagSenseOn() { return !Settings::Get().prepareUninstall && g_q.stagReward == 1 && (g_q.mounted & (1u << kSlotWhiteStag)) && Rested() && SenseDeadPresent(); }
        bool TotemStanding()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!dh) {
                return false;
            }
            // the piece is a carved Falmer totem (0x08E5E1); a sabre-cat plaque raised by an older version (0x0D928D) still counts. Both
            // lookups go through AsBound: TESDataHandler::LookupForm<TESBoundObject> never matches (its FORMTYPE is kNONE).
            return AddonStandingOf(AsBound(::HW::Integrations::LookupForm(dh, 0x08E5E1, "Skyrim.esm"sv))) || AddonStandingOf(AsBound(::HW::Integrations::LookupForm(dh, 0x0D928D, "Skyrim.esm"sv)));
        }
        // 0.53.17: the Hunter's Path completed and every tier of the Hunter's Totem mounted grants the night sight (it was the
        // crafted Cat's Eye totem). Checked every upkeep tick, so a save that has it complete already gets the power on load.
        bool         TotemUnlocked();
        std::uint8_t TotemLevel();
        bool         HuntersTotemComplete() { return TotemUnlocked() && TotemLevel() >= kSlotQuestCount; }
        bool CatsEyeOn()
        {
            if (Settings::Get().prepareUninstall) {
                return false;
            }
            if (HuntersTotemComplete()) {
                return true;
            }
            if (g_catsEye.built) {
                return true;  // a save that built the retired Cat's Eye totem keeps the power it had
            }
            // 0.52.0: The Sabre Cat Pair no longer grants Predator Vision (its reward is Sabre's Bite); only the totem does
            return false;
        }
        void SyncCatsEyePower(RE::PlayerCharacter* a_player)
        {
            if (!a_player) {
                return;
            }
            if (!g_catsEye.built && TotemStanding() && !Settings::Get().prepareUninstall) {
                g_catsEye.built = true;  // built (or standing in a save from before 0.37.2): from now on it stays until it is taken down
                logger::info("Cat's Eye: the totem is built; its power stays until it is taken down");
            }
            const bool want = CatsEyeOn();
            // 0.53.18: show Predator Vision in Magic -> Active Effects whenever the reward is active (including existing saves on load)
            if (auto* pvBuff = Own<RE::SpellItem>(kPredatorVisionSpell)) {
                if (want && !a_player->HasSpell(pvBuff)) {
                    a_player->AddSpell(pvBuff);
                } else if (!want && a_player->HasSpell(pvBuff)) {
                    a_player->RemoveSpell(pvBuff);
                }
            }
            auto*      gNV = PVGlobal(kPVCheatNV);
            auto*      gTh = PVGlobal(kPVCheatThermal);
            auto*      sNV = NightToggle();
            auto*      sTh = PredatorToggle();
            const bool mod = gNV && gTh && sNV && sTh;
            auto* eye = RE::TESForm::LookupByID<RE::SpellItem>(kNightEyePower);
            // 0.48.0 (GGMA-197 #7): the Cat's Eye Night Eye effect (a MagicNightEye effect that dispels by keyword) only without Predator
            // Vision: with it, applying that effect dispels Predator Vision's own check effect and switches its vision off
            const bool pvLoaded = RE::TESDataHandler::GetSingleton() && ::HW::Integrations::LookupModByName(RE::TESDataHandler::GetSingleton(), kPVPlugin);
            if (auto* fb = Own<RE::TESGlobal>(kCatsEyeFallback); fb && fb->value != ((mod || pvLoaded) ? 0.0f : 1.0f)) {
                fb->value = (mod || pvLoaded) ? 0.0f : 1.0f;
                logger::info("Cat's Eye: HW_CatsEyeFallback {} ({})", fb->value, (mod || pvLoaded) ? "Predator Vision is loaded: its own night vision, no second Night Eye effect" : "no Predator Vision");
            }
            if (g_pvLoadLogAt != clock::time_point{} && clock::now() >= g_pvLoadLogAt) {
                g_pvLoadLogAt = {};
                PVLogState("game loaded");
            }
            if (mod) {
                // the mod is here: exactly what its two cheat checkboxes give
                struct Cheat
                {
                    RE::TESGlobal* glob;
                    RE::SpellItem* spell;
                    bool&          set;
                };
                const bool stag = StagSenseOn();
                if (stag != g_stagSenseLogged) {
                    g_stagSenseLogged = stag;
                    logger::info("Stag's Blessing: Sense Dead {}", stag ? "on while rested" : "off");
                }
                struct Want
                {
                    Cheat c;
                    bool  on;
                };
                // 0.47.0 (GGMA-196 #4): granted once, as ticking the checkbox once does; after that Predator Vision's MCM manages the
                // global (untick it there and it stays unticked). SetPowers() then puts the powers where the mod's settings say.
                struct Grant
                {
                    Cheat c;
                    bool& granted;
                    bool  on;
                };
                for (auto& [c, granted, on] : { Grant{ { gNV, sNV, g_catsEye.setNV }, g_catsEye.grantedNV, want }, Grant{ { gTh, sTh, g_catsEye.setThermal }, g_catsEye.grantedThermal, want || stag } }) {
                    if (on) {
                        if (granted) {
                            continue;
                        }
                        granted = true;
                        if (c.glob->value < 1.0f) {
                            c.glob->value = 1.0f;
                            c.set = true;
                        }
                        if (c.set && !a_player->HasSpell(c.spell)) {
                            a_player->AddSpell(c.spell);  // the checkbox's end state; the mod's own upkeep keeps it from here
                        }
                        g_pvSetPowersDue = true;
                        logger::info("Cat's Eye: Predator Vision's {} granted once ({}); its MCM manages it from now on", c.spell->GetName(), c.set ? "the cheat was off: set" : "the cheat was already on");
                    } else {
                        granted = false;
                        if (c.set) {
                            c.set = false;
                            c.glob->value = 0.0f;
                            if (a_player->HasSpell(c.spell)) {
                                a_player->RemoveSpell(c.spell);
                            }
                            g_pvSetPowersDue = true;
                        }
                    }
                }
                if (g_pvSetPowersDue) {
                    g_pvSetPowersDue = false;
                    const bool ok = PVCall("HuntersVisionMaintainanceScript", "SetPowers", RE::MakeFunctionArguments(),
                        [] { logger::info("Cat's Eye: Predator Vision's HuntersVisionMaintainanceScript.SetPowers() returned"); });
                    logger::info("Cat's Eye: Predator Vision's HuntersVisionMaintainanceScript.SetPowers() {}", ok ? "dispatched (reported again when it returns)" : "not called");
                }
                if (g_catsEye.addedNightEye) {  // a plain Night Eye power from before the mod was installed: the mod's own does the job now
                    g_catsEye.addedNightEye = false;
                    if (eye && a_player->HasSpell(eye)) {
                        a_player->RemoveSpell(eye);
                    }
                }
            } else {
                // the mod is absent: plain night vision only (no thermal). Nothing of the mod's is touched.
                g_catsEye.setNV = g_catsEye.setThermal = false;
                g_catsEye.grantedNV = g_catsEye.grantedThermal = false;
                if (eye) {
                    const bool has = a_player->HasSpell(eye);
                    if (want && !has) {
                        a_player->AddSpell(eye);
                        g_catsEye.addedNightEye = true;
                        logger::info("Cat's Eye: Predator Vision not found ({}{}); the fallback, the vanilla Night Eye power (HW_CatsEye_NightEye: PowerKhajiitNightEye), is given",
                            RE::TESDataHandler::GetSingleton() && ::HW::Integrations::LookupModByName(RE::TESDataHandler::GetSingleton(), kPVPlugin) ? "loaded, but its forms did not check out" : "not loaded",
                            "");
                    } else if (!want && has && g_catsEye.addedNightEye) {
                        a_player->RemoveSpell(eye);  // only the one the totem gave
                    }
                    if (!want) {
                        g_catsEye.addedNightEye = false;
                    }
                }
            }
        }
        // the totem was taken down at the bench (not packed up): its power goes
        void CatsEyeTakenDown()
        {
            g_catsEye.built = false;
            logger::info("Cat's Eye: the totem was taken down; its power is withdrawn");
            QueueMain([] { SyncCatsEyePower(RE::PlayerCharacter::GetSingleton()); });
        }
        void SaveCatsEye(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord('HWY1', 2)) {  // 0.47.0 v2: + granted once (NV, thermal)
                return;
            }
            const std::uint8_t v[6] = { g_catsEye.built, g_catsEye.setNV, g_catsEye.setThermal, g_catsEye.addedNightEye, g_catsEye.grantedNV, g_catsEye.grantedThermal };
            for (const auto b : v) {
                a_intfc->WriteRecordData(b);
            }
        }
        void LoadCatsEye(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
        {
            g_pvFrozen = false;  // 0.48.1: a freeze belongs to one save; the next call decides again
            g_pvFrozenLogged = false;
            g_pvLoadLogAt = clock::now() + 5s;  // 0.48.0: Predator Vision's state logged once the game runs again
            std::uint8_t v[6]{};
            if (a_version == 1 || a_version == 2) {
                for (std::size_t i = 0; i < (a_version == 2 ? 6u : 4u); ++i) {
                    a_intfc->ReadRecordData(v[i]);
                }
                // a v1 save: what the totem set counts as granted (so the MCM manages it from now on)
                g_catsEye = { v[0] != 0, v[1] != 0, v[2] != 0, v[3] != 0, a_version == 2 ? v[4] != 0 : v[1] != 0, a_version == 2 ? v[5] != 0 : v[2] != 0 };
            }
            logger::info("Co-save: HWY1 totem built {} (set NV {}, thermal {}; Night Eye power {})", g_catsEye.built, g_catsEye.setNV, g_catsEye.setThermal, g_catsEye.addedNightEye);
        }
        // ---- 0.52.0 the Trophy Rack, 0.53.0 the Hunter's Totem (same form, HW_TrophyRack 0xF0F) ----
        // Every camp comes with one (BundleLayouts kNeutral, placed after the ground is levelled and the foundation is down; an
        // older camp gets it the next time you are there). Using it does one thing at a time: a finished quest's trophy goes up as
        // a new tier and its reward starts, then the next quest is offered; a running quest shows where it stands; a new quest is
        // offered (Accept / Not now). Its mesh (tools/art/totempole.py) carries a hidden node per tier (HW_Slot_<name>; the White
        // Stag has HW_Slot_WhiteStag and HW_Slot_WhiteStagSpared) and per height (HW_Crown_<k>, the cap on top of level k).
        bool Mounted(std::uint8_t a_slot) { return (g_q.mounted & (1u << a_slot)) != 0; }
        bool Earned(std::uint8_t a_slot)
        {
            switch (a_slot) {
            case kSlotOrphans:    return g_q.packBond != 0;
            case kSlotBeast:      return g_q.ghostStep != 0;
            case kSlotWhiteStag:  return g_q.stagReward != 0;
            case kSlotSabreCat:   return g_q.catsEye != 0 || g_q.stage[4] == 20;
            case kSlotApprentice: return g_q.lore != 0;
            default:              return false;  // the totem tablets: no totem quests yet
            }
        }
        // the totem's height: the tiers stack in the Ledger order, so a trophy mounted out of order (an older save) waits for the ones below
        std::uint8_t TotemLevel()
        {
            std::uint8_t k = 0;
            while (k < kSlotQuestCount && Mounted(k)) {
                ++k;
            }
            return k;
        }
        bool SlotShown(std::uint8_t a_slot) { return a_slot < TotemLevel(); }
        // 0.53.14 the Hunter's Path: the totem comes to the camp after kTotemHunts animals hunted (yours or a follower's kill). A save that
        // has any Hunter's Ledger progress (a quest started, a reward, a tier mounted) has it already, whatever it has hunted.
        bool TotemProgress()
        {
            if (g_q.mounted != 0 || g_q.packBond || g_q.ghostStep || g_q.stagReward || g_q.catsEye || g_q.lore) {
                return true;
            }
            for (std::int32_t q = 1; q <= 5; ++q) {
                if (g_q.stage[q] != 0) {
                    return true;
                }
            }
            return false;
        }
        bool TotemUnlocked() { return g_q.totemUnlocked != 0 || g_q.totemHunts >= kTotemHunts || TotemProgress(); }
        void TotemUnlock(const char* a_why)
        {
            if (g_q.totemUnlocked) {
                return;
            }
            g_q.totemUnlocked = 1;
            g_q.rackEnsured = false;  // a standing camp gets the totem the next time you are at it
            logger::info("Hunter's Path: the Hunter's Totem is unlocked ({})", a_why);
            if (QuestsOn() && g_q.totemDecided) {
                Notify(g_camps[kNeutral].active ? "The spirits of the hunt take notice. Something now stands at your camp."
                                                : "The spirits of the hunt take notice. Something will be waiting at your camp.");
            }
        }
        const char* MountLabel(std::uint8_t a_slot)
        {
            switch (a_slot) {
            case kSlotOrphans:    return "Mount the wolf's trophy";
            case kSlotBeast:      return "Mount Greymantle's trophy";
            case kSlotWhiteStag:  return g_q.stagReward == 1 ? "Record the white stag" : "Mount the white stag";
            case kSlotSabreCat:   return "Mount the sabre-cat pair";
            case kSlotApprentice: return "Mount Elsa's shield";
            default:              return "Mount";
            }
        }
        const char* RewardText(std::uint8_t a_slot)
        {
            switch (a_slot) {
            case kSlotOrphans:    return "Orphans of the Pack: gentle animals (deer, elk, foxes, hares, goats, horkers and farm animals) do not run from you, unless you attack one; the wolf pup stays as your companion and can walk with you";
            case kSlotBeast:      return "Ghost Step: Sneak +10";
            case kSlotWhiteStag:  return g_q.stagReward == 1 ? "Stag's Blessing: health regenerates 15% faster outdoors" : "White Stag's Vigor: Health +50";
            case kSlotSabreCat:   return "Sabre's Bite: critical hits do 15% more damage";
            case kSlotApprentice: return "Lore of the Hunt: jerky and arrows in the Hunter's Chest";
            default:              return "";
            }
        }
        std::vector<RE::TESObjectREFR*> RackRefs()
        {
            std::vector<RE::TESObjectREFR*> out;
            for (const auto k : { kNeutral, kHunter }) {
                if (!g_camps[k].active) {
                    continue;
                }
                for (const auto id : g_camps[k].objects) {
                    auto* r = Ref(id);
                    if (r && f.trophyRack && r->GetBaseObject() == f.trophyRack && !r->IsDeleted()) {
                        out.push_back(r);
                    }
                }
            }
            return out;
        }
        void RackSync()
        {
            const auto level = TotemLevel();
            for (auto* r : RackRefs()) {
                auto* root = r->Get3D();
                if (!root) {
                    continue;
                }
                auto set = [&](const std::string& a_name, bool a_show) {
                    if (auto* n = root->GetObjectByName(a_name)) {
                        if (n->GetFlags().any(RE::NiAVObject::Flag::kHidden) == a_show) {
                            n->SetAppCulled(!a_show);
                        }
                    }
                };
                for (std::uint8_t i = 0; i < 11; ++i) {
                    const bool tier = i < kSlotQuestCount && SlotShown(i);  // the totem tablets (5..10) stay hidden: no totem quests yet
                    if (i == kSlotWhiteStag) {
                        set("HW_Slot_WhiteStag", tier && g_q.stagReward != 1);
                        set("HW_Slot_WhiteStagSpared", tier && g_q.stagReward == 1);  // spared: shed antlers instead of the skull
                        continue;
                    }
                    set(std::string("HW_Slot_") + kSlotNames[i], tier);
                }
                for (std::uint8_t k = 0; k <= kSlotQuestCount; ++k) {
                    set(std::format("HW_Crown_{}", k), k == level);
                }
            }
        }
        // 0.53.7 (Renzo, 7:31 PM: "change it so that non hostile animals such as foxes, deer, rabbits, do not run from you automatically"):
        // Orphans of the Pack, once its tier is on the Hunter's Totem: passive wildlife (deer, elk, foxes, hares, goats, horkers, cows,
        // chickens; not mudcrabs, skeevers or predators) no longer flees from you on sight. Actor::InitiateFlee is hooked on the Character
        // vtable: a flee from the player (or a follower) by such an animal is dropped unless the player hit that animal or another passive
        // animal within 3000 units in the last 60 seconds. Nothing is written to any animal record; they never turn hostile.
        namespace PreyCalm
        {
            inline std::atomic<bool>          g_on{ false };
            inline std::mutex                 g_mu;
            struct Scare { RE::FormID id; RE::NiPoint3 pos; std::chrono::steady_clock::time_point at; };
            inline std::vector<Scare>         g_scares;
            inline std::unordered_set<RE::FormID> g_races;
            constexpr auto  kScareFor = 60s;
            constexpr float kScareNear = 3000.0f;
            // 0.53.8: replacer mods (Deer Reworked and the like) give animals races of their own, so besides the vanilla races a race
            // whose name is a passive animal's counts too (mudcrabs, skeevers, wolves, bears, sabre cats and other predators do not)
            inline bool PreyName(const char* a_n)
            {
                if (!a_n || !*a_n) {
                    return false;
                }
                std::string n(a_n);
                std::ranges::transform(n, n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                for (const auto* bad : { "mudcrab", "skeever", "wolf", "bear", "sabre", "troll", "spider", "chaurus", "spriggan", "dragon", "giant", "mammoth", "slaughterfish", "hagraven", "frostbite" }) {
                    if (n.find(bad) != std::string::npos) {
                        return false;
                    }
                }
                for (const auto* ok : { "deer", "elk", "fox", "rabbit", "hare", "goat", "horker", "cow", "chicken" }) {
                    if (n.find(ok) != std::string::npos) {
                        return true;
                    }
                }
                return false;
            }
            inline bool IsPrey(RE::Actor* a_a)
            {
                auto* race = a_a ? a_a->GetRace() : nullptr;
                if (!race) {
                    return false;
                }
                if (g_races.contains(race->GetFormID())) {
                    return true;
                }
                const auto  id = race->GetFormID();
                static std::unordered_map<RE::FormID, bool> cache;
                if (const auto it = cache.find(id); it != cache.end()) {
                    return it->second;
                }
                const bool ok = PreyName(race->GetFullName()) || PreyName(race->GetFormEditorID());
                cache[id] = ok;
                return ok;
            }
            inline bool Scared(RE::Actor* a_a)
            {
                const auto now = std::chrono::steady_clock::now();
                std::lock_guard l(g_mu);
                std::erase_if(g_scares, [&](const Scare& s) { return now - s.at > kScareFor; });
                for (const auto& s : g_scares) {
                    if (s.id == a_a->GetFormID() || s.pos.GetDistance(a_a->GetPosition()) < kScareNear) {
                        return true;
                    }
                }
                return false;
            }
            // 0.53.8: passive animals mostly flee through their flee / avoid packages, not InitiateFlee (today's log never shows the
            // hook dropping a flee). Once a second, an animal near you that is fleeing or running an avoid/flee package aimed at you
            // or a follower is calmed (its package re-evaluated) unless it was scared by an attack.
            inline void CalmPass()
            {
                if (!g_on) {
                    return;
                }
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* pl = RE::ProcessLists::GetSingleton();
                if (!player || !pl) {
                    return;
                }
                pl->ForEachHighActor([&](RE::Actor* a) {
                    if (!a || a == player || a->IsDead(false) || !a->Is3DLoaded() || !IsPrey(a) || a->IsHostileToActor(player)) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    if (Dist2D(a->GetPosition(), player->GetPosition()) > 4000.0f) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    auto* proc = a->GetActorRuntimeData().currentProcess;
                    bool  fleeing = proc && proc->middleHigh && proc->middleHigh->isFleeing;
                    if (!fleeing && proc) {
                        if (auto* pk = proc->currentPackage.package) {
                            const auto ty = pk->packData.packType.get();
                            if (ty == RE::PACKAGE_TYPE::kFlee || ty == RE::PACKAGE_TYPE::kFleeNotCombat || ty == RE::PACKAGE_TYPE::kAvoidPlayer) {
                                auto  tgt = proc->currentPackage.target.get();
                                auto* ta = tgt ? tgt->As<RE::Actor>() : nullptr;
                                fleeing = tgt && (tgt.get() == player || (ta && ta->IsPlayerTeammate()));
                            }
                        }
                    }
                    if (!fleeing || Scared(a)) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    a->EvaluatePackage(true, true);
                    static int logged = 0;
                    if (logged++ < 20) {
                        logger::info("Orphans of the Pack: {:08X} ({}) was fleeing from you; calmed", a->GetFormID(), a->GetDisplayFullName());
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            inline void OnHit(RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_cause)
            {
                if (!g_on || !a_target || !a_cause) {
                    return;
                }
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* c = a_cause->As<RE::Actor>();
                if (!player || !(a_cause == player || (c && c->IsPlayerTeammate()))) {
                    return;
                }
                auto* t = a_target->As<RE::Actor>();
                if (!t || !IsPrey(t)) {
                    return;
                }
                std::lock_guard l(g_mu);
                std::erase_if(g_scares, [&](const Scare& s) { return s.id == t->GetFormID(); });
                g_scares.push_back({ t->GetFormID(), t->GetPosition(), std::chrono::steady_clock::now() });
            }
            struct FleeHook
            {
                static void Thunk(RE::Actor* a_this, RE::TESObjectREFR* a_fleeRef, bool a_runOnce, bool a_knows, bool a_combatMode, RE::TESObjectCELL* a_cell,
                    RE::TESObjectREFR* a_ref, float a_from, float a_to)
                {
                    if (a_this && g_campWolfId && a_this->GetFormID() == g_campWolfId && !g_hunter.wolfFollow) {  // 0.53.8: the camp wolf stays
                        static std::atomic<int> logged{ 0 };
                        if (logged.fetch_add(1) < 12) {
                            logger::info("Camp wolf: {:08X} did not flee", a_this->GetFormID());
                        }
                        return;
                    }
                    if (g_on && a_this && a_fleeRef && IsPrey(a_this)) {
                        auto* player = RE::PlayerCharacter::GetSingleton();
                        auto* f = a_fleeRef->As<RE::Actor>();
                        const bool fromYou = a_fleeRef == player || (f && f->IsPlayerTeammate());
                        if (fromYou && !a_this->IsHostileToActor(player) && !Scared(a_this)) {
                            static std::atomic<int> logged{ 0 };
                            if (logged.fetch_add(1) < 12) {
                                logger::info("Orphans of the Pack: {:08X} ({}) did not flee from you", a_this->GetFormID(), a_this->GetDisplayFullName());
                            }
                            return;
                        }
                    }
                    func(a_this, a_fleeRef, a_runOnce, a_knows, a_combatMode, a_cell, a_ref, a_from, a_to);
                }
                static inline REL::Relocation<decltype(Thunk)> func;
            };
            struct HitSink final : RE::BSTEventSink<RE::TESHitEvent>
            {
                RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_e, RE::BSTEventSource<RE::TESHitEvent>*) override
                {
                    if (a_e) {
                        OnHit(a_e->target.get(), a_e->cause.get());
                    }
                    return RE::BSEventNotifyControl::kContinue;
                }
            };
            inline HitSink g_hitSink;
            inline void Install()
            {
                auto* dh = RE::TESDataHandler::GetSingleton();
                for (const auto id : { 0x0CF89Bu, 0x0131EDu, 0x109C7Cu, 0x06DC99u, 0x0131FAu, 0x06FC4Au, 0x0131FCu, 0x04E785u, 0x0A919Du }) {  // Deer, Elk, Fox, Hare, Goat, GoatDomestic, Horker, Cow, Chicken
                    if (dh) {
                        if (const auto r = ::HW::Integrations::LookupFormID(dh, id, "Skyrim.esm")) {
                            g_races.insert(r);
                        }
                    }
                }
                REL::Relocation<std::uintptr_t> vt{ RE::VTABLE_Character[0] };
                FleeHook::func = vt.write_vfunc(0xDD, FleeHook::Thunk);
                if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
                    holder->AddEventSink<RE::TESHitEvent>(&g_hitSink);
                }
                logger::info("Orphans of the Pack: calm wildlife hook installed ({} prey races)", g_races.size());
            }
        }
        void PreyCalmInstall() { PreyCalm::Install(); }
        // Orphans of the Pack: PlayerFaction and WolfFaction are friends (the vanilla Faction natives, saved with the game and set
        // again after every load). Greymantle is not in WolfFaction (esp); werewolves have their own faction; a wolf a quest holds in
        // an alias is taken out of WolfFaction while it is loaded, so it stays what its quest made it.
        void SetWolfTruce(bool a_on)
        {
            auto* pf = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerFaction);
            auto* wf = RE::TESForm::LookupByID<RE::TESFaction>(kWolfFaction);
            if (!pf || !wf) {
                return;
            }
            if (a_on) {
                Native(pf, "Faction", "SetAlly", wf, true, true);  // friends both ways
            } else {
                Native(pf, "Faction", "SetEnemy", wf, true, true);  // back to neutral both ways
            }
            logger::info("Ledger: Orphans of the Pack {} (PlayerFaction / WolfFaction)", a_on ? "on: friends" : "off: neutral");
        }
        void QuestWolvesHostile(RE::PlayerCharacter* a_player)
        {
            auto* wf = RE::TESForm::LookupByID<RE::TESFaction>(kWolfFaction);
            auto* pl = RE::ProcessLists::GetSingleton();
            if (!wf || !pl) {
                return;
            }
            pl->ForEachHighActor([&](RE::Actor* a) {
                if (!a || a == a_player || a->GetFormID() == g_hunter.wolfRef || g_q.questWolves.contains(a->GetFormID()) || !a->IsInFaction(wf)) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                if (a->extraList.HasType(RE::ExtraDataType::kAliasInstanceArray)) {
                    g_q.questWolves.insert(a->GetFormID());
                    Native(a, "Actor", "RemoveFromFaction", wf);
                    logger::info("Ledger: quest wolf {:08X} ({}) stays hostile", a->GetFormID(), a->GetDisplayFullName());
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        void ApplyRewards(RE::PlayerCharacter* a_player)
        {
            const bool un = Settings::Get().prepareUninstall;
            auto       spell = [&](RE::FormID a_id, bool a_on) {
                auto* sp = Own<RE::SpellItem>(a_id);
                if (!sp) {
                    return;
                }
                if (a_on && !a_player->HasSpell(sp)) {
                    a_player->AddSpell(sp);
                } else if (!a_on && a_player->HasSpell(sp)) {
                    a_player->RemoveSpell(sp);
                }
            };
            spell(kFriendOfWildSpell, !un && g_q.packBond && Mounted(kSlotOrphans));  // 0.53.8: Friend of the Wild, shown in Active Effects
            spell(kGhostStepSpell, !un && g_q.ghostStep && Mounted(kSlotBeast));
            spell(kStagBlessingSpell, !un && g_q.stagReward == 1 && Mounted(kSlotWhiteStag));
            spell(kStagVigorSpell, !un && g_q.stagReward == 2 && Mounted(kSlotWhiteStag));
            if (auto* perk = Own<RE::BGSPerk>(kSabresBitePerk)) {
                const bool on = !un && g_q.catsEye && Mounted(kSlotSabreCat);
                if (on && !a_player->HasPerk(perk)) {
                    a_player->AddPerk(perk);
                } else if (!on && a_player->HasPerk(perk)) {
                    a_player->RemovePerk(perk);
                }
                spell(kSabresBiteSpell, on);  // 0.53.14: the perk never shows in Active Effects; this ability does (same condition)
            }
            spell(kPredatorVisionSpell, !un && CatsEyeOn());  // 0.53.18: Hunter's Path Predator Vision reward shown in Active Effects
            // 0.53.7: the wild-wolf truce is replaced by the calm wildlife reward. A save that has the truce on (orphansSet, and the
            // PlayerFaction / WolfFaction friendship saved with the game) has it taken back once: neutral both ways, as vanilla.
            if (g_q.orphansSet) {
                SetWolfTruce(false);
                g_q.orphansSet = 0;
                // quest wolves the truce took out of WolfFaction go back into it
                if (auto* wf = RE::TESForm::LookupByID<RE::TESFaction>(kWolfFaction); wf && !g_q.questWolves.empty()) {
                    for (const auto id : g_q.questWolves) {
                        if (auto* w = RE::TESForm::LookupByID<RE::Actor>(id); w && !w->IsInFaction(wf)) {
                            w->AddToFaction(wf, 0);
                        }
                    }
                    g_q.questWolves.clear();
                }
                logger::info("Ledger: the wild-wolf truce is retired; PlayerFaction / WolfFaction are neutral again");
            }
            PreyCalm::g_on = !un && g_q.packBond && Mounted(kSlotOrphans);
        }
        void Mount(std::uint8_t a_slot)
        {
            if (!Earned(a_slot) || Mounted(a_slot)) {
                return;
            }
            g_q.mounted |= static_cast<std::uint16_t>(1u << a_slot);
            if (a_slot == kSlotSabreCat && g_q.stage[4] == 20) {
                g_q.catsEye = 1;
                Advance(4, 100);
                PublishLedger();
            }
            logger::info("Ledger: {} mounted on the Hunter's Totem (height {})", kSlotNames[a_slot], TotemLevel());
            if (HuntersTotemComplete() && !g_catsEye.built) {  // 0.53.17: the Hunter's Path is done; its night sight is yours
                Notify("The Hunter's Path is complete. Its final reward is yours: Predator Vision.");
                logger::info("Cat's Eye: the Hunter's Totem is complete; Predator Vision / night sight granted");
            }
            if (auto* player = RE::PlayerCharacter::GetSingleton()) {
                ApplyRewards(player);
            }
            RackSync();
            Notify(std::format("{}. {}.", a_slot == kSlotWhiteStag && g_q.stagReward == 1 ? "The Hunter's Totem grows: shed antlers for the stag you spared" : "The Hunter's Totem grows a tier", RewardText(a_slot)));
        }
        void TotemDecide();                              // 0.53.14 (defined after ShowButtons, below)
        void TotemIntroTick(RE::PlayerCharacter* a_player);
        // An older camp (pitched before 0.52.0) gets its rack the first time you are at it.
        // 0.53.14: and a camp standing when the totem is unlocked (the 5th animal hunted) gets it the next time you are at it.
        void EnsureRack(RE::PlayerCharacter* a_player)
        {
            auto& c = g_camps[kNeutral];
            if (g_q.rackEnsured || !TotemUnlocked() || !QuestsOn() || !f.trophyRack || !c.active || !a_player || !PlayerAtCamp(a_player, 1500.0f) || LKind() != kNeutral) {
                return;
            }
            g_q.rackEnsured = true;
            if (PieceRef(kNeutral, f.trophyRack->GetFormID())) {
                return;
            }
            const auto& d = kDefs[kNeutral];
            for (std::uint32_t i = 0; i < d.count; ++i) {
                const auto& it = d.pieces[i].it;
                if (it.id == BundleLayouts::kTrophyRack && std::string_view(it.plugin) == "Hearthward.esp") {
                    bool resolved = false;
                    const auto id = PlacePiece(kNeutral, i, resolved);
                    logger::info("Hunter's Totem: added to the standing camp ({:08X})", id);
                    return;
                }
            }
        }
        // 0.53.0: the totem stands on its own spot round the camp's foundation, outside it like the well and the hitching post
        // (Arrange::SettleTotem, src/TotemSlotMath.h); every 2 s, once the ground is levelled and the foundation is in
        clock::time_point g_totemPlaceAt{};
        void TotemPlaceTick()
        {
            const auto now = clock::now();
            if (now < g_totemPlaceAt || !g_camps[kNeutral].active || !f.trophyRack) {
                return;
            }
            g_totemPlaceAt = now + 2s;
            for (const auto id : g_camps[kNeutral].objects) {
                if (auto* r = Ref(id); r && r->GetBaseObject() == f.trophyRack && !r->IsDeleted()) {
                    Arrange::SettleTotem(Arrange::OwnerId('C', "4"), id);
                }
            }
        }
        void RackTick(RE::PlayerCharacter* a_player)
        {
            if (!g_q.rackChecked) {
                g_q.rackChecked = true;
                if (!g_q.rackLoaded) {  // a save from before 0.52.0: what it had earned is mounted already (nothing earned is lost)
                    for (std::uint8_t i = 0; i < kSlotQuestCount; ++i) {
                        if (Earned(i) && !(i == kSlotSabreCat && g_q.stage[4] == 20)) {
                            g_q.mounted |= static_cast<std::uint16_t>(1u << i);
                        }
                    }
                    if (g_q.stage[4] >= 10 && g_q.stage[4] < 100) {
                        g_q.q4Sabre = 1;  // that quest began with a Sabre Cat pelt
                    }
                    logger::info("Ledger: older save, trophies mounted for what it had earned (mask {:04X})", g_q.mounted);
                }
                // 0.53.0: nothing is handed in. A save waiting to hand in Greymantle's pelt has finished Beast of the Hunt; the
                // retired Trophy Board is no longer an upgrade of an old Hunter's Camp.
                if (QuestsOn() && g_q.stage[2] == 60) {
                    g_q.ghostStep = 1;
                    Advance(2, 100);
                    PublishLedger();
                }
                g_hunter.mask &= ~(1u << BundleLayouts::kUpBoard);
                JournalSync();  // 0.53.1
                PublishCounts();
                if (g_q.lore) {
                    ElsaFollowerReady(LiveActor(g_q.apprentice));
                }
            }
            TotemDecide();  // 0.53.14 an older save keeps a totem it already has
            EnsureRack(a_player);
            TotemPlaceTick();
            ApplyRewards(a_player);
            RackSync();
            TotemIntroTick(a_player);
        }
        // 0.53.12: the companion wolf's upkeep, once a second: its follower state follows the vanilla CurrentFollowerFaction (a follower
        // framework or the vanilla 3-day wait can dismiss it too), a wolf dismissed away from the camp goes home (disabled until you are back
        // at the camp, then it is at its den), its name stays on it, and the naming window opens once the dialogue that asked for it closed.
        void ElsaTick(RE::PlayerCharacter* a_player)
        {
            auto* elsa = LiveActor(g_q.apprentice);
            if (g_elsaTradePending) {
                auto* ui = RE::UI::GetSingleton();
                if (ui && !ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
                    g_elsaTradePending = false;
                    if (elsa && IsElsa(elsa)) {
                        Native(elsa, "Actor", "OpenInventory", true);
                    }
                }
            }
            if (!elsa || !IsElsa(elsa)) {
                return;
            }
            if (InFollowerFaction(elsa)) {
                g_elsaHomeAt = {};
                return;
            }
            if (g_elsaHomeAt != clock::time_point{} && clock::now() >= g_elsaHomeAt && !elsa->IsInCombat()) {
                g_elsaHomeAt = {};
                if (!elsa->IsDisabled() && !PlayerAtCamp(a_player, 1500.0f)) {
                    elsa->Disable();
                    logger::info("Elsa Wolfsong: {:08X} dismissed away from camp; returning home when you visit camp", elsa->GetFormID());
                }
            }
            if (elsa->IsDisabled() && g_camps[LKind()].active && PlayerAtCamp(a_player)) {
                elsa->MoveTo(a_player);
                elsa->SetPosition(CampPoint(-140.0f, 150.0f), true);
                elsa->Enable(false);
                logger::info("Elsa Wolfsong: {:08X} is back at camp", elsa->GetFormID());
            }
        }
        void WolfMateTick(RE::PlayerCharacter* a_player)
        {
            SyncWolfNamedGlob();
            if (g_wolfNamePending) {
                auto* ui = RE::UI::GetSingleton();
                if (ui && !ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
                    g_wolfNamePending = false;
                    if (!::HW::Menu::OpenWolfName(g_hunter.wolfName)) {
                        Notify("Naming your wolf needs SKSE Menu Framework.");
                    }
                }
            }
            auto* w = LiveActor(g_hunter.wolfRef);
            if (!w || !IsWolfMate(w)) {
                return;
            }
            const bool inParty = InFollowerFaction(w);
            if (clock::now() - g_wolfMateCallAt > 5s && inParty != (g_hunter.wolfFollow != 0)) {
                g_hunter.wolfFollow = inParty ? 1 : 0;
                logger::info("Camp wolf: {:08X} {} (CurrentFollowerFaction)", w->GetFormID(), inParty ? "follows you" : "was dismissed");
                if (!inParty) {
                    w->GetActorRuntimeData().boolBits.reset(RE::Actor::BOOL_BITS::kPlayerTeammate);
                    g_wolfHomeAt = clock::now() + 8s;
                }
                PublishLedger();
            }
            if (const auto want = WolfDisplayName(); !w->GetDisplayFullName() || want != w->GetDisplayFullName()) {
                w->SetDisplayName(want, true);
            }
            if (g_hunter.wolfFollow) {
                g_wolfHomeAt = {};
                return;
            }
            if (g_wolfHomeAt != clock::time_point{} && clock::now() >= g_wolfHomeAt && !w->IsInCombat()) {
                g_wolfHomeAt = {};
                if (!w->IsDisabled() && !PlayerAtCamp(a_player, 1500.0f)) {
                    w->Disable();
                    logger::info("Camp wolf: {:08X} dismissed away from the camp: it goes home (back at its den when you are at the camp)", w->GetFormID());
                }
            }
            if (w->IsDisabled() && g_camps[LKind()].active && PlayerAtCamp(a_player)) {
                w->MoveTo(a_player);
                w->SetPosition(CampPoint(-120.0f, 200.0f), true);
                w->Enable(false);
                logger::info("Camp wolf: {:08X} is back at its den", w->GetFormID());
            }
        }
        void WolfTopicEnd(RE::FormID a_info, RE::Actor* a_speaker)
        {
            if (!a_speaker || !IsWolfMate(a_speaker)) {
                return;
            }
            auto id = [](RE::FormID a_local) {
                auto* f2 = QuestsForm(a_local);
                return f2 ? f2->GetFormID() : 0;
            };
            if (a_info == id(kWolfInfoRecruit)) {
                if (a_speaker->GetFormID() != g_hunter.wolfRef) {
                    logger::warn("Camp wolf: {:08X} answered Follow me but the camp wolf is {:08X}", a_speaker->GetFormID(), g_hunter.wolfRef);
                }
                WolfJoin(a_speaker);
                PublishLedger();
            } else if (a_info == id(kWolfInfoDismiss)) {  // the vanilla fragment (DismissAnimal) did the rest
                g_hunter.wolfFollow = 0;
                g_wolfMateCallAt = clock::now();
                g_wolfHomeAt = clock::now() + 8s;
                a_speaker->GetActorRuntimeData().boolBits.reset(RE::Actor::BOOL_BITS::kPlayerTeammate);
                logger::info("Camp wolf: {:08X} dismissed by talking to it", a_speaker->GetFormID());
                PublishLedger();
            } else if (a_info == id(kWolfInfoName)) {
                g_wolfNamePending = true;
                logger::info("Camp wolf: naming asked for");
            } else if (a_info == id(kWolfInfoWait) || a_info == id(kWolfInfoFollow) || a_info == id(kWolfInfoRefuse)) {
                logger::info("Camp wolf: line {:08X}", a_info);
            }
        }
        void ApplyWolfName(std::string a_name)
        {
            const std::string n = WolfNameMath::Normalize(a_name);
            g_hunter.wolfName = n;
            SyncWolfNamedGlob();
            if (auto* w = LiveActor(g_hunter.wolfRef); w && g_q.stage[1] >= 50) {
                w->SetDisplayName(WolfDisplayName(), true);
            }
            logger::info("Camp wolf: named '{}'", n);
            Notify(n.empty() ? std::string("Your wolf is the Camp Wolf again.") : std::format("Your wolf is called {} now.", n));
        }
        bool WolfNameable() { return WolfMateStage() && LiveActor(g_hunter.wolfRef) != nullptr; }
        // 0.53.12: HW_CampWolfRace wears what WolfRace wears: it is added at load to every armor addon made for wolves (the skins), and takes
        // the loaded WolfRace's skeleton and behavior paths, so the companion looks and moves as your wolves do (wolf replacers included).
        void InitWolfMate()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* rf = QuestsForm(kWolfMateRace);
            auto* mine = rf ? rf->As<RE::TESRace>() : nullptr;
            auto* wolf = RE::TESForm::LookupByID<RE::TESRace>(kWolfRace);
            if (dh && wolf) {
                // 0.55.9: patch A Dog's Life non-skin armor/backpack/harness/lantern/book ARMA addons so they render on WolfRace & HW_CampWolfRace
                if (const auto* adlFile = ::HW::Integrations::LookupModByName(dh, "ADogsLife.esp")) {
                    int adlPatched = 0;
                    for (auto* aa : dh->GetFormArray<RE::TESObjectARMA>()) {
                        if (!aa || aa->GetFile(0) != adlFile) {
                            continue;
                        }
                        if (aa->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kBody)) {
                            continue;  // skip full-body dog skin addons (slot 32); only patch gear/armor/backpacks/addons
                        }
                        auto& add = aa->additionalRaces;
                        bool  changed = false;
                        if (aa->race != wolf && std::ranges::find(add, wolf) == add.end()) {
                            add.push_back(wolf);
                            changed = true;
                        }
                        if (mine && aa->race != mine && std::ranges::find(add, mine) == add.end()) {
                            add.push_back(mine);
                            changed = true;
                        }
                        if (changed) {
                            ++adlPatched;
                        }
                    }
                    logger::info("Camp wolf: ADogsLife.esp detected; patched {} non-skin dog gear armor addon(s) for WolfRace{}", adlPatched, mine ? " + HW_CampWolfRace" : "");
                }
            }
            if (!dh || !mine || !wolf) {
                logger::info("Camp wolf: no HW_CampWolfRace (Hearthward - Quests.esp not loaded): the companion wolf walks with you as in 0.53.7");
                return;
            }
            int n = 0;
            for (auto* aa : dh->GetFormArray<RE::TESObjectARMA>()) {
                if (!aa) {
                    continue;
                }
                auto&      add = aa->additionalRaces;
                const bool forWolf = aa->race == wolf || std::ranges::find(add, wolf) != add.end();
                if (forWolf && aa->race != mine && std::ranges::find(add, mine) == add.end()) {
                    add.push_back(mine);
                    ++n;
                }
            }
            for (std::size_t i = 0; i < RE::SEXES::kTotal; ++i) {
                if (const char* m = wolf->skeletonModels[i].GetModel(); m && *m) {
                    mine->skeletonModels[i].SetModel(m);
                }
                if (const char* m = wolf->behaviorGraphs[i].GetModel(); m && *m) {
                    mine->behaviorGraphs[i].SetModel(m);
                }
            }
            logger::info("Camp wolf: HW_CampWolfRace {:08X} added to {} wolf armor addon(s); skeleton {}", mine->GetFormID(), n,
                mine->skeletonModels[0].GetModel() ? mine->skeletonModels[0].GetModel() : "");
        }
        void LedgerTick(RE::PlayerCharacter* a_player)
        {
            if (auto* perk = Own<RE::BGSPerk>(kSneakBowPerk); perk && g_hunter.learned && !Settings::Get().prepareUninstall && !a_player->HasPerk(perk)) {
                a_player->AddPerk(perk);
            }
            if (auto* qb = Own<RE::SpellItem>(kQuestBuffs); qb && a_player->HasSpell(qb)) {
                a_player->RemoveSpell(qb);  // 0.52.0: retired (the rewards are permanent once mounted on the Trophy Rack)
            }
            RackTick(a_player);
            {
                static auto s_pupAt = clock::now();
                if (clock::now() - s_pupAt >= 1s) {
                    s_pupAt = clock::now();
                    if (g_hunter.wolfRef) {
                        GuardPup(RE::TESForm::LookupByID<RE::Actor>(g_hunter.wolfRef), true);
                        WolfMateTick(a_player);  // 0.53.12
                    } else {
                        SyncWolfNamedGlob();
                    }
                    ElsaTick(a_player);  // 0.53.15
                }
            }
            if (g_wolfNamePending && !g_hunter.wolfRef) {
                g_wolfNamePending = false;
            }
            {
                static auto s_calmAt = clock::now();
                if (clock::now() - s_calmAt >= 1s) {  // 0.53.8
                    s_calmAt = clock::now();
                    PreyCalm::CalmPass();
                }
            }
            SyncCatsEyePower(a_player);
            PackBondUpkeep();
            if (!QuestsOn()) {
                return;
            }
            if (g_q.stage[1] >= 10 && g_hunter.wolfRef && !LiveActor(g_hunter.wolfRef)) {
                g_hunter.wolfRef = 0;  // lost: a new one comes to the den at the next set-up
                g_q.wolfBuffed = 0;
            }
            BeastUpkeep(a_player);
            StagUpkeep(a_player);
            if (g_q.stage[5] == 20 || g_q.stage[5] == 30) {
                Shadow(true);  // 0.52.0: she follows you through her first two lessons (skinning, the bow)
            }
            LoreUpkeep(a_player);
        }

        // ---- the Trophy Board menu and the Ledger page ----
        std::vector<std::function<void()>> g_boardActs;
        void OnBoardChoice(std::uint8_t a_button)
        {
            if (a_button < g_boardActs.size()) {
                auto fn = g_boardActs[a_button];
                QueueMain([fn] { fn(); });
            }
        }
        bool ShowButtons(const std::string& a_title, const std::vector<std::string>& a_labels)
        {
            const auto n = a_labels.size();
            auto       b = [&](std::size_t i) { return a_labels[i].c_str(); };
            switch (n) {
            case 1: return RE::MessageBoxMenu::Create(a_title.c_str(), OnBoardChoice, 0, 4, 10, b(0));
            case 2: return RE::MessageBoxMenu::Create(a_title.c_str(), OnBoardChoice, 0, 4, 10, b(0), b(1));
            case 3: return RE::MessageBoxMenu::Create(a_title.c_str(), OnBoardChoice, 0, 4, 10, b(0), b(1), b(2));
            case 4: return RE::MessageBoxMenu::Create(a_title.c_str(), OnBoardChoice, 0, 4, 10, b(0), b(1), b(2), b(3));
            case 5: return RE::MessageBoxMenu::Create(a_title.c_str(), OnBoardChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4));
            default: return RE::MessageBoxMenu::Create(a_title.c_str(), OnBoardChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4), b(5));
            }
        }
        // once per session, after the load: a save without 'HWK4' (from before 0.53.14) keeps a totem that already stands at its camp
        void TotemDecide()
        {
            if (g_q.totemDecided) {
                return;
            }
            if (!g_q.totemLoaded) {
                if (TotemProgress() || !RackRefs().empty()) {
                    g_q.totemUnlocked = 1;
                    logger::info("Hunter's Path: older save; the Hunter's Totem stays ({})", TotemProgress() ? "Ledger progress" : "it already stands at the camp");
                }
            } else if (!g_q.totemUnlocked && TotemUnlocked()) {
                g_q.totemUnlocked = 1;
            }
            g_q.totemDecided = true;
            logger::info("Hunter's Path: totem {} ({}/{} animals hunted), popup {}", g_q.totemUnlocked ? "unlocked" : "locked", std::min(g_q.totemHunts, kTotemHunts), kTotemHunts,
                g_q.totemIntro ? "shown" : "not shown yet");
        }
        // 0.53.14 the first time the Hunter's Totem is seen standing at camp (once per save): what this totem is
        void TotemIntroTick(RE::PlayerCharacter* a_player)
        {
            if (g_q.totemIntro || !TotemUnlocked() || !QuestsOn() || !a_player || !g_camps[kNeutral].active || !PlayerAtCamp(a_player, 1500.0f)) {
                g_q.totemSeenAt = {};
                return;
            }
            bool seen = false;
            for (auto* r : RackRefs()) {
                if (r->Is3DLoaded() && !r->IsDisabled()) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                g_q.totemSeenAt = {};
                return;
            }
            const auto now = clock::now();
            if (g_q.totemSeenAt == clock::time_point{}) {
                g_q.totemSeenAt = now;  // let it settle on its spot (Arrange::SettleTotem, every 2 s) before the popup
                return;
            }
            auto* ui = RE::UI::GetSingleton();
            if (now - g_q.totemSeenAt < 3s || !ui || a_player->IsInCombat()) {
                return;
            }
            // an explicit list, not UI::GameIsPaused (another mod or SkyrimSoulsRE can leave that true; see Arrange BlockedBy, 0.31.6)
            static const char* const kBusy[] = { "Console", "Dialogue Menu", "MessageBoxMenu", "InventoryMenu", "MagicMenu", "ContainerMenu", "BarterMenu",
                "GiftMenu", "FavoritesMenu", "MapMenu", "Journal Menu", "TweenMenu", "Sleep/Wait Menu", "LevelUp Menu", "StatsMenu", "Lockpicking Menu",
                "Book Menu", "Crafting Menu", "Training Menu", "RaceSex Menu", "Loading Menu", "Main Menu", "Fader Menu" };
            for (const auto* m : kBusy) {
                if (ui->IsMenuOpen(m)) {
                    return;
                }
            }
            g_boardActs.clear();
            g_boardActs.push_back([] {});
            if (ShowButtons(kTotemIntroText, { "I will heed it" })) {
                g_q.totemIntro = 1;
                logger::info("Hunter's Path: the totem's first-sighting popup shown");
            }
        }
        const char* RankTitle(std::int32_t r)
        {
            static constexpr const char* k[6] = { "Bare Camp", "Tracker", "Hunter", "Stalker", "Warden of the Wild", "Master of the Hunt" };
            return k[std::clamp(r, 0, 5)];
        }
        std::string QuestNow(std::int32_t a_q)
        {
            const auto& q = g_q;
            auto done = [](std::uint8_t a_slot) { return Mounted(a_slot) ? std::string("done, on the Hunter's Totem") : std::string("done: use the Hunter's Totem to mount it"); };
            switch (a_q) {
            case 1:
                return q.stage[1] >= 100 ? done(kSlotOrphans) : q.stage[1] >= 50 ? "grown: choose its place (Quest actions)" :
                       q.stage[1] >= 40 ? std::format("raising it ({}/5 days fed)", q.growFeeds) : q.stage[1] >= 20 ? "sleep at camp with the pup nearby" :
                       std::format("win its trust ({}/3 days fed)", q.pupFeeds);
            case 2:
                return q.stage[2] >= 100 ? done(kSlotBeast) : q.stage[2] >= 50 ? "kill Greymantle" :
                       q.stage[2] >= 20 ? std::format("follow the claw marks ({}/3)", (q.stage[2] - 20) / 10) : std::format("hunt wolves ({}/8)", std::min(q.q2Wolves, 8));
            case 3:
                return q.stage[3] >= 100 ? (q.stage[3] >= 110 ? "hunted, " : "spared, ") + done(kSlotWhiteStag) : q.stage[3] >= 40 ? "hunt the stag" :
                       q.stage[3] >= 30 ? "decide its fate" : q.stage[3] >= 20 ? std::format("stalk it ({:.0f}/60 s)", q.stalk) : "look for it at dawn, 5-8 am, clear weather";
            case 4:
                return q.stage[4] >= 100 ? done(kSlotSabreCat) : q.stage[4] >= 20 ? "mount the pair at the Hunter's Totem" :
                       std::format("hunt a sabre cat ({}) and a snowy sabre cat ({})", q.q4Sabre ? "done" : "to do", q.q4Snowy ? "done" : "to do");
            case 5:
                return q.stage[5] >= 100 ? done(kSlotApprentice) : q.stage[5] >= 40 ? "take down a wolf with her close by" :
                       q.stage[5] >= 30 ? std::format("arrows on targets or game ({}/20)", std::min(q.hits, 20)) :
                       q.stage[5] >= 20 ? std::format("skin animals with her close ({}/3)", std::min(q.skins, 3)) :
                       std::format("show her you can hunt ({}/4 animals)", std::min(q.appKills, 4));
            default:
                return "";
            }
        }
        // 0.53.0 the first quest in the Ledger order whose trophy is not on the totem yet (0: the totem is complete)
        std::int32_t CurrentQuest()
        {
            for (std::int32_t q = 1; q <= 5; ++q) {
                if (!Mounted(static_cast<std::uint8_t>(q - 1))) {
                    return q;
                }
            }
            return 0;
        }
        bool        Offerable(std::int32_t a_q) { return QuestsOn() && a_q == CurrentQuest() && g_q.stage[a_q] == 0; }
        std::string LedgerText()
        {
            const auto cur = CurrentQuest();
            std::string out = std::format("The Hunter's Totem stands {} of 5 tiers tall (Hunter rank {}, {}).", TotemLevel(), HunterRank(), RankTitle(HunterRank()));
            if (!QuestsOn()) {
                return out + "\n(Quests are off: bHunterQuests=0.)";
            }
            if (!TotemUnlocked()) {  // 0.53.14 the Hunter's Path
                return std::format("No Hunter's Totem stands at your camp yet. Hunt animals: {} of {} hunted. Then the Hunter's Path begins at your camp.",
                    std::min(g_q.totemHunts, kTotemHunts), kTotemHunts);
            }
            for (std::int32_t q = 1; q <= 5; ++q) {
                const auto st = g_q.stage[q] != 0 ? QuestNow(q) : q == cur ? std::string("offered at the Hunter's Totem") : std::format("comes after {}", kQuestName[q - 1]);
                out += std::format("\n{}. {}: {}", q, kQuestName[q], st);
            }
            std::string earned;
            for (std::uint8_t i = 0; i < kSlotQuestCount; ++i) {
                if (Earned(i)) {
                    earned += std::format("\n- {}{}", RewardText(i), Mounted(i) ? "" : " (not mounted yet)");
                }
            }
            if (!earned.empty()) {
                out += "\n\nRewards:" + earned;
            }
            return out;
        }
        void StartApprenticeLessons()
        {
            if (g_q.stage[5] != 10) {
                return;
            }
            Advance(5, 20);
            ShowCount(5, kLQSkins, 0, 20);
            Shadow(true);
            ElsaSay(1);
            Notify("\"Thank you! I'll stay close and watch.\" First lesson: skin 3 animals with her close by.");
        }
        void FinishApprentice()
        {
            if (g_q.stage[5] != 40) {
                return;
            }
            g_q.lore = 1;
            Advance(5, 100);
            PublishLedger();
            PlaceApprentice();
            ElsaFollowerReady(LiveActor(g_q.apprentice));
            ElsaSay(4);
            Notify("She makes her first quiver from the wolf's hide: Elsa is a journeyman hunter now, and she would follow you if you asked. Use the Hunter's Totem to mount her shield for Lore of the Hunt.");
        }
        void CallWolf()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (auto* w = LiveActor(g_hunter.wolfRef); w && player) {
                w->MoveTo(player);
                Notify("The wolf comes to you.");
            }
        }
        // the wolf's quest actions (Orphans of the Pack), from the progress view or the wolf itself; nothing is handed in at the totem
        bool HasQuestActions()
        {
            return QuestsOn() && (((g_q.stage[1] == 10 || g_q.stage[1] == 40) && LiveActor(g_hunter.wolfRef)) || g_q.stage[1] == 50 ||
                                     (g_q.stage[1] >= 40 && LiveActor(g_hunter.wolfRef)));
        }
        // 0.53.3: the wolf's actions are buttons on the Hearthward page (SKSE Menu Framework, Quests), not a pop-up at the totem
        std::vector<std::pair<std::string, std::function<void()>>> QuestActionList()
        {
            std::vector<std::pair<std::string, std::function<void()>>> v;
            if (!QuestsOn()) {
                return v;
            }
            auto add = [&](std::string a_label, std::function<void()> a_fn) { v.emplace_back(std::move(a_label), std::move(a_fn)); };
            if ((g_q.stage[1] == 10 || g_q.stage[1] == 40) && LiveActor(g_hunter.wolfRef)) {
                add("Feed the wolf", [] { FeedWolf(); });
            }
            // 0.54.0: follow-vs-stay choice removed; once grown, A Dog's Life manages companion behavior directly
            if (g_q.stage[1] >= 40 && LiveActor(g_hunter.wolfRef)) {
                add("Call the wolf", [] { CallWolf(); });
            }
            return v;
        }
        std::vector<std::string> QuestActionLabels()
        {
            std::vector<std::string> v;
            for (auto& [l, f] : QuestActionList()) {
                v.push_back(l);
            }
            return v;
        }
        void RunQuestAction(const std::string& a_label)
        {
            for (auto& [l, f] : QuestActionList()) {
                if (l == a_label) {
                    logger::info("Ledger: quest action '{}' (Hearthward page)", l);
                    f();
                    return;
                }
            }
        }
        [[maybe_unused]] void OpenQuestActions()
        {
            g_boardActs.clear();
            std::vector<std::string> labels;
            auto add = [&](std::string a_label, std::function<void()> a_fn) {
                labels.push_back(std::move(a_label));
                g_boardActs.push_back(std::move(a_fn));
            };
            if ((g_q.stage[1] == 10 || g_q.stage[1] == 40) && LiveActor(g_hunter.wolfRef)) {
                add("Feed the wolf", [] { FeedWolf(); });
            }
            // 0.54.0: follow-vs-stay choice removed; once grown, A Dog's Life manages companion behavior directly
            if (labels.size() < 5 && g_q.stage[1] >= 40 && LiveActor(g_hunter.wolfRef)) {
                add("Call the wolf", [] { CallWolf(); });
            }
            add("Back", [] {});
            ShowButtons("Hunter's Ledger: what needs doing", labels);
        }
        std::string OfferText(std::int32_t a_q)
        {
            static constexpr const char* k[6] = { "",
                "Orphans of the Pack\n\nA wolf pup watches the camp from the tree line. Win its trust with food over three days, see it through a night at camp, then raise it.\n\nReward, once its tier is on the Hunter's Totem: gentle animals (deer, elk, foxes, hares, goats, horkers and farm animals) no longer run from you, unless you attack one, and the wolf pup stays as your companion and can walk with you.",
                "Beast of the Hunt\n\nSomething big is killing at the edge of the marches. Hunt 8 wolves and their scars will show you where its trail starts.\n\nReward, once Greymantle's head is on the Hunter's Totem: Ghost Step, Sneak +10.",
                "The White Stag\n\nA white stag is seen near camp at dawn, in clear weather. Stalk it unseen and decide its fate.\n\nSpare it: Stag's Blessing, health regenerates 15% faster outdoors. Hunt it: its skull on the totem and White Stag's Vigor, Health +50.",
                "The Sabre Cat Pair\n\nSabre cats run in pairs, and some mates are white. Hunt a sabre cat and a snowy sabre cat, then mount their teeth on the totem.\n\nReward: Sabre's Bite, critical hits do 15% more damage.",
                "The Hunter's Apprentice\n\nA young hunter, Elsa, wants to learn the trade. Show her you can hunt, then teach her skinning, the bow and how to make her first quiver.\n\nReward: Lore of the Hunt, and a companion who would follow you." };
            return std::format("Hunter's Totem, tier {} of 5\n\n{}", a_q, k[a_q]);
        }
        void Accept(std::int32_t a_q)
        {
            if (!Offerable(a_q)) {
                return;
            }
            Advance(a_q, 10);
            switch (a_q) {
            case 1:
                ShowCount(1, kLQPup, 0, 10);
                PlaceQuestWolf();
                if (LiveActor(g_hunter.wolfRef)) {
                    Notify("A wolf pup watches the camp from the tree line (it has a quest marker).");
                }
                break;
            case 2:
                ShowCount(2, kLQWolves, std::min(g_q.q2Wolves, 8), 10);
                break;
            case 5:
                g_q.appKills = 0;
                PlaceApprentice();
                break;
            default:
                break;
            }
            Notify(std::format("Hunter's Totem: {} accepted.", kQuestName[a_q]));
        }
        void OfferQuest(std::int32_t a_q)
        {
            g_boardActs.clear();
            g_boardActs.push_back([a_q] { Accept(a_q); });
            g_boardActs.push_back([] {});
            ShowButtons(OfferText(a_q), { "Accept", "Not now" });
        }
        [[maybe_unused]] void ShowLedgerPage()
        {
            const auto text = LedgerText();
            g_boardActs.clear();
            g_boardActs.push_back([] {});
            ShowButtons(text, { "Close" });
        }
        [[maybe_unused]] void ShowQuestProgress(std::int32_t a_q)
        {
            g_boardActs.clear();
            std::vector<std::string> labels;
            if (HasQuestActions()) {
                labels.push_back("Quest actions");
                g_boardActs.push_back([] { OpenQuestActions(); });
            }
            labels.push_back("Hunter's Ledger");
            g_boardActs.push_back([] { ShowLedgerPage(); });
            labels.push_back("Close");
            g_boardActs.push_back([] {});
            ShowButtons(std::format("Hunter's Totem, tier {} of 5\n\n{}: {}.", TotemLevel(), kQuestName[a_q], QuestNow(a_q)), labels);
        }
        // 0.53.0 using the Hunter's Totem: one thing at a time, never a list to pick from.
        //   the current quest is finished -> its trophy goes up (a new tier, the reward starts), then the next quest is offered;
        //   the current quest is running  -> where it stands (and the wolf's actions, if any);
        //   the current quest is new      -> Accept / Not now;
        //   the totem is complete         -> the Ledger.
        // 0.53.3 (Renzo: no status pop-up and no Hunter's Ledger at the totem): the totem's only window is the offer (Accept / Not now);
        // anything else is a line in the corner, and the wolf's actions are on the Hearthward page (SKSE Menu Framework).
        void UseTotem()
        {
            if (!QuestsOn()) {
                Notify("The Hunter's Totem: its quests are off (Hearthward.ini).");
                return;
            }
            auto q = CurrentQuest();
            if (q != 0 && Earned(static_cast<std::uint8_t>(q - 1))) {
                while (q != 0 && Earned(static_cast<std::uint8_t>(q - 1))) {  // an older save may have more than one waiting
                    Mount(static_cast<std::uint8_t>(q - 1));
                    q = CurrentQuest();
                }
                if (q != 0 && g_q.stage[q] == 0) {
                    OfferQuest(q);
                }
                return;
            }
            if (q == 0) {
                Notify(std::format("The Hunter's Totem stands complete: {} of 5 tiers.", TotemLevel()));
            } else if (g_q.stage[q] == 0) {
                OfferQuest(q);
            } else {
                Notify(std::format("{}: {}.{}", kQuestName[q], QuestNow(q), QuestActionList().empty() ? "" : " (Quest actions: Hearthward page, Quests.)"));
            }
        }

        // ---- 0.53.13 debug: the quest stage stepper (Hearthward page > Advanced and Debug, behind "Enable debug tools") ----
        // One press completes the current stage of one quest and stops at the next one. It runs the same function play runs when
        // that stage is finished (journal stage and objectives, spawned actors, the wolf's growth and the companion swap, rewards,
        // the totem's tiers); only the counted part of the stage (food eaten, kills, skins, hits) is filled in instead of played.
        // A quest whose trophy is earned but not up yet has "mount it on the Hunter's Totem" as its next step (Mount(), as the totem
        // does). Nothing here runs unless the button is pressed; play is unchanged.
        void DebugKillOrRemove(RE::FormID a_id)
        {
            auto* a = LiveActor(a_id);
            if (!a) {
                return;
            }
            if (a->Is3DLoaded()) {
                a->KillImmediate();  // a body to loot, as in play (the death handler sees the stage already done and does nothing)
            } else {
                RE::FormID id = a_id;
                Unplace(id);
            }
        }
        std::string DebugStageNext(std::int32_t a_q, std::vector<std::string>* a_alts)
        {
            const auto s = g_q.stage[a_q];
            const auto slot = static_cast<std::uint8_t>(a_q - 1);
            if (s == 0) {
                return Offerable(a_q) ? "accept it (as Accept at the Hunter's Totem: stage 10, its first actors placed)" : "";
            }
            if (s >= 100 || (a_q == 2 && s == 60)) {
                if (a_q == 2 && s == 60) {
                    return "";  // an old save's hand-in stage: the totem tick finishes it by itself
                }
                return Mounted(slot) ? "" : std::format("mount its tier on the Hunter's Totem (reward: {})", RewardText(slot));
            }
            switch (a_q) {
            case 1:
                switch (s) {
                case 10: return "pup fed 3/3 days -> stage 30 (it comes into camp, to the den)";
                case 20: return "the old wolf-den step -> stage 30";
                case 30: return "a night at camp with the pup -> stage 40";
                case 40: return "fed 5/5 days -> stage 50 (full size)";
                case 50:
                    if (a_alts) {
                        a_alts->push_back("Wolf: walk with me");
                    }
                    return "Wolf: keep the camp -> stage 100 (companion wolf swapped in, Friend of the Wild earned)";
                default: return "";
                }
            case 2:
                switch (s) {
                case 10: return "8/8 wolves -> stage 20 (trail planned, first claw-marked stump placed)";
                case 20: return "first stump found -> stage 30 (second stump placed)";
                case 30: return "second stump found -> stage 40 (third stump placed)";
                case 40: return "third stump found -> stage 50 (Greymantle placed at its lair)";
                case 50: return "Greymantle killed -> stage 100 (Ghost Step earned, stumps removed)";
                default: return "";
                }
            case 3:
                switch (s) {
                case 10: return "the stag is found -> stage 20 (it is placed about 35 m from you if it is not out)";
                case 20: return "stalked 60/60 s -> stage 30";
                case 30:
                    if (a_alts) {
                        a_alts->push_back("Hunt it (stage 40)");
                    }
                    return "Spare it -> stage 100 (Stag's Blessing earned)";
                case 40: return "the stag killed -> stage 110 (White Stag's Vigor earned)";
                default: return "";
                }
            case 4:
                switch (s) {
                case 10: return "a sabre cat and a snowy sabre cat hunted -> stage 20";
                case 20: return "mount the pair on the Hunter's Totem -> stage 100 (Sabre's Bite)";
                default: return "";
                }
            case 5:
                switch (s) {
                case 10: return "4/4 animals hunted -> stage 20 (Elsa follows you to watch)";
                case 20: return "3/3 animals skinned with her close -> stage 30";
                case 30: return "20/20 arrows on target -> stage 40";
                case 40: return "a wolf taken down with her close -> stage 100 (she can be recruited, Lore of the Hunt earned)";
                default: return "";
                }
            default:
                return "";
            }
        }
        std::string DebugStageAsk(std::int32_t a_q)
        {
            const auto s = g_q.stage[a_q];
            if (s == 0) {
                const auto cur = CurrentQuest();
                return a_q == cur ? std::string("not accepted: offered at the Hunter's Totem") :
                                    std::format("not offered yet: the totem offers {} first", cur > 0 ? kQuestName[cur] : "nothing");
            }
            if (a_q == 2 && s == 60) {
                return "an old save's Greymantle hand-in (the totem finishes it)";
            }
            return QuestNow(a_q);
        }
        std::string DebugStageStep(std::int32_t a_q, std::int32_t a_alt)
        {
            if (a_q < 1 || a_q > 5) {
                return "no such Hunter's Ledger quest";
            }
            if (!QuestsOn()) {
                return "The Hunter's Ledger quests are off (Hearthward.ini bHunterQuests=0)";
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return "no player yet";
            }
            const auto  old = g_q.stage[a_q];
            const auto  slot = static_cast<std::uint8_t>(a_q - 1);
            const auto  oldTotem = TotemLevel();
            std::string fx;
            auto        exterior = [&] { return player->GetParentCell() && !player->GetParentCell()->IsInteriorCell() && player->GetWorldspace(); };
            auto        wolfFx = [&] {
                auto* w = LiveActor(g_hunter.wolfRef);
                return w ? std::format("wolf {:08X} '{}' scale {:.2f}{}", w->GetFormID(), w->GetDisplayFullName(), WolfScale(), IsWolfMate(w) ? ", companion record" : "") :
                           std::string(g_camps[LKind()].active ? "no wolf placed" : "no wolf placed (the camp is not set up: it comes at the next set-up)");
            };
            if (old == 0) {
                if (!Offerable(a_q)) {
                    return std::format("{} is not offered yet (the totem offers {} first)", kQuestName[a_q], CurrentQuest() > 0 ? kQuestName[CurrentQuest()] : "nothing");
                }
                Accept(a_q);
                fx = "accepted (Accept: journal stage 10, first objective)";
                if (a_q == 1) {
                    fx += "; " + wolfFx();
                } else if (a_q == 5) {
                    fx += LiveActor(g_q.apprentice) ? std::format("; Elsa {:08X} placed at camp", g_q.apprentice) : std::string("; Elsa not placed (the camp is not set up)");
                }
            } else if (old >= 100 || (a_q == 4 && old == 20)) {
                if (Mounted(slot)) {
                    return std::format("{} is done and already on the Hunter's Totem: nothing left to complete", kQuestName[a_q]);
                }
                Mount(slot);  // as the totem does: the tier, the reward, the rack (and The Sabre Cat Pair's stage 100)
                fx = std::format("mounted on the Hunter's Totem (height {} -> {}), reward applied: {}", oldTotem, TotemLevel(), RewardText(slot));
            } else {
                switch (a_q) {
                case 1:
                    if (old == 10) {
                        g_q.pupFeeds = std::max(g_q.pupFeeds, 3);
                        g_q.lastFeedDay = DayNow();
                        ShowCount(1, kLQPup, 3, 10);
                        PupTrustWon();
                        PlaceQuestWolf();
                        fx = "pup fed 3/3 (no food taken), PupTrustWon, wolf moved to the den; " + wolfFx();
                    } else if (old == 20) {
                        Advance(1, 30);
                        PlaceQuestWolf();
                        fx = "old den step closed (LedgerCheck); " + wolfFx();
                    } else if (old == 30) {
                        PupNightDone();
                        fx = "PupNightDone (the night at camp); " + wolfFx();
                    } else if (old == 40) {
                        g_q.growFeeds = std::max(g_q.growFeeds, 5);
                        g_q.lastFeedDay = DayNow();
                        ShowCount(1, kLQGrow, 5, 40);
                        WolfGrown();
                        PlaceQuestWolf();
                        fx = "fed 5/5 (no food taken), WolfGrown, full size; " + wolfFx();
                    } else if (old == 50) {
                        SettleWolf(a_alt == 1);
                        fx = std::format("SettleWolf({}): Orphans of the Pack earned; {}", a_alt == 1 ? "walk with me" : "keep the camp", wolfFx());
                    }
                    break;
                case 2:
                    if (old == 10) {
                        if (!exterior()) {
                            return "Beast of the Hunt: stand outdoors first (the trail is planned in the world you are in)";
                        }
                        g_q.q2Wolves = std::max(g_q.q2Wolves, 8);
                        ShowCount(2, kLQWolves, 8, 10);
                        WolvesHunted();
                        fx = std::format("8/8 wolves, WolvesHunted: trail planned, stump 1 placed {:.0f} m away", Dist2D(player->GetPosition(), g_q.q2Pos[0]) / kUnitsPerM);
                    } else if (old >= 20 && old <= 40) {
                        auto* ws = player->GetWorldspace();
                        if (!ws || ws->GetFormID() != g_q.q2World) {
                            return "Beast of the Hunt: the trail is in another world space; go back there first (as in play)";
                        }
                        const auto i = static_cast<std::int32_t>((old - 20) / 10);
                        FoundTree(i);
                        fx = i < 2 ? std::format("FoundTree({}): stump {} placed", i, i + 2) :
                                     std::format("FoundTree(2): Greymantle {} at its lair", LiveActor(g_q.beast) ? std::format("{:08X} placed", g_q.beast) : std::string("NOT placed"));
                    } else if (old == 50) {
                        const auto beast = g_q.beast;
                        BeastSlain();
                        DebugKillOrRemove(beast);
                        fx = "BeastSlain (Ghost Step earned, stumps removed), Greymantle killed";
                    }
                    break;
                case 3:
                    if (old == 10) {
                        if (!LiveActor(g_q.stag)) {
                            if (!exterior()) {
                                return "The White Stag: stand outdoors first (the stag is placed near you)";
                            }
                            PlaceStagNear(player, { 35.0f, 30.0f, 25.0f, 20.0f });
                        }
                        Advance(3, 20);
                        fx = LiveActor(g_q.stag) ? std::format("stag {:08X} out, {:.0f} m away (outside 5-8 am it slips away again, as in play)", g_q.stag,
                                                       Dist2D(player->GetPosition(), LiveActor(g_q.stag)->GetPosition()) / kUnitsPerM) :
                                                   std::string("stag NOT placed (no ground found)");
                    } else if (old == 20) {
                        g_q.stalk = 60.0f;
                        StagStalked();
                        fx = "stalked 60/60, StagStalked";
                    } else if (old == 30) {
                        if (a_alt == 1) {
                            StagHuntChosen();
                            fx = "StagHuntChosen (Hunt it)";
                        } else {
                            StagSpared();
                            fx = "StagSpared (Spare it): Stag's Blessing earned, the stag leaves";
                        }
                    } else if (old == 40) {
                        const auto stag = g_q.stag;
                        StagSlain();
                        DebugKillOrRemove(stag);
                        fx = "StagSlain: White Stag's Vigor earned, the stag killed";
                    }
                    break;
                case 4:
                    if (old == 10) {
                        g_q.q4Sabre = 1;
                        g_q.q4Snowy = 1;
                        SabrePairDone();
                        fx = "both cats counted, SabrePairDone";
                    }
                    break;
                case 5:
                    if (old == 10) {
                        g_q.appKills = std::max(g_q.appKills, 4);
                        StartApprenticeLessons();
                        fx = "4/4 animals, StartApprenticeLessons (Elsa shadows you, her line)";
                    } else if (old == 20) {
                        g_q.skins = std::max(g_q.skins, 3);
                        ShowCount(5, kLQSkins, 3, 20);
                        SkinLessonDone();
                        fx = "3/3 skins, SkinLessonDone";
                    } else if (old == 30) {
                        g_q.hits = std::max(g_q.hits, 20);
                        ShowCount(5, kLQHits, 20, 30);
                        RangeLessonDone();
                        fx = "20/20 hits, RangeLessonDone";
                    } else if (old == 40) {
                        FinishApprentice();
                        fx = "FinishApprentice: Elsa can be recruited, Lore of the Hunt earned";
                    }
                    break;
                default:
                    break;
                }
            }
            if (fx.empty()) {
                return std::format("{}: stage {} has nothing to complete here", kQuestName[a_q], old);
            }
            auto*      q = QuestOf(a_q);
            const auto line = std::format("DEBUG stage: {}: stage {} -> {} (journal {}): {}", kQuestName[a_q], old, g_q.stage[a_q], q ? q->GetCurrentStageID() : 0, fx);
            logger::info("{}", line);
            return line;
        }
        std::vector<::HW::DebugQuestRow> DebugStageRows()
        {
            std::vector<::HW::DebugQuestRow> v;
            for (std::int32_t i = 1; i <= 5; ++i) {
                ::HW::DebugQuestRow r;
                r.key = std::format("hl{}", i);
                r.name = std::format("Hunter's Ledger {}: {}", i, kQuestName[i]);
                auto* q = QuestOf(i);
                r.stage = std::format("stage {} (journal {}{}){}", g_q.stage[i], q ? static_cast<int>(q->GetCurrentStageID()) : -1, q && q->IsRunning() ? ", running" : "",
                    Mounted(static_cast<std::uint8_t>(i - 1)) ? ", on the totem" : "");
                r.ask = QuestsOn() ? DebugStageAsk(i) : std::string("quests are off (bHunterQuests=0)");
                r.next = QuestsOn() ? DebugStageNext(i, &r.alts) : std::string();
                v.push_back(std::move(r));
            }
            return v;
        }

        // ---- co-save (HWK2) ----
        void SaveLedger(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord('HWK2', 1)) {
                return;
            }
            auto w = [&](const auto& v) { a_intfc->WriteRecordData(v); };
            for (const auto s : g_q.stage) {
                w(s);
            }
            w(g_q.pupFeeds), w(g_q.growFeeds), w(g_q.lastFeedDay);
            w(g_q.q2Wolves), w(g_q.q2World);
            for (const auto& p : g_q.q2Pos) {
                w(p);
            }
            for (const auto t : g_q.trees) {
                w(t);
            }
            w(g_q.beast), w(g_q.beastBoosted);
            w(g_q.stag), w(g_q.stagDay), w(g_q.stalk);
            w(g_q.apprentice), w(g_q.skins), w(g_q.hits), w(g_q.lastProvDay), w(g_q.lastPeltWeek);
            w(g_q.packBond), w(g_q.ghostStep), w(g_q.stagReward), w(g_q.catsEye), w(g_q.lore), w(g_q.wolfBuffed);
        }
        void LoadLedger(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
        {
            if (a_version != 1) {
                logger::warn("Co-save: HWK2 version {} not understood; skipped", a_version);
                return;
            }
            auto r = [&](auto& v) { a_intfc->ReadRecordData(v); };
            for (auto& s : g_q.stage) {
                r(s);
            }
            r(g_q.pupFeeds), r(g_q.growFeeds), r(g_q.lastFeedDay);
            r(g_q.q2Wolves), r(g_q.q2World);
            for (auto& p : g_q.q2Pos) {
                r(p);
            }
            for (auto& t : g_q.trees) {
                r(t);
            }
            r(g_q.beast), r(g_q.beastBoosted);
            r(g_q.stag), r(g_q.stagDay), r(g_q.stalk);
            r(g_q.apprentice), r(g_q.skins), r(g_q.hits), r(g_q.lastProvDay), r(g_q.lastPeltWeek);
            r(g_q.packBond), r(g_q.ghostStep), r(g_q.stagReward), r(g_q.catsEye), r(g_q.lore), r(g_q.wolfBuffed);
            auto fix = [&](RE::FormID& a_id) {
                RE::FormID n = 0;
                a_id = (a_id && a_intfc->ResolveFormID(a_id, n)) ? n : 0;
            };
            fix(g_q.q2World);
            for (auto& t : g_q.trees) {
                fix(t);
            }
            fix(g_q.beast), fix(g_q.stag), fix(g_q.apprentice);
            logger::info("Co-save: HWK2 stages {}/{}/{}/{}/{} rewards PB{} GS{} ST{} CE{} LH{}", g_q.stage[1], g_q.stage[2], g_q.stage[3], g_q.stage[4], g_q.stage[5],
                g_q.packBond, g_q.ghostStep, g_q.stagReward, g_q.catsEye, g_q.lore);
        }

        // ---- co-save (HWK4, 0.53.14): the Hunter's Path totem unlock and its popup ----
        void SaveTotemPath(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord('HWK4', 1)) {
                return;
            }
            a_intfc->WriteRecordData(g_q.totemHunts);
            a_intfc->WriteRecordData(g_q.totemUnlocked);
            a_intfc->WriteRecordData(g_q.totemIntro);
        }
        void LoadTotemPath(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
        {
            if (a_version != 1) {
                logger::warn("Co-save: HWK4 version {} not understood; skipped", a_version);
                return;
            }
            a_intfc->ReadRecordData(g_q.totemHunts);
            a_intfc->ReadRecordData(g_q.totemUnlocked);
            a_intfc->ReadRecordData(g_q.totemIntro);
            g_q.totemLoaded = true;
            logger::info("Co-save: HWK4 animals hunted {}, totem unlocked {}, popup shown {}", g_q.totemHunts, g_q.totemUnlocked, g_q.totemIntro);
        }
        // ---- co-save (HWK3, 0.52.0): the Trophy Rack ----
        void SaveRack(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord('HWK3', 2)) {
                return;
            }
            a_intfc->WriteRecordData(g_q.mounted);
            a_intfc->WriteRecordData(g_q.q4Sabre), a_intfc->WriteRecordData(g_q.q4Snowy);
            a_intfc->WriteRecordData(g_q.orphansSet), a_intfc->WriteRecordData(g_q.elsaReady);
            a_intfc->WriteRecordData(g_q.appKills);  // 0.53.0 (v2)
        }
        void LoadRack(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
        {
            if (a_version != 1 && a_version != 2) {
                logger::warn("Co-save: HWK3 version {} not understood; skipped", a_version);
                return;
            }
            a_intfc->ReadRecordData(g_q.mounted);
            a_intfc->ReadRecordData(g_q.q4Sabre), a_intfc->ReadRecordData(g_q.q4Snowy);
            a_intfc->ReadRecordData(g_q.orphansSet), a_intfc->ReadRecordData(g_q.elsaReady);
            g_q.appKills = 0;
            if (a_version >= 2) {
                a_intfc->ReadRecordData(g_q.appKills);
            }
            g_q.rackLoaded = true;
            logger::info("Co-save: HWK3 v{} trophies mounted {:04X}, sabre pair {}/{}, wolf truce {}, Elsa {}, apprentice hunts {}", a_version, g_q.mounted, g_q.q4Sabre, g_q.q4Snowy, g_q.orphansSet, g_q.elsaReady, g_q.appKills);
        }

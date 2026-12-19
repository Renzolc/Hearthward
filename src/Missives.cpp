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

#include "Missives.h"
#include "Arrange.h"
#include "Settings.h"
#include "MissivesMath.h"
#include <random>

namespace HW::Missives
{
    namespace
    {
        constexpr float kWalkUp = 420.0f;  // 6 m: Missives' board triggers are about this deep
        // the holds Missives' jobs are written for: the name in the quest's editor ID, its hold location, how it is shown
        struct Hold { std::string_view key; const char* plugin; RE::FormID loc; const char* name; };
        constexpr Hold kHolds[] = {
            { "Whiterun"sv, "Skyrim.esm", 0x016772, "Whiterun Hold" }, { "Eastmarch"sv, "Skyrim.esm", 0x01676A, "Eastmarch" },
            { "Falkreath"sv, "Skyrim.esm", 0x01676F, "Falkreath Hold" }, { "Haafingar"sv, "Skyrim.esm", 0x016770, "Haafingar" },
            { "Hjaalmarch"sv, "Skyrim.esm", 0x01676E, "Hjaalmarch" }, { "Pale"sv, "Skyrim.esm", 0x01676D, "the Pale" },
            { "Reach"sv, "Skyrim.esm", 0x016769, "the Reach" }, { "Rift"sv, "Skyrim.esm", 0x01676C, "the Rift" },
            { "Winterhold"sv, "Skyrim.esm", 0x01676B, "Winterhold" }, { "Solstheim"sv, "Dragonborn.esm", 0x016E2A, "Solstheim" },
        };
        constexpr std::int32_t kHoldCount = static_cast<std::int32_t>(std::size(kHolds));

        struct Bounty
        {
            RE::TESQuest* quest{ nullptr };
            std::int32_t  hold{ -1 };
            std::uint32_t boardAlias{ 0xFFFFFFFF }, missiveAlias{ 0xFFFFFFFF };
            std::string   kind;  // "KillBandit", "TrackThief", ...
        };
        std::vector<Bounty>                           g_bounties;
        RE::TESBoundObject*                           g_board{ nullptr };
        std::array<RE::FormID, std::size(kHolds)>     g_holdLoc{};
        bool                                          g_resolved{ false };
        std::unordered_map<RE::FormID, std::chrono::steady_clock::time_point> g_tried;  // 0.53.6 last attempt (not saved)
        std::unordered_map<RE::FormID, float>         g_lastPost;  // camp board ref -> game day it last posted (co-save)
        std::int32_t                                  g_lastHold{ -1 };  // the hold the player was last seen in (a board in no location)
        struct Pending { RE::TESQuest* quest; std::uint32_t boardAlias, missiveAlias; RE::FormID board; std::chrono::steady_clock::time_point at; };
        std::vector<Pending>                          g_pending;
        std::mt19937                                  g_rng{ std::random_device{}() };
        std::string                                   g_last;  // the page's last result line

        // "_M_Quest<Hold><Kind>..." (and the same pattern under a short "_M<TAG>_Quest" prefix, as add-ons to Missives name theirs),
        // Kind Kill / Track (not KillPests: a chore, not a bounty)
        bool ParseBounty(std::string_view a_ed, std::int32_t& a_hold, std::string& a_kind)
        {
            if (!a_ed.starts_with("_M"sv)) {
                return false;
            }
            const auto q = a_ed.find("_Quest"sv);
            if (q == std::string_view::npos || q < 2 || q > 5) {
                return false;
            }
            for (std::size_t i = 2; i < q; ++i) {
                if (a_ed[i] < 'A' || a_ed[i] > 'Z') {
                    return false;
                }
            }
            {
                const auto pre = a_ed.substr(0, q + 6);
                auto rest = a_ed.substr(pre.size());
                for (std::int32_t h = 0; h < kHoldCount; ++h) {
                    if (!rest.starts_with(kHolds[h].key)) {
                        continue;
                    }
                    auto kind = rest.substr(kHolds[h].key.size());
                    if ((kind.starts_with("Kill"sv) || kind.starts_with("Track"sv)) && !kind.starts_with("KillPests"sv)) {
                        a_hold = h;
                        a_kind = std::string(kind);
                        return true;
                    }
                }
            }
            return false;
        }
        RE::TESForm* GetIsIDOf(RE::BGSRefAlias* a_alias)
        {
            for (auto* c = a_alias && a_alias->conditions ? a_alias->conditions->head : nullptr; c; c = c->next) {
                if (c->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetIsID) {
                    return static_cast<RE::TESForm*>(c->data.functionData.params[0]);
                }
            }
            return nullptr;
        }
        void Resolve()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (g_resolved || !dh) {
                return;
            }
            g_resolved = true;
            for (std::int32_t h = 0; h < kHoldCount; ++h) {
                g_holdLoc[h] = ::HW::Integrations::LookupFormID(dh, kHolds[h].loc, kHolds[h].plugin);
            }
            if (!::HW::Integrations::Installed(::HW::Integrations::Mod::kMissives)) {
                logger::info("Missives: not loaded; the camp Missive Board is not offered");
                return;
            }
            std::unordered_map<RE::TESBoundObject*, std::size_t> votes;
            for (auto* q : dh->GetFormArray<RE::TESQuest>()) {
                const char* ed = q ? q->GetFormEditorID() : nullptr;
                Bounty      b;
                if (!ed || !ParseBounty(ed, b.hold, b.kind) || q->eventID != RE::QuestEvent::kNone) {
                    continue;
                }
                b.quest = q;
                RE::TESBoundObject* base = nullptr;
                for (auto* a : q->aliases) {
                    if (!a || a->GetVMTypeID() != RE::BGSRefAlias::VMTYPEID) {
                        continue;
                    }
                    const std::string_view n = a->aliasName.c_str();
                    if (n == "MissiveBoard"sv) {
                        b.boardAlias = a->aliasID;
                        auto* f = GetIsIDOf(static_cast<RE::BGSRefAlias*>(a));
                        base = f ? f->As<RE::TESBoundObject>() : nullptr;
                    } else if (n == "Missive"sv) {
                        b.missiveAlias = a->aliasID;
                    }
                }
                if (!base || b.missiveAlias == 0xFFFFFFFF) {
                    continue;  // not a board job
                }
                ++votes[base];
                g_bounties.push_back(std::move(b));
            }
            std::size_t best = 0;
            for (const auto& [base, n] : votes) {
                if (n > best && base->Is(RE::FormType::Container)) {
                    best = n;
                    g_board = base;
                }
            }
            std::array<std::size_t, std::size(kHolds)> per{};
            for (const auto& b : g_bounties) {
                ++per[b.hold];
            }
            std::string holds;
            for (std::int32_t h = 0; h < kHoldCount; ++h) {
                if (per[h]) {
                    holds += std::format("{}{} {}", holds.empty() ? "" : ", ", kHolds[h].name, per[h]);
                }
            }
            logger::info("Missives: {} bounty jobs ({}); board container {:08X} ({} of them post to it)", g_bounties.size(), holds,
                g_board ? g_board->GetFormID() : 0, best);
        }
        std::int32_t HoldOfLocation(RE::BGSLocation* a_loc)
        {
            for (std::int32_t depth = 0; a_loc && depth < 10; a_loc = a_loc->parentLoc, ++depth) {
                for (std::int32_t h = 0; h < kHoldCount; ++h) {
                    if (g_holdLoc[h] && a_loc->GetFormID() == g_holdLoc[h]) {
                        return h;
                    }
                }
            }
            return -1;
        }
        void Notify(const std::string& a_msg)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_msg.c_str());
            logger::info("HUD: {}", a_msg);
        }
        RE::TESObjectREFR* AliasRef(RE::TESQuest* a_q, std::uint32_t a_alias)
        {
            RE::BSReadLockGuard l(a_q->aliasAccessLock);
            const auto it = a_q->refAliasMap.find(a_alias);
            return it != a_q->refAliasMap.end() ? it->second.get().get() : nullptr;
        }
        // ObjectReference.AddItem(akRef, 1, true) on the board, the way Missives' own scripts move a note in (an unscripted board is bound first)
        bool AddRefToBoard(RE::TESObjectREFR* a_board, RE::TESObjectREFR* a_item)
        {
            auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            auto* hp = vm ? vm->GetObjectHandlePolicy() : nullptr;
            auto* bp = vm ? vm->GetObjectBindPolicy() : nullptr;
            const auto handle = hp ? hp->GetHandleForObject(a_board->GetFormType(), a_board) : 0;
            if (!handle || !bp) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::Object> obj;
            if (!vm->FindBoundObject(handle, "ObjectReference", obj) || !obj) {
                if (!vm->CreateObject("ObjectReference", obj) || !obj) {
                    return false;
                }
                bp->BindObject(obj, handle);
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto* args = RE::MakeFunctionArguments(static_cast<RE::TESForm*>(a_item), static_cast<std::int32_t>(1), true);
            return vm->DispatchMethodCall(obj, "AddItem", args, cb);
        }
        // 0.53.16: TESQuest::IsRunning() is true for a quest never started (CommonLibSSE-NG: !stopping && !promoteTask, no enabled check),
        // so a new game's stopped jobs counted as "out on another board" and the camp board stayed empty
        bool Live(RE::TESQuest* a_q) { return MissivesMath::Live(a_q->IsEnabled(), a_q->IsStopping(), a_q->promoteTask.get() != nullptr); }
        // a started job straight onto the camp board: its board alias, and its note moved in (no settle delay)
        bool SettleNow(RE::TESQuest* a_q, std::uint32_t a_boardAlias, std::uint32_t a_missiveAlias, RE::TESObjectREFR* a_board)
        {
            if (!Live(a_q)) {
                return false;
            }
            if (AliasRef(a_q, a_boardAlias) != a_board) {
                a_q->ForceRefIntoAlias(a_boardAlias, a_board);
            }
            auto* note = AliasRef(a_q, a_missiveAlias);
            if (!note) {
                return false;  // aliases not filled yet: the pending check (next tick) finishes it
            }
            if (note->GetParentCell()) {
                AddRefToBoard(a_board, note);
            }
            return true;
        }
        std::size_t PostedOn(RE::TESObjectREFR* a_board)
        {
            std::size_t n = 0;
            for (const auto& b : g_bounties) {
                if (Live(b.quest) && b.quest->GetCurrentStageID() == 0 && AliasRef(b.quest, b.boardAlias) == a_board && AliasRef(b.quest, b.missiveAlias)) {
                    ++n;
                }
            }
            return n;
        }
        std::size_t Post(RE::TESObjectREFR* a_board, bool a_force)
        {
            const auto& s = Settings::Get();
            auto*       cal = RE::Calendar::GetSingleton();
            const float day = cal ? cal->GetDaysPassed() : 0.0f;
            g_lastPost[a_board->GetFormID()] = day;
            // 0.53.6: the hold is the camp's own: the board's location, else where you stand (a board is only posted to when you are at it),
            // else the last hold seen; never the nearest town
            std::int32_t hold = HoldOfLocation(a_board->GetCurrentLocation());
            if (hold < 0) {
                if (auto* pl = RE::PlayerCharacter::GetSingleton()) {
                    hold = HoldOfLocation(pl->GetCurrentLocation());
                }
            }
            if (hold < 0) {
                hold = g_lastHold;
            }
            if (hold < 0) {
                g_last = "The camp board could not tell which hold it is in; nothing posted.";
                Notify("Missive Board: this camp is in no hold Missives posts jobs for.");
                return 0;
            }
            std::vector<const Bounty*> free, taken;  // not running; running and still on a board (stage 0) elsewhere
            std::size_t                inHold = 0, running = 0, blocked = 0, underway = 0, stale = 0;
            for (const auto& b : g_bounties) {
                if (b.hold != hold) {
                    continue;
                }
                ++inHold;
                auto* file = b.quest->GetFile(0);
                if (file && ::HW::Integrations::Blocked(file->GetFilename())) {
                    ++blocked;
                } else {
                    auto*                   q = b.quest;
                    const MissivesMath::State st{ q->IsEnabled(), q->IsStopping(), q->promoteTask.get() != nullptr, q->IsStarting(), q->GetCurrentStageID(),
                        AliasRef(q, b.boardAlias) == a_board, AliasRef(q, b.missiveAlias) != nullptr };
                    switch (MissivesMath::Classify(st)) {
                    case MissivesMath::Job::kFree:
                        free.push_back(&b);
                        break;
                    case MissivesMath::Job::kElsewhere:
                        ++running;
                        taken.push_back(&b);
                        break;
                    case MissivesMath::Job::kStale:
                        // 0.53.16: running at stage 0, unclaimed, its note gone (a town board that never filled it): a clean stop and reset,
                        // then it is free for this board
                        q->Stop();
                        q->Reset();
                        ++stale;
                        logger::info("Missives: {} was running with no note; stopped and reset for the camp board", q->GetFormEditorID());
                        free.push_back(&b);
                        break;
                    case MissivesMath::Job::kOnThis:
                        break;  // counted by PostedOn
                    default:
                        ++underway;  // started by you, or starting
                    }
                }
            }
            std::ranges::shuffle(free, g_rng);
            std::size_t       have = PostedOn(a_board), started = 0;
            const std::size_t max = static_cast<std::size_t>(std::max(1, s.missiveMax));
            std::string names;
            for (const auto* b : free) {
                if (have >= max) {
                    break;
                }
                // 0.53.6 (Renzo, 7:23 PM: the board "generates 4 bounties"): it fills to its maximum (4) every time; the old chance per job
                // (iMissiveBountyChance) left a board with none, one or two
                if (b->quest->Start()) {
                    ++have;
                    ++started;
                    names += std::format("{}{}", names.empty() ? "" : ", ", b->kind);
                    if (!SettleNow(b->quest, b->boardAlias, b->missiveAlias, a_board)) {
                        g_pending.push_back({ b->quest, b->boardAlias, b->missiveAlias, a_board->GetFormID(), std::chrono::steady_clock::now() });
                    }
                } else {
                    logger::info("Missives: {} did not start", b->quest->GetFormEditorID());
                }
            }
            // when the hold's jobs are already out (a town board started them and nobody took them yet), the camp board takes the ones still
            // on a board: its alias is the camp board and the note moves in (the same AddItem the pending check uses)
            std::size_t adopted = 0;
            std::ranges::shuffle(taken, g_rng);
            for (const auto* b : taken) {
                if (have >= max) {
                    break;
                }
                auto* note = AliasRef(b->quest, b->missiveAlias);
                if (!note) {
                    continue;
                }
                b->quest->ForceRefIntoAlias(b->boardAlias, a_board);
                const bool ok = AddRefToBoard(a_board, note);
                logger::info("Missives: {} was on another board; set to the camp board {:08X}, note {:08X} moved in ({})", b->quest->GetFormEditorID(),
                    a_board->GetFormID(), note->GetFormID(), ok ? "AddItem dispatched" : "failed");
                if (ok) {
                    ++have;
                    ++adopted;
                    names += std::format("{}{} (taken over)", names.empty() ? "" : ", ", b->kind);
                }
            }
            started += adopted;
            g_last = std::format("{}: {} bount{} on the board ({} new, {} taken over; the hold has {} job(s): {} free, {} out elsewhere, {} under way, {} blocked).", kHolds[hold].name, have,
                have == 1 ? "y" : "ies", started - adopted, adopted, inHold, free.size(), running, underway, blocked);
            logger::info("Missives: camp board {:08X} in {}: posted {} ({}); {} on the board of at most {}; the hold has {} job(s): {} free, {} out on another board, {} under way, {} blocked, {} restarted",
                a_board->GetFormID(), kHolds[hold].name, started, names, have, max, inHold, free.size(), running, underway, blocked, stale);
            if (started) {
                Notify(std::format("Missive Board: {} new bount{} posted for {}.", started, started == 1 ? "y" : "ies", kHolds[hold].name));
            }
            return started;
        }
        // a started job's board alias and note: on the camp board (the closest loaded board takes it; another board loaded nearer is fixed here)
        void Settle()
        {
            const auto now = std::chrono::steady_clock::now();
            std::erase_if(g_pending, [&](const Pending& p) {
                if (now < p.at) {
                    return false;
                }
                auto* board = RE::TESForm::LookupByID<RE::TESObjectREFR>(p.board);
                if (!board || !Live(p.quest)) {
                    logger::info("Missives: {} is not running after its start", p.quest->GetFormEditorID());
                    return true;
                }
                if (AliasRef(p.quest, p.boardAlias) != board) {
                    p.quest->ForceRefIntoAlias(p.boardAlias, board);
                    logger::info("Missives: {}'s board was another; set to the camp board {:08X}", p.quest->GetFormEditorID(), p.board);
                }
                if (auto* note = AliasRef(p.quest, p.missiveAlias); note && note->GetParentCell()) {
                    const bool ok = AddRefToBoard(board, note);
                    logger::info("Missives: {}'s note {:08X} was not in a board; moved into the camp board ({})", p.quest->GetFormEditorID(), note->GetFormID(),
                        ok ? "AddItem dispatched" : "failed");
                }
                return true;
            });
        }

        // 0.53.4 for other mods (generic: no mod is named here). HW_CampMissiveBoards (FLST, Hearthward.esp 0xE1D) lists the standing camp
        // Missive Boards, kept by the DLL (the list is empty in the plugin and refilled at every load); and the mod event
        // "Hearthward_RefreshMissiveBoard", sent by a camp board (Form.SendModEvent on the board reference), refreshes that board now:
        // the hold's free bounty jobs, up to iMissiveBoardMax on it. A mod that fills boards can test a board against the list
        // (Game.GetFormFromFile(0xE1D, "Hearthward.esp") as FormList, no master) and leave camp boards to Hearthward.
        constexpr RE::FormID    kCampBoardsList = 0xE1D;
        constexpr RE::FormID    kCampMissiveBoardCont = 0xE1F;  // esp/build_ids.json CONT:HW_CampMissiveBoard  // esp/build_ids.json FLST:HW_CampMissiveBoards
        std::vector<RE::FormID> g_listed;
        RE::BGSListForm*        CampList()
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? ::HW::Integrations::LookupForm<RE::BGSListForm>(dh, kCampBoardsList, "Hearthward.esp") : nullptr;
        }
        void SyncList(bool a_active)
        {
            auto* fl = CampList();
            if (!fl) {
                return;
            }
            std::vector<RE::FormID> now;
            if (a_active) {
                for (auto* b : Arrange::BuiltRefs("Missive board")) {
                    now.push_back(b->GetFormID());
                }
            }
            std::ranges::sort(now);
            if (now == g_listed && fl->forms.size() == now.size()) {
                return;
            }
            fl->forms.clear();
            for (const auto id : now) {
                if (auto* r = RE::TESForm::LookupByID(id)) {
                    fl->forms.push_back(r);
                }
            }
            g_listed = std::move(now);
            logger::info("Missives: HW_CampMissiveBoards lists {} camp board(s)", g_listed.size());
        }
        void RefreshRequest(RE::FormID a_id)
        {
            RE::TESObjectREFR* board = nullptr;
            for (auto* b : Arrange::BuiltRefs("Missive board")) {
                if (b->GetFormID() == a_id) {
                    board = b;
                }
            }
            if (!board) {
                logger::info("Missives: a refresh was asked for {:08X}, which is not a camp Missive Board", a_id);
                return;
            }
            if (!Active()) {
                Notify("Missive Board: Missives is switched off in Mod Support.");
                return;
            }
            const auto n = Post(board, true);
            logger::info("Missives: camp board {:08X} refreshed on request ({} posted)", a_id, n);
            if (!n) {
                Notify(std::format("Missive Board: no new bounties ({} on the board, at most {}).", PostedOn(board), std::max(1, Settings::Get().missiveMax)));
            }
        }
        struct ModEventSink final : RE::BSTEventSink<SKSE::ModCallbackEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
            {
                if (a_e && a_e->sender && a_e->eventName == "Hearthward_RefreshMissiveBoard") {
                    const auto id = a_e->sender->GetFormID();
                    if (auto* t = SKSE::GetTaskInterface()) {
                        t->AddTask([id] { RefreshRequest(id); });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        ModEventSink g_modSink;
        // 0.53.16: opening an empty camp board posts to it at once
        struct ActivateSink final : RE::BSTEventSink<RE::TESActivateEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_e, RE::BSTEventSource<RE::TESActivateEvent>*) override
            {
                if (a_e && a_e->objectActivated && a_e->actionRef.get() == RE::PlayerCharacter::GetSingleton()) {
                    const auto id = a_e->objectActivated->GetFormID();
                    if (auto* t = SKSE::GetTaskInterface()) {
                        t->AddTask([id] {
                            if (!Active()) {
                                return;
                            }
                            for (auto* b : Arrange::BuiltRefs("Missive board")) {
                                if (b->GetFormID() == id && PostedOn(b) == 0) {
                                    Post(b, false);
                                }
                            }
                        });
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        ActivateSink g_activateSink;
    }

    void Install()
    {
        Resolve();
        if (auto* src = SKSE::GetModCallbackEventSource()) {
            src->AddEventSink(&g_modSink);  // 0.53.4 "Hearthward_RefreshMissiveBoard"
        }
        if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
            holder->AddEventSink<RE::TESActivateEvent>(&g_activateSink);  // 0.53.16
        }
    }
    RE::TESBoundObject* BoardBase()
    {
        Resolve();
        if (!Integrations::On(Integrations::Mod::kMissives) || !g_board) {
            return nullptr;
        }
        if (auto* dh = RE::TESDataHandler::GetSingleton()) {
            if (auto* f = ::HW::Integrations::LookupForm(dh, kCampMissiveBoardCont, "Hearthward.esp")) {
                if (auto* bo = f->As<RE::TESBoundObject>()) {
                    return bo;
                }
            }
        }
        return g_board;
    }
    bool Active() { return BoardBase() != nullptr && !g_bounties.empty(); }
    std::size_t BountyCount() { return g_bounties.size(); }

    void Tick()
    {
        Settle();
        SyncList(Active());  // 0.53.4 HW_CampMissiveBoards
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !Active()) {
            return;
        }
        if (const auto h = HoldOfLocation(player->GetCurrentLocation()); h >= 0) {
            g_lastHold = h;
        }
        auto*       cal = RE::Calendar::GetSingleton();
        const float day = cal ? cal->GetDaysPassed() : 0.0f;
        const auto  pp = player->GetPosition();
        for (auto* b : Arrange::BuiltRefs("Missive board")) {
            if (!b->Is3DLoaded() || b->GetWorldspace() != player->GetWorldspace() || (!player->GetWorldspace() && b->GetParentCell() != player->GetParentCell())) {
                continue;
            }
            const auto it = g_lastPost.find(b->GetFormID());
            // 0.53.16: a board never posted to (just built with the camp) fills the moment it loads, at any distance
            if (it != g_lastPost.end() && b->GetPosition().GetDistance(pp) > kWalkUp) {
                continue;
            }
            // 0.53.6: a camp board with nothing on it is tried again every 30 seconds you stand at it (the first fill, and a board whose jobs
            // were all out when it was first tried); a stocked one refreshes on its game-day schedule
            const auto now = std::chrono::steady_clock::now();
            auto&      tried = g_tried[b->GetFormID()];
            const bool empty = PostedOn(b) == 0;
            if (it == g_lastPost.end() || day - it->second >= Settings::Get().missiveRefreshDays || (empty && now - tried >= std::chrono::seconds(5))) {
                tried = now;
                Post(b, false);
            }
        }
    }
    std::size_t PostNow()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !Active()) {
            g_last = "Missives is not active.";
            return 0;
        }
        RE::TESObjectREFR* best = nullptr;
        float              bd = 1e30f;
        for (auto* b : Arrange::BuiltRefs("Missive board")) {
            if (b->Is3DLoaded() && b->GetWorldspace() == player->GetWorldspace()) {
                if (const float d = b->GetPosition().GetDistance(player->GetPosition()); d < bd) {
                    bd = d;
                    best = b;
                }
            }
        }
        if (!best) {
            g_last = "No camp Missive Board is loaded near you.";
            return 0;
        }
        return Post(best, true);
    }
    std::string Status()
    {
        Resolve();
        if (!Integrations::Installed(Integrations::Mod::kMissives)) {
            return "Missives is not loaded: the camp Missive Board is not offered.";
        }
        if (!Integrations::Enabled(Integrations::Mod::kMissives)) {
            return "Missives is switched off: the camp Missive Board recipe is hidden.";
        }
        std::string s = g_board ? std::format("{} bounty jobs found; the camp board is Missives' board container ({:08X}).", g_bounties.size(), g_board->GetFormID())
                                : std::string("Missives is loaded but no bounty job names a board: the camp Missive Board is not offered.");
        if (g_lastHold >= 0) {
            s += std::format(" Last hold seen: {}.", kHolds[g_lastHold].name);
        }
        if (!g_last.empty()) {
            s += " Last post: " + g_last;
        }
        return s;
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        const auto n = static_cast<std::uint32_t>(g_lastPost.size());
        a_intfc->WriteRecordData(n);
        for (const auto& [id, day] : g_lastPost) {
            a_intfc->WriteRecordData(id);
            a_intfc->WriteRecordData(day);
        }
    }
    void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
    {
        if (a_version != kVersion) {
            return;
        }
        std::uint32_t n = 0;
        a_intfc->ReadRecordData(n);
        for (std::uint32_t i = 0; i < n && i < 4096; ++i) {
            RE::FormID id = 0, nid = 0;
            float      day = 0.0f;
            a_intfc->ReadRecordData(id);
            a_intfc->ReadRecordData(day);
            if (a_intfc->ResolveFormID(id, nid)) {
                g_lastPost[nid] = day;
            }
        }
        logger::info("Co-save: {} camp Missive Board(s) with a last post day", g_lastPost.size());
    }
    void Revert()
    {
        g_lastPost.clear();
        g_pending.clear();
        g_tried.clear();
        g_listed.clear();  // 0.53.4: refilled by the next Tick
        if (auto* fl = CampList()) {
            fl->forms.clear();
        }
        g_lastHold = -1;
        g_last.clear();
    }
}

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

// 0.10.0 Site Ledgers. A data-driven copy of the Hunter's Ledger (HunterLedger.inl) for the other sites: a board
// placed with the site (offerings -> points -> ranks I-V), upgrades built from the board (pieces placed by the
// DLL, rested effects, provisions, stations), five quests run by a small step engine and mirrored in the journal,
// unique foes at the end of marker trails, and a companion. Rested gating: the site's ranks/rewards/upgrade
// spells ride on the host's own sleep buff (Lair/Bundles add and remove it), so they last exactly as long.
#include "Sites.h"
#include "Bundles.h"
#include "Lair.h"
#include "Settings.h"
#include "SiteTypes.h"
#include "SleepEvent.h"
#include "SiteDefs.inl"

namespace HW::Sites
{
    namespace
    {
        using namespace std::chrono_literals;
        using clock = std::chrono::steady_clock;
        using namespace Data;

        constexpr const char* kPlugin = "Renzo-Hearthward.esp";
        constexpr std::uint32_t kRecord = 'HWS1';
        constexpr std::uint32_t kVersion = 1;
        constexpr std::int32_t  kRankPoints[5] = { 10, 35, 80, 150, 260 };
        constexpr RE::FormID    kLairStorageRef = 0x805, kCaravanTrunkRef = 0xE19;
        constexpr RE::FormID    kOffChest = 0x01, kOffChestRef = 0x2F, kHoldingMarker = 0x806;
        constexpr RE::FormID    kOffMarker = 0x02, kOffStation = 0x06, kOffQuest = 0x09, kOffRank = 0x0E;
        constexpr RE::FormID    kPlayerFaction = 0x00000DB1, kMarriedFaction = 0x000C6472, kLoversComfort = 0x000CDA1D, kGold = 0x0000000F;
        constexpr float         kUnitsPerM = 70.0f;
        constexpr std::size_t   kN = std::size(kSites);
        constexpr std::size_t   kProvSlots = 17;  // 12 upgrades + 5 quests

        struct Trail
        {
            RE::FormID   world{ 0 };
            RE::NiPoint3 pos[4]{};
            RE::FormID   marker{ 0 };
            RE::FormID   foe{ 0 };
            std::int32_t quest{ -1 };
            std::uint8_t found{ 0 };    // markers found (0-3)
            std::uint8_t boosted{ 0 };  // foe Health raised
            std::uint8_t planned{ 0 };
        };
        struct State
        {
            std::int32_t                           points{ 0 };
            std::uint32_t                          mask{ 0 };
            std::array<std::uint16_t, 5>           stage{};
            std::array<std::int32_t, 5>            count{};
            std::array<std::int32_t, 5>            since{};  // game day the current step began
            std::array<std::vector<RE::FormID>, 5> seen;     // distinct locations / objects of the current step
            Trail                                  trail;
            std::array<std::int32_t, kProvSlots>   provDay{};
            std::array<float, 3>                   stationAt{};  // game hours (cure) / day + 1 (study) of the last use
            std::int32_t                           healDay{ -1 };
            float                                  loverUntil{ 0.0f };
            std::vector<RE::FormID>                refs;  // board + upgrade pieces
            std::uint32_t                          builtMask{ 0 };
            std::uint8_t                           builtBoard{ 0 };
            RE::NiPoint3                           builtAt{};
            RE::FormID                             companion{ 0 };
            RE::FormID                             npc{ 0 };
            std::int32_t                           npcQuest{ -1 };
            std::uint8_t                           follow{ 0 };
            // not saved
            bool                                   refreshSpells{ true };
            bool                                   verify{ true };
        };
        std::array<State, kN> g_s{};
        float                 g_sleepStart{ 0.0f };
        RE::FormID            g_lastLocation{ 0 };
        clock::time_point     g_lastSlow{};

        // ---- small helpers ----
        float HoursNow()
        {
            auto* cal = RE::Calendar::GetSingleton();
            return cal ? cal->GetHoursPassed() : 0.0f;
        }
        std::int32_t DayNow() { return static_cast<std::int32_t>(std::floor(HoursNow() / 24.0f)); }
        void         Notify(const std::string& a_text)
        {
            RE::SendHUDMessage::ShowHUDMessage(a_text.c_str());
            logger::info("HUD: {}", a_text);
        }
        void         QueueMain(std::function<void()> a_fn)
        {
            if (auto* t = SKSE::GetTaskInterface()) {
                t->AddTask(std::move(a_fn));
            }
        }
        RE::TESObjectREFR* Ref(RE::FormID a_id)
        {
            auto* r = a_id ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_id) : nullptr;
            return (r && !r->IsDeleted()) ? r : nullptr;
        }
        RE::Actor* LiveActor(RE::FormID a_id)
        {
            auto* a = a_id ? RE::TESForm::LookupByID<RE::Actor>(a_id) : nullptr;
            return (a && !a->IsDead() && !a->IsDeleted()) ? a : nullptr;
        }
        RE::TESForm* Lookup(const Form& a_f)
        {
            if (!a_f.plugin || !a_f.id) {
                return nullptr;
            }
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? dh->LookupForm(a_f.id, a_f.plugin) : nullptr;
        }
        template <class T>
        T* Own(RE::FormID a_local)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            return dh ? dh->LookupForm<T>(a_local, kPlugin) : nullptr;
        }
        RE::TESBoundObject* Bound(const Form& a_f)
        {
            auto* f = Lookup(a_f);
            return f ? f->As<RE::TESBoundObject>() : nullptr;
        }
        std::int32_t CountItem(RE::PlayerCharacter* a_player, RE::TESBoundObject* a_obj)
        {
            if (!a_player || !a_obj) {
                return 0;
            }
            std::int32_t n = 0;
            for (const auto& [obj, cnt] : a_player->GetInventoryCounts([&](RE::TESBoundObject& o) { return &o == a_obj; })) {
                n += cnt;
            }
            return n;
        }
        void Take(RE::PlayerCharacter* a_player, RE::TESBoundObject* a_obj, std::int32_t a_n)
        {
            if (a_player && a_obj && a_n > 0) {
                a_player->RemoveItem(a_obj, a_n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            }
        }
        float        Dist2D(const RE::NiPoint3& a, const RE::NiPoint3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
        RE::NiPoint3 Local(const RE::NiPoint3& a_center, float a_heading, float a_x, float a_y)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            return { a_center.x + a_x * c + a_y * s, a_center.y - a_x * s + a_y * c, a_center.z };
        }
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
        const char* Roman(std::int32_t a_r)
        {
            static constexpr const char* k[6] = { "0", "I", "II", "III", "IV", "V" };
            return k[std::clamp(a_r, 0, 5)];
        }
        std::int32_t RankOf(std::int32_t a_points)
        {
            std::int32_t r = 0;
            while (r < 5 && a_points >= kRankPoints[r]) {
                ++r;
            }
            return r;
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
        void Unplace(RE::FormID& a_id)
        {
            if (auto* r = Ref(a_id)) {
                r->Disable();
                r->SetDelete(true);
            }
            a_id = 0;
        }
        bool Rested(const SiteDef& d)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* buff = Own<RE::SpellItem>(d.baseBuff);
            return player && buff && player->HasSpell(buff);
        }
        bool On() { return Settings::Get().siteLedgers; }

        // ---- host frames ----
        struct Frame
        {
            RE::NiPoint3       center{};
            float              heading{ 0.0f };
            float              zOrigin{ 0.0f };
            float              radius{ 0.0f };
            RE::FormID         worldspace{ 0 };
            RE::TESObjectREFR* anchor{ nullptr };
        };
        bool HostFrame(const SiteDef& d, Frame& f)
        {
            if (d.host == 0) {
                if (Lair::StandingLair() != d.key) {
                    return false;
                }
                Lair::Frame lf;
                if (!Lair::StandingFrame(lf)) {
                    return false;
                }
                f = Frame{ lf.center, lf.heading, lf.zOrigin, lf.radius, lf.worldspace, lf.anchor };
                return true;
            }
            Bundles::CampInfo ci;
            if (!Bundles::CampFrame(d.host, ci)) {
                return false;
            }
            f = Frame{ ci.center, ci.heading, ci.groundZ, ci.radius, ci.worldspace, ci.anchor };
            return true;
        }
        bool PlayerAt(const SiteDef& d, float a_extra = 0.0f)
        {
            Frame f;
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !HostFrame(d, f)) {
                return false;
            }
            auto* ws = player->GetWorldspace();
            return ws && ws->GetFormID() == f.worldspace && Dist2D(player->GetPosition(), f.center) < f.radius + a_extra;
        }
        RE::NiPoint3 SitePoint(const Frame& f, float a_x, float a_y, float a_z, bool a_yard)
        {
            auto p = Local(f.center, f.heading, a_x, a_y);
            if (a_yard) {
                float h = f.zOrigin;
                GroundAt(p.x, p.y, f.center.z, h);
                p.z = h + a_z;
            } else {
                p.z = f.zOrigin + a_z;
            }
            return p;
        }
        RE::TESObjectREFR* Storage(const SiteDef& d)
        {
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (d.storage == 0) {
                return Ref(dh->LookupFormID(kLairStorageRef, kPlugin));
            }
            if (d.storage == 2) {
                return Ref(dh->LookupFormID(kCaravanTrunkRef, kPlugin));
            }
            return Ref(dh->LookupFormID(d.block + kOffChestRef, kPlugin));  // the site chest (persistent; waits in the holding cell)
        }
        // ---- camp chests: one persistent ref per site, moved in with the camp and home again on pack-up (contents kept) ----
        bool IsChestPiece(const SiteDef& d, const Piece& p)
        {
            return d.storage == 1 && p.base.plugin && std::string_view(p.base.plugin) == kPlugin && p.base.id == d.block + kOffChest;
        }
        void ChestHome(const SiteDef& d)
        {
            if (d.storage != 1) {
                return;
            }
            auto* dh = RE::TESDataHandler::GetSingleton();
            auto* chest = Storage(d);
            auto* mark = Ref(dh->LookupFormID(kHoldingMarker, kPlugin));
            if (!chest || !mark || chest->GetParentCell() == mark->GetParentCell()) {
                return;
            }
            chest->MoveTo(mark);
            logger::info("Sites: {} chest back in the holding cell", d.key);
        }

        // ---- journal mirror (the vanilla Quest natives through the VM, as in the Hunter's Ledger) ----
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
                    logger::warn("Sites: no VM object for {:08X} ({})", a_form->GetFormID(), a_class);
                    return false;
                }
                vm->BindObject(obj, handle, false);
            }
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
            auto*      args = RE::MakeFunctionArguments(std::forward<Args>(a_args)...);
            const bool ok = vm->DispatchMethodCall(obj, a_fn, args, cb);
            if (!ok) {
                logger::warn("Sites: {}.{} on {:08X} was not dispatched", a_class, a_fn, a_form->GetFormID());
            }
            return ok;
        }
        RE::TESQuest* QuestOf(const SiteDef& d, std::int32_t a_q) { return Own<RE::TESQuest>(d.block + kOffQuest + static_cast<RE::FormID>(a_q)); }
        void          Alias(const SiteDef& d, std::int32_t a_q, RE::TESObjectREFR* a_ref)
        {
            if (auto* q = QuestOf(d, a_q); q && a_ref && q->IsRunning()) {
                q->ForceRefIntoAlias(0, a_ref);
            }
        }
        std::int32_t RankNow(std::size_t a_i) { return RankOf(g_s[a_i].points); }
        void         BeginStep(std::size_t a_i, std::int32_t a_q);
        void         Complete(std::size_t a_i, std::int32_t a_q);
        void         Rebuild(std::size_t a_i);
        void         SetStage(std::size_t a_i, std::int32_t a_q, std::uint16_t a_stage)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  prev = s.stage[a_q];
            if (a_stage <= prev) {
                return;
            }
            s.stage[a_q] = a_stage;
            logger::info("Sites: {} Q{} stage {} -> {}", d.key, a_q + 1, prev, a_stage);
            auto* q = QuestOf(d, a_q);
            if (!q) {
                return;
            }
            const auto last = static_cast<std::uint16_t>(10 * d.quests[a_q].steps.size());
            Native(q, "Quest", "SetCurrentStageID", static_cast<std::int32_t>(a_stage));
            if (prev >= 10 && prev <= last) {
                Native(q, "Quest", "SetObjectiveCompleted", static_cast<std::int32_t>(prev), true);
            }
            if (a_stage >= 10 && a_stage <= last) {
                Native(q, "Quest", "SetObjectiveDisplayed", static_cast<std::int32_t>(a_stage), true, false);
            }
        }
        std::int32_t StepIdx(std::size_t a_i, std::int32_t a_q)
        {
            const auto st = g_s[a_i].stage[a_q];
            const auto n = static_cast<std::int32_t>(kSites[a_i].quests[a_q].steps.size());
            if (st < 10 || st >= 100) {
                return -1;
            }
            const auto idx = st / 10 - 1;
            return idx < n ? idx : -1;
        }
        const Step* CurStep(std::size_t a_i, std::int32_t a_q)
        {
            const auto idx = StepIdx(a_i, a_q);
            return idx < 0 ? nullptr : &kSites[a_i].quests[a_q].steps[idx];
        }
        void NextStep(std::size_t a_i, std::int32_t a_q)
        {
            const auto idx = StepIdx(a_i, a_q);
            if (idx < 0) {
                return;
            }
            const auto& q = kSites[a_i].quests[a_q];
            if (idx + 1 >= static_cast<std::int32_t>(q.steps.size())) {
                Complete(a_i, a_q);
                return;
            }
            SetStage(a_i, a_q, static_cast<std::uint16_t>(10 * (idx + 2)));
            BeginStep(a_i, a_q);
            Notify(std::format("{}: {}", q.name, q.steps[idx + 1].objective));
        }
        void Progress(std::size_t a_i, std::int32_t a_q, const Step& a_st)
        {
            auto& s = g_s[a_i];
            if (s.count[a_q] >= a_st.n) {
                NextStep(a_i, a_q);
            } else {
                Notify(std::format("{} ({}/{})", a_st.objective, s.count[a_q], a_st.n));
            }
        }

        // ---- unique foes: three markers 150/50/50 m out, the foe 40 m past the last (Greymantle's trail) ----
        float        RandAngle() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX) * 2.0f * std::numbers::pi_v<float>; }
        RE::NiPoint3 Toward(const RE::NiPoint3& a_from, float a_angle, float a_dist) { return { a_from.x + a_dist * std::cos(a_angle), a_from.y + a_dist * std::sin(a_angle), a_from.z }; }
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
        bool PlanTrail(std::size_t a_i, std::int32_t a_q)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!ws) {
                return false;  // indoors: plan when the player is outside
            }
            auto&      t = g_s[a_i].trail;
            Frame      f;
            const bool here = HostFrame(kSites[a_i], f) && f.worldspace == ws->GetFormID();
            const auto origin = here ? f.center : player->GetPosition();
            const float a = RandAngle();
            t = Trail{};
            t.world = ws->GetFormID();
            t.quest = a_q;
            t.pos[0] = Toward(origin, a, 150.0f * kUnitsPerM);
            t.pos[1] = Toward(t.pos[0], a + 0.5f, 50.0f * kUnitsPerM);
            t.pos[2] = Toward(t.pos[1], a - 0.4f, 50.0f * kUnitsPerM);
            t.pos[3] = Toward(t.pos[2], a, 40.0f * kUnitsPerM);
            for (auto& p : t.pos) {
                p.z = origin.z;
            }
            t.planned = 1;
            logger::info("Sites: {} Q{} trail planned in {:08X} from ({:.0f},{:.0f})", kSites[a_i].key, a_q + 1, t.world, origin.x, origin.y);
            return true;
        }
        void PlaceTrailRef(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       t = g_s[a_i].trail;
            if (t.found < 3) {
                if (!Ref(t.marker)) {
                    if (auto* m = PlaceAt(Own<RE::TESBoundObject>(d.block + kOffMarker), t.pos[t.found], true)) {
                        t.marker = m->GetFormID();
                        Alias(d, t.quest, m);
                    }
                }
                return;
            }
            if (auto* foe = t.foe ? RE::TESForm::LookupByID<RE::Actor>(t.foe) : nullptr; foe && !foe->IsDeleted()) {
                return;
            }
            const auto idx = StepIdx(a_i, t.quest);
            if (idx < 0) {
                return;
            }
            const auto& u = d.uniques[d.quests[t.quest].steps[idx].arg];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            auto        pos = t.pos[3];
            if (player && !GroundAt(pos.x, pos.y, player->GetPositionZ(), pos.z)) {
                pos.z = player->GetPositionZ();
            }
            if (auto* r = PlaceAt(Bound(u.base), pos, true)) {
                t.foe = r->GetFormID();
                t.boosted = 0;
                r->SetDisplayName(u.name, true);
                if (u.scale != 1.0f) {
                    r->SetScale(u.scale);
                }
                if (auto* trophy = Bound(u.trophy)) {
                    r->AddObjectToContainer(trophy, nullptr, 1, nullptr);
                }
                Alias(d, t.quest, r);
                logger::info("Sites: {} placed {} {:08X}", d.key, u.name, t.foe);
            }
        }
        void ClearTrail(std::size_t a_i)
        {
            auto& t = g_s[a_i].trail;
            Unplace(t.marker);
            t = Trail{};
        }
        void TrailUpkeep(std::size_t a_i, RE::PlayerCharacter* a_player)
        {
            auto& t = g_s[a_i].trail;
            if (t.quest < 0) {
                return;
            }
            const auto* st = CurStep(a_i, t.quest);
            if (!st || st->t != StepT::kUnique) {
                ClearTrail(a_i);
                return;
            }
            if (!t.planned && !PlanTrail(a_i, t.quest)) {
                return;
            }
            auto* ws = a_player->GetWorldspace();
            if (!ws || ws->GetFormID() != t.world) {
                return;
            }
            PlaceTrailRef(a_i);
            const auto& u = kSites[a_i].uniques[st->arg];
            if (t.found < 3) {
                auto* m = Ref(t.marker);
                if (!m) {
                    return;
                }
                const float dist = Dist2D(a_player->GetPosition(), m->GetPosition());
                if (dist < 80.0f * kUnitsPerM && !m->extraList.HasType(RE::ExtraDataType::kTextDisplayData)) {
                    float z = 0.0f;  // the cell is loaded now: put the marker on the ground
                    if (GroundAt(m->GetPositionX(), m->GetPositionY(), a_player->GetPositionZ(), z)) {
                        m->SetPosition(RE::NiPoint3{ m->GetPositionX(), m->GetPositionY(), z });
                    }
                    m->SetDisplayName(m->GetDisplayFullName(), true);  // also marks "grounded"
                }
                if (dist < 6.0f * kUnitsPerM) {
                    static constexpr const char* kHint[3] = { "The trail goes on.", "Fresher signs. It is close now.", "Its lair can't be far." };
                    Notify(std::format("{}. {}", m->GetDisplayFullName(), kHint[t.found]));
                    Unplace(t.marker);
                    ++t.found;
                    PlaceTrailRef(a_i);
                    if (t.found == 3) {
                        Notify(std::format("{} is near.", u.name));
                    }
                }
                return;
            }
            auto* foe = t.foe ? RE::TESForm::LookupByID<RE::Actor>(t.foe) : nullptr;
            if (foe && foe->IsDead()) {
                const auto q = t.quest;
                ClearTrail(a_i);
                Notify(std::format("{} is laid low. Take what it carried.", u.name));
                NextStep(a_i, q);
                return;
            }
            if (foe && !t.boosted && foe->Is3DLoaded()) {
                auto*       av = foe->AsActorValueOwner();
                const float base = av->GetBaseActorValue(RE::ActorValue::kHealth);
                av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kHealth, base * (u.hp - 1.0f));
                t.boosted = 1;
            }
        }

        // ---- steps ----
        void BeginStep(std::size_t a_i, std::int32_t a_q)
        {
            auto& s = g_s[a_i];
            s.count[a_q] = 0;
            s.seen[a_q].clear();
            s.since[a_q] = DayNow();
            const auto* st = CurStep(a_i, a_q);
            if (st && st->t == StepT::kUnique) {
                ClearTrail(a_i);
                s.trail.quest = a_q;
                PlanTrail(a_i, a_q);
            }
        }
        void Complete(std::size_t a_i, std::int32_t a_q)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto& q = d.quests[a_q];
            SetStage(a_i, a_q, 100);
            auto* player = RE::PlayerCharacter::GetSingleton();
            for (const auto& r : q.rewards) {
                if (r.t == RewT::kItem) {
                    if (auto* it = Bound(r.form); it && player) {
                        player->AddObjectToContainer(it, nullptr, r.n, nullptr);
                    }
                } else if (r.t == RewT::kPoints) {
                    s.points += r.n;
                } else if (r.t == RewT::kProv) {
                    s.provDay[12 + a_q] = DayNow();
                }
            }
            s.refreshSpells = true;
            Notify(std::format("{} complete. {}", q.name, q.done));
            Rebuild(a_i);  // the companion / visitor
        }
        void OnStepTick(std::size_t a_i, std::int32_t a_q)
        {
            const auto* st = CurStep(a_i, a_q);
            if (!st) {
                return;
            }
            auto& s = g_s[a_i];
            if (st->t == StepT::kBuild && ((s.mask >> st->arg) & 1u)) {
                NextStep(a_i, a_q);
            } else if (st->t == StepT::kUnique && s.trail.quest < 0) {
                s.trail.quest = a_q;  // the trail was cleared (or an old save): plan it again
            }
        }
        void StartQuests(std::size_t a_i)
        {
            if (!On() || !PlayerAt(kSites[a_i], 1500.0f)) {
                return;  // a ledger opens its entries while you stand at the site
            }
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  rank = RankNow(a_i);
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (s.stage[q] == 0 && rank >= d.quests[q].start) {
                    SetStage(a_i, q, 10);
                    BeginStep(a_i, q);
                    Notify(std::format("{}: a new entry in the ledger, {}.", d.title, d.quests[q].name));
                    Rebuild(a_i);  // a visitor may come with it
                }
            }
        }
        void AddPoints(std::size_t a_i, std::int32_t a_pts)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            const auto  before = RankNow(a_i);
            s.points += a_pts;
            const auto after = RankNow(a_i);
            if (after > before) {
                Notify(std::format("{}: rank {} ({}).", d.title, Roman(after), d.ranks[after]));
                s.refreshSpells = true;
                StartQuests(a_i);
            }
        }

        // ---- rested spells ----
        void SyncSpells(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            const bool rested = Rested(d);
            const auto rank = RankNow(a_i);
            auto       want = [&](RE::SpellItem* a_sp, bool a_on) {
                if (!a_sp) {
                    return;
                }
                const bool has = player->HasSpell(a_sp);
                if (has && (!a_on || s.refreshSpells)) {
                    player->RemoveSpell(a_sp);
                }
                if (a_on && (!has || s.refreshSpells)) {
                    player->AddSpell(a_sp);
                }
            };
            for (std::int32_t r = 1; r <= 5; ++r) {
                want(Own<RE::SpellItem>(d.block + kOffRank + static_cast<RE::FormID>(r - 1)), rested && rank == r);
            }
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (d.quests[q].rewardSpell) {
                    want(Own<RE::SpellItem>(d.quests[q].rewardSpell), rested && s.stage[q] >= 100);
                }
            }
            for (std::int32_t slot = 0; slot < 3; ++slot) {
                auto* sp = d.upSpell[slot] ? Own<RE::SpellItem>(d.upSpell[slot]) : nullptr;
                if (!sp) {
                    continue;
                }
                const Upgrade* best = nullptr;
                for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                    const auto& u = d.upgrades[b];
                    if (u.eff == Eff::kUpbuff && u.slot == slot && ((s.mask >> b) & 1u)) {
                        best = &u;  // the later (higher) upgrade of the slot wins
                    }
                }
                if (best && s.refreshSpells) {
                    std::size_t k = 0;
                    for (auto* e : sp->effects) {
                        if (e && k < best->mags.size()) {
                            e->effectItem.magnitude = best->mags[k];
                        }
                        ++k;
                    }
                }
                want(sp, rested && best != nullptr);
            }
            s.refreshSpells = false;
        }

        // ---- pieces ----
        void RemoveRefs(State& s)
        {
            for (auto& id : s.refs) {
                Unplace(id);
            }
            s.refs.clear();
            s.builtMask = 0;
            s.builtBoard = 0;
        }
        RE::FormID PlacePiece(const Frame& f, const Piece& p)
        {
            auto* base = Bound(p.base);
            if (!base || !f.anchor) {
                logger::warn("Sites: piece {} {:06X} not found; skipped", p.base.plugin ? p.base.plugin : "?", p.base.id);
                return 0;
            }
            auto ref = f.anchor->PlaceObjectAtMe(base, false);
            if (!ref) {
                return 0;
            }
            ref->SetPosition(SitePoint(f, p.x, p.y, p.z, p.yard));
            ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, f.heading + p.yaw * std::numbers::pi_v<float> / 180.0f });
            if (p.scale != 1.0f) {
                ref->SetScale(p.scale);
            }
            return ref->GetFormID();
        }
        bool MoveChest(const SiteDef& d, const Frame& f, const Piece& p)
        {
            auto* chest = Storage(d);
            if (!chest || !f.anchor) {
                return false;
            }
            chest->MoveTo(f.anchor);
            chest->SetPosition(SitePoint(f, p.x, p.y, p.z, p.yard));
            chest->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, f.heading + p.yaw * std::numbers::pi_v<float> / 180.0f });
            chest->Disable();
            chest->Enable(false);
            return true;
        }
        RE::Actor* PlaceActor(const Frame& f, const Form& a_base, float a_x, float a_y, float a_z, const char* a_name)
        {
            auto* base = Bound(a_base);
            if (!base || !f.anchor) {
                return nullptr;
            }
            auto  ref = f.anchor->PlaceObjectAtMe(base, true);
            auto* a = ref ? ref->As<RE::Actor>() : nullptr;
            if (!a) {
                return nullptr;
            }
            a->SetPosition(SitePoint(f, a_x, a_y, a_z + 8.0f, false), true);
            a->SetDisplayName(a_name, true);
            Calm(a);
            return a;
        }
        void ApplyFollow(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            auto* a = LiveActor(s.companion);
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!a || !player) {
                return;
            }
            if (s.follow && Settings::Get().siteCompanionsFollow) {
                Native(a, "Actor", "KeepOffsetFromActor", static_cast<RE::Actor*>(player), -120.0f, -180.0f, 0.0f, 0.0f, 0.0f, 0.0f, 300.0f, 150.0f);
            } else {
                s.follow = 0;
                Native(a, "Actor", "ClearKeepOffsetFromActor");
            }
        }
        bool CompanionEarned(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            for (std::size_t q = 0; q < d.quests.size(); ++q) {
                for (const auto& r : d.quests[q].rewards) {
                    if (r.t == RewT::kCompanion && g_s[a_i].stage[q] >= 100) {
                        return true;
                    }
                }
            }
            return false;
        }
        std::int32_t VisitorQuest(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                if (d.quests[q].npc.plugin && g_s[a_i].stage[q] >= 10 && g_s[a_i].stage[q] < 100) {
                    return q;
                }
            }
            return -1;
        }
        void Rebuild(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            Frame       f;
            if (!HostFrame(d, f)) {
                return;
            }
            RemoveRefs(s);
            bool chestPlaced = false;
            if (On()) {
                if (const auto id = PlacePiece(f, d.board)) {
                    s.refs.push_back(id);
                    s.builtBoard = 1;
                }
            }
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if (!((s.mask >> b) & 1u)) {
                    continue;
                }
                for (const auto& p : d.upgrades[b].pieces) {
                    if (IsChestPiece(d, p)) {
                        chestPlaced = MoveChest(d, f, p);
                        continue;
                    }
                    if (const auto id = PlacePiece(f, p)) {
                        s.refs.push_back(id);
                    }
                }
            }
            if (!chestPlaced) {
                ChestHome(d);
            }
            s.builtMask = s.mask;
            s.builtAt = f.center;
            if (CompanionEarned(a_i) && !LiveActor(s.companion)) {
                Unplace(s.companion);
                const auto& c = d.companion;
                if (auto* a = PlaceActor(f, c.base, c.x, c.y, c.z, c.name)) {
                    s.companion = a->GetFormID();
                    ApplyFollow(a_i);
                }
            }
            const auto vq = VisitorQuest(a_i);
            if (vq != s.npcQuest || (vq >= 0 && !LiveActor(s.npc))) {
                Unplace(s.npc);
                s.npcQuest = vq;
                if (vq >= 0) {
                    const auto& q = d.quests[vq];
                    if (auto* a = PlaceActor(f, q.npc, d.board.x - 90.0f, d.board.y + 60.0f, d.board.z, q.npcName)) {
                        s.npc = a->GetFormID();
                    }
                }
            }
            logger::info("Sites: {} built: board {}, mask {:03X}, {} refs, companion {:08X}, visitor {:08X}", d.key, s.builtBoard, s.mask, s.refs.size(), s.companion, s.npc);
        }
        void TearDown(std::size_t a_i)
        {
            auto& s = g_s[a_i];
            ChestHome(kSites[a_i]);  // cheap: moves only when the chest is out
            if (s.refs.empty() && !s.companion && !s.npc) {
                return;
            }
            RemoveRefs(s);
            if (!s.follow) {
                Unplace(s.companion);
            }
            Unplace(s.npc);
            s.npcQuest = -1;
            logger::info("Sites: {} folded away with its host", kSites[a_i].key);
        }
        void BuildUpkeep(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            Frame       f;
            if (!HostFrame(d, f)) {
                TearDown(a_i);
                return;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* ws = player ? player->GetWorldspace() : nullptr;
            if (!ws || ws->GetFormID() != f.worldspace || Dist2D(player->GetPosition(), f.center) > 8000.0f || !f.anchor) {
                return;  // build when the player is near (pieces go into the dome's / camp's cell)
            }
            bool need = s.builtMask != s.mask || (s.builtBoard != 0) != On() || Dist2D(s.builtAt, f.center) > 1.0f;
            if (!need && s.verify) {
                need = std::ranges::any_of(s.refs, [](RE::FormID id) { return !Ref(id); });
            }
            s.verify = false;
            if (!need) {
                need = (CompanionEarned(a_i) && !LiveActor(s.companion)) || VisitorQuest(a_i) != s.npcQuest;
            }
            if (need) {
                Rebuild(a_i);
            }
        }

        // ---- provisions ----
        void Provide(std::size_t a_i, std::size_t a_slot, std::span<const Count> a_items, std::int32_t a_days)
        {
            auto&      s = g_s[a_i];
            const auto day = DayNow();
            if (s.provDay[a_slot] <= 0) {
                s.provDay[a_slot] = day;
                return;
            }
            if (day - s.provDay[a_slot] < a_days) {
                return;
            }
            auto* box = Storage(kSites[a_i]);
            if (!box) {
                return;
            }
            for (const auto& c : a_items) {
                if (auto* it = Bound(c.form)) {
                    box->AddObjectToContainer(it, nullptr, c.n, nullptr);
                }
            }
            s.provDay[a_slot] = day;
            logger::info("Sites: {} provisions (slot {}) into storage", kSites[a_i].key, a_slot);
        }
        void ProvisionUpkeep(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            for (std::size_t b = 0; b < d.upgrades.size() && b < 12; ++b) {
                if (d.upgrades[b].eff == Eff::kProv && ((s.mask >> b) & 1u)) {
                    Provide(a_i, b, d.upgrades[b].prov, d.upgrades[b].days);
                }
            }
            for (std::size_t q = 0; q < d.quests.size(); ++q) {
                if (s.stage[q] < 100) {
                    continue;
                }
                for (const auto& r : d.quests[q].rewards) {
                    if (r.t == RewT::kProv) {
                        Provide(a_i, 12 + q, r.prov, r.days);
                    }
                }
            }
        }

        // ---- the board ----
        std::vector<std::function<void()>> g_acts;
        void OnChoice(std::uint8_t a_button)
        {
            if (a_button < g_acts.size()) {
                auto fn = g_acts[a_button];
                QueueMain([fn] { fn(); });
            }
        }
        bool ShowButtons(const std::string& a_title, const std::vector<std::string>& a_labels)
        {
            const auto n = a_labels.size();
            auto       b = [&](std::size_t i) { return a_labels[i].c_str(); };
            switch (n) {
            case 1: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0));
            case 2: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1));
            case 3: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2));
            case 4: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2), b(3));
            case 5: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4));
            default: return RE::MessageBoxMenu::Create(a_title.c_str(), OnChoice, 0, 4, 10, b(0), b(1), b(2), b(3), b(4), b(5));
            }
        }
        void Message(const std::string& a_text)
        {
            g_acts.assign(1, [] {});
            if (!ShowButtons(a_text, { "Close" })) {
                Notify(a_text);
            }
        }
        std::string Name(const Form& a_f)
        {
            auto*       f = Lookup(a_f);
            const char* n = f ? f->GetName() : nullptr;
            return (n && *n) ? n : "?";
        }
        std::string CostText(std::span<const Count> a_items, std::int32_t a_gold)
        {
            std::string out;
            for (const auto& c : a_items) {
                out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, Name(c.form));
            }
            if (a_gold > 0) {
                out += std::format("{}{} gold", out.empty() ? "" : ", ", a_gold);
            }
            return out.empty() ? "nothing" : out;
        }
        bool CanPay(RE::PlayerCharacter* a_player, std::span<const Count> a_items, std::int32_t a_gold)
        {
            auto* gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
            if (a_gold > 0 && CountItem(a_player, gold) < a_gold) {
                return false;
            }
            return std::ranges::all_of(a_items, [&](const Count& c) { return CountItem(a_player, Bound(c.form)) >= c.n; });
        }
        void Pay(RE::PlayerCharacter* a_player, std::span<const Count> a_items, std::int32_t a_gold)
        {
            Take(a_player, RE::TESForm::LookupByID<RE::TESBoundObject>(kGold), a_gold);
            for (const auto& c : a_items) {
                Take(a_player, Bound(c.form), c.n);
            }
        }
        std::int32_t HeldBack(std::size_t a_i, RE::TESBoundObject* a_obj)
        {
            std::int32_t n = 0;  // what an open hand-in step of this site still needs stays in the pack
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[a_i].quests.size()); ++q) {
                if (const auto* st = CurStep(a_i, q); st && st->t == StepT::kOffer) {
                    for (const auto& c : st->items) {
                        if (Bound(c.form) == a_obj) {
                            n += c.n;
                        }
                    }
                }
            }
            return n;
        }
        void MakeOffering(std::size_t a_i)
        {
            const auto&  d = kSites[a_i];
            auto*        player = RE::PlayerCharacter::GetSingleton();
            std::int32_t pts = 0, items = 0;
            for (const auto& o : d.offers) {
                auto*      obj = Bound(o.form);
                const auto spare = CountItem(player, obj) - HeldBack(a_i, obj);
                const auto sets = spare / std::max(o.per, 1);
                if (sets > 0) {
                    Take(player, obj, sets * o.per);
                    pts += sets * o.pts;
                    items += sets * o.per;
                }
            }
            if (!pts) {
                std::string what;
                for (const auto& o : d.offers) {
                    what += std::format("{}{}{}", what.empty() ? "" : ", ", o.per > 1 ? std::format("{} ", o.per) : "", Name(o.form));
                }
                Message(std::format("The {} accepts: {}.", d.shortName, what));
                return;
            }
            Notify(std::format("You offer {} items: +{} {}.", items, pts, d.points));
            AddPoints(a_i, pts);
        }
        std::string StepText(std::size_t a_i, std::int32_t a_q)
        {
            const auto& s = g_s[a_i];
            const auto* st = CurStep(a_i, a_q);
            if (!st) {
                return "-";
            }
            switch (st->t) {
            case StepT::kKill:
            case StepT::kSleep:
            case StepT::kCast:
            case StepT::kHits:
            case StepT::kTrips:
            case StepT::kVisit:
            case StepT::kVisitKw:
            case StepT::kActivate:
                return std::format("{} ({}/{})", st->objective, s.count[a_q], st->n);
            case StepT::kWait:
                return std::format("{} ({}/{} days)", st->objective, std::clamp(DayNow() - s.since[a_q], 0, st->n), st->n);
            case StepT::kUnique:
                return std::format("{} (signs found {}/3)", st->objective, s.trail.quest == a_q ? s.trail.found : 0);
            case StepT::kOffer:
                return std::format("{} (hand in at the board)", st->objective);
            default:
                return st->objective;
            }
        }
        std::string LedgerText(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            const auto& s = g_s[a_i];
            const auto  r = RankNow(a_i);
            std::string out = std::format("{} Ledger: {}, rank {} ({}), {} {}", d.shortName, d.tiers[r], Roman(r), d.ranks[r], s.points, d.points);
            out += r < 5 ? std::format(" (rank {} at {}).", Roman(r + 1), kRankPoints[r]) : ".";
            if (!On()) {
                return out + "\n(Quests are off: bSiteLedgers=0.)";
            }
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                const auto& qd = d.quests[q];
                std::string now;
                if (s.stage[q] == 0) {
                    now = std::format("opens at rank {}", Roman(qd.start));
                } else if (s.stage[q] >= 100) {
                    std::string labels;
                    for (const auto& rw : qd.rewards) {
                        if (rw.t == RewT::kBuff && rw.label && *rw.label && labels.find(rw.label) == std::string::npos) {
                            labels += std::format("{}{}", labels.empty() ? "" : ", ", rw.label);
                        }
                    }
                    now = labels.empty() ? "done" : std::format("done ({})", labels);
                } else {
                    now = StepText(a_i, q);
                }
                out += std::format("\n{}: {}", qd.name, now);
            }
            return out;
        }
        void OpenBuild(std::size_t a_i, std::size_t a_page);
        void Build(std::size_t a_i, std::size_t a_b)
        {
            const auto& u = kSites[a_i].upgrades[a_b];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            auto&       s = g_s[a_i];
            if ((s.mask >> a_b) & 1u) {
                return;
            }
            if (RankNow(a_i) < u.rank) {
                Notify(std::format("{} needs rank {}.", u.name, Roman(u.rank)));
                return;
            }
            if (!player || !CanPay(player, u.cost, u.gold)) {
                Notify(std::format("{} needs {}.", u.name, CostText(u.cost, u.gold)));
                return;
            }
            Pay(player, u.cost, u.gold);
            s.mask |= 1u << a_b;
            s.refreshSpells = true;
            if (u.eff == Eff::kProv) {
                s.provDay[a_b] = DayNow();
            }
            logger::info("Sites: {} built {} (mask {:03X})", kSites[a_i].key, u.name, s.mask);
            Rebuild(a_i);
            Notify(std::format("{}: {} built.", kSites[a_i].shortName, u.name));
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[a_i].quests.size()); ++q) {
                OnStepTick(a_i, q);
            }
        }
        void ConfirmBuild(std::size_t a_i, std::size_t a_b)
        {
            const auto& u = kSites[a_i].upgrades[a_b];
            g_acts.clear();
            g_acts.push_back([a_i, a_b] { Build(a_i, a_b); });
            g_acts.push_back([a_i] { OpenBuild(a_i, 0); });
            ShowButtons(std::format("{} (rank {}). {}\nCost: {}.", u.name, Roman(u.rank), u.desc, CostText(u.cost, u.gold)), { "Build", "Back" });
        }
        void OpenBuild(std::size_t a_i, std::size_t a_page)
        {
            const auto&              d = kSites[a_i];
            const auto&              s = g_s[a_i];
            const auto               rank = RankNow(a_i);
            std::vector<std::size_t> open;
            std::int32_t             nextRank = 0;
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if ((s.mask >> b) & 1u) {
                    continue;
                }
                if (d.upgrades[b].rank <= rank) {
                    open.push_back(b);
                } else if (!nextRank) {
                    nextRank = d.upgrades[b].rank;
                }
            }
            if (open.empty()) {
                Message(nextRank ? std::format("Nothing more to build at rank {}. More at rank {}.", Roman(rank), Roman(nextRank)) : std::string("Every upgrade is built."));
                return;
            }
            constexpr std::size_t kPer = 4;
            const auto            first = std::min(a_page * kPer, (open.size() - 1) / kPer * kPer);
            g_acts.clear();
            std::vector<std::string> labels;
            for (std::size_t k = first; k < open.size() && k < first + kPer; ++k) {
                const auto b = open[k];
                labels.emplace_back(d.upgrades[b].name);
                g_acts.push_back([a_i, b] { ConfirmBuild(a_i, b); });
            }
            if (first + kPer < open.size()) {
                labels.emplace_back("More");
                g_acts.push_back([a_i, a_page] { OpenBuild(a_i, a_page + 1); });
            }
            labels.emplace_back("Back");
            g_acts.push_back([] {});
            ShowButtons(std::format("Build at the {} (rank {})", d.shortName, Roman(rank)), labels);
        }
        void HandIn(std::size_t a_i, std::int32_t a_q)
        {
            const auto* st = CurStep(a_i, a_q);
            auto*       player = RE::PlayerCharacter::GetSingleton();
            if (!st || st->t != StepT::kOffer || !player) {
                return;
            }
            if (!CanPay(player, st->items, st->gold)) {
                Notify(std::format("{}: {}.", st->objective, CostText(st->items, st->gold)));
                return;
            }
            Pay(player, st->items, st->gold);
            NextStep(a_i, a_q);
        }
        void OpenBoard(std::size_t a_i)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            g_acts.clear();
            std::vector<std::string> labels;
            auto add = [&](std::string a_label, std::function<void()> a_fn) {
                labels.push_back(std::move(a_label));
                g_acts.push_back(std::move(a_fn));
            };
            add("Make an offering", [a_i] { MakeOffering(a_i); });
            add(std::format("{} Ledger", d.shortName), [a_i] { Message(LedgerText(a_i)); });
            add("Build an upgrade", [a_i] { OpenBuild(a_i, 0); });
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()) && labels.size() < 4; ++q) {
                if (const auto* st = CurStep(a_i, q); st && st->t == StepT::kOffer) {
                    add(std::format("Hand in: {}", d.quests[q].name), [a_i, q] { HandIn(a_i, q); });
                }
            }
            if (labels.size() < 5 && Settings::Get().siteCompanionsFollow && LiveActor(s.companion)) {
                add(s.follow ? std::format("{}: stay here", d.companion.name) : std::format("{}: walk with me", d.companion.name), [a_i] {
                    g_s[a_i].follow = g_s[a_i].follow ? 0 : 1;
                    ApplyFollow(a_i);
                });
            }
            add("Close", [] {});
            const auto r = RankNow(a_i);
            ShowButtons(std::format("{}: rank {} ({}), {} {}", d.title, Roman(r), d.ranks[r], s.points, d.points), labels);
        }

        // ---- stations ----
        void UseStation(std::size_t a_i, std::int32_t a_idx)
        {
            const auto&    d = kSites[a_i];
            auto&          s = g_s[a_i];
            auto*          player = RE::PlayerCharacter::GetSingleton();
            const Upgrade* u = nullptr;
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if (d.upgrades[b].eff == Eff::kStation && d.upgrades[b].stationIdx == a_idx && ((s.mask >> b) & 1u)) {
                    u = &d.upgrades[b];
                }
            }
            if (!u || !player || a_idx < 0 || a_idx > 2) {
                return;
            }
            const float now = HoursNow();
            auto*       av = player->AsActorValueOwner();
            const char* name = d.stations[a_idx];
            if (u->station == StationT::kCure) {
                if (s.stationAt[a_idx] > 0.0f && now - s.stationAt[a_idx] < 1.0f) {
                    Notify(std::format("The {} is still. Come back in an hour.", name));
                    return;
                }
                s.stationAt[a_idx] = now;
                std::vector<RE::SpellItem*> sick;
                for (auto* sp : player->GetActorRuntimeData().addedSpells) {
                    if (sp && sp->GetSpellType() == RE::MagicSystem::SpellType::kDisease) {
                        sick.push_back(sp);
                    }
                }
                for (auto* sp : sick) {
                    player->RemoveSpell(sp);
                }
                const RE::ActorValue bars[3] = { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina };
                for (std::int32_t k = 0; k < (u->arg == 1 ? 2 : 3); ++k) {
                    av->RestoreActorValue(bars[k], 100000.0f);
                }
                Notify(sick.empty() ? std::format("{}: you feel whole again.", name) : std::format("{}: you feel whole again, and the sickness leaves you.", name));
            } else if (u->station == StationT::kStudy) {
                const auto day = DayNow();
                if (static_cast<std::int32_t>(s.stationAt[a_idx]) == day + 1) {
                    Notify(std::format("You have already studied the {} today.", name));
                    return;
                }
                s.stationAt[a_idx] = static_cast<float>(day + 1);
                player->AddSkillExperience(static_cast<RE::ActorValue>(u->arg), 250.0f);
                Notify(std::format("You study the {}. You feel more practised.", name));
            } else if (u->station == StationT::kTransmute || u->station == StationT::kRecharge) {
                const auto day = DayNow();
                if (static_cast<std::int32_t>(s.stationAt[a_idx]) == day + 1) {
                    Notify(std::format("The {} needs a day to settle.", name));
                    return;
                }
                if (u->station == StationT::kRecharge) {
                    s.stationAt[a_idx] = static_cast<float>(day + 1);
                    av->RestoreActorValue(RE::ActorValue::kRightItemCharge, 100000.0f);
                    av->RestoreActorValue(RE::ActorValue::kLeftItemCharge, 100000.0f);
                    Notify(std::format("{}: your equipped weapons drink their fill.", name));
                    return;
                }
                std::int32_t done = 0, cap = 0;
                std::string  made;
                for (const auto& row : kTransmute) {
                    if (row.arg != u->arg) {
                        continue;
                    }
                    cap = row.cap;
                    auto* from = Bound(row.from);
                    auto* to = Bound(row.to);
                    std::int32_t n = 0;
                    while (from && to && done < cap && CountItem(player, from) >= row.nFrom) {
                        Take(player, from, row.nFrom);
                        player->AddObjectToContainer(to, nullptr, row.nTo, nullptr);
                        ++done, ++n;
                    }
                    if (n) {
                        made += std::format("{}{} {}", made.empty() ? "" : ", ", n * row.nTo, Name(row.to));
                    }
                }
                if (!done) {
                    std::string need;
                    for (const auto& row : kTransmute) {
                        if (row.arg == u->arg) {
                            need += std::format("{}{}", need.empty() ? "" : " or ", Name(row.from));
                        }
                    }
                    Notify(std::format("The {} needs {}.", name, need));
                    return;
                }
                s.stationAt[a_idx] = static_cast<float>(day + 1);
                Notify(std::format("{}: {}.", name, made));
            } else {
                // trade: once a day, sell loose loot (weapons, armour, gems and other misc goods) up to 500 gold at 60% of value
                const auto day = DayNow();
                if (static_cast<std::int32_t>(s.stationAt[a_idx]) == day + 1) {
                    Notify(std::format("The {} has bought all it can today.", name));
                    return;
                }
                constexpr std::int32_t kCap = 500;
                auto inv = player->GetInventory([](RE::TESBoundObject& o) { return o.IsWeapon() || o.IsArmor() || o.Is(RE::FormType::Misc); });
                std::int32_t paid = 0, sold = 0;
                auto*        gold = RE::TESForm::LookupByID<RE::TESBoundObject>(kGold);
                for (auto& [obj, data] : inv) {
                    auto& [count, entry] = data;
                    if (!obj || obj == gold || count <= 0 || !entry || entry->IsQuestObject() || entry->IsWorn() || entry->IsFavorited()) {
                        continue;
                    }
                    if (const auto* file = obj->GetFile(0); file && std::string_view(file->GetFilename()) == kPlugin) {
                        continue;  // Hearthward's own trophies and tokens
                    }
                    const auto each = static_cast<std::int32_t>(static_cast<float>(entry->GetValue()) * 0.6f);
                    const auto spare = count - HeldBack(a_i, obj);
                    if (each <= 0 || spare <= 0) {
                        continue;
                    }
                    const auto n = std::min(spare, (kCap - paid) / each);
                    if (n <= 0) {
                        continue;
                    }
                    Take(player, obj, n);
                    paid += n * each;
                    sold += n;
                    if (paid >= kCap) {
                        break;
                    }
                }
                if (!sold) {
                    Notify(std::format("Nothing to sell at the {} (equipped, favourited and quest items are kept).", name));
                    return;
                }
                s.stationAt[a_idx] = static_cast<float>(day + 1);
                player->AddObjectToContainer(gold, nullptr, paid, nullptr);
                Notify(std::format("{}: sold {} item(s) for {} gold.", name, sold, paid));
            }
        }

        // ---- sleep and world events ----
        std::vector<RE::Actor*> NearActors(const RE::NiPoint3& a_at, float a_r, const std::function<bool(RE::Actor*)>& a_pred)
        {
            std::vector<RE::Actor*> out;
            auto*                   pl = RE::ProcessLists::GetSingleton();
            if (!pl) {
                return out;
            }
            for (auto& h : pl->highActorHandles) {
                auto a = h.get();
                if (a && !a->IsDead() && Dist2D(a->GetPosition(), a_at) < a_r && a_pred(a.get())) {
                    out.push_back(a.get());
                }
            }
            return out;
        }
        void OnSleptAt(std::size_t a_i, float a_slept)
        {
            const auto& d = kSites[a_i];
            auto&       s = g_s[a_i];
            auto*       player = RE::PlayerCharacter::GetSingleton();
            Frame       f;
            if (!player || a_slept < 1.0f || !HostFrame(d, f)) {
                return;
            }
            logger::info("Sites: slept {:.1f} h at the {}", a_slept, d.key);
            if (On()) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    const auto* st = CurStep(a_i, q);
                    if (st && st->t == StepT::kSleep) {
                        ++s.count[q];
                        Progress(a_i, q, *st);
                    } else if (st && st->t == StepT::kWait && DayNow() - s.since[q] >= st->n) {
                        NextStep(a_i, q);
                    }
                }
            }
            const auto day = DayNow();
            if (d.companion.heals && LiveActor(s.companion) && s.healDay != day) {
                s.healDay = day;
                player->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, 100000.0f);
                Notify(std::format("{} tended you while you slept.", d.companion.name));
            }
            for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
                if (!((s.mask >> b) & 1u)) {
                    continue;
                }
                if (d.upgrades[b].eff == Eff::kHealFollowers) {
                    for (auto* a : NearActors(f.center, f.radius + 300.0f, [](RE::Actor* x) { return x->IsPlayerTeammate(); })) {
                        for (auto v : { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina }) {
                            a->AsActorValueOwner()->RestoreActorValue(v, 100000.0f);
                        }
                    }
                } else if (d.upgrades[b].eff == Eff::kLover) {
                    auto* married = RE::TESForm::LookupByID<RE::TESFaction>(kMarriedFaction);
                    auto* lover = RE::TESForm::LookupByID<RE::SpellItem>(kLoversComfort);
                    if (married && lover && !NearActors(f.center, f.radius + 300.0f, [&](RE::Actor* x) { return x->IsInFaction(married); }).empty()) {
                        if (!player->HasSpell(lover)) {
                            player->AddSpell(lover);
                            s.loverUntil = HoursNow() + 8.0f;
                        }
                        Notify("Your spouse slept beside you. Lover's Comfort.");
                    }
                }
            }
        }
        bool Matches(RE::Actor* a_actor, const Form& a_form, bool a_faction)
        {
            auto* form = Lookup(a_form);
            if (!form) {
                return false;
            }
            if (a_faction) {
                auto* fac = form->As<RE::TESFaction>();
                return fac && a_actor->IsInFaction(fac);
            }
            auto* kw = form->As<RE::BGSKeyword>();
            return kw && a_actor->HasKeyword(kw);
        }
        void OnKill(RE::Actor* a_dead)
        {
            for (std::size_t i = 0; i < kN; ++i) {
                const auto& d = kSites[i];
                if (auto& t = g_s[i].trail; t.foe && t.foe == a_dead->GetFormID() && t.quest >= 0) {
                    const auto q = t.quest;
                    const auto* st = CurStep(i, q);
                    ClearTrail(i);
                    if (st && st->t == StepT::kUnique) {
                        Notify(std::format("{} is laid low. Take what it carried.", d.uniques[st->arg].name));
                        NextStep(i, q);
                    }
                }
                for (const auto& k : d.kills) {
                    if (Matches(a_dead, k.form, k.faction)) {
                        AddPoints(i, k.pts);
                    }
                }
                if (!On()) {
                    continue;
                }
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    if (const auto* st = CurStep(i, q); st && st->t == StepT::kKill && Matches(a_dead, st->form, st->faction)) {
                        ++g_s[i].count[q];
                        Progress(i, q, *st);
                    }
                }
            }
        }
        void CountStep(StepT a_t, std::int32_t a_every)
        {
            if (!On()) {
                return;
            }
            for (std::size_t i = 0; i < kN; ++i) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    if (const auto* st = CurStep(i, q); st && st->t == a_t) {
                        const auto c = ++g_s[i].count[q];
                        if (c >= st->n || c % a_every == 0) {
                            Progress(i, q, *st);
                        }
                    }
                }
            }
        }
        void OnCast(RE::MagicItem* a_spell)
        {
            if (!On() || !a_spell) {
                return;
            }
            const auto skill = static_cast<std::int32_t>(a_spell->GetAssociatedSkill());
            for (std::size_t i = 0; i < kN; ++i) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    if (const auto* st = CurStep(i, q); st && st->t == StepT::kCast && st->arg == skill) {
                        const auto c = ++g_s[i].count[q];
                        if (c >= st->n || c % 5 == 0) {
                            Progress(i, q, *st);
                        }
                    }
                }
            }
        }
        bool LocIn(RE::BGSLocation* a_loc, RE::TESForm* a_target)
        {
            for (auto* l = a_loc; l; l = l->parentLoc) {
                if (l == a_target) {
                    return true;
                }
            }
            return false;
        }
        void OnLocation(RE::BGSLocation* a_loc)
        {
            if (!On() || !a_loc) {
                return;
            }
            for (std::size_t i = 0; i < kN; ++i) {
                auto& s = g_s[i];
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    const auto* st = CurStep(i, q);
                    if (!st) {
                        continue;
                    }
                    RE::FormID key = 0;
                    if (st->t == StepT::kVisit) {
                        for (const auto& f : st->forms) {
                            if (auto* target = Lookup(f); target && LocIn(a_loc, target)) {
                                key = target->GetFormID();
                            }
                        }
                    } else if (st->t == StepT::kVisitKw) {
                        auto* kw = Lookup(st->form);
                        if (kw && kw->As<RE::BGSKeyword>() && a_loc->HasKeyword(kw->As<RE::BGSKeyword>())) {
                            key = a_loc->GetFormID();
                        }
                    }
                    if (key && std::ranges::find(s.seen[q], key) == s.seen[q].end()) {
                        s.seen[q].push_back(key);
                        s.count[q] = static_cast<std::int32_t>(s.seen[q].size());
                        Progress(i, q, *st);
                    }
                }
            }
        }
        void OnActivate(RE::FormID a_ref)
        {
            auto* ref = Ref(a_ref);
            auto* base = ref ? ref->GetBaseObject() : nullptr;
            if (!base) {
                return;
            }
            for (std::size_t i = 0; i < kN; ++i) {
                const auto& d = kSites[i];
                auto&       s = g_s[i];
                if (std::ranges::find(s.refs, a_ref) != s.refs.end()) {
                    if (base == Bound(d.board.base)) {
                        OpenBoard(i);
                        return;
                    }
                    for (std::int32_t k = 0; k < d.nStations; ++k) {
                        if (base == Own<RE::TESBoundObject>(d.block + kOffStation + static_cast<RE::FormID>(k))) {
                            UseStation(i, k);
                            return;
                        }
                    }
                }
                if (!On()) {
                    continue;
                }
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                    const auto* st = CurStep(i, q);
                    if (!st || st->t != StepT::kActivate) {
                        continue;
                    }
                    for (const auto& f : st->forms) {
                        if (Lookup(f) == base && std::ranges::find(s.seen[q], base->GetFormID()) == s.seen[q].end()) {
                            s.seen[q].push_back(base->GetFormID());
                            s.count[q] = static_cast<std::int32_t>(s.seen[q].size());
                            Progress(i, q, *st);
                            break;
                        }
                    }
                }
            }
        }

        class Sinks :
            public RE::BSTEventSink<RE::TESActivateEvent>,
            public RE::BSTEventSink<RE::TESDeathEvent>,
            public RE::BSTEventSink<RE::TESSpellCastEvent>,
            public RE::BSTEventSink<RE::TESSleepStartEvent>,
            public RE::BSTEventSink<RE::TESSleepStopEvent>
        {
        public:
            static Sinks* Get()
            {
                static Sinks s;
                return &s;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent* a_event, RE::BSTEventSource<RE::TESActivateEvent>*) override
            {
                if (a_event && a_event->objectActivated && a_event->actionRef.get() == RE::PlayerCharacter::GetSingleton()) {
                    const auto id = a_event->objectActivated->GetFormID();
                    QueueMain([id] { OnActivate(id); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*) override
            {
                if (a_event && a_event->dead && a_event->actorDying && a_event->actorKiller.get() == RE::PlayerCharacter::GetSingleton()) {
                    const auto id = a_event->actorDying->GetFormID();
                    QueueMain([id] {
                        if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id)) {
                            OnKill(a);
                        }
                    });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event, RE::BSTEventSource<RE::TESSpellCastEvent>*) override
            {
                if (a_event && a_event->object.get() == RE::PlayerCharacter::GetSingleton()) {
                    const auto spell = a_event->spell;
                    QueueMain([spell] { OnCast(RE::TESForm::LookupByID<RE::MagicItem>(spell)); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStartEvent*, RE::BSTEventSource<RE::TESSleepStartEvent>*) override
            {
                g_sleepStart = HoursNow();
                return RE::BSEventNotifyControl::kContinue;
            }
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSleepStopEvent*, RE::BSTEventSource<RE::TESSleepStopEvent>*) override
            {
                const float slept = HoursNow() - g_sleepStart;
                QueueMain([slept] {
                    for (std::size_t i = 0; i < kN; ++i) {
                        if (PlayerAt(kSites[i], 200.0f)) {
                            OnSleptAt(i, slept);
                        }
                    }
                });
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // ---- co-save (HWS1) ----
        template <class T>
        void W(SKSE::SerializationInterface* a_intfc, const T& a_v)
        {
            a_intfc->WriteRecordData(a_v);
        }
        template <class T>
        void R(SKSE::SerializationInterface* a_intfc, T& a_v)
        {
            a_intfc->ReadRecordData(a_v);
        }
        void WIds(SKSE::SerializationInterface* a_intfc, const std::vector<RE::FormID>& a_v)
        {
            W(a_intfc, static_cast<std::uint32_t>(a_v.size()));
            for (const auto id : a_v) {
                W(a_intfc, id);
            }
        }
        void RIds(SKSE::SerializationInterface* a_intfc, std::vector<RE::FormID>& a_v)
        {
            std::uint32_t n = 0;
            R(a_intfc, n);
            a_v.clear();
            for (std::uint32_t k = 0; k < n; ++k) {
                RE::FormID id = 0, fixed = 0;
                R(a_intfc, id);
                if (id && a_intfc->ResolveFormID(id, fixed)) {
                    a_v.push_back(fixed);
                }
            }
        }
        RE::FormID Fix(SKSE::SerializationInterface* a_intfc, RE::FormID a_id)
        {
            RE::FormID n = 0;
            return (a_id && a_intfc->ResolveFormID(a_id, n)) ? n : 0;
        }
    }

    void Install()
    {
        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        holder->AddEventSink<RE::TESActivateEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESDeathEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSpellCastEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStartEvent>(Sinks::Get());
        holder->AddEventSink<RE::TESSleepStopEvent>(Sinks::Get());
        std::size_t missing = 0;
        for (const auto& d : kSites) {
            missing += Bound(d.board.base) == nullptr;
            for (RE::FormID r = 0; r < 5; ++r) {
                missing += Own<RE::SpellItem>(d.block + kOffRank + r) == nullptr;
            }
            for (std::int32_t q = 0; q < static_cast<std::int32_t>(d.quests.size()); ++q) {
                missing += QuestOf(d, q) == nullptr;
            }
        }
        logger::info("Sites: {} site ledger(s) installed ({} records missing)", kN, missing);
    }

    void OnGameReady()
    {
        for (auto& s : g_s) {
            s.refreshSpells = true;
            s.verify = true;
        }
        g_lastLocation = 0;
    }

    void Tick()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Is3DLoaded()) {
            return;
        }
        const auto now = clock::now();
        if (now - g_lastSlow < 250ms) {
            return;
        }
        g_lastSlow = now;
        if (auto* loc = player->GetCurrentLocation(); (loc ? loc->GetFormID() : 0) != g_lastLocation) {
            g_lastLocation = loc ? loc->GetFormID() : 0;
            OnLocation(loc);
        }
        for (std::size_t i = 0; i < kN; ++i) {
            auto& s = g_s[i];
            BuildUpkeep(i);
            SyncSpells(i);
            StartQuests(i);
            if (On()) {
                for (std::int32_t q = 0; q < static_cast<std::int32_t>(kSites[i].quests.size()); ++q) {
                    OnStepTick(i, q);
                }
                TrailUpkeep(i, player);
            }
            ProvisionUpkeep(i);
            if (s.loverUntil > 0.0f && HoursNow() >= s.loverUntil) {
                if (auto* lover = RE::TESForm::LookupByID<RE::SpellItem>(kLoversComfort); lover && player->HasSpell(lover)) {
                    player->RemoveSpell(lover);
                }
                s.loverUntil = 0.0f;
            }
        }
    }

    void Save(SKSE::SerializationInterface* a_intfc)
    {
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        W(a_intfc, static_cast<std::uint32_t>(kN));
        for (std::size_t i = 0; i < kN; ++i) {
            const auto&            s = g_s[i];
            const std::string_view key = kSites[i].key;
            W(a_intfc, static_cast<std::uint32_t>(key.size()));
            a_intfc->WriteRecordData(key.data(), static_cast<std::uint32_t>(key.size()));
            W(a_intfc, s.points), W(a_intfc, s.mask);
            for (std::size_t q = 0; q < 5; ++q) {
                W(a_intfc, s.stage[q]), W(a_intfc, s.count[q]), W(a_intfc, s.since[q]);
                WIds(a_intfc, s.seen[q]);
            }
            const auto& t = s.trail;
            W(a_intfc, t.world);
            for (const auto& p : t.pos) {
                W(a_intfc, p);
            }
            W(a_intfc, t.marker), W(a_intfc, t.foe), W(a_intfc, t.quest), W(a_intfc, t.found), W(a_intfc, t.boosted), W(a_intfc, t.planned);
            for (const auto v : s.provDay) {
                W(a_intfc, v);
            }
            for (const auto v : s.stationAt) {
                W(a_intfc, v);
            }
            W(a_intfc, s.healDay), W(a_intfc, s.loverUntil);
            WIds(a_intfc, s.refs);
            W(a_intfc, s.builtMask), W(a_intfc, s.builtBoard), W(a_intfc, s.builtAt);
            W(a_intfc, s.companion), W(a_intfc, s.npc), W(a_intfc, s.npcQuest), W(a_intfc, s.follow);
        }
    }

    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type != kRecord) {
            return false;
        }
        if (a_version != kVersion) {
            logger::warn("Co-save: HWS1 version {} not understood; skipped", a_version);
            return true;
        }
        std::uint32_t n = 0;
        R(a_intfc, n);
        for (std::uint32_t k = 0; k < n && k < 64; ++k) {
            std::uint32_t len = 0;
            R(a_intfc, len);
            if (len > 64) {
                logger::warn("Co-save: HWS1 site key of {} bytes; record skipped", len);
                return true;
            }
            std::string key(len, '\0');
            a_intfc->ReadRecordData(key.data(), len);
            State s;
            R(a_intfc, s.points), R(a_intfc, s.mask);
            for (std::size_t q = 0; q < 5; ++q) {
                R(a_intfc, s.stage[q]), R(a_intfc, s.count[q]), R(a_intfc, s.since[q]);
                RIds(a_intfc, s.seen[q]);
            }
            auto& t = s.trail;
            R(a_intfc, t.world);
            for (auto& p : t.pos) {
                R(a_intfc, p);
            }
            R(a_intfc, t.marker), R(a_intfc, t.foe), R(a_intfc, t.quest), R(a_intfc, t.found), R(a_intfc, t.boosted), R(a_intfc, t.planned);
            for (auto& v : s.provDay) {
                R(a_intfc, v);
            }
            for (auto& v : s.stationAt) {
                R(a_intfc, v);
            }
            R(a_intfc, s.healDay), R(a_intfc, s.loverUntil);
            RIds(a_intfc, s.refs);
            R(a_intfc, s.builtMask), R(a_intfc, s.builtBoard), R(a_intfc, s.builtAt);
            R(a_intfc, s.companion), R(a_intfc, s.npc), R(a_intfc, s.npcQuest), R(a_intfc, s.follow);
            t.marker = Fix(a_intfc, t.marker), t.foe = Fix(a_intfc, t.foe), t.world = Fix(a_intfc, t.world);
            s.companion = Fix(a_intfc, s.companion), s.npc = Fix(a_intfc, s.npc);
            bool used = false;
            for (std::size_t i = 0; i < kN; ++i) {
                if (key == kSites[i].key) {
                    g_s[i] = std::move(s);
                    used = true;
                    logger::info("Co-save: HWS1 {} points {} mask {:03X} stages {}/{}/{}/{}/{}, {} refs", key, g_s[i].points, g_s[i].mask, g_s[i].stage[0],
                        g_s[i].stage[1], g_s[i].stage[2], g_s[i].stage[3], g_s[i].stage[4], g_s[i].refs.size());
                    break;
                }
            }
            if (!used) {
                logger::warn("Co-save: HWS1 site {} is not in this build; its state is dropped", key);
            }
        }
        return true;
    }

    void OnDummyHit() { CountStep(StepT::kHits, 10); }
    void OnCaravanTrip() { CountStep(StepT::kTrips, 1); }

    void Revert()
    {
        g_s = {};
        g_lastLocation = 0;
    }

    std::string StatusText()
    {
        std::string out;
        for (std::size_t i = 0; i < kN; ++i) {
            const auto r = RankNow(i);
            out += std::format("{}{}: rank {} ({}), {} {}, upgrades {:03X}", out.empty() ? "" : "\n", kSites[i].title, Roman(r), kSites[i].ranks[r], g_s[i].points,
                kSites[i].points, g_s[i].mask);
        }
        return out;
    }
}

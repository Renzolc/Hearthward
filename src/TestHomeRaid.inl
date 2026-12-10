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

// 0.31.0 the test mode's home defense check (included in Sites.cpp's Sites namespace, after the base build tests).
// It runs on the base the base build test founded, forced past the test mode's own raid block, in four steps a few
// seconds apart (the quest stages and the Papyrus calls are asynchronous):
//   1 the attacker table, the safe-near-cities list, a warned raid (stage 10), the attack (stage 20), a child that
//     hides and cannot be hurt, the raiders killed;
//   2 the raid held: stage 100, points, kills, materials, a trophy, Hearth Defended, everyone released; then a raid
//     lost: pieces wrecked (disabled, never deleted), stage 150, the repair at half the materials, stage 160;
//   3 the repaired pieces stand again; a raid left alone takes nothing; the cooldown and the test-mode block hold;
//   4 the cleanup.

namespace
{
    struct HomeRaidTestState
    {
        bool                    ran{ false };
        std::uint32_t           inst{ 0 };
        RE::FormID              child{ 0 };
        RE::FormID              spouse{ 0 };  // 0.31.3: a stand-in when the save has no spouse
        std::int32_t            rankBefore{ 0 };
        std::int32_t            pointsBefore{ 0 };
        std::int32_t            bankBefore{ 0 };
        std::int32_t            pool{ 0 };
        std::size_t             stashBefore{ 0 };
        std::vector<std::int32_t> matsBefore;
        std::vector<RE::FormID> wrecked;
        float                   lastEndBefore{ 0.0f };
        float                   nextRollBefore{ 0.0f };
    };
    HomeRaidTestState g_hrTest;

    RE::TESQuest* HomeQuest() { return Own<RE::TESQuest>(BD::kHomeQuest); }
    std::string   QuestLine()
    {
        auto* q = HomeQuest();
        return q ? std::format("quest stage {} (set {}), running {}", q->currentStage, g_hr.stage, q->IsRunning()) : std::string("the quest HW_HomeDefense is missing");
    }
    std::int32_t InvTotal(RE::TESObjectREFR* a_ref)
    {
        std::int32_t n = 0;
        if (a_ref) {
            for (const auto& [obj, cnt] : a_ref->GetInventoryCounts()) {
                n += cnt;
            }
        }
        return n;
    }
    bool TestHome(HomeAt& a_h)
    {
        return g_hrTest.ran && HomeFrame(2, g_hrTest.inst, a_h) && a_h.base;
    }
}

std::vector<TestLine> TestHomeRaid()
{
    std::vector<TestLine> out;
    g_hrTest = HomeRaidTestState{};
    auto* player = RE::PlayerCharacter::GetSingleton();
    // 1 who attacks: matched to what you are and who you side with
    struct Case
    {
        const char* what;
        HR::Who     who;
        HR::Kind    want;
    };
    const Case cases[] = {
        { "nobody in particular", {}, HR::kBandits },
        { "a vampire", { .vampire = true }, HR::kDawnguard },
        { "a vampire without Dawnguard", { .vampire = true, .dawnguardEsm = false }, HR::kVigilants },
        { "a werewolf", { .werewolf = true }, HR::kSilverHand },
        { "of the Circle", { .circle = true }, HR::kSilverHand },
        { "of the Dawnguard", { .dawnguard = true }, HR::kVampires },
        { "a Stormcloak", { .sons = true }, HR::kImperials },
        { "a Legionnaire", { .legion = true }, HR::kStormcloaks },
        { "of the Dark Brotherhood", { .brotherhood = true }, HR::kPenitus },
        { "at the Hunter's Camp", { .hunterHome = true }, HR::kBeasts },
        { "a vampire in the Legion", { .vampire = true, .legion = true }, HR::kDawnguard },
    };
    std::string bad;
    for (const auto& c : cases) {
        if (HR::Pick(c.who) != c.want) {
            bad += std::format("{}{}: {} (want {})", bad.empty() ? "" : "; ", c.what, HR::kKind[HR::Pick(c.who)].label, HR::kKind[c.want].label);
        }
    }
    out.push_back(Mk(bad.empty() ? "PASS" : "FAIL", "raiders matched to you", bad.empty() ? std::format("{} cases", std::size(cases)) : bad));
    std::size_t forms = 0, formsOk = 0;
    for (const auto& k : HR::kKind) {
        for (const auto& m : k.members) {
            if (m.plugin && (std::string_view(m.plugin) == "Skyrim.esm" || ::HW::Integrations::LookupLoadedModByName(RE::TESDataHandler::GetSingleton(), m.plugin))) {
                ++forms;
                formsOk += Bound(m) ? 1 : 0;
            }
        }
        if (k.boss.plugin && (std::string_view(k.boss.plugin) == "Skyrim.esm" || ::HW::Integrations::LookupLoadedModByName(RE::TESDataHandler::GetSingleton(), k.boss.plugin))) {
            ++forms;
            formsOk += Bound(k.boss) ? 1 : 0;
        }
    }
    out.push_back(Mk(forms && formsOk == forms ? "PASS" : "FAIL", "raider forms resolve", std::format("{} of {} (masters loaded)", formsOk, forms)));
    out.push_back(Mk(!Cities().empty() ? "PASS" : "FAIL", "cities and towns known (safe near cities)", std::format("{} city or town markers, {} m around them safe", Cities().size(), Settings::Get().homeRaidSafeMeters)));
    const auto blockedTest = HRBlocked(true);
    out.push_back(Mk(!blockedTest.empty() ? "PASS" : "FAIL", "no raid during the test mode", blockedTest.empty() ? "not blocked" : blockedTest));
    if (!player || !C2B() || !Settings::Get().homeRaids) {
        out.push_back(Mk("SKIP", "home defense", "not in camp-to-base mode, or bHomeRaids=0"));
        return out;
    }
    Base* b = g_bbTest.ran ? BaseOfInst(g_bbTest.inst) : nullptr;
    if (!b) {
        out.push_back(Mk("SKIP", "home defense", "the base build test did not found a base"));
        return out;
    }
    g_hrTest.ran = true;
    g_hrTest.inst = b->inst;
    HomeAt h;
    if (!TestHome(h)) {
        out.push_back(Mk("FAIL", "the test base is a home", "no frame"));
        g_hrTest.ran = false;
        return out;
    }
    out.push_back(Mk("INFO", "the test base near a city", NearCity(h.ws, h.center) ? "yes (would be safe from raids)" : "no"));
    out.push_back(Mk("INFO", "the test base's defenses", std::format("{} of 5", Defenses(h))));
    // the state the check changes, put back at the end
    g_hrTest.rankBefore = g_camp.rank;
    g_hrTest.pointsBefore = g_camp.points;
    g_hrTest.lastEndBefore = g_hr.lastEnd;
    g_hrTest.nextRollBefore = g_hr.nextRoll;
    g_camp.rank = std::max(g_camp.rank, 5);
    g_hrl.force = true;
    HRScatter("the test starts clean");
    g_hr.wrecked.clear();
    g_hr.report = 0;
    g_hr.pendingWreck = 0;
    // a child of the household, by the hall
    if (auto* kid = Bound(Form{ "Skyrim.esm", 0x0B94A3 })) {  // WERJ04Kid01 (NPC_)
        auto at = Local(h.center, h.heading, 350.0f, 350.0f);
        GroundAt(at.x, at.y, h.center.z, at.z);
        at.z += 16.0f;
        if (auto* r = PlaceAt(kid, at, false)) {
            g_hrTest.child = r->GetFormID();
        }
    }
    // 0.31.3: the spouse (a stand-in adult when the save has none)
    if (!Spouse()) {
        if (auto* adult = Bound(Form{ "Skyrim.esm", 0x1034E6 })) {  // WEFarmerFemale (NPC_)
            auto at = Local(h.center, h.heading, -350.0f, 350.0f);
            GroundAt(at.x, at.y, h.center.z, at.z);
            at.z += 16.0f;
            if (auto* r = PlaceAt(adult, at, false)) {
                g_hrTest.spouse = r->GetFormID();
                g_hrl.testSpouse = g_hrTest.spouse;
            }
        }
    }
    auto* child = LiveActor(g_hrTest.child);
    out.push_back(Mk(child && child->IsChild() ? "PASS" : "FAIL", "a child at home", child ? std::format("{} {:08X}, child {}", child->GetDisplayFullName(), child->GetFormID(), child->IsChild()) : "not placed"));
    // warned
    HRWarn(2, b->inst, h);
    out.push_back(Mk(g_hr.phase == 1 && g_hr.stage == 10 && g_hr.warnUntil > HoursNow() ? "PASS" : "FAIL", "a raid is announced (Defend Your Home, stage 10)",
        std::format("{} against {}, tier {}, {:.0f} h to get home", HR::kKind[g_hr.kind].label, h.name, g_hr.tier, g_hr.warnUntil - HoursNow())));
    // the attack
    HRSpawn(h);
    const auto wave1 = g_hr.raiders.size();
    out.push_back(Mk(g_hr.phase == 2 && wave1 >= 2 && g_hr.stage == 20 ? "PASS" : "FAIL", "the raiders attack (stage 20)",
        std::format("{} now, {} in a second wave (party {}, {} defenses)", wave1, g_hr.wave2, PartySize(h), Defenses(h))));
    std::int32_t hostile = 0;
    for (const auto id : g_hr.raiders) {
        if (auto* a = LiveActor(id); a && a->IsHostileToActor(player)) {
            ++hostile;
        }
    }
    out.push_back(Mk(hostile > 0 ? "PASS" : "WARN", "raiders hostile to you", std::format("{} of {}", hostile, wave1)));
    if (child) {
        const auto  p = std::ranges::find_if(g_hr.prot, [&](const HR::Prot& x) { return x.id == child->GetFormID(); });
        const bool  ess = child->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential);
        out.push_back(Mk(p != g_hr.prot.end() && (p->flags & 1) && ess ? "PASS" : "FAIL", "the child hides and is essential",
            p != g_hr.prot.end() ? std::format("flags {}, essential {}, {:.0f} units from the hall", p->flags, ess, Dist2D(child->GetPosition(), HideSpot(h, 0))) : "not protected"));
        // hurt it (never to death): the guard heals it at once
        auto*       av = child->AsActorValueOwner();
        const float full = av->GetPermanentActorValue(RE::ActorValue::kHealth);
        av->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kHealth, -0.6f * full);
        const float hurt = av->GetActorValue(RE::ActorValue::kHealth);
        const auto  g0 = g_hrl.guarded;
        HRGuard(h);
        const float healed = av->GetActorValue(RE::ActorValue::kHealth);
        out.push_back(Mk(!child->IsDead() && healed > hurt && g_hrl.guarded > g0 ? "PASS" : "FAIL", "a hurt child is healed at once",
            std::format("health {:.0f} -> {:.0f} -> {:.0f} of {:.0f}", full, hurt, healed, full)));
    }
    if (auto* sp = Spouse() ? Spouse() : LiveActor(g_hrTest.spouse)) {
        const auto p = std::ranges::find_if(g_hr.prot, [&](const HR::Prot& x) { return x.id == sp->GetFormID(); });
        const bool ess = sp->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential);
        const bool cover = Settings::Get().spouseRaidMode == 0;
        out.push_back(Mk(p != g_hr.prot.end() && (p->flags & 8) && (!cover || (p->flags & 1)) && ess ? "PASS" : "FAIL",
            cover ? "the spouse takes cover with the children" : "the spouse fights, protected",
            std::format("{}{}: {}", sp->GetDisplayFullName(), Spouse() ? "" : " (stand-in)",
                p != g_hr.prot.end() ? std::format("flags {}, essential {}", p->flags, ess) : std::string("not protected"))));
    } else {
        out.push_back(Mk("WARN", "the spouse takes cover", "no spouse and no stand-in could be placed"));
    }
    std::size_t prot = g_hr.prot.size();
    out.push_back(Mk(prot >= (child ? 1u : 0u) ? "PASS" : "FAIL", "residents protected", std::format("{} protected (children hide; the spouse per iSpouseRaidMode; followers essential)", prot)));
    // the snapshot for the rewards, then the raiders fall
    const auto t = std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 3;
    g_hrTest.pool = HRPool(h);
    g_hrTest.bankBefore = g_obj.bank[g_hrTest.pool];
    g_hrTest.pointsBefore = g_camp.points;
    g_hrTest.stashBefore = Arrange::StashCount();
    for (const auto& m : HR::kBundle[h.theme]) {
        g_hrTest.matsBefore.push_back(CountItem(player, Bound(m.form)));
    }
    (void)t;
    g_hr.wave2 = 0;  // the second wave was counted above
    for (const auto id : g_hr.raiders) {
        if (auto* a = LiveActor(id)) {
            Native(a, "Actor", "Kill", static_cast<RE::Actor*>(nullptr));
        }
    }
    return out;
}

std::vector<TestLine> TestHomeRaidWon()
{
    std::vector<TestLine> out;
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    HomeAt                h;
    if (!player || !TestHome(h)) {
        out.push_back(Mk("SKIP", "home defense held", "the raid check did not start"));
        return out;
    }
    auto* q = HomeQuest();
    out.push_back(Mk(q && q->IsRunning() && q->currentStage == 20 ? "PASS" : "FAIL", "the defend quest runs at stage 20", QuestLine()));
    std::size_t alive = 0;
    for (const auto id : g_hr.raiders) {
        alive += LiveActor(id) ? 1 : 0;
    }
    out.push_back(Mk(alive == 0 ? "PASS" : "FAIL", "the raiders are down", std::format("{} of {} still standing", alive, g_hr.raiders.size())));
    if (auto* child = LiveActor(g_hrTest.child)) {
        out.push_back(Mk("PASS", "the child lived through the raid", std::format("health {:.0f}", child->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth))));
    } else {
        out.push_back(Mk("FAIL", "the child lived through the raid", "dead or gone"));
    }
    const auto t = std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 3;
    const auto won0 = g_hr.won;
    HRWon(h);
    out.push_back(Mk(g_hr.won == won0 + 1 && g_hr.stage == 100 && g_hr.phase == 0 ? "PASS" : "FAIL", "the raid held (stage 100)", std::format("{} won so far", g_hr.won)));
    out.push_back(Mk(g_camp.points - g_hrTest.pointsBefore == HR::kPts[t] ? "PASS" : "FAIL", "points for holding", std::format("+{} (want +{})", g_camp.points - g_hrTest.pointsBefore, HR::kPts[t])));
    out.push_back(Mk(g_obj.bank[g_hrTest.pool] - g_hrTest.bankBefore == HR::kKills[t] ? "PASS" : "FAIL", "kills banked",
        std::format("+{} {} (want +{})", g_obj.bank[g_hrTest.pool] - g_hrTest.bankBefore, kPoolName[g_hrTest.pool], HR::kKills[t])));
    std::string mats;
    bool        matsOk = true;
    for (std::size_t i = 0; i < g_hrTest.matsBefore.size(); ++i) {
        const auto& m = HR::kBundle[h.theme][i];
        const auto  d = CountItem(player, Bound(m.form)) - g_hrTest.matsBefore[i];
        matsOk = matsOk && d == m.n[t];
        mats += std::format("{}+{} {}", mats.empty() ? "" : ", ", d, Bound(m.form) ? Bound(m.form)->GetName() : "?");
    }
    out.push_back(Mk(matsOk ? "PASS" : "FAIL", "building materials, never gold", mats));
    out.push_back(Mk(g_hr.tier < 4 || Arrange::StashCount() > g_hrTest.stashBefore ? "PASS" : "FAIL", "a trophy in the stash (tier IV and V)",
        std::format("stash {} -> {}", g_hrTest.stashBefore, Arrange::StashCount())));
    out.push_back(Mk(g_hr.tier < 5 || g_hr.defendedUntil > HoursNow() ? "PASS" : "FAIL", "Hearth Defended (tier V)",
        std::format("{:.0f} h left (cast while you are at home)", std::max(0.0f, g_hr.defendedUntil - HoursNow()))));
    auto* child = LiveActor(g_hrTest.child);
    out.push_back(Mk(g_hr.prot.empty() && (!child || !child->GetActorRuntimeData().boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential)) ? "PASS" : "FAIL", "residents released",
        std::format("{} still held", g_hr.prot.size())));
    // a raid lost: the hearth was held by the raiders
    HRWarn(2, g_hrTest.inst, h);
    g_hr.phase = 2;
    HRLost(h, false);
    std::size_t disabled = 0, deleted = 0;
    for (const auto& w : g_hr.wrecked) {
        g_hrTest.wrecked.push_back(w.ref);
        auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(w.ref);
        disabled += r && r->IsDisabled() ? 1 : 0;
        deleted += !r || r->IsDeleted() ? 1 : 0;
    }
    const auto want = std::clamp<std::int32_t>(g_hr.tier, 3, 5) - 2;
    out.push_back(Mk(static_cast<std::int32_t>(g_hr.wrecked.size()) == want && disabled == g_hr.wrecked.size() && deleted == 0 && g_hr.stage == 150 ? "PASS" : "FAIL",
        "an overrun home: pieces wrecked, not destroyed (stage 150)", std::format("{} wrecked (want {}), {} disabled, {} deleted", g_hr.wrecked.size(), want, disabled, deleted)));
    std::string none;
    const auto  without = HRRepairAll(none);
    out.push_back(Mk(without == 0 && !g_hr.wrecked.empty() ? "PASS" : "FAIL", "no repair without the materials", none.empty() ? "nothing missing?" : "missing " + none));
    for (const auto& w : g_hr.wrecked) {
        for (const auto& c : Arrange::Catalog::kPieces[w.piece].cost) {
            if (auto* f = c.n ? CatForm(c.id) : nullptr) {
                player->AddObjectToContainer(f, nullptr, Half(c.n), nullptr);
            }
        }
    }
    const auto  n0 = g_hr.wrecked.size();
    std::string missing;
    const auto  fixed = HRRepairAll(missing);
    out.push_back(Mk(fixed == static_cast<std::int32_t>(n0) && g_hr.wrecked.empty() && g_hr.stage == 160 ? "PASS" : "FAIL", "repaired at half the materials (stage 160)",
        std::format("{} of {} repaired{}", fixed, n0, missing.empty() ? "" : ", missing " + missing)));
    return out;
}

std::vector<TestLine> TestHomeRaidAfter()
{
    std::vector<TestLine> out;
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    HomeAt                h;
    if (!player || !TestHome(h)) {
        out.push_back(Mk("SKIP", "home defense after", "the raid check did not start"));
        return out;
    }
    std::size_t up = 0;
    for (const auto id : g_hrTest.wrecked) {
        auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
        up += r && !r->IsDisabled() && !r->IsDeleted() ? 1 : 0;
    }
    out.push_back(Mk(!g_hrTest.wrecked.empty() && up == g_hrTest.wrecked.size() ? "PASS" : "FAIL", "repaired pieces stand again", std::format("{} of {}", up, g_hrTest.wrecked.size())));
    auto* q = HomeQuest();
    out.push_back(Mk(q && q->currentStage == 160 ? "PASS" : "FAIL", "the quest shows the repair (stage 160)", QuestLine()));
    // a raid left alone: whatever happens, nothing is taken
    auto*      chest = Ref(h.base->chest);
    const auto inv0 = InvTotal(player), chest0 = InvTotal(chest);
    const auto ign0 = g_hr.ignored;
    HRWarn(2, g_hrTest.inst, h);
    g_hr.warnUntil = HoursNow() - 1.0f;
    HRIgnored(h, true);
    out.push_back(Mk(g_hr.ignored == ign0 + 1 && g_hr.phase == 0 && (g_hr.stage == 110 || g_hr.stage == 150) ? "PASS" : "FAIL", "a raid left alone is fought without you",
        std::format("{} (stage {}), {} piece(s) to be wrecked when you are back", g_hr.report == 1 ? "held" : "overrun", g_hr.stage, g_hr.pendingWreck)));
    out.push_back(Mk(InvTotal(player) == inv0 && InvTotal(chest) == chest0 ? "PASS" : "FAIL", "nothing taken from you or the chest",
        std::format("you {} -> {}, chest {} -> {}", inv0, InvTotal(player), chest0, InvTotal(chest))));
    out.push_back(Mk(g_hr.nextRoll - HoursNow() <= Settings::Get().homeRaidDays * 12.0f + 0.1f ? "PASS" : "FAIL", "left alone, raiders come back sooner",
        std::format("next roll in {:.0f} h (interval {:.0f} days)", g_hr.nextRoll - HoursNow(), Settings::Get().homeRaidDays)));
    g_hr.report = 0;
    g_hr.pendingWreck = 0;
    // the cooldown and the test-mode block
    g_hr.lastEnd = HoursNow();
    const auto cool = HRBlocked(true);
    out.push_back(Mk(!cool.empty() ? "PASS" : "FAIL", "the cooldown blocks a new raid", cool.empty() ? "not blocked" : cool));
    g_hrl.force = false;
    const auto off = HRBlocked(true);
    out.push_back(Mk(!off.empty() ? "PASS" : "FAIL", "the test mode blocks raids again", off.empty() ? "not blocked" : off));
    // the cleanup
    HRScatter("the test is done");
    if (auto* hd = Own<RE::SpellItem>(BD::kHearthDefended); hd && player->HasSpell(hd)) {
        player->RemoveSpell(hd);
    }
    g_hr.defendedUntil = 0.0f;
    g_hr.lastEnd = g_hrTest.lastEndBefore;
    g_hr.nextRoll = g_hrTest.nextRollBefore;
    g_hr.stage = 0;
    g_camp.rank = g_hrTest.rankBefore;
    Unplace(g_hrTest.child);
    Unplace(g_hrTest.spouse);
    g_hrl.testSpouse = 0;
    out.push_back(Mk(g_hr.phase == 0 && g_hr.prot.empty() && g_hr.raiders.empty() ? "PASS" : "FAIL", "the raid check cleaned up",
        std::format("won {}, lost {}, left alone {}; co-save HWS1 v{}", g_hr.won, g_hr.lost, g_hr.ignored, kVersion)));
    g_hrTest.ran = false;
    return out;
}

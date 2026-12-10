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

// 0.25.0 test mode: the objective flow (no gold). Included at the end of Sites.cpp (after TestSpawn.inl), inside HW::Sites.
// Runs only from the harness on the temporary test sites; every change to the objective state is undone before it
// returns (the run never saves anyway).

namespace
{
    struct ObjSnap
    {
        ObjState                     obj;
        std::array<State, kN>        s;
        bool                         noGates;
    };
    std::int32_t PlayerGold()
    {
        auto* p = RE::PlayerCharacter::GetSingleton();
        return p ? CountItem(p, GoldForm()) : 0;
    }
    std::int32_t GoldCobjs(std::int32_t& a_ours)
    {
        a_ours = 0;
        std::int32_t gold = 0;
        auto*        dh = RE::TESDataHandler::GetSingleton();
        const auto*  file = dh ? ::HW::Integrations::LookupModByName(dh, kPlugin) : nullptr;
        if (!dh || !file) {
            return -1;
        }
        for (auto* c : dh->GetFormArray<RE::BGSConstructibleObject>()) {
            if (!c || !c->GetFile(0) || c->GetFile(0) != file) {
                continue;
            }
            ++a_ours;
            for (std::uint32_t k = 0; k < c->requiredItems.numContainerObjects; ++k) {
                if (auto* e = c->requiredItems.containerObjects[k]; e && e->obj && e->obj->GetFormID() == kGold) {
                    ++gold;
                }
            }
        }
        return gold;
    }
}

std::vector<TestLine> TestObjectives()
{
    std::vector<TestLine> out;
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    if (!player) {
        out.push_back(Mk("FAIL", "objectives", "no player"));
        return out;
    }
    const ObjSnap snap{ g_obj, g_s, g_objTestNoGates };
    // 1. no recipe of the plugin takes gold
    std::int32_t ours = 0;
    const auto   gold = GoldCobjs(ours);
    out.push_back(Mk(gold == 0 && ours > 0 ? "PASS" : "FAIL", "no builder recipe takes gold", std::format("{} recipes of the plugin, {} gold components", ours, gold)));
    out.push_back(Mk(kVersion == 14 ? "PASS" : "FAIL", "co-save objectives format", std::format("HWS1 v{} (expected v14)", kVersion)));
    // the test site: the spawned War Camp (or any standing ledger site with upgrades)
    std::size_t site = kN;
    for (std::size_t i = 0; i < kN; ++i) {
        Frame f;
        if (TNear(i, f) && !kSites[i].upgrades.empty() && (site == kN || std::string_view(kSites[i].key) == "War")) {
            site = i;
        }
    }
    if (site == kN) {
        out.push_back(Mk("SKIP", "objective flow", "no standing ledger site near the player"));
        return out;
    }
    const auto& d = kSites[site];
    auto&       s = g_s[site];
    const auto  pool = PoolOfSite(site);
    std::size_t b1 = d.upgrades.size();
    for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
        if (d.upgrades[b].rank == 1 && !((s.mask >> b) & 1u)) {
            b1 = b;
            break;
        }
    }
    g_obj = ObjState{};
    g_obj.huntFloor = snap.obj.huntFloor;
    g_objTestNoGates = false;
    const bool gates = Settings::Get().progressionGates;
    // 2. the tier gate: points for rank I, none of its kills -> rank 0, and the ledger says what is missing
    s.points = kRankPoints[0];
    s.rankFloor = 0;
    ObjRefreshCaps();
    const auto need = NextRankText(site);
    if (gates) {
        out.push_back(Mk(RankNow(site) == 0 ? "PASS" : "FAIL", "rank I refused without its objective", std::format("{}: rank {} with {} points; shows \"{}\"", d.key, RankNow(site), s.points, need)));
        out.push_back(Mk(need.find("0/") != std::string::npos ? "PASS" : "FAIL", "objective progress shows", need));
    } else {
        out.push_back(Mk("SKIP", "rank I refused without its objective", "bProgressionGates=0"));
    }
    // 3. the level gate: every count of tier V met, level below 40 -> refused
    {
        auto& t = kTiers[pool][4];
        g_obj.foe[t.a.foe] = 9999, g_obj.foe[t.b.foe] = 9999;
        for (std::int32_t k = 0; k < 4; ++k) {
            g_obj.foe[kTiers[pool][k].a.foe] = 9999, g_obj.foe[kTiers[pool][k].b.foe] = 9999;
        }
        for (std::int32_t k = 0; k < 200; ++k) {
            g_obj.places.push_back(0xFF000000u + static_cast<RE::FormID>(k));
        }
        g_obj.nights = 999;
        if (PlayerLevel() < t.level) {
            const bool refused = !TierMet(pool, 5);
            out.push_back(Mk(refused ? "PASS" : "FAIL", "rank V refused below its level", std::format("level {} < {}: {}", PlayerLevel(), t.level, TierText(pool, 5))));
        } else {
            out.push_back(Mk("SKIP", "rank V refused below its level", std::format("the character is level {} (>= {})", PlayerLevel(), t.level)));
        }
        g_obj.places.clear();
        g_obj.nights = 0;
        g_obj.foe = {};
    }
    // 4. counting: a bow hit then a kill counts a bow kill and fills the Hunt bank; the kill of a person counts "people"
    {
        const auto bow0 = g_obj.foe[kFBow], hunt0 = g_obj.bank[kPHunt], npc0 = g_obj.foe[kFNPC];
        ObjHit(player->GetFormID(), 0x013985);  // HuntingBow (WEAP)
        ObjKill(player, true);  // the counting only reads the victim's race, keywords and factions (nobody dies)
        const bool ok = g_obj.foe[kFBow] == bow0 + 1 && g_obj.bank[kPHunt] == hunt0 + 1 && g_obj.foe[kFNPC] == npc0 + 1;
        out.push_back(Mk(ok ? "PASS" : "FAIL", "kill counting (bow kill, person, Hunt bank)",
            std::format("bow kills {}->{}, people {}->{}, Hunt bank {}->{}", bow0, g_obj.foe[kFBow], npc0, g_obj.foe[kFNPC], hunt0, g_obj.bank[kPHunt])));
        const auto mag0 = g_obj.foe[kFMagic], dest0 = g_obj.foe[kFDestruction];
        ObjHit(player->GetFormID(), 0x012FCD);  // Flames (SPEL)
        ObjKill(player, true);
        const bool okm = g_obj.foe[kFMagic] == mag0 + 1 && g_obj.foe[kFDestruction] == dest0 + 1;
        out.push_back(Mk(okm ? "PASS" : "FAIL", "kill counting (Destruction spell)", std::format("magic kills {}->{}, Destruction kills {}->{}", mag0, g_obj.foe[kFMagic], dest0, g_obj.foe[kFDestruction])));
        g_obj = ObjState{};
        g_obj.huntFloor = snap.obj.huntFloor;
    }
    // 5. upgrade refused without its kills, then built with materials + kills and no gold
    if (b1 < d.upgrades.size()) {
        const auto& u = d.upgrades[b1];
        // test-only completion of the tier I objective
        g_obj.foe[kTiers[pool][0].a.foe] = Scaled(kTiers[pool][0].a.n);
        if (kTiers[pool][0].b.n > 0) {
            g_obj.foe[kTiers[pool][0].b.foe] = Scaled(kTiers[pool][0].b.n);
        }
        ObjRefreshCaps();
        out.push_back(Mk(RankNow(site) >= 1 ? "PASS" : "FAIL", "rank I opens once its objective is met", std::format("{} rank {}", d.key, RankNow(site))));
        for (const auto& c : u.cost) {
            if (auto* it = Bound(c.form)) {
                player->AddObjectToContainer(it, nullptr, c.n, nullptr);
            }
        }
        const auto gold0 = PlayerGold();
        const auto req = UpReq(site, b1);
        Build(site, b1);
        const bool refused = !((s.mask >> b1) & 1u);
        out.push_back(Mk(refused || GoldMode() ? "PASS" : "FAIL", "upgrade refused without its kills", std::format("{}: needs {}", u.name, NeedText(u.cost, req))));
        g_obj.bank[req.pool] = req.n;  // test-only completion of the kill objective
        Build(site, b1);
        const bool built = ((s.mask >> b1) & 1u) != 0;
        out.push_back(Mk(built && PlayerGold() == gold0 ? "PASS" : "FAIL", "upgrade built with materials + kills, no gold",
            std::format("{}: built {}, gold {} -> {}, bank left {}", u.name, built, gold0, PlayerGold(), req.pool >= 0 ? g_obj.bank[req.pool] : 0)));
        // the workbench GLOB follows the objective
        ObjSyncGlobs(static_cast<std::int32_t>(site) + 1);
        g_obj.bank = {};
        ObjSyncGlobs(static_cast<std::int32_t>(site) + 1);
        auto* g0 = Own<RE::TESGlobal>(kGlobObjUp + static_cast<RE::FormID>(b1 == 0 ? 1 : 0));
        out.push_back(Mk(g0 ? "PASS" : "FAIL", "workbench objective GLOBs exist", g0 ? std::format("HW_ObjUp = {:.0f} with an empty bank", g0->value) : "HW_ObjUp missing"));
    } else {
        out.push_back(Mk("SKIP", "upgrade objective", std::format("{} has no unbuilt rank I upgrade", d.key)));
    }
    // 6. dedication and lair hearts: refused at 0, met after a test-only grant
    {
        g_obj.bank = {};
        const bool r0 = !ReqMet(DedReq(1)) || GoldMode();
        g_obj.bank[kStyleTheme[1]] = DedReq(1).n;
        const bool r1 = ReqMet(DedReq(1));
        out.push_back(Mk(r0 && r1 ? "PASS" : "FAIL", "dedication objective (War Camp)", std::format("refused at 0, met at {}: {}", DedReq(1).n, ReqText(DedReq(1)))));
        g_obj.bank = {};
        const auto h = HeartReq(0);
        g_obj.bank[h.pool] = h.n;
        out.push_back(Mk("INFO", "lair heart objective (Heart of Mercy)", std::format("{} (met: {})", ReqText(h), ReqMet(h))));
    }
    // 7. pets: an unearned kind is refused, earning opens it; its role gift lands in the storage
    if (Settings::Get().sitePets && Settings::Get().petsEarned) {
        std::size_t lair = kN;
        for (std::size_t i = 0; i < kN; ++i) {
            Frame f;
            if (TNear(i, f) && kSites[i].host == 0) {
                lair = i;
            }
        }
        if (lair < kN) {
            auto&      ls = g_s[lair];
            const auto kind0 = ls.petKind;
            ls.petKind = 0;
            g_obj.petEarned = 0;
            const bool refused = PetPick(lair) == nullptr;
            const auto t = TypeOf(lair);
            g_obj.bank = {};
            const auto pr = PetReq(t);
            g_obj.bank[pr.pool] = pr.n;
            const bool levelLow = PlayerLevel() < pr.level;
            const bool canEarn = ReqMet(pr) || levelLow;  // below the kind's level the refusal is right; the earning below is test-only
            ReqSpend(pr);
            g_obj.petEarned |= 1u << t;
            const bool open = PetPick(lair) != nullptr;
            out.push_back(Mk(refused && canEarn && open ? "PASS" : "FAIL", "pet earned, not given", std::format("{}: unearned {} -> earned {} ({}{})", kSites[lair].key, refused ? "refused" : "SHOWN", open ? "open" : "CLOSED", ReqText(pr), levelLow ? "; refused below its level, earned test-only" : "")));
            auto* box = Storage(kSites[lair]);
            auto* gift = Bound(kPetGift[t]);
            std::int32_t before = 0, after = 0;
            auto count = [&](std::int32_t& n) {
                n = 0;
                if (box && gift) {
                    for (const auto& [o, c] : box->GetInventoryCounts([&](RE::TESBoundObject& x) { return &x == gift; })) {
                        n += c;
                    }
                }
            };
            count(before);
            const bool gave = PetRoleTick(lair, LiveActor(ls.pet), player, true);
            count(after);
            if (kPetGiftDays[t]) {
                out.push_back(Mk(gave && after == before + 1 ? "PASS" : before >= kPetGiftCap ? "WARN" : "FAIL", "pet role gift", std::format("{} in {}: {} -> {}", gift ? gift->GetName() : "?", box ? "storage" : "NO STORAGE", before, after)));
                if (gave && box && gift) {
                    box->RemoveItem(gift, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);  // undo
                }
            } else {
                out.push_back(Mk("INFO", "pet role", kPetEarn[t].role ? kPetEarn[t].role : "-"));
            }
            ls.petKind = kind0;
        } else {
            out.push_back(Mk("SKIP", "pet earned, not given", "no standing lair near the player"));
        }
    }
    // undo
    const auto mask = s.mask;
    g_obj = snap.obj;
    g_objTestNoGates = snap.noGates;
    for (std::size_t i = 0; i < kN; ++i) {
        const auto keepMask = g_s[i].mask;
        const auto keepRefs = g_s[i].refs;
        g_s[i].points = snap.s[i].points;
        g_s[i].rankFloor = snap.s[i].rankFloor;
        g_s[i].mask = keepMask;  // built pieces stay (the later Customize checks build every upgrade anyway)
        (void)keepRefs;
    }
    (void)mask;
    // the rest of the run needs every pet kind open (Customize set 1/2 choose kinds 1 and 2) and no rank gate
    g_obj.petEarned = 0xFFFFFFFFu;
    g_objTestNoGates = true;
    ObjRefreshCaps();
    out.push_back(Mk("INFO", "objective state restored", "test-only: every pet kind open and the rank gates off for the rest of this run (never saved)"));
    return out;
}

// after the other checks: dedicate the spawned neutral camp through its workbench token, with no gold
std::vector<TestLine> TestDedicate()
{
    std::vector<TestLine> out;
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    auto*                 in = FindInst(g_active[0]);
    if (!player || !in || !Bundles::CampStanding(4)) {
        out.push_back(Mk("SKIP", "dedicate the neutral camp", "no standing neutral camp"));
        return out;
    }
    const auto id = in->id;
    const auto gold0 = PlayerGold();
    const bool hunterTaken = std::ranges::any_of(g_inst, [](const Inst& x) { return x.type == 1; });
    const std::int32_t t = hunterTaken ? 4 : 0;  // the Hunter's Camp, else the Arcane Camp
    const auto bank0 = g_obj.bank;
    g_objTestNoGates = false;
    g_obj.bank[kStyleTheme[t]] = DedReq(t).n;
    if (auto* tok = Bound(Form{ kPlugin, kDedToken + static_cast<RE::FormID>(t) })) {
        player->AddObjectToContainer(tok, nullptr, 1, nullptr);  // what crafting the recipe gives; the token handler takes it back
        OnBenchToken(kDedToken + static_cast<RE::FormID>(t), 1);
    }
    auto*      after = FindInst(id);
    const bool ok = after && after->type == TypeOfStyle(t);
    out.push_back(Mk(ok && PlayerGold() == gold0 ? "PASS" : "FAIL", "neutral camp dedicated without gold",
        std::format("'{}' type {} (want {}), gold {} -> {}, bank {} -> {}", after ? after->name : "?", after ? after->type : -1, TypeOfStyle(t), gold0, PlayerGold(),
            DedReq(t).n, g_obj.bank[kStyleTheme[t]])));
    g_obj.bank = bank0;
    g_objTestNoGates = true;
    return out;
}

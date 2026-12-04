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

// 0.26.0 test mode: rank I/III/V views of every standing site (for the screenshot harness), the placement check (every
// piece has its 3D, nothing floats above the floor or ground after the snap pass), the building bench (decor and a
// cross-path element through their tokens), the sleep-buff stack. Included at the end of Sites.cpp inside HW::Sites.
// Everything is undone by TestBenchRestore (the run never saves anyway).

namespace
{
    struct BenchSnap
    {
        bool                  taken{ false };
        std::array<State, kN> s;
        bool                  noGates{ false };
        std::vector<Carried>  stack;
        std::vector<RE::FormID> spells;  // the player's sleep-buff abilities before the stack test
    };
    BenchSnap g_benchSnap;
    std::vector<std::size_t> StandingNear()
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < kN; ++i) {
            Frame f;
            if (TNear(i, f)) {
                out.push_back(i);
            }
        }
        return out;
    }
    void SetRankState(std::size_t a_i, std::int32_t a_rank)
    {
        auto&       s = g_s[a_i];
        const auto& d = kSites[a_i];
        s.mask = 0;
        for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
            if (d.upgrades[b].rank <= a_rank) {
                s.mask |= 1u << b;
            }
        }
        s.points = kRankPoints[std::clamp(a_rank, 1, 5) - 1];
        s.rankFloor = static_cast<std::uint8_t>(a_rank);
        s.decor = 0;
        s.cross = {};
        if (a_rank >= 3) {
            s.decor = a_rank >= 5 ? 7 : 3;
        }
        if (a_rank >= 5) {  // two other styles' elements (the next two sites in ENABLED order)
            s.cross[0] = static_cast<std::uint8_t>((a_i + 1) % kN + 1);
            s.cross[1] = static_cast<std::uint8_t>((a_i + 2) % kN + 1);
        }
    }
}

std::vector<TestLine> TestBenchRank(std::int32_t a_rank)
{
    std::vector<TestLine> out;
    if (!g_benchSnap.taken) {
        g_benchSnap.taken = true;
        g_benchSnap.s = g_s;
        g_benchSnap.noGates = g_objTestNoGates;
        g_benchSnap.stack = g_stack;
    }
    g_objTestNoGates = true;
    std::string keys;
    for (const auto i : StandingNear()) {
        SetRankState(i, a_rank);
        Rebuild(i);
        keys += std::format(" {} ({} refs)", kSites[i].key, g_s[i].refs.size());
    }
    out.push_back(Mk(keys.empty() ? "FAIL" : "PASS", std::format("sites at rank {}", Roman(a_rank)), keys.empty() ? "no standing ledger site near the player" : "rebuilt:" + keys));
    return out;
}

std::vector<std::string> TestStandingKeys()
{
    std::vector<std::string> out;
    for (const auto i : StandingNear()) {
        out.emplace_back(kSites[i].key);
    }
    return out;
}

// how far a line from a_from towards a_to gets before it hits something (1 = clear)
float LineClear(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* cell = player ? player->GetParentCell() : nullptr;
    auto* world = cell ? cell->GetbhkWorld() : nullptr;
    if (!world) {
        return 1.0f;
    }
    const float      sc = RE::bhkWorld::GetWorldScale();
    RE::bhkPickData  pick;
    pick.rayInput.from = RE::hkVector4(a_from.x * sc, a_from.y * sc, a_from.z * sc, 0.0f);
    pick.rayInput.to = RE::hkVector4(a_to.x * sc, a_to.y * sc, a_to.z * sc, 0.0f);
    pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
    {
        RE::BSReadLockGuard lock(world->worldLock);
        world->PickObject(pick);
    }
    return pick.rayOutput.HasHit() ? pick.rayOutput.hitFraction : 1.0f;
}

// the player stands outside the site looking at it (third person). Eight directions around the site are tried and
// ranked by how clear the line of sight to the site's centre is; a_view 0 takes the clearest, 1 the clearest at least 90 degrees from it
bool TestView(const std::string& a_key, std::int32_t a_view)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    for (std::size_t i = 0; i < kN && player; ++i) {
        Frame f;
        if (a_key != kSites[i].key || !TNear(i, f)) {
            continue;
        }
        const float dist = std::max(700.0f, f.radius + 400.0f);
        struct Cand { int k; float clear; RE::NiPoint3 at; };
        std::vector<Cand> cands;
        const RE::NiPoint3 target{ f.center.x, f.center.y, f.center.z + 90.0f };
        for (int k = 0; k < 8; ++k) {
            const float a = static_cast<float>(k) * 0.785398f;
            auto        from = Local(f.center, f.heading, dist * std::sin(a), -dist * std::cos(a));
            float       gz = f.center.z;
            if (!GroundAt(from.x, from.y, f.center.z, gz) || std::abs(gz - f.center.z) > 450.0f) {
                continue;
            }
            from.z = gz;
            // the camera sits roughly 140 up and behind the player; judge the line from there
            const float clear = LineClear(RE::NiPoint3{ from.x, from.y, gz + 140.0f }, target) - (k == 0 ? 0.0f : 0.01f);
            cands.push_back({ k, clear, from });
        }
        if (cands.empty()) {
            return false;
        }
        std::stable_sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.clear > y.clear; });
        const Cand* pick = &cands.front();
        if (a_view == 1) {
            pick = nullptr;
            for (const auto& c : cands) {
                const int d = std::abs(c.k - cands.front().k) % 8;
                if (std::min(d, 8 - d) >= 2) {
                    pick = &c;
                    break;
                }
            }
            if (!pick) {
                pick = cands.size() > 1 ? &cands[1] : &cands.front();
            }
        }
        auto from = pick->at;
        from.z += 8.0f;
        logger::info("Test: view {} of {}: direction {} clear {:.2f}", a_view, a_key, pick->k, pick->clear);
        player->SetPosition(from, true);
        const float yaw = std::atan2(f.center.x - from.x, f.center.y - from.y);
        player->SetHeading(yaw);
        player->data.angle.z = yaw;
        player->data.angle.x = 0.12f;  // look a little down onto the site
        if (auto* cam = RE::PlayerCamera::GetSingleton()) {
            cam->ForceThirdPerson();
        }
        return true;
    }
    return false;
}

// every piece has its 3D; after the snap pass nothing floats 4-48 units above what is under it
std::vector<TestLine> TestPlacement()
{
    std::vector<TestLine> out;
    const auto            sites = StandingNear();
    if (sites.empty()) {
        out.push_back(Mk("SKIP", "placement", "no standing ledger site near the player"));
        return out;
    }
    for (const auto i : sites) {
        const auto& d = kSites[i];
        std::int32_t pieces = 0, no3D = 0, noHit = 0, floating = 0, tilted = 0, sunk = 0, high = 0;
        std::vector<std::string> fl, lg, sk;
        const auto before = g_snap.snapped;
        SnapSite(i, &lg);  // the runtime pass may have done it already; this catches the rest
        for (const auto id : g_s[i].refs) {
            auto* r = Ref(id);
            if (!r || r->IsDisabled() || r->As<RE::Actor>() || (r->GetBaseObject() && r->GetBaseObject()->Is(RE::FormType::Light))) {
                continue;
            }
            ++pieces;
            const auto c = CheckPiece(r);
            no3D += !c.has3D;
            noHit += c.has3D && !c.hit;
            if (Snappable(c)) {
                ++floating;
                fl.push_back(std::format("{:08X} {} gap {:.1f}", id, r->GetBaseObject() ? r->GetBaseObject()->GetName() : "?", c.gap));
            }
            high += c.hit && c.gap > 48.0f;  // on a wall, a table or an upper floor: not judged
            tilted += c.tilt > 0.09f;
            if (d.host != 0 && c.sunk > 24.0f) {
                ++sunk;
                sk.push_back(std::format("{:08X} {} {:.1f} below", id, r->GetBaseObject() ? r->GetBaseObject()->GetName() : "?", c.sunk));
            }
        }
        out.push_back(Mk(no3D == 0 ? "PASS" : "WARN", std::format("{}: every piece has its 3D", d.key), std::format("{} pieces, {} without 3D", pieces, no3D)));
        out.push_back(Mk(floating == 0 ? "PASS" : "FAIL", std::format("{}: nothing floats after the snap pass", d.key),
            floating == 0 ? std::format("{} snapped in this check ({} in all so far), {} high (wall/table/upper floor), {} with nothing under them", g_snap.snapped - before, g_snap.snapped, high, noHit) :
                            std::format("{} still floating: {}", floating, fl.front())));
        if (!lg.empty()) {
            out.push_back(Mk("INFO", std::format("{}: snapped", d.key), lg.front() + (lg.size() > 1 ? std::format(" (+{} more)", lg.size() - 1) : std::string())));
        }
        out.push_back(Mk(tilted == 0 ? "PASS" : "WARN", std::format("{}: pieces level", d.key), std::format("{} tilted more than 5 degrees", tilted)));
        if (d.host != 0) {
            out.push_back(Mk(sunk == 0 ? "PASS" : "WARN", std::format("{}: nothing sunk into the ground", d.key), sunk == 0 ? std::string("0 more than 24 units below the land") : std::format("{} more than 24 units below the land, first {}", sunk, sk.front())));
        }
    }
    out.push_back(Mk("INFO", "snap pass totals", std::format("checked {}, snapped {} (largest gap {:.1f}), without 3D {}, nothing under {}", g_snap.checked, g_snap.snapped, g_snap.maxGap, g_snap.no3D, g_snap.noHit)));
    return out;
}

// the bench: a decor token and a cross-path token as the workbench hands them over; the stack: blessings kept at once
std::vector<TestLine> TestBenchFlow()
{
    std::vector<TestLine> out;
    auto*                 player = RE::PlayerCharacter::GetSingleton();
    const auto            sites = StandingNear();
    if (!player || sites.empty()) {
        out.push_back(Mk("SKIP", "building bench", "no standing ledger site near the player"));
        return out;
    }
    const auto i = sites.front();
    auto&      s = g_s[i];
    SetRankState(i, 3);
    s.decor = 0, s.cross = {};
    // 1. decor piece 2 through its token
    OnDecorToken(kDecorToken + static_cast<RE::FormID>(3 * i + 2), 1);
    out.push_back(Mk((s.decor & 4u) ? "PASS" : "FAIL", "bench: decor token builds its piece", std::format("{}: decor bits {:X} ({})", kSites[i].key, s.decor, kDecor[i][2].label)));
    // 2. a cross-path element of another style at this bench
    const auto j = (i + 1) % kN;
    auto*      g = Own<RE::TESGlobal>(kGlobBenchSite);
    const auto oldSite = g ? g->value : 0.0f;
    if (g) {
        g->value = static_cast<float>(i + 1);
    }
    OnDecorToken(kCrossToken + static_cast<RE::FormID>(j), 1);
    if (g) {
        g->value = oldSite;
    }
    out.push_back(Mk(s.cross[0] == j + 1 ? "PASS" : "FAIL", "bench: cross-path token fills a slot", std::format("{} slot 1 = {} (want {} of the {})", kSites[i].key, s.cross[0], j + 1, kSites[j].key)));
    // 3. the recipe gates follow the bench site
    BenchSyncGlobs(static_cast<std::int32_t>(i + 1));
    auto*      own = Own<RE::TESGlobal>(kGlobCrossOk + static_cast<RE::FormID>(i));
    auto*      built = Own<RE::TESGlobal>(kGlobDecorBuilt + 2);
    auto*      freeG = Own<RE::TESGlobal>(kGlobCrossFree);
    out.push_back(Mk(own && own->value == 0.0f && built && built->value == 1.0f && freeG && freeG->value == 1.0f ? "PASS" : "FAIL", "bench: recipe globals",
        std::format("own style offered {}, decor 2 built {}, cross slots free {}", own ? own->value : -1.0f, built ? built->value : -1.0f, freeG ? freeG->value : -1.0f)));
    // 4. rebuilt: the decor piece and the element stand at the site
    Rebuild(i);
    auto has = [&](const Form& a_base) {
        auto* b = Bound(a_base);
        return b && std::ranges::any_of(s.refs, [&](RE::FormID id) { auto* r = Ref(id); return r && r->GetBaseObject() == b; });
    };
    out.push_back(Mk(has(kDecor[i][2].base) && has(kCross[j].base) ? "PASS" : "FAIL", "bench: placed at the site",
        std::format("decor {} {}, element {} {}", kDecor[i][2].label, has(kDecor[i][2].base) ? "placed" : "missing", kCross[j].label, has(kCross[j].base) ? "placed" : "missing")));
    // 5. the stack: a night here gives the element's style blessing beside the ones you have
    if (g_benchSnap.spells.empty()) {
        for (std::size_t k = 0; k < kN; ++k) {
            if (auto* sp = Own<RE::SpellItem>(kSites[k].baseBuff); sp && player->HasSpell(sp)) {
                g_benchSnap.spells.push_back(sp->GetFormID());
            }
        }
    }
    auto* spJ = Own<RE::SpellItem>(kSites[j].baseBuff);
    CrossSleep(i, 8.0f);
    const bool gotJ = spJ && player->HasSpell(spJ) && SleepStackHolds(spJ->GetFormID());
    if (StackCap() > 1) {
        out.push_back(Mk(gotJ ? "PASS" : "FAIL", "stack: cross-path blessing", std::format("{} {} (cap {}): {}", spJ ? spJ->GetName() : "?", gotJ ? "held" : "missing", StackCap(), SleepStackText())));
        // more blessings than the cap: the ones ending first go
        for (std::size_t k = 0; k < kN; ++k) {
            if (auto* sp = Own<RE::SpellItem>(kSites[k].baseBuff); sp && k != i) {
                StackGrant(sp, 2.0f + static_cast<float>(k));
            }
        }
        std::vector<std::pair<RE::FormID, float>> cur;
        const auto mods = ModuleCurrents(0, &cur);
        const bool capped = g_stack.size() + mods <= StackCap();
        out.push_back(Mk(capped ? "PASS" : "FAIL", "stack: never more than the cap", std::format("{} carried + {} camp/lair = {} (cap {})", g_stack.size(), mods, g_stack.size() + mods, StackCap())));
        const bool allOn = std::ranges::all_of(g_stack, [&](const Carried& c) { auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(c.spell); return sp && player->HasSpell(sp); });
        out.push_back(Mk(allOn ? "PASS" : "FAIL", "stack: every carried blessing is on", SleepStackText()));
    } else {
        out.push_back(Mk("SKIP", "stack: cross-path blessing", "iSleepBuffStack=1"));
    }
    out.push_back(Mk("INFO", "spouse and home name", "not covered: a permanent base needs a rank V site and a built compound, which the test does not fabricate"));
    return out;
}

void TestBenchRestore()
{
    if (!g_benchSnap.taken) {
        return;
    }
    auto* player = RE::PlayerCharacter::GetSingleton();
    for (const auto& c : g_stack) {  // blessings the test gave
        auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(c.spell);
        if (player && sp && player->HasSpell(sp) && std::ranges::find(g_benchSnap.spells, c.spell) == g_benchSnap.spells.end()) {
            player->RemoveSpell(sp);
        }
    }
    g_stack = g_benchSnap.stack;
    g_s = g_benchSnap.s;
    g_objTestNoGates = g_benchSnap.noGates;
    for (const auto i : StandingNear()) {
        Rebuild(i);
    }
    g_benchSnap = BenchSnap{};
}

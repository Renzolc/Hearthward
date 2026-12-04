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

// 0.24.2 test mode: the in-save checks the built-in harness (TestMode.cpp, [Test] bAutoTest=1) runs after a save has loaded.
// Included at the end of Sites.cpp, inside HW::Sites, so it can read the ledgers directly. Read-only, except that
// TestCustomize(true) calls Rebuild() on a standing site (exactly what the site's own upkeep does when its choices change).
// Nothing in this file runs unless the harness calls it.

namespace
{
    TestLine Mk(const char* a_status, std::string a_name, std::string a_detail = {}) { return TestLine{ a_status, std::move(a_name), std::move(a_detail) }; }

    struct TState
    {
        const Inst*  inst{ nullptr };
        std::int32_t site{ -1 };  // kSites index of the instance's type (-1: no ledger, the neutral camp)
        bool         active{ false };
        const State* st{ nullptr };
    };
    std::vector<TState> TStates()
    {
        std::vector<TState> v;
        for (const auto& in : g_inst) {
            TState t;
            t.inst = &in;
            t.site = in.type >= 0 && in.type < kTypes ? kTypeSite[in.type] : -1;
            t.active = t.site >= 0 && g_active[in.type] == in.id;
            t.st = t.active ? &g_s[static_cast<std::size_t>(t.site)] : (in.hasState ? &in.st : nullptr);
            v.push_back(t);
        }
        return v;
    }
    std::string TName(const TState& t) { return std::format("'{}' (id {}, type {}, {})", t.inst->name, t.inst->id, t.inst->type, t.active ? "active" : "stashed"); }

    std::uint8_t TMaxVar(const SiteDef& d, const Upgrade& u)
    {
        std::uint8_t m = 0;
        for (const auto& p : u.pieces) {
            if (!IsChestPiece(d, p)) {
                m = std::max(m, VCount(p.base));
            }
        }
        return m;
    }

    // what Rebuild() places for site a_i, in its order (board, upgrade pieces, banner and rug, trophies, builder bench)
    std::vector<Piece> TExpected(std::size_t a_i)
    {
        const auto&        d = kSites[a_i];
        const auto&        s = g_s[a_i];
        std::vector<Piece> out;
        if (On()) {
            out.push_back(d.board);
        }
        for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
            if (!((s.mask >> b) & 1u)) {
                continue;
            }
            for (const auto& piece : d.upgrades[b].pieces) {
                if (!IsChestPiece(d, piece)) {
                    out.push_back(Variant(s, piece, b));
                }
            }
        }
        if (Settings::Get().siteCosmetics) {
            auto cos = [&](const Piece& a_slot, float a_mul, const Style* a_styles, std::size_t a_n, std::uint8_t a_pick) {
                if (a_pick == 0 || a_pick > a_n) {
                    return;
                }
                Piece p = a_slot;
                p.base = a_styles[a_pick - 1].base;
                p.scale = a_styles[a_pick - 1].scale * a_mul;
                out.push_back(p);
            };
            cos(d.bannerSlot, d.bannerMul, kBanners, std::size(kBanners), s.banner);
            cos(d.rugSlot, d.rugMul, kRugs, std::size(kRugs), s.rug);
        }
        if (Settings::Get().siteTrophies) {
            for (std::size_t n = 0; n < s.trophies.size() && n < std::size(d.trophySlot); ++n) {
                const auto k = s.trophies[n];
                if (k == 0 || k > std::size(kTrophyKinds)) {
                    continue;
                }
                Piece p = d.trophySlot[n];
                p.base = kTrophyKinds[k - 1].display;
                p.scale = kTrophyKinds[k - 1].scale * d.trophyMul[n];
                out.push_back(p);
            }
        }
        if (d.hasBench && InstOn()) {
            out.push_back(d.benchSlot);
        }
        if (Settings::Get().siteDecor && a_i < std::size(kDecor)) {  // 0.26.0: as PlaceBench places them
            for (std::size_t n = 0; n < static_cast<std::size_t>(kDecorN); ++n) {
                if ((s.decor >> n) & 1u) {
                    out.push_back(kDecor[a_i][n].slot);
                }
            }
            for (std::size_t c = 0; c < static_cast<std::size_t>(kCrossSlots); ++c) {
                if (const auto k = s.cross[c]; k && k <= kN && k - 1u != a_i) {
                    Piece p = kCrossSlot[a_i][c];
                    p.base = kCross[k - 1].base;
                    p.scale = kCross[k - 1].scale * kCrossSlot[a_i][c].scale;
                    out.push_back(p);
                }
            }
        }
        return out;
    }

    // the same test BuildUpkeep applies before it places anything: the host stands, the player is near, its cell is loaded
    bool TNear(std::size_t a_i, Frame& f)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* ws = player ? player->GetWorldspace() : nullptr;
        return HostFrame(kSites[a_i], f) && ws && ws->GetFormID() == f.worldspace && Dist2D(player->GetPosition(), f.center) <= 8000.0f && f.anchor;
    }

    struct TVerify
    {
        std::size_t              expected{ 0 }, placed{ 0 };
        std::vector<std::string> fails, warns;
    };
    TVerify TVerifyPlaced(std::size_t a_i, const Frame& f)
    {
        TVerify     out;
        const auto& s = g_s[a_i];
        if (s.builtMask != s.mask) {
            out.fails.push_back(std::format("built mask {:03X} != mask {:03X}", s.builtMask, s.mask));
        }
        if (s.builtCos != CosKey(s)) {
            out.fails.push_back(std::format("built choices key {:08X} != current {:08X}", s.builtCos, CosKey(s)));
        }
        std::size_t idx = 0, posOff = 0;
        for (const auto& p : TExpected(a_i)) {
            auto* want = Bound(p.base);
            if (!want) {
                continue;  // PlacePiece skips a piece whose form is missing
            }
            ++out.expected;
            if (idx >= s.refs.size()) {
                out.fails.push_back(std::format("no ref for expected piece {:06X}", want->GetFormID() & 0xFFFFFF));
                continue;
            }
            auto* r = Ref(s.refs[idx++]);
            if (!r) {
                out.fails.push_back(std::format("ref {:08X} (expected piece {:06X}) is gone", s.refs[idx - 1], want->GetFormID() & 0xFFFFFF));
                continue;
            }
            ++out.placed;
            auto* have = r->GetBaseObject();
            if (!have || have->GetFormID() != want->GetFormID()) {
                out.fails.push_back(std::format("ref {:08X} is {:08X}, the choices say {:08X}", r->GetFormID(), have ? have->GetFormID() : 0, want->GetFormID()));
                continue;
            }
            const auto at = SitePoint(f, p.x, p.y, p.z, p.yard);
            const auto pos = r->GetPosition();
            if (!Arrange::IsArranged(r->GetFormID()) && (Dist2D(pos, at) > 3.0f || pos.z > at.z + 10.0f || pos.z < at.z - (Settings::Get().snapPieces ? 50.0f : 10.0f))) {  // 0.26.0: the snap pass lowers up to 48; 0.27.0: arranged pieces stand where the player set them
                ++posOff;
            }
            if (std::abs(r->GetScale() - p.scale) > 0.02f) {
                out.warns.push_back(std::format("ref {:08X} scale {:.2f}, expected {:.2f}", r->GetFormID(), r->GetScale(), p.scale));
            }
        }
        if (idx < s.refs.size()) {
            out.fails.push_back(std::format("{} ref(s) beyond what the choices place", s.refs.size() - idx));
        }
        if (posOff) {
            out.warns.push_back(std::format("{} piece(s) off their slot by more than 3 units", posOff));
        }
        return out;
    }
    std::string TJoin(const std::vector<std::string>& v)
    {
        std::string o;
        for (std::size_t k = 0; k < v.size() && k < 4; ++k) {
            o += (k ? "; " : "") + v[k];
        }
        return v.size() > 4 ? o + std::format("; +{} more", v.size() - 4) : o;
    }
}

ChainSnap TestChainSnapshot()
{
    ChainSnap out;
    if (auto* q = Own<RE::TESQuest>(C2B() ? BD::kCampQuest : BD::kMainQuest)) {  // 0.29.0
        out.have = true;
        out.enabled = q->IsEnabled();
        out.stage = q->GetCurrentStageID();
    }
    return out;
}

std::vector<TestLine> TestChain(const ChainSnap& a_atLoad, bool& a_settled)
{
    a_settled = false;
    std::vector<TestLine> out;
    if (!Linear() || !InstOn()) {
        out.push_back(Mk("SKIP", "The Hearthward Road quest", std::format("bLinearProgression={} bSiteInstances={}", Linear(), InstOn())));
        a_settled = true;
        return out;
    }
    if (!g_instLoaded) {
        out.push_back(Mk("INFO", "The Hearthward Road quest", "site instances are not loaded yet"));
        return out;
    }
    const RE::FormID qid = C2B() ? BD::kCampQuest : BD::kMainQuest;  // 0.29.0: HW_CampRoad in camp-to-base mode
    auto*            q = Own<RE::TESQuest>(qid);
    if (!q) {
        out.push_back(Mk("FAIL", "The Hearthward Road quest", std::format("quest {:03X} is not in Renzo-Hearthward.esp", qid)));
        a_settled = true;
        return out;
    }
    const auto k = ChainStep();
    const auto want = static_cast<std::uint16_t>((k + 1) * 10);
    const auto stage = q->GetCurrentStageID();
    const bool ok = q->IsEnabled() && !q->IsStarting() && stage == want && g_chainShown == k;
    const auto title = k < RoadLen() ? std::string(RoadTitle(k)) : std::string("walked");
    out.push_back(Mk(ok ? "PASS" : "FAIL", "The Hearthward Road quest at the step derived from ownership",
        std::format("quest {:03X}: step {} of {} ({}), journal stage {} (want {}), enabled {}, starting {}, active {}, running {}, shown step {}", qid, k, RoadLen(),
            title, stage, want, q->IsEnabled(), q->IsStarting(), q->IsActive(), q->IsRunning(), g_chainShown == 999 ? -1 : static_cast<int>(g_chainShown))));
    if (ok && a_atLoad.have) {
        if (a_atLoad.stage == 0) {
            out.push_back(Mk("PASS", "native Quest.Start on The Hearthward Road",
                std::format("the save had the quest at stage 0 (enabled {}); Hearthward started it through the Quest native, it is now at stage {}; StartsEnabled flag {}", a_atLoad.enabled, stage,
                    q->StartsEnabled())));
        } else {
            out.push_back(Mk("INFO", "native Quest.Start on The Hearthward Road",
                std::format("not exercised: the save already had the quest at stage {} (enabled {}); use a save from before the quest began, or a new game, to exercise it", a_atLoad.stage, a_atLoad.enabled)));
        }
    }
    a_settled = ok;
    return out;
}

std::vector<TestLine> TestCounts()
{
    std::vector<TestLine> out;
    constexpr std::size_t kExpectedLedgers = 10;
    out.push_back(Mk(kN == kExpectedLedgers ? "PASS" : "FAIL", "ledger count", std::format("{} site ledger(s) compiled in (expected {})", kN, kExpectedLedgers)));
    out.push_back(Mk(kVersion == 14 ? "PASS" : "FAIL", "co-save format", std::format("this build writes HWS1 v{} (expected v14)", kVersion)));
    if (g_loadedVersion == 0) {
        out.push_back(Mk("INFO", "co-save version in this save", "no HWS1 record (a new game, or a save made without Hearthward)"));
    } else if (g_loadedVersion == kVersion) {
        out.push_back(Mk("PASS", "co-save version in this save", std::format("HWS1 v{}", g_loadedVersion)));
    } else {
        out.push_back(Mk("WARN", "co-save version in this save", std::format("HWS1 v{} was migrated; the next save writes v{}", g_loadedVersion, kVersion)));
    }
    out.push_back(Mk(g_instLoaded ? "PASS" : "FAIL", "site instances loaded", std::format("{} site(s) owned, Renown {}, styles unlocked {:X}, schools attuned {:X}", g_inst.size(), Renown(), g_unlocked, g_attuned)));
    std::string types;
    std::set<std::uint32_t> ids;
    bool dupId = false, badActive = false, stateless = false;
    for (const auto& in : g_inst) {
        types += std::format("{}{}", types.empty() ? "" : ",", in.type);
        dupId |= !ids.insert(in.id).second || in.id >= g_nextId;
        if (in.type < 0 || in.type >= kTypes) {
            badActive = true;
        }
    }
    for (std::int32_t t = 0; t < kTypes; ++t) {
        if (g_active[t]) {
            const auto* in = FindInst(g_active[t]);
            badActive |= !in || in->type != t;
        }
    }
    for (const auto& t : TStates()) {
        stateless |= t.site >= 0 && !t.st;
    }
    out.push_back(Mk(dupId || badActive ? "FAIL" : "PASS", "site instance table", std::format("ids unique and below the next id {}: {}; every active instance matches its type: {}; types [{}]", g_nextId, !dupId, !badActive, types)));
    out.push_back(Mk(stateless ? "WARN" : "PASS", "site ledgers kept with their instances", stateless ? "an instance with a ledger has no state" : "every instance with a ledger has its state"));
    const auto sl = SlotsNow();
    out.push_back(Mk("INFO", "slots", std::format("{} of {} site slots used, {} lair slot(s)", g_inst.size(), sl.sites, sl.lairs)));
    bool baseBad = false;
    std::set<std::int32_t> slots;
    for (const auto& b : g_bases) {
        baseBad |= !FindInst(b.inst) || !slots.insert(b.slot).second;
    }
    out.push_back(Mk(baseBad ? "FAIL" : "PASS", "permanent bases", std::format("{} base(s), each tied to an instance, slots unique: {}", g_bases.size(), !baseBad)));
    return out;
}

std::vector<TestLine> TestCustomize(bool a_reapply)
{
    std::vector<TestLine> out;
    const auto            states = TStates();
    std::size_t           checked = 0;
    for (const auto& t : states) {
        if (t.site < 0) {
            continue;
        }
        const auto  nm = TName(t);
        const auto& d = kSites[static_cast<std::size_t>(t.site)];
        if (!t.st) {
            out.push_back(Mk("INFO", "Customize " + nm, "no ledger state kept for this instance"));
            continue;
        }
        const auto&              s = *t.st;
        std::vector<std::string> bad, unsafe;
        if (!(s.petKind <= 7 || s.petKind == 255)) {
            bad.push_back(std::format("pet {}", s.petKind));
        }
        if (s.lightSet > kLightSets) {
            bad.push_back(std::format("lights {}", s.lightSet));
        } else if (!SafeLight(d.key, s.lightSet)) {
            unsafe.push_back(std::format("lights {}", s.lightSet));
        }
        if (s.boxSet > kBoxSets) {
            bad.push_back(std::format("containers {}", s.boxSet));
        } else if (!SafeBox(d.key, s.boxSet)) {
            unsafe.push_back(std::format("containers {}", s.boxSet));
        }
        if (s.lookSet > std::size(kLooks)) {
            bad.push_back(std::format("look {}", s.lookSet));
        }
        if (s.banner > std::size(kBanners)) {
            bad.push_back(std::format("banner {}", s.banner));
        }
        if (s.rug > std::size(kRugs)) {
            bad.push_back(std::format("rug {}", s.rug));
        }
        if (s.dome > std::size(kDomeColours)) {
            bad.push_back(std::format("dome {}", s.dome));
        }
        for (std::size_t b = 0; b < s.pieceVar.size(); ++b) {
            const auto max = b < d.upgrades.size() ? TMaxVar(d, d.upgrades[b]) : std::uint8_t{ 0 };
            if (s.pieceVar[b] > max) {
                bad.push_back(std::format("piece {} variant {} (max {})", b, s.pieceVar[b], max));
            } else if (s.pieceVar[b] && !SafeUp(d.key, b, s.pieceVar[b])) {
                unsafe.push_back(std::format("piece {} variant {}", b, s.pieceVar[b]));
            }
        }
        out.push_back(Mk(bad.empty() ? "PASS" : "FAIL", "Customize choices in range " + nm,
            bad.empty() ? std::format("pet {}{}, lights {}, containers {}, look {}, banner {}, rug {}, dome {}", s.petKind, s.petName[0] ? std::format(" '{}'", s.petName.data()) : std::string(), s.lightSet, s.boxSet,
                              s.lookSet, s.banner, s.rug, s.dome) :
                          TJoin(bad)));
        if (!unsafe.empty()) {
            out.push_back(Mk("WARN", "Customize choices outside the checked-safe set " + nm, TJoin(unsafe)));
        }
        ++checked;
        if (!t.active) {
            continue;
        }
        const auto i = static_cast<std::size_t>(t.site);
        Frame      f;
        if (!TNear(i, f)) {
            out.push_back(Mk("SKIP", "placed refs match the choices " + nm, std::format("the site is not standing near the player (refs kept: {}); load a save at the site to check them", g_s[i].refs.size())));
            continue;
        }
        auto report = [&](const char* a_what, const TVerify& v) {
            std::string detail = std::format("{} piece(s) expected, {} refs placed and matching", v.expected, v.placed);
            if (!v.fails.empty()) {
                detail += "; " + TJoin(v.fails);
            }
            out.push_back(Mk(v.fails.empty() ? "PASS" : "FAIL", std::string(a_what) + " " + nm, detail));
            if (!v.warns.empty()) {
                out.push_back(Mk("WARN", std::string(a_what) + " " + nm, TJoin(v.warns)));
            }
        };
        report("placed refs match the choices", TVerifyPlaced(i, f));
        if (a_reapply) {
            const auto before = g_s[i].refs.size();
            Rebuild(i);
            const auto v = TVerifyPlaced(i, f);
            report("choices re-applied, refs match", v);
            out.push_back(Mk(g_s[i].refs.size() == before ? "PASS" : "FAIL", "re-apply is stable " + nm, std::format("{} refs before, {} after", before, g_s[i].refs.size())));
        }
    }
    for (const auto& b : g_bases) {
        const auto* in = FindInst(b.inst);
        const auto  nm = std::format("base {} (slot {}, '{}')", b.inst, b.slot, in ? in->name : std::string("?"));
        bool        bad = b.bedStyle > 2;
        for (const auto v : b.stageVar) {
            bad |= v > 2;
        }
        out.push_back(Mk(bad ? "FAIL" : "PASS", "Customize choices in range " + nm, std::format("beds {}, stage decor {} {} {} {} {}", b.bedStyle, b.stageVar[0], b.stageVar[1], b.stageVar[2], b.stageVar[3], b.stageVar[4])));
        ++checked;
    }
    if (checked == 0) {
        out.push_back(Mk("SKIP", "Customize choices", "this save has no site with a ledger and no permanent base"));
    }
    return out;
}

std::vector<TestLine> TestRefs()
{
    std::vector<TestLine> out;
    std::map<RE::FormID, std::string> seen;
    std::vector<std::string>          dups;
    auto track = [&](RE::FormID a_id, const std::string& a_where) {
        if (!a_id) {
            return;
        }
        if (auto [it, fresh] = seen.try_emplace(a_id, a_where); !fresh) {
            dups.push_back(std::format("{:08X} in {} and {}", a_id, it->second, a_where));
        }
    };
    const auto states = TStates();
    for (const auto& t : states) {
        if (!t.st) {
            continue;
        }
        const auto w = std::format("'{}'", t.inst->name);
        for (const auto id : t.st->refs) {
            track(id, w + " pieces");
        }
        for (const auto id : t.st->dreamRefs) {
            track(id, w + " dream");
        }
        track(t.st->companion, w + " companion");
        track(t.st->npc, w + " visitor");
        track(t.st->pet, w + " pet");
        track(t.st->guest, w + " wanderer");
        for (const auto id : t.st->staffRef) {
            track(id, w + " staff");
        }
    }
    for (const auto& b : g_bases) {
        const auto w = std::format("base {}", b.inst);
        for (const auto id : b.pieces) {
            track(id, w + " pieces");
        }
        track(b.chest, w + " chest");
        for (const auto id : b.bed) {
            track(id, w + " bed");
        }
        for (const auto id : b.resident) {
            track(id, w + " resident");
        }
    }
    out.push_back(Mk(dups.empty() ? "PASS" : "FAIL", "no ref tracked twice", dups.empty() ? std::format("{} tracked refs, all unique", seen.size()) : TJoin(dups)));

    std::vector<std::string> orphans, doubles;
    std::size_t              looked = 0;
    for (const auto& t : states) {
        if (!t.active || !t.st) {
            continue;
        }
        const auto  i = static_cast<std::size_t>(t.site);
        const auto& s = g_s[i];
        Frame       f;
        if (!HostFrame(kSites[i], f)) {
            if (!s.refs.empty()) {
                orphans.push_back(std::format("{} keeps {} piece ref(s) but its host is not standing", TName(t), s.refs.size()));
            }
            continue;
        }
        if (!TNear(i, f)) {
            continue;
        }
        ++looked;
        std::size_t gone = 0;
        for (const auto id : s.refs) {
            gone += Ref(id) ? 0 : 1;
        }
        if (gone) {
            orphans.push_back(std::format("{} has {} piece ref(s) that no longer resolve", TName(t), gone));
        }
        // the same piece twice: two tracked refs of one base at one spot
        std::vector<std::pair<RE::FormID, RE::NiPoint3>> at;
        for (const auto id : s.refs) {
            if (auto* r = Ref(id); r && r->GetBaseObject()) {
                for (const auto& [b, p] : at) {
                    if (b == r->GetBaseObject()->GetFormID() && Dist2D(p, r->GetPosition()) < 0.5f && std::abs(p.z - r->GetPosition().z) < 0.5f) {
                        doubles.push_back(std::format("{} has {:06X} twice at one spot", TName(t), b & 0xFFFFFF));
                        break;
                    }
                }
                at.emplace_back(r->GetBaseObject()->GetFormID(), r->GetPosition());
            }
        }
        // an untracked runtime ref of a tracked piece's base at that piece's spot: a build that ran twice
        if (auto* cell = f.anchor ? f.anchor->GetParentCell() : nullptr) {
            std::size_t shadow = 0;
            cell->ForEachReference([&](RE::TESObjectREFR* r) {
                if (r && (r->GetFormID() >> 24) == 0xFF && !seen.contains(r->GetFormID()) && !r->IsDeleted() && !r->IsDisabled() && r->GetBaseObject()) {
                    for (const auto& [b, p] : at) {
                        if (b == r->GetBaseObject()->GetFormID() && Dist2D(p, r->GetPosition()) < 0.5f && std::abs(p.z - r->GetPosition().z) < 0.5f) {
                            ++shadow;
                            break;
                        }
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (shadow) {
                doubles.push_back(std::format("{} has {} untracked copy(ies) of its pieces standing on them", TName(t), shadow));
            }
        }
    }
    out.push_back(looked == 0 && orphans.empty() ? Mk("SKIP", "no orphaned refs", "no site stands near the player (load a save at a site to check)") :
                                                   Mk(orphans.empty() ? "PASS" : "FAIL", "no orphaned refs", orphans.empty() ? std::format("{} standing site(s): every piece ref resolves", looked) : TJoin(orphans)));
    out.push_back(looked == 0 && doubles.empty() ? Mk("SKIP", "no duplicated pieces", "no site stands near the player") :
                                                   Mk(doubles.empty() ? "PASS" : "FAIL", "no duplicated pieces", doubles.empty() ? std::format("{} standing site(s): no piece twice", looked) : TJoin(doubles)));
    return out;
}

std::vector<TestLine> TestDome()
{
    std::vector<TestLine> out;
    std::size_t           standing = 0;
    for (std::size_t i = 0; i < kN; ++i) {
        const auto& d = kSites[i];
        Frame       f;
        if (!HostFrame(d, f)) {
            continue;
        }
        ++standing;
        const bool lair = d.host == 0;
        if (!f.anchor) {
            out.push_back(Mk("SKIP", std::format("{} {}", lair ? "dome" : "camp anchor", d.key), "standing, but its cell is not loaded (the player is elsewhere)"));
            continue;
        }
        const bool here = !f.anchor->IsDeleted() && !f.anchor->IsDisabled();
        std::string detail = std::format("anchor {:08X} {}, 3D {}", f.anchor->GetFormID(), here ? "present" : "deleted or disabled", f.anchor->Is3DLoaded() ? "loaded" : "not loaded");
        if (lair) {
            const auto want = Settings::Get().siteCosmetics ? static_cast<std::int32_t>(g_s[i].dome) : 0;
            detail += std::format(", colour choice {} {}", want, g_s[i].domeSent == want ? "applied" : "not applied yet");
        }
        out.push_back(Mk(here ? "PASS" : "FAIL", std::format("{} {}", lair ? "dome" : "camp anchor", d.key), detail));
    }
    if (standing == 0) {
        out.push_back(Mk("SKIP", "dome", "no lair or camp is standing in this save"));
    }
    return out;
}

std::string TestCustomizeDump()
{
    std::string out = std::format("own unlocked={:X} attuned={:X} sites={} bases={}\n", g_unlocked, g_attuned, g_inst.size(), g_bases.size());
    for (const auto& t : TStates()) {
        out += std::format("inst {} '{}' type {} tier {} {}", t.inst->id, t.inst->name, t.inst->type, t.inst->tier, t.active ? "active" : "stashed");
        if (t.st) {
            const auto& s = *t.st;
            std::string pv;
            for (const auto v : s.pieceVar) {
                pv += std::format("{}{}", pv.empty() ? "" : ",", v);
            }
            out += std::format(": pet={} petName='{}' light={} box={} look={} banner={} rug={} dome={} pieceVar={}", s.petKind, s.petName.data(), s.lightSet, s.boxSet, s.lookSet, s.banner, s.rug, s.dome, pv);
        }
        out += "\n";
    }
    for (const auto& b : g_bases) {
        out += std::format("base inst {} slot {} theme {} bedStyle={} stageVar={},{},{},{},{}\n", b.inst, b.slot, b.theme, b.bedStyle, b.stageVar[0], b.stageVar[1], b.stageVar[2], b.stageVar[3], b.stageVar[4]);
    }
    return out;
}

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

// 0.29.0 camp to base, milestone 3 (docs/plans/camp-to-base.md sections 2 and 4). Included in Sites.cpp's private
// namespace after Building.inl.
//
// With bLegacySites=0 (the default) the prebuilt lairs and the styled camps are retired: lair powers are no longer
// taught or kept, lairs cannot be raised, the neutral camp can no longer be dedicated and styled bundles no longer
// pitch. Your camp grows from built pieces instead, and the camp ledger (the merged ledgers) gives its rank.
//
// The migration runs once per save (HWS1 v12 remembers it), at the first tick after the load or before the next save:
//   1. lair powers are taken away;
//   2. every retired site's storage (site chests, Lair Storage, the caravan trunk) empties into your camp chest when
//      the camp stands, else into your pack; a site that is part of a permanent base keeps its chest;
//   3. styled bundles in your pack are refunded as their recipe materials (a Camp Kit is given if you have no camp);
//   4. the built upgrades of every style ledger whose site does not stand go into the stash as pieces;
//   5. the camp ledger starts from the best ledger you have (points and rank are never lowered).
// A styled camp or lair that still stands is retired as soon as you are near it (its pieces must be loaded to be
// read): its pieces go into the stash with their spots (they come back around your camp with "Put back the pieces as
// they were"), its containers empty into your camp chest or pack, and it folds away. Every step is logged.

struct CampLedger
{
    std::int32_t points{ 0 };  // the best ledger's points plus what the camp itself earned (never lowered)
    std::int32_t rank{ 0 };    // the best ledger rank reached (never lowered)
    // 0.37.2 camp points earned at the camp itself (co-save HWS1 v15): a plain camp ranks up without a lair
    std::int32_t               own{ 0 };           // points from new pieces, sleeping and unlocked gates
    std::int32_t               lastSleepDay{ -1 };  // the game day of the last sleep that paid a point
    std::vector<std::uint16_t> builtTypes;         // catalog pieces built at least once (each pays once)
    std::vector<std::uint16_t> gatesPaid;          // quest gates that paid once
};
struct MigReport
{
    std::uint8_t done{ 0 };
    std::int32_t items{ 0 };    // items moved out of retired storage and containers
    std::int32_t pieces{ 0 };   // pieces put into the stash
    std::int32_t powers{ 0 };   // lair powers taken away
    std::int32_t bundles{ 0 };  // styled bundles refunded
    std::int32_t retired{ 0 };  // standing camps and lairs retired
    std::int32_t fromVersion{ 0 };
};
CampLedger        g_camp;
MigReport         g_mig;
clock::time_point g_migTick{};
clock::time_point g_migReady{};  // not before a few seconds after the load (the modules settle)

std::int32_t CampRank()
{
    if (const auto o = Arrange::Debug().rank; o >= 0) {  // 0.32.2 debug menu: this save's camp rank override
        return std::min(o, 5);
    }
    std::int32_t r = std::clamp(g_camp.rank, 0, 5);
    for (const auto& b : g_bases) {
        if (b.pieceMode) {
            r = std::max(r, 3);  // 0.30.0: a base you build piece by piece counts as III; its stages come from the ledger rank
        } else {
            r = std::max(r, std::min(5, 3 + static_cast<std::int32_t>(b.stage)));
        }
    }
    return std::clamp(r, 0, 5);
}
// the merged ledger: the best of every style ledger (active and stashed instances) and the Hunter's Ledger
void CampLedgerTick()
{
    auto& c = g_camp;
    for (std::size_t i = 0; i < kN; ++i) {
        c.points = std::max(c.points, g_s[i].points);
        c.rank = std::max(c.rank, RankNow(i));
    }
    for (const auto& in : g_inst) {
        const auto si = in.type >= 0 && in.type < kTypes ? kTypeSite[in.type] : -1;
        const auto pts = InstPoints(in);
        c.points = std::max(c.points, pts);
        c.rank = std::max(c.rank, si >= 0 ? std::min(RankOf(pts), TierCapOf(static_cast<std::size_t>(si))) : 0);
    }
    c.points = std::max(c.points, Bundles::HunterPoints() + c.own);
    c.rank = std::clamp(std::max(c.rank, Bundles::DebugHunterRank()), 0, 5);
    c.rank = std::max(c.rank, std::min(RankOf(c.points), 5));  // 0.37.2: the camp's own points rank it up too
}
// 0.37.2: points earned at the camp (Sites.h: CampPieceBuilt, CampSlept, CampGateOpened)
void CampEarn(std::int32_t a_pts, const std::string& a_why)
{
    auto&       c = g_camp;
    const auto  before = std::min(RankOf(c.points), 5);
    c.own += a_pts;
    c.points += a_pts;
    CampLedgerTick();
    Notify(std::format("Camp points +{}: {}. {} of {} for rank {}.", a_pts, a_why, c.points, c.rank >= 5 ? kRankPoints[4] : kRankPoints[std::clamp(c.rank, 0, 4)], Roman(std::min(c.rank + 1, 5))));
    if (std::min(RankOf(c.points), 5) > before) {
        Notify(std::format("Your camp is now rank {}.", Roman(g_camp.rank)));
    }
}

RE::TESObjectREFR* MigDest(bool* a_chest = nullptr)
{
    auto* chest = Bundles::NeutralChest();
    if (a_chest) {
        *a_chest = chest != nullptr;
    }
    return chest ? chest : RE::PlayerCharacter::GetSingleton();
}
std::int32_t ItemsIn(RE::TESObjectREFR* a_ref)
{
    std::int32_t n = 0;
    if (a_ref) {
        for (const auto& [obj, data] : a_ref->GetInventory()) {
            n += std::max(0, data.first);
        }
    }
    return n;
}
bool OurForm(RE::FormID a_id)
{
    auto* dh = RE::TESDataHandler::GetSingleton();
    return dh && (a_id & 0xFFF) >= 0x800 && ::HW::Integrations::LookupFormID(dh, a_id & 0xFFF, kPlugin) == a_id;
}
// a placed form worth keeping as a style piece: it has a model; Hearthward's own boards, workbenches, chests and
// tokens stay behind (they belong to the retired site), its plain decor statics and lights come along
bool IsStationForm(RE::FormID a_id, std::size_t* a_site = nullptr, std::int32_t* a_idx = nullptr);  // BaseBuild.inl
bool KeepAsPiece(RE::TESBoundObject* a_base)
{
    if (!a_base || a_base->GetFormID() < 0x800 || a_base->As<RE::Actor>() || a_base->Is(RE::FormType::NPC)) {
        return false;
    }
    auto* m = a_base->As<RE::TESModel>();
    if (!m || !m->GetModel() || !*m->GetModel()) {
        return false;
    }
    if (OurForm(a_base->GetFormID())) {
        return a_base->Is(RE::FormType::Static) || a_base->Is(RE::FormType::MovableStatic) || a_base->Is(RE::FormType::Light) ||
               IsStationForm(a_base->GetFormID());  // 0.30.0: a style's station works where you place it
    }
    return true;
}
std::int32_t StashUpgrades(std::size_t a_i, std::uint32_t a_mask, std::string& a_log)
{
    std::int32_t n = 0;
    const auto&  d = kSites[a_i];
    for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
        if (!((a_mask >> b) & 1u)) {
            continue;
        }
        std::int32_t here = 0;
        for (const auto& p : d.upgrades[b].pieces) {
            auto* base = Bound(p.base);
            if (KeepAsPiece(base)) {
                Arrange::StashForm(base->GetFormID(), 0, 0.0f, 0.0f, 0.0f, 0.0f);
                ++here;
            }
        }
        n += here;
        a_log += std::format("{}{} ({} piece{})", a_log.empty() ? "" : ", ", d.upgrades[b].name, here, here == 1 ? "" : "s");
    }
    return n;
}
// every retired site's storage empties (a site that is part of a base keeps its chest)
std::int32_t DrainStorages(std::vector<std::string>& a_log)
{
    bool       toChest = false;
    auto*      dest = MigDest(&toChest);
    bool       lairAtBase = false;
    std::vector<RE::TESObjectREFR*> done;
    for (std::size_t i = 0; i < kN; ++i) {
        Frame bf;
        if (BaseFrameFor(kSites[i], bf) && kSites[i].storage == 0) {
            lairAtBase = true;
        }
    }
    std::int32_t total = 0;
    for (std::size_t i = 0; i < kN && dest; ++i) {
        const auto& d = kSites[i];
        Frame       bf;
        if (BaseFrameFor(d, bf) || (d.storage == 0 && lairAtBase)) {
            continue;  // a base still uses it
        }
        auto* st = Storage(d);
        if (!st || std::ranges::find(done, st) != done.end()) {
            continue;
        }
        done.push_back(st);
        const auto before = ItemsIn(st);
        if (before <= 0) {
            continue;
        }
        const auto moved = MoveAllTo(st, dest);
        const auto left = ItemsIn(st);
        total += moved;
        a_log.push_back(std::format("{} storage: {} item(s) to {}{}", d.shortName, moved, toChest ? "the camp chest" : "your pack", left ? std::format(" ({} LEFT IN IT)", left) : ""));
        if (left) {
            logger::warn("Migration: {} storage still holds {} item(s) after the move; it is kept (nothing deleted)", d.key, left);
        }
    }
    return total;
}

void MigrationMessage(const std::string& a_head, const std::vector<std::string>& a_lines)
{
    std::string text = a_head;
    for (std::size_t k = 0; k < a_lines.size() && k < 8; ++k) {
        text += "\n- " + a_lines[k];
    }
    if (a_lines.size() > 8) {
        text += std::format("\n(+{} more in the Hearthward log)", a_lines.size() - 8);
    }
    Message(text);
}

// steps 1-5 (once per save)
void MigrateOnce(RE::PlayerCharacter* a_player)
{
    if (g_mig.done || !C2B() || !a_player) {
        return;
    }
    std::vector<std::string> log;
    logger::info("Migration: camp to base starts (co-save HWS1 v{} -> v{})", g_loadedVersion, kVersion);
    g_mig.fromVersion = static_cast<std::int32_t>(g_loadedVersion);
    // 1. lair powers
    for (std::size_t i = 0; i < kN; ++i) {
        std::string name;
        if (kSites[i].host != 0) {
            continue;
        }
        if (auto* sp = Lair::PowerFor(kSites[i].key, &name); sp && a_player->HasSpell(sp)) {
            a_player->RemoveSpell(sp);
            ++g_mig.powers;
            log.push_back(std::format("power taken away: {}", name.empty() ? kSites[i].title : name));
        }
    }
    // 2. storage
    std::vector<std::string> st;
    g_mig.items += DrainStorages(st);
    log.insert(log.end(), st.begin(), st.end());
    // 3. styled bundles
    std::string bl;
    g_mig.bundles += Bundles::RetireBundles(bl, true);
    if (!bl.empty()) {
        log.push_back("bundles: " + bl);
    }
    // 4. built upgrades of ledgers whose site does not stand
    for (std::size_t i = 0; i < kN; ++i) {
        Frame f;
        if (!g_s[i].mask || HostFrame(kSites[i], f)) {
            continue;  // nothing built, or it stands (or is part of a base): read when it is retired
        }
        std::string ul;
        const auto  n = StashUpgrades(i, g_s[i].mask, ul);
        g_mig.pieces += n;
        if (n) {
            log.push_back(std::format("{}: {} piece(s) into the stash ({})", kSites[i].shortName, n, ul));
        }
    }
    for (const auto& in : g_inst) {  // instances not active keep their ledger stashed: their upgrades too
        const auto si = in.type >= 0 && in.type < kTypes ? kTypeSite[in.type] : -1;
        if (si < 0 || !in.hasState || !in.st.mask || g_active[in.type] == in.id || BaseHasInst(in.id)) {
            continue;
        }
        std::string ul;
        const auto  n = StashUpgrades(static_cast<std::size_t>(si), in.st.mask, ul);
        g_mig.pieces += n;
        if (n) {
            log.push_back(std::format("{}: {} piece(s) into the stash ({})", in.name, n, ul));
        }
    }
    // 5. the camp ledger
    CampLedgerTick();
    log.push_back(std::format("camp ledger: rank {} ({} points, the best of your ledgers)", Roman(g_camp.rank), g_camp.points));
    g_mig.done = 1;
    for (const auto& l : log) {
        logger::info("Migration: {}", l);
    }
    logger::info("Migration: done: {} item(s) moved, {} piece(s) stashed, {} power(s) taken away, {} bundle(s) refunded", g_mig.items, g_mig.pieces, g_mig.powers,
        g_mig.bundles);
    if (g_mig.fromVersion > 0) {  // a new game has nothing to tell
        MigrationMessage("Hearthward 0.29.0: lairs and styled camps are retired. Your camp now grows from pieces you build at its workbench (G).", log);
    }
}

// a standing styled camp or lair: its pieces into the stash (spots kept), its containers emptied, then it folds away
bool Near(RE::FormID a_ws, const RE::NiPoint3& a_c, RE::PlayerCharacter* a_player, float a_r)
{
    auto* ws = a_player->GetWorldspace();
    return ws && ws->GetFormID() == a_ws && Dist2D(a_player->GetPosition(), a_c) < a_r;
}
std::int32_t Capture(const RE::NiPoint3& a_center, std::int32_t& a_items)
{
    const auto                     neutral = Arrange::OwnerId('C', "4");
    auto*                          dest = MigDest();
    std::unordered_set<RE::FormID> seen;
    std::int32_t                   n = 0;
    const Arrange::Visit           v = [&](RE::FormID a_id, std::uint32_t, const RE::NiPoint3& a_c, float a_h) {
        if (Dist2D(a_c, a_center) > 64.0f || !seen.insert(a_id).second) {
            return;
        }
        auto* r = Ref(a_id);
        auto* base = r ? r->GetBaseObject() : nullptr;
        if (!r || !base || r->IsDisabled()) {
            return;
        }
        if (base->Is(RE::FormType::Container) && dest) {
            a_items += MoveAllTo(r, dest);
        }
        if (!KeepAsPiece(base)) {
            return;
        }
        const auto  pos = r->GetPosition();
        const float wx = pos.x - a_c.x, wy = pos.y - a_c.y;
        const float c = std::cos(a_h), s = std::sin(a_h);
        Arrange::StashForm(base->GetFormID(), neutral, wx * c - wy * s, wx * s + wy * c, pos.z - a_c.z, r->GetAngle().z - a_h);
        ++n;
    };
    Bundles::ForEachArrangeable(v);
    Lair::ForEachArrangeable(v);
    HW::Sites::ForEachArrangeable(v);
    return n;
}
void RetireStanding(RE::PlayerCharacter* a_player, bool a_force)
{
    if (!C2B() || !a_player || (Settings::Get().testMode && !a_force)) {
        return;
    }
    const float reach = a_force ? 1.0e9f : 6000.0f;
    const auto  neutral = Arrange::OwnerId('C', "4");
    const float room = Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 100.0f;
    for (const std::int32_t kind : { 0, 1, 2, 3, 5 }) {
        Bundles::CampInfo ci;
        if (!Bundles::CampFrame(kind, ci) || !ci.anchor || !Near(ci.worldspace, ci.center, a_player, reach)) {
            continue;
        }
        std::int32_t items = 0;
        Arrange::OwnerGone(ci.center, room, neutral);  // pieces you built there come along to your camp
        const auto pieces = Capture(ci.center, items);
        std::vector<std::string> st;
        items += DrainStorages(st);
        std::int32_t campItems = 0;
        Bundles::RetireCamp(kind, campItems);
        items += campItems;
        g_mig.items += items;
        g_mig.pieces += pieces;
        ++g_mig.retired;
        logger::info("Migration: Bundles kind {} retired at ({:.0f},{:.0f}): {} piece(s) into the stash, {} item(s) moved", kind, ci.center.x, ci.center.y, pieces, items);
        for (const auto& l : st) {
            logger::info("Migration: {}", l);
        }
        Notify(std::format("This camp is retired: {} piece{} went into your stash, {} item{} to your {}. Put them back at your camp's workbench.", pieces,
            pieces == 1 ? "" : "s", items, items == 1 ? "" : "s", Bundles::NeutralChest() ? "camp chest" : "pack"));
    }
    Lair::Frame lf;
    if (Lair::StandingFrame(lf) && lf.anchor && Near(lf.worldspace, lf.center, a_player, reach)) {
        std::int32_t items = 0;
        Arrange::OwnerGone(lf.center, room, neutral);
        const auto               pieces = Capture(lf.center, items);
        std::vector<std::string> st;
        items += DrainStorages(st);
        const auto name = std::string(Lair::StandingLair());
        Lair::DebugDismiss();
        g_mig.items += items;
        g_mig.pieces += pieces;
        ++g_mig.retired;
        logger::info("Migration: lair {} retired at ({:.0f},{:.0f}): {} piece(s) into the stash, {} item(s) moved", name, lf.center.x, lf.center.y, pieces, items);
        for (const auto& l : st) {
            logger::info("Migration: {}", l);
        }
        Notify(std::format("The {} lair folds away for good: {} piece{} went into your stash, {} item{} to your {}.", name, pieces, pieces == 1 ? "" : "s", items,
            items == 1 ? "" : "s", Bundles::NeutralChest() ? "camp chest" : "pack"));
    }
}
void MigrationTick(RE::PlayerCharacter* a_player)
{
    const auto now = clock::now();
    if (g_migReady == clock::time_point{}) {
        g_migReady = now + 3s;
    }
    if (now < g_migReady || now - g_migTick < 2s) {
        return;
    }
    g_migTick = now;
    CampLedgerTick();
    if (!C2B()) {
        return;
    }
    MigrateOnce(a_player);
    RetireStanding(a_player, false);
    std::string bl;  // a styled bundle crafted or handed over later is refunded too
    if (const auto n = Bundles::RetireBundles(bl, false); n > 0) {
        g_mig.bundles += n;
        logger::info("Migration: styled bundle(s) refunded: {}", bl);
        Notify(std::format("Styled camps are retired; your bundle's materials are back in your pack ({}).", bl));
    }
}

// ---- 0.29.0 section 2: style pieces at the bench (a style's ledger upgrades, built once, placed anywhere) ----
std::size_t g_styleUpPage{ 0 };
void        OpenStyleUps(std::size_t a_i);
std::size_t g_huntPage{ 0 };  // 0.30.0 (BaseBuild.inl)
void        OpenHuntUps();
void        OpenStyles()
{
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    for (std::size_t i = 0; i < kN; ++i) {
        const auto rk = std::max(RankNow(i), HeartRankFor(i));  // 0.34.0: a standing Lair Heart opens its school's set
        if (rk < 1 || kSites[i].upgrades.empty()) {
            continue;
        }
        labels.push_back(std::format("{} (rank {})", kSites[i].title, Roman(rk)));
        acts.push_back([i] {
            g_styleUpPage = 0;
            OpenStyleUps(i);
        });
    }
    labels.push_back(std::format("Hunter's Camp (Hunter rank {})", Roman(Bundles::DebugHunterRank())));  // 0.30.0
    acts.push_back([] {
        g_huntPage = 0;
        OpenHuntUps();
    });
    ShowPaged("Style pieces: a style's upgrades, built once and placed where you like.", labels, acts, g_stylePage, [] { OpenStyles(); }, [] { OpenBuilding2(); });
}
void OpenStyleUps(std::size_t a_i)
{
    const auto&                        d = kSites[a_i];
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    for (std::size_t b = 0; b < d.upgrades.size(); ++b) {
        const auto& u = d.upgrades[b];
        if ((g_s[a_i].mask >> b) & 1u) {
            labels.push_back(std::format("{} (built)", u.name));
            acts.push_back([a_i] { OpenStyleUps(a_i); });
        } else if (std::max(RankNow(a_i), HeartRankFor(a_i)) < u.rank) {
            labels.push_back(std::format("{} (rank {})", u.name, Roman(u.rank)));
            acts.push_back([a_i] { OpenStyleUps(a_i); });
        } else {
            labels.push_back(std::format("{}: {}", u.name, NeedText(u.cost, UpReq(a_i, b))));
            acts.push_back([a_i, b] {
                Build(a_i, b);  // checks and takes the materials and the kills
                if ((g_s[a_i].mask >> b) & 1u) {
                    std::string ul;
                    const auto  n = StashUpgrades(a_i, 1u << b, ul);
                    logger::info("Building: style piece {} of {} built, {} piece(s) into the stash", kSites[a_i].upgrades[b].name, kSites[a_i].key, n);
                    Notify(std::format("{} built: {} piece{} wait in the stash.", kSites[a_i].upgrades[b].name, n, n == 1 ? "" : "s"));
                }
            });
        }
    }
    ShowPaged(std::format("{}: its upgrades as pieces.", d.title), labels, acts, g_styleUpPage, [a_i] { OpenStyleUps(a_i); }, [] { OpenStyles(); });
}

void MigrationSave(SKSE::SerializationInterface* a_intfc)  // HWS1 v12
{
    W(a_intfc, g_mig.done), W(a_intfc, g_mig.items), W(a_intfc, g_mig.pieces), W(a_intfc, g_mig.powers), W(a_intfc, g_mig.bundles), W(a_intfc, g_mig.retired),
        W(a_intfc, g_mig.fromVersion);
    W(a_intfc, g_camp.points), W(a_intfc, g_camp.rank);
}
void CampPointsSave(SKSE::SerializationInterface* a_intfc)  // HWS1 v15 (0.37.2)
{
    W(a_intfc, g_camp.own), W(a_intfc, g_camp.lastSleepDay);
    for (const auto* v : { &g_camp.builtTypes, &g_camp.gatesPaid }) {
        W(a_intfc, static_cast<std::uint32_t>(v->size()));
        for (const auto t : *v) {
            W(a_intfc, t);
        }
    }
}
void CampPointsLoad(SKSE::SerializationInterface* a_intfc)
{
    R(a_intfc, g_camp.own), R(a_intfc, g_camp.lastSleepDay);
    for (auto* v : { &g_camp.builtTypes, &g_camp.gatesPaid }) {
        std::uint32_t n = 0;
        R(a_intfc, n);
        v->clear();
        for (std::uint32_t i = 0; i < std::min<std::uint32_t>(n, 4096); ++i) {
            std::uint16_t t = 0;
            R(a_intfc, t);
            v->push_back(t);
        }
    }
    logger::info("Co-save: HWS1 v15: camp points earned at the camp {} ({} piece types, {} gates)", g_camp.own, g_camp.builtTypes.size(), g_camp.gatesPaid.size());
}
void MigrationLoad(SKSE::SerializationInterface* a_intfc)
{
    R(a_intfc, g_mig.done), R(a_intfc, g_mig.items), R(a_intfc, g_mig.pieces), R(a_intfc, g_mig.powers), R(a_intfc, g_mig.bundles), R(a_intfc, g_mig.retired),
        R(a_intfc, g_mig.fromVersion);
    R(a_intfc, g_camp.points), R(a_intfc, g_camp.rank);
    g_camp.rank = std::clamp(g_camp.rank, 0, 5);
    logger::info("Co-save: HWS1 v12: camp-to-base migration {} (from v{}), camp ledger rank {} ({} points)", g_mig.done ? "done" : "pending", g_mig.fromVersion,
        g_camp.rank, g_camp.points);
}
void MigrationRevert()
{
    g_camp = {};
    g_mig = {};
    g_migTick = {};
    g_migReady = {};
}

// ---- test mode (TestMigration / TestMigrationAfter in Sites.cpp) ----
struct MigTest
{
    std::int32_t rankBefore{ 0 };
    std::int32_t standingBefore{ 0 };
    bool         ran{ false };
};
MigTest g_migTest;
std::int32_t StandingOld()
{
    std::int32_t n = 0;
    for (const std::int32_t kind : { 0, 1, 2, 3, 5 }) {
        Bundles::CampInfo ci;
        n += Bundles::CampFrame(kind, ci) ? 1 : 0;
    }
    return n + (Lair::StandingLair().empty() ? 0 : 1);
}

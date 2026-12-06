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

// 0.30.0 camp to base, milestone 4 (docs/plans/camp-to-base.md section 6). Included in Sites.cpp's private namespace
// after Migration.inl.
//
// - Founding: at camp rank III the building menu founds your camp as a permanent base (a theme: Imperial, Nordic or
//   Wild). The camp's pieces become the base's, its built pieces follow, the Camp Kit comes back. Such a base has no
//   prebuilt stage layout: it grows from what you build and set down there (Palisade, Halls, Walls and gates,
//   Towers, Keep in the catalog), at the camp ranks of each stage:
//     Hall   (rank IV): a hall (a large tent)
//     Wings  (rank IV): three buildings (halls or tents)
//     Walls  (rank V):  eight wall or palisade sections and a gate
//     Keep   (rank V):  two towers and a keep tower
//   A stage never goes down (beds and residents depend on it).
// - The navmesh: whenever a piece is set down, moved, stored or put back at a base (or at your camp once it has
//   structure pieces), the SkyBuild runtime navmesh there is generated again a few seconds later with every piece
//   (NavmeshBridge::Refresh), so residents and followers path around and into what you built. A resident standing
//   where a structure was set down is moved to their bed (or the base's centre) first.
// - Older bases: their palisade and stage buildings can be moved now (the navmesh follows the same way).
// - Style effects on placed pieces: a style upgrade works where its pieces stand. Provisions go to your base's chest
//   (or the camp chest), rested blessings and upgrade buffs come from sleeping at your camp or base, stations work
//   when activated, follower healing and Lover's Comfort apply there too. The Hunter's Camp upgrades are style pieces.

struct BaseBuildState
{
    std::uint32_t                 seenSerial{ 0 };
    clock::time_point             tick{};
    clock::time_point             slow{};
    clock::time_point             campDirtyAt{};
    bool                          campNav{ false };
    std::array<std::uint32_t, kN> placed{};      // per site: built upgrades whose pieces stand (or that have none)
    bool                          hunterPlaced{ false };
    bool                          restored{ false };  // the station and Hunter pieces 0.29.0 left out (once per session)
    // test mode
    std::int32_t                  residentsMoved{ 0 };
    std::int32_t                  refreshes{ 0 };
    std::int32_t                  stageUps{ 0 };
};
BaseBuildState g_bb;

float BaseReach(const Base& b) { return b.pieceMode ? BD::kRingR[kLastStage] + 700.0f : RingOf(b) + 300.0f; }
std::uint32_t BaseOwner(const Base& b) { return Arrange::OwnerId('B', std::to_string(b.inst)); }

// ---- founding a base from your camp ----
constexpr std::int32_t kFoundTypes[3] = { 2, 4, 3 };  // Imperial (War style), Nordic (Caravan style), Wild (Roost style)
std::string FoundCampBlock(RE::PlayerCharacter* a_player, Bundles::CampInfo& a_ci)
{
    if (!C2B()) {
        return "Bases grow from the old sites while bLegacySites=1.";
    }
    if (!BasesOn()) {
        return "Permanent bases are switched off (bPermanentBases).";
    }
    if (CampRank() < BD::kStageRank[0]) {
        return std::format("Your camp must be rank {} to found a base (it is rank {}).", Roman(BD::kStageRank[0]), Roman(CampRank()));
    }
    const auto max = std::min(Settings::Get().maxPermanent, BD::kSlots);
    if (static_cast<std::int32_t>(g_bases.size()) >= max || FreeBaseSlot() < 0) {
        return std::format("You already hold {} permanent base(s), the most you can (iMaxPermanent {}).", g_bases.size(), max);
    }
    if (!Bundles::CampFrame(4, a_ci) || !a_ci.anchor) {
        return "Pitch your camp where the base should stand, then found it at its workbench.";
    }
    auto* ws = a_player->GetWorldspace();
    if (!ws || ws->GetFormID() != a_ci.worldspace || Dist2D(a_player->GetPosition(), a_ci.center) > a_ci.radius + 1500.0f) {
        return "Stand at your camp to found it as a base.";
    }
    return {};
}
bool FoundFromCamp(std::int32_t a_type)
{
    auto*             player = RE::PlayerCharacter::GetSingleton();
    Bundles::CampInfo ci;
    if (!player) {
        return false;
    }
    if (auto why = FoundCampBlock(player, ci); !why.empty()) {
        Message(why);
        return false;
    }
    const auto theme = BD::kTypeTheme[a_type];
    const auto spot = CheckSpot(ci.worldspace, ci.center, ci.heading, 0, a_type, nullptr, ci.anchor, theme);
    if (!spot.ok) {
        Message(std::format("Your camp can't become a base here: {}.{}", spot.why, SuggestSpot(ci.worldspace, ci.center, ci.heading, a_type, theme, ci.anchor)));
        return false;
    }
    // the ledger: the type's active instance when it is not a base yet, else a new one
    std::uint32_t inst = 0;
    if (auto* act = FindInst(g_active[a_type]); act && act->mode != kModePermanent && !BaseHasInst(act->id)) {
        inst = act->id;
    } else {
        inst = Create(a_type, 1, {});
    }
    auto* in = FindInst(inst);
    HW::DetachedHost h;
    if (!in || !Bundles::DetachForBase(4, h, true)) {
        Message("Your camp could not be handed over; nothing changed.");
        return false;
    }
    Base b;
    b.inst = inst;
    b.slot = FreeBaseSlot();
    b.type = a_type;
    b.theme = static_cast<std::uint8_t>(theme);
    b.stage = 0;
    b.pieceMode = 1;
    b.ws = h.worldspace;
    b.center = h.center;
    b.heading = h.heading;
    b.zOrigin = h.zOrigin;
    b.hostRadius = h.radius;
    b.stroke = h.stroke;
    b.host = std::move(h.objects);
    b.flora = std::move(h.flora);
    if (auto* anchor = AnchorOf(b)) {
        anchor->MoveTo(player);
        auto  c = b.center;
        float g = b.zOrigin;
        GroundAt(c.x, c.y, b.center.z, g);
        c.z = g;
        anchor->SetPosition(c);
        anchor->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, b.heading });
    }
    in->mode = kModePermanent;
    in->ws = b.ws;
    in->pos = b.center;
    const auto camp = Arrange::OwnerId('C', "4");
    g_bases.push_back(std::move(b));
    auto& nb = g_bases.back();
    Arrange::RenameOwner(camp, BaseOwner(nb));  // the pieces you built at the camp belong to the base now
    Arrange::SetReach(BaseOwner(nb), BaseReach(nb));
    BuildCompound(inst, false);  // piece mode: only the chest (and beds you craft)
    if (g_active[a_type] != inst && !TempStanding(a_type)) {
        Activate(inst);
    }
    logger::info("Bases: '{}' founded from your camp (type {}, theme {}, slot {}, {} camp refs kept), built piece by piece", in->name, a_type,
        BD::kThemeName[std::min<std::size_t>(theme, 2)], nb.slot, nb.host.size());
    Notify(std::format("{} is now a permanent base: the Hearth. Build its hall, walls, towers and keep piece by piece at the workbench.", in->name));
    return true;
}

// ---- a base built piece by piece grows with what stands there ----
std::int32_t PieceStage(const Base& b)
{
    const auto n = Arrange::RolesWithin(b.center, BaseReach(b));
    using namespace Arrange::Catalog;
    const auto rank = std::clamp(g_camp.rank, 0, 5);  // the ledger rank (a base's own stage does not count here)
    std::int32_t st = 0;
    if (rank >= BD::kStageRank[1] && n[kRoleHall] >= 1) {
        st = 1;
    }
    if (st == 1 && rank >= BD::kStageRank[2] && n[kRoleHall] + n[kRoleBuilding] >= 3) {
        st = 2;
    }
    if (st == 2 && rank >= BD::kStageRank[3] && n[kRoleWall] >= 8 && n[kRoleGate] >= 1) {
        st = 3;
    }
    if (st == 3 && rank >= BD::kStageRank[4] && n[kRoleTower] >= 2 && n[kRoleKeep] >= 1) {
        st = 4;
    }
    return st;
}
std::string PieceStageNext(const Base& b)
{
    const auto n = Arrange::RolesWithin(b.center, BaseReach(b));
    using namespace Arrange::Catalog;
    switch (b.stage) {
    case 0:
        return std::format("the Hall: camp rank IV and a hall (a large tent) set down here ({} now)", n[kRoleHall]);
    case 1:
        return std::format("the Wings: three buildings, halls or tents ({} now)", n[kRoleHall] + n[kRoleBuilding]);
    case 2:
        return std::format("the Walls: camp rank V, eight wall or palisade sections ({}) and a gate ({})", n[kRoleWall], n[kRoleGate]);
    case 3:
        return std::format("the Keep: two towers ({}) and a keep tower ({})", n[kRoleTower], n[kRoleKeep]);
    default:
        return "the Keep stands: your base is complete";
    }
}
void PieceStageTick(Base& b)
{
    if (!b.pieceMode) {
        return;
    }
    const auto want = PieceStage(b);
    if (want <= b.stage) {
        return;
    }
    b.stage = static_cast<std::uint8_t>(std::min<std::int32_t>(want, static_cast<std::int32_t>(kLastStage)));
    g_spotBase = -1;
    b.navDirtyAt = clock::now();  // a wider ring
    ++g_bb.stageUps;
    logger::info("Bases: '{}' grew to the {} (built pieces)", BaseName(b), BD::kStageName[b.stage]);
    Notify(std::format("{}: the {} stands.", BaseName(b), BD::kStageName[b.stage]));
}

// ---- the navmesh after pieces move, and residents kept clear ----
std::vector<RE::FormID> CampNavRefs(const Bundles::CampInfo& a_ci)
{
    std::vector<RE::FormID> out;
    const auto              camp = Arrange::OwnerId('C', "4");
    Bundles::ForEachArrangeable([&](RE::FormID a_id, std::uint32_t a_owner, const RE::NiPoint3&, float) {
        if (a_owner == camp) {
            out.push_back(a_id);
        }
    });
    const auto built = Arrange::FreeRefsWithin(a_ci.center, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 300.0f);
    out.insert(out.end(), built.begin(), built.end());
    return out;
}
bool CampHasStructures(const Bundles::CampInfo& a_ci)
{
    const auto n = Arrange::RolesWithin(a_ci.center, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 300.0f);
    std::int32_t any = 0;
    for (std::size_t k = 1; k < n.size(); ++k) {
        any += n[k];
    }
    return any > 0 || Arrange::PlacedInCat(CatIdx("Foundations")) > 0;
}
void KeepClear(Base& b, const Arrange::Change& a_ch)
{
    const float r = a_ch.size * 0.5f + 60.0f;
    for (std::size_t k = 0; k < kResidentSlots; ++k) {
        auto* a = RE::TESForm::LookupByID<RE::Actor>(b.resident[k]);
        if (!a || !a->Get3D() || a->IsDead() || Dist2D(a->GetPosition(), a_ch.pos) > r) {
            continue;
        }
        auto* to = Ref(b.bed[k]);
        if (!to || Dist2D(to->GetPosition(), a_ch.pos) <= r) {
            to = AnchorOf(b);
        }
        if (to) {
            a->MoveTo(to);
            ++g_bb.residentsMoved;
            logger::info("Bases: resident {:08X} moved clear of a piece set down at ({:.0f},{:.0f})", a->GetFormID(), a_ch.pos.x, a_ch.pos.y);
        }
    }
}
void NavTick(RE::PlayerCharacter* a_player)
{
    const auto now = clock::now();
    const auto ch = Arrange::LastChange();
    if (ch.serial != g_bb.seenSerial) {
        g_bb.seenSerial = ch.serial;
        bool atBase = false;
        if (ch.size >= 48.0f) {  // a candle or a book does not change where anyone walks
            for (auto& b : g_bases) {
                if (Dist2D(ch.pos, b.center) <= BaseReach(b) || Dist2D(ch.from, b.center) <= BaseReach(b)) {
                    b.navDirtyAt = now;
                    KeepClear(b, ch);
                    atBase = true;
                }
            }
            Bundles::CampInfo ci;
            if (!atBase && Bundles::CampFrame(4, ci) && Dist2D(ch.pos, ci.center) <= Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 300.0f) {
                g_bb.campDirtyAt = now;
            }
        }
    }
    for (auto& b : g_bases) {
        if (b.navDirtyAt == clock::time_point{} || now - b.navDirtyAt < 4s || b.building) {
            continue;
        }
        b.navDirtyAt = {};
        if (!PlayerInBase(b, a_player, 1024.0f) || HW::Navmesh::LairOwned()) {
            b.nav = false;  // generated again on arrival (BaseTick)
            continue;
        }
        const float radius = std::max(RingOf(b), Arrange::FarthestWithin(b.center, BaseReach(b)) + 300.0f);
        if (HW::Navmesh::Refresh(b.slot + 1, BaseRefs(b), b.center, radius)) {
            b.nav = true;
            ++g_bb.refreshes;
        }
    }
    Bundles::CampInfo ci;
    const bool        camp = Bundles::CampFrame(4, ci) && ci.anchor;
    if (g_bb.campDirtyAt != clock::time_point{} && now - g_bb.campDirtyAt >= 4s) {
        g_bb.campDirtyAt = {};
        auto* ws = a_player->GetWorldspace();
        if (camp && ws && ws->GetFormID() == ci.worldspace && Dist2D(a_player->GetPosition(), ci.center) < ci.radius + 1024.0f && CampHasStructures(ci) &&
            !HW::Navmesh::LairOwned()) {
            const float radius = std::max(ci.radius, Arrange::FarthestWithin(ci.center, Settings::Get().arrangeMaxMeters * Settings::kUnitsPerMeter + 300.0f) + 300.0f);
            if (HW::Navmesh::Refresh(HW::Navmesh::kCampNav, CampNavRefs(ci), ci.center, radius)) {
                g_bb.campNav = true;
                ++g_bb.refreshes;
            }
        }
    }
    if (g_bb.campNav && (!camp || Dist2D(a_player->GetPosition(), ci.center) > 4096.0f)) {
        g_bb.campNav = false;
        HW::Navmesh::BaseLeft(HW::Navmesh::kCampNav);
    }
}

// ---- style effects where their pieces stand ----
bool IsStationForm(RE::FormID a_id, std::size_t* a_site, std::int32_t* a_idx)
{
    for (std::size_t i = 0; i < kN; ++i) {
        for (std::int32_t k = 0; k < kSites[i].nStations; ++k) {
            if (auto* st = Own<RE::TESBoundObject>(kSites[i].block + kOffStation + static_cast<RE::FormID>(k)); st && st->GetFormID() == a_id) {
                if (a_site) {
                    *a_site = i;
                }
                if (a_idx) {
                    *a_idx = k;
                }
                return true;
            }
        }
    }
    return false;
}
bool HaveHome()  // your camp or a base stands
{
    Bundles::CampInfo ci;
    return Bundles::CampFrame(4, ci) || !g_bases.empty();
}
void PlacedTick()
{
    const auto                     bases = Arrange::PlacedBases();
    const std::unordered_set<RE::FormID> here(bases.begin(), bases.end());
    const bool                     home = HaveHome();
    for (std::size_t i = 0; i < kN; ++i) {
        const auto&   d = kSites[i];
        std::uint32_t m = 0;
        for (std::size_t b = 0; b < d.upgrades.size() && b < 32; ++b) {
            if (!((g_s[i].mask >> b) & 1u)) {
                continue;
            }
            const auto& u = d.upgrades[b];
            bool        on = u.pieces.empty() && home;
            for (const auto& p : u.pieces) {
                auto* base = Bound(p.base);
                on = on || (base && here.contains(base->GetFormID()));
            }
            if (on) {
                m |= 1u << b;
            }
        }
        g_bb.placed[i] = m;
    }
    bool hunter = false;
    for (const auto& hu : Bundles::HunterUpgrades()) {
        if (!hu.built) {
            continue;
        }
        for (const auto id : Bundles::HunterUpgradeForms(hu.bit)) {
            hunter = hunter || here.contains(id);
        }
    }
    g_bb.hunterPlaced = hunter;
}
std::uint32_t EffMask(std::size_t a_i)
{
    Frame f;
    if (!C2B() || a_i >= kN || HostFrame(kSites[a_i], f)) {
        return g_s[a_i].mask;  // a standing site (the old way, or the test mode's spawned sites)
    }
    return g_s[a_i].mask & g_bb.placed[a_i];
}
RE::TESObjectREFR* StyleChest()  // provisions of placed style pieces
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (auto* b = player ? BaseHere(player, 2000.0f) : nullptr; b && Ref(b->chest)) {
        return Ref(b->chest);
    }
    for (const auto& b : g_bases) {
        if (auto* c = Ref(b.chest)) {
            return c;
        }
    }
    return Bundles::NeutralChest();
}
bool AtHome(RE::PlayerCharacter* a_player)
{
    if (BaseHere(a_player, 300.0f)) {
        return true;
    }
    Bundles::CampInfo ci;
    auto*             ws = a_player->GetWorldspace();
    return Bundles::CampFrame(4, ci) && ws && ws->GetFormID() == ci.worldspace && Dist2D(a_player->GetPosition(), ci.center) < ci.radius + 600.0f;
}
// slept at your camp or base: the blessings of the styles whose pieces stand, their buffs, healing and comfort
std::int32_t StyleSlept(float a_slept)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!C2B() || !player || a_slept + 0.05f < Settings::Get().sleepMinHours || !AtHome(player)) {
        return 0;
    }
    std::int32_t n = 0;
    const auto   at = player->GetPosition();
    for (std::size_t i = 0; i < kN; ++i) {
        Frame f;
        const auto m = EffMask(i);
        if (!m || HostFrame(kSites[i], f)) {
            continue;
        }
        if (auto* sp = Own<RE::SpellItem>(kSites[i].baseBuff); sp && StackGrant(sp, Settings::Get().bundleCampBuffHours)) {
            ++n;
            g_s[i].refreshSpells = true;
            logger::info("Sites: slept at home with {} style pieces: {} ({:08X})", kSites[i].key, sp->GetName(), sp->GetFormID());
        }
        for (std::size_t b = 0; b < kSites[i].upgrades.size(); ++b) {
            if (!((m >> b) & 1u)) {
                continue;
            }
            if (kSites[i].upgrades[b].eff == Eff::kHealFollowers) {
                for (auto* a : NearActors(at, 3000.0f, [](RE::Actor* x) { return x->IsPlayerTeammate(); })) {
                    for (auto v : { RE::ActorValue::kHealth, RE::ActorValue::kMagicka, RE::ActorValue::kStamina }) {
                        a->AsActorValueOwner()->RestoreActorValue(v, 100000.0f);
                    }
                }
            } else if (kSites[i].upgrades[b].eff == Eff::kLover) {
                auto* married = RE::TESForm::LookupByID<RE::TESFaction>(kMarriedFaction);
                auto* lover = RE::TESForm::LookupByID<RE::SpellItem>(kLoversComfort);
                if (married && lover && !NearActors(at, 3000.0f, [&](RE::Actor* x) { return x->IsInFaction(married); }).empty() && !player->HasSpell(lover)) {
                    player->AddSpell(lover);
                    g_s[i].loverUntil = HoursNow() + 8.0f;
                    Notify("Your spouse slept beside you. Lover's Comfort.");
                }
            }
        }
    }
    if (g_bb.hunterPlaced) {
        Bundles::GrantHunterRest();
        ++n;
    }
    n += HeartSlept(player);  // 0.34.0: the blessing of the school whose Lair Heart stands here
    return n;
}
bool StyleStationActivated(RE::FormID a_ref)  // a placed station piece
{
    if (!Arrange::IsFree(a_ref)) {
        return false;
    }
    auto*        r = Ref(a_ref);
    auto*        base = r ? r->GetBaseObject() : nullptr;
    std::size_t  i = 0;
    std::int32_t k = 0;
    if (!base || !IsStationForm(base->GetFormID(), &i, &k)) {
        return false;
    }
    UseStation(i, k);
    return true;
}
// 0.29.0 left the stations (Hearthward activators) and the Hunter's Camp upgrades out of the stash: put them in now
void RestoreLeftOut(std::vector<std::string>& a_log)
{
    for (std::size_t i = 0; i < kN; ++i) {
        Frame f;
        if (HostFrame(kSites[i], f)) {
            continue;
        }
        for (std::size_t b = 0; b < kSites[i].upgrades.size(); ++b) {
            const auto& u = kSites[i].upgrades[b];
            if (u.eff != Eff::kStation || !((g_s[i].mask >> b) & 1u)) {
                continue;
            }
            for (const auto& p : u.pieces) {
                auto* base = Bound(p.base);
                if (base && IsStationForm(base->GetFormID()) && Arrange::CountForm(base->GetFormID()) == 0) {
                    Arrange::StashForm(base->GetFormID(), 0, 0.0f, 0.0f, 0.0f, 0.0f);
                    a_log.push_back(std::format("{}: {} into the stash", kSites[i].shortName, u.name));
                }
            }
        }
    }
    Bundles::CampInfo ci;
    if (Bundles::CampFrame(0, ci)) {
        return;  // a standing Hunter's Camp is retired with its pieces
    }
    for (const auto& hu : Bundles::HunterUpgrades()) {
        if (!hu.built) {
            continue;
        }
        const auto forms = Bundles::HunterUpgradeForms(hu.bit);
        const bool any = std::ranges::any_of(forms, [](RE::FormID id) { return Arrange::CountForm(id) > 0; });
        if (any || forms.empty()) {
            continue;
        }
        std::int32_t n = 0;
        for (const auto id : forms) {
            if (KeepAsPiece(RE::TESForm::LookupByID<RE::TESBoundObject>(id))) {
                Arrange::StashForm(id, 0, 0.0f, 0.0f, 0.0f, 0.0f);
                ++n;
            }
        }
        if (n) {
            a_log.push_back(std::format("Hunter's Camp: {} ({} piece(s)) into the stash", hu.name, n));
        }
    }
}

void BaseBuildTick(RE::PlayerCharacter* a_player)
{
    const auto now = clock::now();
    if (now - g_bb.tick < 1s || !a_player) {
        return;
    }
    g_bb.tick = now;
    for (const auto& b : g_bases) {
        Arrange::SetReach(BaseOwner(b), BaseReach(b));
    }
    NavTick(a_player);
    if (now - g_bb.slow < 2s) {
        return;
    }
    g_bb.slow = now;
    for (auto& b : g_bases) {
        PieceStageTick(b);
    }
    if (C2B()) {
        PlacedTick();
        if (!g_bb.restored && g_mig.done) {
            g_bb.restored = true;
            std::vector<std::string> log;
            RestoreLeftOut(log);
            for (const auto& l : log) {
                logger::info("Migration: {}", l);
            }
            if (!log.empty()) {
                Notify(std::format("{} style piece set{} from your old sites wait in the stash.", log.size(), log.size() == 1 ? "" : "s"));
            }
        }
    }
}

// ---- the building menu ----
void OpenFound()
{
    auto*             player = RE::PlayerCharacter::GetSingleton();
    Bundles::CampInfo ci;
    if (!player) {
        return;
    }
    if (auto why = FoundCampBlock(player, ci); !why.empty()) {
        g_acts.assign(1, [] { OpenBuilding2(); });
        ShowButtons(why, { "Back" });
        return;
    }
    std::vector<std::string> labels;
    g_acts.clear();
    for (const auto t : kFoundTypes) {
        labels.push_back(std::format("{} ({} ledger)", BD::kThemeName[std::min<std::int32_t>(BD::kTypeTheme[t], 2)], TypeName(t)));
        g_acts.push_back([t] { FoundFromCamp(t); });
    }
    labels.emplace_back("Not now");
    g_acts.push_back([] { OpenBuilding2(); });
    ShowButtons("Found your camp as a permanent base? It stays where it stands; you build its hall, walls, towers and keep piece by piece. Its theme:", labels);
}
bool C2BFoundOffer()  // the building menu offers founding: camp-to-base mode, bases on, your camp stands and is not a base yet
{
    Bundles::CampInfo ci;
    return C2B() && BasesOn() && Bundles::CampFrame(4, ci) && CampRank() >= BD::kStageRank[0];
}
std::string BaseLine(RE::PlayerCharacter* a_player)
{
    auto* b = a_player ? BaseHere(a_player, 600.0f) : nullptr;
    if (!b) {
        return {};
    }
    if (!b->pieceMode) {
        return std::format(" {}: the {}.", BaseName(*b), BD::kStageName[StageOf(*b)]);
    }
    return std::format(" {}: the {}; next, {}.", BaseName(*b), BD::kStageName[StageOf(*b)], PieceStageNext(*b));
}

// ---- 0.30.0 Hunter's Camp upgrades as style pieces ----
void OpenHuntUps()
{
    std::vector<std::string>           labels;
    std::vector<std::function<void()>> acts;
    const auto                         rank = Bundles::DebugHunterRank();
    for (const auto& hu : Bundles::HunterUpgrades()) {
        if (hu.built) {
            labels.push_back(std::format("{} (built)", hu.name));
            acts.push_back([] { OpenHuntUps(); });
        } else if (rank < hu.rank) {
            labels.push_back(std::format("{} (Hunter rank {})", hu.name, Roman(hu.rank)));
            acts.push_back([] { OpenHuntUps(); });
        } else {
            labels.push_back(std::format("{}: {}", hu.name, hu.need.empty() ? std::string("ready") : "need " + hu.need));
            acts.push_back([bit = hu.bit] {
                std::string msg;
                if (!Bundles::BuildHunterUpgrade(bit, msg)) {
                    Notify(msg);
                    return;
                }
                std::int32_t n = 0;
                for (const auto id : Bundles::HunterUpgradeForms(bit)) {
                    if (KeepAsPiece(RE::TESForm::LookupByID<RE::TESBoundObject>(id))) {
                        Arrange::StashForm(id, 0, 0.0f, 0.0f, 0.0f, 0.0f);
                        ++n;
                    }
                }
                logger::info("Building: Hunter upgrade bit {} built, {} piece(s) into the stash", bit, n);
                Notify(std::format("{} {} piece{} wait in the stash.", msg, n, n == 1 ? "" : "s"));
            });
        }
    }
    ShowPaged(std::format("The Hunter's Camp upgrades (Hunter rank {}): built once, placed at your camp.", Roman(rank)), labels, acts, g_huntPage, [] { OpenHuntUps(); },
        [] { OpenStyles(); });
}

// ---- HWS1 v13 ----
void BaseBuildSave(SKSE::SerializationInterface* a_intfc)
{
    const auto n = static_cast<std::uint32_t>(g_bases.size());
    W(a_intfc, n);
    for (const auto& b : g_bases) {
        W(a_intfc, b.inst), W(a_intfc, b.pieceMode);
    }
}
void BaseBuildLoad(SKSE::SerializationInterface* a_intfc)
{
    std::uint32_t n = 0;
    R(a_intfc, n);
    for (std::uint32_t k = 0; k < n && k < 64; ++k) {
        std::uint32_t inst = 0;
        std::uint8_t  pm = 0;
        R(a_intfc, inst), R(a_intfc, pm);
        if (auto* b = BaseOfInst(inst)) {
            b->pieceMode = pm;
        }
    }
    logger::info("Co-save: HWS1 v13: {} base(s), {} built piece by piece", n, std::ranges::count_if(g_bases, [](const Base& b) { return b.pieceMode != 0; }));
}
void BaseBuildRevert() { g_bb = BaseBuildState{}; }

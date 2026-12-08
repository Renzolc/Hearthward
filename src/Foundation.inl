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


// 0.37.0 camp foundations, saved layouts and the bench's ward colours (docs/plans/camp-crafting.md, "Foundations and
// layouts"). Included in Arrange.cpp's private namespace after Slots.inl.
//
// Foundations: every camp stands on one foundation. The dirt pad comes with the basic camp (free, no recipe); the three
// raised stone platforms are upgrades crafted at the bench (Structures and Floors), sized to the ward bubbles. Only one
// stands at a time: crafting another swaps it in (the old upgrade's materials come back, the dirt pad has none), and
// "Take down: (foundation, back to dirt)" goes back to the pad. The basic camp (fire, hides, bench) and every crafted
// piece stand on its top; the tier is kept per camp, so the camp is pitched on the same foundation wherever you go.
// The platform pieces are not camp pieces (not in g_free or g_reg): rays stop on them, the move key cannot pick them up.
//
// Saved layouts: a crafted piece remembers the spot it was built for (g_slotOf: group, spot). Moving it with the move
// key records where you put it, relative to the camp (g_layout); crafting that spot's piece again, or pitching the camp
// anywhere else, puts it there again (on the ground or the foundation under it). "Reset camp layout" (MCM) forgets it.
// the state (FoundationState.inl) is included before Slots.inl

std::uint16_t GroupIndex(const SlotGroup* a_g)
{
    const auto& gs = SlotGroups();
    for (std::size_t i = 0; i < gs.size(); ++i) {
        if (&gs[i] == a_g) {
            return static_cast<std::uint16_t>(i);
        }
    }
    return 0xFFFF;
}
const FoundDef* FoundDefOf(int a_tier)
{
    for (const auto& d : kFoundDefs) {
        if (d.tier == a_tier) {
            return &d;
        }
    }
    return nullptr;
}
std::string RefundCost(const std::array<Catalog::Cost, 3>& a_cost)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    if (!p || Debug().freeCost) {
        return {};
    }
    std::string out;
    for (const auto& c : a_cost) {
        if (auto* m = c.id && c.n ? SlotMat(c.id) : nullptr) {
            p->AddObjectToContainer(m, nullptr, c.n, nullptr);
            out += std::format("{}{} {}", out.empty() ? "" : ", ", c.n, m->GetName());
        }
    }
    return out;
}

// ---- the foundation's pieces ----
void FoundRemoveParts(FoundState& a_s)
{
    for (const auto id : a_s.parts) {
        if (auto* r = Ref(id)) {
            r->Disable();
            r->SetDelete(true);
        }
    }
    a_s.parts.clear();
}
clock::time_point g_foundSpawnedAt{}, g_foundVerifiedAt{};
std::size_t       FoundSpawnParts(FoundState& a_s)
{
    FoundRemoveParts(a_s);
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* dh = RE::TESDataHandler::GetSingleton();
    if (!p || !dh) {
        return 0;
    }
    g_foundSpawnedAt = clock::now();
    g_foundVerifiedAt = {};
    for (const auto& part : FM::Parts(a_s.tier)) {
        auto* base = AsBound(dh->LookupForm(part.form, "Skyrim.esm"));
        auto  ref = base ? p->PlaceObjectAtMe(base, true) : RE::NiPointer<RE::TESObjectREFR>{};
        if (!ref) {
            logger::warn("Foundation: Skyrim.esm {:06X} could not be placed ({})", part.form, base ? "the game refused to place it" : "no such form in Skyrim.esm");
            continue;
        }
        float wx = 0.0f, wy = 0.0f;
        ToWorld(a_s.heading, part.x, part.y, wx, wy);
        ref->SetScale(part.scale);
        ref->SetPosition(RE::NiPoint3{ a_s.center.x + wx, a_s.center.y + wy, a_s.center.z + part.z });
        ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, a_s.heading + part.yawDeg * kPi / 180.0f });
        ref->Disable();  // load its 3D (and collision) again at its own place and scale
        ref->Enable(false);
        a_s.parts.push_back(ref->GetFormID());
    }
    logger::info("Foundation: {} ({} of {} piece(s)) at ({:.0f},{:.0f},{:.0f}), top {:.0f} above the ground", FM::Label(a_s.tier), a_s.parts.size(),
        FM::Parts(a_s.tier).size(), a_s.center.x, a_s.center.y, a_s.center.z, FM::Lift(a_s.tier));
    return a_s.parts.size();
}
// self-test (a few seconds after the parts are placed, and logged once): every platform reference exists, is enabled and has its 3D
// (and so its collision); a disabled one is enabled, one without 3D is refreshed once. Returns "" when all is well.
std::string FoundVerify(FoundState& a_s, bool a_fix)
{
    std::size_t refs = 0, enabled = 0, with3D = 0, withCol = 0;
    for (const auto id : a_s.parts) {
        auto* r = Ref(id);
        if (!r || r->IsDeleted()) {
            continue;
        }
        ++refs;
        if (r->IsDisabled()) {
            if (a_fix) {
                r->Enable(false);
            }
        } else {
            ++enabled;
        }
        if (r->Is3DLoaded()) {
            ++with3D;
            if (auto* root = r->Get3D(); root && root->collisionObject) {
                ++withCol;
            }
        }
    }
    const auto want = FM::Parts(a_s.tier).size();
    const std::string line = std::format("{} of {} platform reference(s) exist, {} enabled, {} with 3D, {} with a collision object on the root", refs, want, enabled, with3D, withCol);
    return (refs == want && enabled == want && with3D == want) ? std::string{} : line;
}
bool FoundPartsMissing(const FoundState& a_s)
{
    if (a_s.parts.size() != FM::Parts(a_s.tier).size()) {
        return true;
    }
    return std::ranges::any_of(a_s.parts, [](RE::FormID a_id) {
        auto* r = Ref(a_id);
        return !r || r->IsDeleted();
    });
}
// the walking surface of a standing raised foundation under a world point (false: none there)
bool FoundTopAt(float a_x, float a_y, float& a_z)
{
    auto*      p = RE::PlayerCharacter::GetSingleton();
    const auto ws = PlaceOf(p).id;
    for (const auto& [owner, s] : g_found) {
        if (!s.up || s.ws != ws || FM::Lift(s.tier) <= 0.0f || s.parts.size() != FM::Parts(s.tier).size()) {
            continue;  // (no platform standing: pieces stand on the ground, never in the air over a platform that is not there)
        }
        float lx = 0.0f, ly = 0.0f, top = 0.0f;
        ToLocal(s.heading, a_x - s.center.x, a_y - s.center.y, lx, ly);
        if (FM::TopAt(s.tier, lx, ly, top)) {
            a_z = s.center.z + top;
            return true;
        }
    }
    return false;
}
// what a crafted piece stands on at (x, y): the foundation's top on it, else the ground (other camp pieces looked past)
float FoundFloorFor(RE::TESObjectREFR* a_ref, float a_x, float a_y, float a_groundZ)
{
    float top = 0.0f;
    if (FoundTopAt(a_x, a_y, top)) {
        return top;
    }
    return FloorAt(a_ref, a_x, a_y, a_groundZ, true);
}

// the move key leaves these where they are
bool FoundIsPart(RE::FormID a_id)
{
    for (const auto& [owner, s] : g_found) {
        if (std::find(s.parts.begin(), s.parts.end(), a_id) != s.parts.end()) {
            return true;
        }
    }
    return false;
}
bool PinnedPiece(RE::FormID a_id, std::string& a_why)
{
    const auto it = g_free.find(a_id);
    const auto* g = it != g_free.end() && IsCat(it->second.piece) ? SlotGroupOf(it->second.piece) : nullptr;
    if (g && std::string_view(g->name) == "ward bubble") {
        a_why = "The ward bubble stays centred on your camp.";
        return true;
    }
    if (g && std::string_view(g->name) == "fire pit") {  // 0.37.3
        a_why = "The fire pit stays round your campfire.";
        return true;
    }
    return false;
}

// ---- spots: which group spot a built piece holds ----
// a piece without a recorded spot (an older save, or put back after a pitch) finds it: its remembered layout spot, else
// the group's own places
void AssignSlot(RE::FormID a_id, const Free& a_f)
{
    const auto* g = IsCat(a_f.piece) ? SlotGroupOf(a_f.piece) : nullptr;
    if (!g || g_slotOf.contains(a_id)) {
        return;
    }
    const auto gi = GroupIndex(g);
    std::vector<bool> taken(g->spots.size(), false);
    for (const auto& [id, gk] : g_slotOf) {
        if (gk.first == gi && gk.second < taken.size() && id != a_id && Ref(id) && g_free.contains(id) && g_free[id].spot.owner == a_f.spot.owner) {
            taken[gk.second] = true;
        }
    }
    for (std::size_t k = 0; k < g->spots.size(); ++k) {
        if (taken[k]) {
            continue;
        }
        if (const auto* rel = g_layout.Find(a_f.spot.owner, gi, static_cast<std::uint16_t>(k)); rel && std::hypot(a_f.spot.x - rel->x, a_f.spot.y - rel->y) < 4.0f) {
            g_slotOf[a_id] = { gi, static_cast<std::uint16_t>(k) };
            return;
        }
    }
    for (std::size_t k = 0; k < g->spots.size(); ++k) {
        if (taken[k]) {
            continue;
        }
        const auto close = [&](const std::pair<float, float>& a_p) { return std::hypot(a_f.spot.x - a_p.first, a_f.spot.y - a_p.second) < 60.0f; };
        if (std::ranges::any_of(SlotPlaces(*g, k), close)) {
            g_slotOf[a_id] = { gi, static_cast<std::uint16_t>(k) };
            return;
        }
    }
}
// set down with the move key: the layout remembers where this spot's piece goes (Arrange.cpp SetDownFree)
void LayoutRemember(RE::FormID a_id, const Free& a_f, float a_raise)
{
    AssignSlot(a_id, a_f);
    const auto it = g_slotOf.find(a_id);
    if (it == g_slotOf.end() || !a_f.spot.owner) {
        return;
    }
    g_layout.Remember(a_f.spot.owner, it->second.first, it->second.second, FM::Rel{ a_f.spot.x, a_f.spot.y, std::max(0.0f, a_raise), a_f.spot.yaw });
    if (const auto fs = g_found.find(a_f.spot.owner); fs != g_found.end()) {
        g_layout.tier[a_f.spot.owner] = fs->second.tier;
    }
    logger::info("Layout: {} ({:08X}) remembered at ({:.0f}, {:.0f}, raise {:.0f}, yaw {:.0f}) for {} spot {}", LabelOf(a_f.piece, a_f.form), a_id, a_f.spot.x, a_f.spot.y,
        a_raise, a_f.spot.yaw * 180.0f / kPi, SlotGroups()[it->second.first].name, it->second.second + 1);
}

// ---- re-seating: everything at a camp onto its (new) foundation ----
std::size_t FoundReseat(std::uint32_t a_owner, const Frame& a_fr)
{
    std::size_t n = 0;
    for (auto& [id, f] : g_free) {
        auto* r = f.placed && f.spot.owner == a_owner && !(g_holding && id == g_held.ref) ? Ref(id) : nullptr;
        if (!r) {
            continue;
        }
        auto        pos = r->GetPosition();
        const float floor = FoundFloorFor(r, pos.x, pos.y, a_fr.center.z);
        const float sx = f.spot.x, sy = f.spot.y;
        pos.z = floor + BottomOffset(r);
        r->SetPosition(pos);
        Sync3D(r);
        f.spot = SpotOf(r, a_owner, true);
        f.spot.x = sx, f.spot.y = sy;  // its spot is unchanged (the group still finds it)
        MoveExtras(f, r);
        g_snapQueue.emplace_back(id, clock::now() + 10s);
        ++n;
    }
    return n;
}

// ---- Bundles: the camp was pitched / packed (Arrange.h) ----
void FoundPitchedImpl(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws)
{
    auto& s = g_found[a_owner];
    s.up = true;
    s.center = a_center;
    s.heading = a_heading;
    s.ws = a_ws;
    s.tier = static_cast<std::uint8_t>(FM::ClampTier(s.tier));
    FoundSpawnParts(s);
}
void FoundPackedImpl(std::uint32_t a_owner)
{
    if (const auto it = g_found.find(a_owner); it != g_found.end()) {
        FoundRemoveParts(it->second);
        it->second.up = false;  // the tier stays: the next camp stands on the same foundation
    }
}

void FoundRefit(std::uint32_t a_owner);  // 0.37.3 (below)
// ---- the bench: a foundation upgrade crafted, the foundation taken down, everything taken down, a ward colour ----
bool FoundCraft(int a_tier)
{
    auto*            p = RE::PlayerCharacter::GetSingleton();
    const auto*      def = FoundDefOf(a_tier);
    Sites::CraftHome h;
    Frame            fr;
    if (!p || !def) {
        return false;
    }
    if (!SlotHome(p, h, fr) || h.owner != CampOwner() || !Bundles::CampStanding(4)) {
        const auto back = RefundCost(def->cost);
        Notify(std::format("A foundation is built under your camp: stand at your camp.{}", back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
        return false;
    }
    auto& s = g_found[h.owner];
    if (!s.up) {  // a camp pitched before 0.37.0: it stands on the dirt pad from now on
        FoundPitchedImpl(h.owner, fr.center, fr.heading, PlaceOf(p).id);
    }
    const int old = s.tier;
    if (old == a_tier) {
        const auto back = RefundCost(def->cost);
        Notify(std::format("Your camp already stands on the {}.{}", def->label, back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
        return false;
    }
    std::string swapped;
    if (const auto* od = FoundDefOf(old)) {
        const auto back = RefundCost(od->cost);
        swapped = std::format(" It replaces the {}{}.", od->label, back.empty() ? "" : std::format(" (back in your pack: {})", back));
    }
    const float dLift = FM::Lift(a_tier) - FM::Lift(old);
    s.tier = static_cast<std::uint8_t>(a_tier);
    if (FoundSpawnParts(s) == 0) {  // the platform could not be placed: nothing is lifted, nothing is lost
        s.tier = static_cast<std::uint8_t>(old);
        FoundSpawnParts(s);
        const auto back = RefundCost(def->cost);
        Notify(std::format("The foundation could not be built (the game would not place it: see the log).{}", back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
        logger::error("Foundation: tier {} could not be placed; the camp stays on tier {}", a_tier, old);
        return false;
    }
    Bundles::LiftCamp(dLift);  // the fire, the hides and the bench onto the new top
    for (auto& [id, rg] : g_reg) {  // their layout spots (the move key's "back on its own spot") rise with them
        if (rg.owner == h.owner) {
            rg.defPos.z += dLift;
        }
    }
    const auto n = FoundReseat(h.owner, fr);
    g_layout.tier[h.owner] = s.tier;
    FoundRefit(h.owner);  // 0.37.3: the levelled and cleared ground and the ward follow the new radius
    Sounds::Play(Sounds::Cue::Craft);
    Notify(std::format("{} built under your camp.{}", def->label, swapped));
    logger::info("Foundation: tier {} -> {} at your camp; basic camp lifted {:.0f}; {} crafted piece(s) re-seated", old, a_tier, dLift, n);
    g_kitGlobsAt = {};
    return true;
}
bool FoundTakeDown()
{
    auto*            p = RE::PlayerCharacter::GetSingleton();
    Sites::CraftHome h;
    Frame            fr;
    if (!p || !SlotHome(p, h, fr) || h.owner != CampOwner()) {
        Notify("The foundation is taken down at your camp.");
        return false;
    }
    auto& s = g_found[h.owner];
    const auto* od = FoundDefOf(s.tier);
    if (!od) {
        Notify("Your camp already stands on the dirt pad.");
        return false;
    }
    const auto  back = RefundCost(od->cost);
    const float dLift = -FM::Lift(s.tier);
    s.tier = 0;
    FoundSpawnParts(s);
    Bundles::LiftCamp(dLift);
    for (auto& [id, rg] : g_reg) {  // their layout spots (the move key's "back on its own spot") rise with them
        if (rg.owner == h.owner) {
            rg.defPos.z += dLift;
        }
    }
    const auto n = FoundReseat(h.owner, fr);
    g_layout.tier[h.owner] = 0;
    FoundRefit(h.owner);
    Notify(std::format("{} taken down; the camp stands on its dirt pad again.{}", od->label, back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
    logger::info("Foundation: {} taken down (back to dirt); {} crafted piece(s) re-seated; refunded {}", od->label, n, back.empty() ? "nothing" : back);
    g_kitGlobsAt = {};
    return true;
}
bool SlotRemoveAt(const SlotGroup& a_g, std::size_t a_k, RE::FormID a_id, std::string& a_back);
std::size_t TakeDownEverything()
{
    auto*            p = RE::PlayerCharacter::GetSingleton();
    Sites::CraftHome h;
    Frame            fr;
    if (!p || !SlotHome(p, h, fr)) {
        Notify("Pieces are taken down at your camp or base.");
        return 0;
    }
    std::size_t n = 0;
    std::string backAll;
    for (const auto& g : SlotGroups()) {
        if (std::string_view(g.name) == "workbench") {
            continue;
        }
        const auto occ = SlotOccupants(g, h.owner);
        for (std::size_t k = occ.size(); k-- > 0;) {
            std::string back;
            if (occ[k] && SlotRemoveAt(g, k, occ[k], back)) {
                ++n;
            }
        }
    }
    SlotRelayout(h.owner, fr);
    Notify(n ? std::format("Everything you built is taken down: {} piece{}; their materials and what they held are in your pack. Your layout is kept: craft a piece again and it goes back where you had it.", n, n == 1 ? "" : "s")
             : std::string("Nothing you built stands here."));
    logger::info("Camp crafting: take down everything: {} piece(s) at {:08X}", n, h.owner);
    g_kitGlobsAt = {};
    return n;
}
const char* WardColourName(int a_i) { return kWardColours[std::clamp(a_i, 0, 7)].label; }
void SetWardColour(int a_i)
{
    g_wardColour = std::clamp(a_i, 0, 7);
    Notify(std::format("Your ward bubble glows {}.", kWardColours[g_wardColour].label));
    logger::info("Ward bubble: colour {} ({}) chosen at the bench", g_wardColour, kWardColours[g_wardColour].label);
    g_kitGlobsAt = {};
}
// Delete while holding a crafted piece: back to its own spot, the layout forgets where you had put it (false: not a
// crafted piece with a spot; it goes into the stash as before)
bool LayoutResetPiece(RE::FormID a_id)
{
    const auto fit = g_free.find(a_id);
    const auto sit = g_slotOf.find(a_id);
    auto*      r = Ref(a_id);
    if (!r || fit == g_free.end() || sit == g_slotOf.end() || sit->second.first >= SlotGroups().size()) {
        return false;
    }
    const auto& g = SlotGroups()[sit->second.first];
    const auto  fr = g_frames.find(fit->second.spot.owner);
    if (sit->second.second >= g.spots.size() || fr == g_frames.end()) {
        return false;
    }
    g_layout.Forget(fit->second.spot.owner, sit->second.first, sit->second.second);
    const auto s = SlotSpotFor(g, sit->second.second, LabelOf(fit->second.piece, fit->second.form), SlotShelterLabel(fit->second.spot.owner));
    float      wx = 0.0f, wy = 0.0f;
    ToWorld(fr->second.heading, s.x, s.y, wx, wy);
    const RE::NiPoint3 at{ fr->second.center.x + wx, fr->second.center.y + wy, fr->second.center.z };
    r->SetPosition(RE::NiPoint3{ at.x, at.y, FoundFloorFor(r, at.x, at.y, at.z) + BottomOffset(r) });
    r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, fr->second.heading + SlotYaw(s) });
    Sync3D(r);
    fit->second.spot = SpotOf(r, fit->second.spot.owner, true);
    fit->second.spot.x = s.x, fit->second.spot.y = s.y;
    fit->second.placed = 1;
    MoveExtras(fit->second, r);
    Changed(r);
    Notify(std::format("The {} is back on its own spot.", LabelOf(fit->second.piece, fit->second.form)));
    return true;
}
// MCM "Reset camp layout": forget where you put things; crafted pieces and the basic camp go back to their spots
std::size_t ResetLayoutImpl()
{
    const auto owner = CampOwner();
    const auto n = g_layout.Reset(owner);
    std::size_t moved = 0;
    Sites::CraftHome h;
    Frame            fr;
    auto*            p = RE::PlayerCharacter::GetSingleton();
    if (p && SlotHome(p, h, fr) && h.owner == owner) {
        const auto shelter = SlotShelterLabel(owner);
        for (auto& [id, f] : g_free) {
            const auto it = g_slotOf.find(id);
            auto*      r = f.placed && f.spot.owner == owner && it != g_slotOf.end() && it->second.first < SlotGroups().size() ? Ref(id) : nullptr;
            if (!r) {
                continue;
            }
            const auto& g = SlotGroups()[it->second.first];
            if (it->second.second >= g.spots.size()) {
                continue;
            }
            const auto s = SlotSpotFor(g, it->second.second, LabelOf(f.piece, f.form), shelter);
            float      wx = 0.0f, wy = 0.0f;
            ToWorld(fr.heading, s.x, s.y, wx, wy);
            const RE::NiPoint3 at{ fr.center.x + wx, fr.center.y + wy, fr.center.z };
            r->SetPosition(RE::NiPoint3{ at.x, at.y, FoundFloorFor(r, at.x, at.y, at.z) + BottomOffset(r) });
            auto ang = r->GetAngle();
            ang.x = ang.y = 0.0f;
            ang.z = fr.heading + SlotYaw(s);
            r->SetAngle(ang);
            Sync3D(r);
            f.spot = SpotOf(r, owner, true);
            f.spot.x = s.x, f.spot.y = s.y;
            MoveExtras(f, r);
            Changed(r);
            ++moved;
        }
        moved += static_cast<std::size_t>(std::max(0, ResetWithin(fr.center, 1200.0f)));
    }
    logger::info("Layout: reset ({} remembered spot(s) forgotten, {} piece(s) back in their spots)", n, moved);
    return n + moved;
}

// ---- upkeep (SlotsTick): a camp from before 0.37.0 gets its dirt pad; missing pieces (a cleanup mod) come back ----
// 0.37.2 orphans: while no camp stands, any platform piece of a remembered foundation (the same base form at exactly a spot of any tier at the
// recorded centre and heading, a runtime reference) is removed. This catches what 0.37.1 left behind when it re-laid a foundation under a broken
// camp, and anything a lost co-save entry no longer lists. Only exact matches go: a lair's or a base's own platform pieces are never touched.
clock::time_point g_foundSweptAt{};
std::size_t       FoundSweepOrphans(const FoundState& a_s, clock::time_point a_now)
{
    auto* p = RE::PlayerCharacter::GetSingleton();
    auto* tes = RE::TES::GetSingleton();
    if (!p || !tes || !std::isfinite(a_s.center.x) || a_now < g_foundSweptAt) {
        return 0;
    }
    const float dist = p->GetPosition().GetDistance(a_s.center);
    if (dist > 3500.0f) {
        return 0;
    }
    g_foundSweptAt = a_now + 10s;
    struct Want
    {
        RE::FormID   base;
        RE::NiPoint3 pos;
    };
    std::vector<Want> want;
    for (const int tier : FM::AllTiers()) {
        for (const auto& part : FM::Parts(tier)) {
            float wx = 0.0f, wy = 0.0f;
            ToWorld(a_s.heading, part.x, part.y, wx, wy);
            want.push_back({ part.form, { a_s.center.x + wx, a_s.center.y + wy, a_s.center.z + part.z } });
        }
    }
    std::vector<RE::FormID> orphans;
    tes->ForEachReferenceInRange(p, dist + 2800.0f, [&](RE::TESObjectREFR* a_ref) {
        auto* b = a_ref ? a_ref->GetBaseObject() : nullptr;
        if (b && (a_ref->GetFormID() >> 24) == 0xFF && !a_ref->IsDeleted()) {
            const auto pos = a_ref->GetPosition();
            for (const auto& w : want) {
                if (w.base == b->GetFormID() && std::fabs(w.pos.x - pos.x) < 4.0f && std::fabs(w.pos.y - pos.y) < 4.0f && std::fabs(w.pos.z - pos.z) < 4.0f) {
                    orphans.push_back(a_ref->GetFormID());
                    break;
                }
            }
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
    for (const auto id : orphans) {
        if (auto* r = Ref(id)) {
            r->Disable();
            r->SetDelete(true);
        }
    }
    if (!orphans.empty()) {
        logger::info("Foundation: {} orphaned platform piece(s) of a broken camp removed", orphans.size());
    }
    return orphans.size();
}
// 0.37.3: the ward bubble covers the foundation it stands on (the camp's, else 1000 units at a lair); a bubble that does not
// match (a 0.36-0.37.2 Lesser / Greater one, or the foundation was just swapped) is re-scaled
float WardFitAt(const RE::NiPoint3& a_pos)
{
    for (const auto& [owner, s] : g_found) {
        if (s.up && std::hypot(a_pos.x - s.center.x, a_pos.y - s.center.y) < 400.0f) {
            return FM::Radius(s.tier);
        }
    }
    return 1000.0f;
}
std::size_t FoundFitWards()
{
    std::size_t n = 0;
    for (const auto& [id, f] : g_free) {
        auto* r = f.placed && WardRadius(f.piece) > 0.0f ? Ref(id) : nullptr;
        if (!r || r->IsDeleted()) {
            continue;
        }
        const float want = WardFitAt(r->GetPosition()) / kDomeModelRadius;
        if (std::abs(r->GetScale() - want) > 0.005f) {
            logger::info("Ward: bubble {:08X} re-fitted from radius {:.0f} to {:.0f}", id, r->GetScale() * kDomeModelRadius, want * kDomeModelRadius);
            r->SetScale(want);
            Sync3D(r);
            ++n;
        }
    }
    return n;
}
void FoundRefit(std::uint32_t a_owner)
{
    if (a_owner == CampOwner()) {
        Bundles::RefitCamp();
    }
    FoundFitWards();
}
clock::time_point g_foundCheckAt{};
void FoundTick(bool a_campUp, clock::time_point a_now)
{
    if (a_now < g_foundCheckAt) {
        return;
    }
    g_foundCheckAt = a_now + 3s;
    const auto owner = CampOwner();
    auto*      p = RE::PlayerCharacter::GetSingleton();
    if (!Bundles::CampStanding(4)) {
        // 0.37.2: no camp stands (broken, packed, or lost): its foundation is gone too, whatever an old save or a stale frame says. The chosen tier is
        // kept, and pitching the camp again lays it again (FoundPitchedImpl).
        if (const auto it = g_found.find(owner); it != g_found.end()) {
            if (it->second.up || !it->second.parts.empty()) {
                logger::info("Foundation: no camp stands; its {} platform piece(s) are removed", it->second.parts.size());
                FoundRemoveParts(it->second);
                it->second.up = false;
            }
            FoundSweepOrphans(it->second, a_now);
        }
        return;
    }
    if (!a_campUp || !p) {
        return;
    }
    // 0.42.0: only in the camp's own worldspace or cell (an interior camp's coordinates mean nothing outside its cell)
    if (const auto it = g_found.find(owner); it != g_found.end() && it->second.up && it->second.ws && it->second.ws != PlaceOf(p).id) {
        return;
    }
    const auto f = g_frames.find(owner);
    if (f == g_frames.end()) {
        return;
    }
    auto& s = g_found[owner];
    if (const auto m = g_foundMigrate.find(owner); m != g_foundMigrate.end() && s.up && p->GetPosition().GetDistance(s.center) < 6000.0f) {
        const float dLift = FM::Lift(s.tier) - m->second;
        g_foundMigrate.erase(m);
        FoundSpawnParts(s);  // the old platform's pieces (its saved refs) are deleted, the disc laid
        Bundles::LiftCamp(dLift);
        for (auto& [id, rg] : g_reg) {
            if (rg.owner == owner) {
                rg.defPos.z += dLift;
            }
        }
        const auto n = FoundReseat(owner, f->second);
        FoundRefit(owner);
        logger::info("Foundation: migrated to the {}; basic camp moved {:.0f}; {} crafted piece(s) re-seated", FM::Label(s.tier), dLift, n);
        return;
    }
    if (!s.up) {
        logger::info("Foundation: your camp (pitched before 0.37.0) gets its dirt pad");
        FoundPitchedImpl(owner, f->second.center, f->second.heading, PlaceOf(p).id);
    } else if (FoundPartsMissing(s) && p->GetPosition().GetDistance(s.center) < 6000.0f) {
        if (a_now - g_foundSpawnedAt > 4s) {  // not a spawn that failed seconds ago over and over
            logger::info("Foundation: piece(s) missing; placed again");
            FoundSpawnParts(s);
        }
    } else if (g_foundVerifiedAt == clock::time_point{} && a_now - g_foundSpawnedAt > 5s && p->GetPosition().GetDistance(s.center) < 3500.0f) {
        const auto bad = FoundVerify(s, true);
        if (bad.empty()) {
            g_foundVerifiedAt = a_now;
            logger::info("Foundation self-test: {} platform reference(s), all enabled with their 3D loaded", s.parts.size());
        } else if (a_now - g_foundSpawnedAt > 12s) {
            g_foundVerifiedAt = a_now;
            logger::warn("Foundation self-test: {}", bad);
        }
    }
    FoundFitWards();  // 0.37.3: an old save's Lesser / Greater bubble, or one built before the foundation was swapped
    for (const auto& [id, fr] : g_free) {  // pieces from an older save, or put back after a pitch, learn their spot
        if (fr.placed && fr.spot.owner == owner && !g_slotOf.contains(id)) {
            AssignSlot(id, fr);
        }
    }
    std::erase_if(g_slotOf, [](const auto& a_kv) { return !g_free.contains(a_kv.first); });
}

// ---- the bench's lists: which take-down entries, foundations and colours show (recipe conditions on GLOBs) ----
void SyncBenchGlobs(RE::PlayerCharacter* a_p)
{
    Sites::CraftHome h;
    Frame            fr;
    const bool       home = a_p && SlotHome(a_p, h, fr);
    bool             any = false, ward = false;
    const auto&      gs = SlotGroups();
    for (std::size_t i = 0; i < kTakeGroups.size(); ++i) {
        bool built = false;
        if (home) {
            for (const auto& g : gs) {
                if (std::string_view(g.name) == kTakeGroups[i]) {
                    const auto occ = SlotOccupants(g, h.owner);
                    built = std::ranges::any_of(occ, [](RE::FormID a_id) { return a_id != 0; });
                    break;
                }
            }
        }
        any = any || built;
        if (std::string_view(kTakeGroups[i]) == "ward bubble") {
            ward = built;
        }
        if (auto* g = KitGlob(kTakeVisGlobs[i])) {
            g->value = built ? 1.0f : 0.0f;
        }
    }
    int tier = 0;
    if (home) {
        if (const auto it = g_found.find(h.owner); it != g_found.end()) {
            tier = it->second.tier;
        }
    }
    if (auto* g = KitGlob(kTakeAnyGlob)) {
        g->value = any ? 1.0f : 0.0f;
    }
    if (auto* g = KitGlob(kFoundTierGlob)) {
        g->value = static_cast<float>(tier);
    }
    if (auto* g = KitGlob(kWardBuiltGlob)) {
        g->value = ward ? 1.0f : 0.0f;
    }
    if (auto* g = KitGlob(kWardColourGlob)) {
        g->value = static_cast<float>(WardColourNow());
    }
}

// ---- co-save HWF1 ----
void FoundSave(SKSE::SerializationInterface* a_intfc)
{
    if (!a_intfc->OpenRecord(kFoundRecord, kFoundVersion)) {
        return;
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_found.size()));
    for (const auto& [owner, s] : g_found) {
        const std::uint8_t up = s.up ? 1 : 0;
        a_intfc->WriteRecordData(owner), a_intfc->WriteRecordData(s.tier), a_intfc->WriteRecordData(up), a_intfc->WriteRecordData(s.ws);
        a_intfc->WriteRecordData(s.center), a_intfc->WriteRecordData(s.heading);
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(s.parts.size()));
        for (const auto id : s.parts) {
            a_intfc->WriteRecordData(id);
        }
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_layout.spots.size()));
    for (const auto& [key, r] : g_layout.spots) {
        a_intfc->WriteRecordData(std::get<0>(key)), a_intfc->WriteRecordData(std::get<1>(key)), a_intfc->WriteRecordData(std::get<2>(key));
        a_intfc->WriteRecordData(r.x), a_intfc->WriteRecordData(r.y), a_intfc->WriteRecordData(r.z), a_intfc->WriteRecordData(r.yaw);
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_layout.tier.size()));
    for (const auto& [owner, t] : g_layout.tier) {
        a_intfc->WriteRecordData(owner), a_intfc->WriteRecordData(t);
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_slotOf.size()));
    for (const auto& [id, gk] : g_slotOf) {
        a_intfc->WriteRecordData(id), a_intfc->WriteRecordData(gk.first), a_intfc->WriteRecordData(gk.second);
    }
    a_intfc->WriteRecordData(g_wardColour);
    logger::info("Co-save: HWF1 v{}: {} foundation(s), {} remembered spot(s), {} built piece spot(s), ward colour {}", kFoundVersion, g_found.size(), g_layout.spots.size(),
        g_slotOf.size(), g_wardColour);
}
bool FoundLoad(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version)
{
    if (a_version < 1 || a_version > kFoundVersion) {
        return false;
    }
    std::uint32_t n = 0;
    a_intfc->ReadRecordData(n);
    for (std::uint32_t i = 0; i < n && i < 64; ++i) {
        std::uint32_t owner = 0, np = 0;
        FoundState    s;
        std::uint8_t  up = 0;
        a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(s.tier), a_intfc->ReadRecordData(up), a_intfc->ReadRecordData(s.ws);
        a_intfc->ReadRecordData(s.center), a_intfc->ReadRecordData(s.heading);
        a_intfc->ReadRecordData(np);
        for (std::uint32_t k = 0; k < np && k < 64; ++k) {
            RE::FormID id = 0, now = 0;
            a_intfc->ReadRecordData(id);
            if (a_intfc->ResolveFormID(id, now) && now) {
                s.parts.push_back(now);
            }
        }
        RE::FormID ws = 0;
        if (s.ws && a_intfc->ResolveFormID(s.ws, ws)) {
            s.ws = ws;
        }
        s.up = up != 0;
        if (s.tier >= 1 && s.tier <= 3) {  // 0.37.3: a raised square platform (84 units high) becomes a Nordic carved disc
            g_foundMigrate[owner] = 84.0f;
            logger::info("Foundation: saved raised platform tier {} becomes the {} (the camp is lowered onto it when it next loads)", s.tier, FM::Label(FM::Migrate(s.tier)));
        }
        s.tier = static_cast<std::uint8_t>(FM::ClampTier(s.tier));
        if (std::isfinite(s.center.x) && std::isfinite(s.center.y) && std::isfinite(s.center.z) && std::isfinite(s.heading)) {
            g_found[owner] = std::move(s);
        }
    }
    std::uint32_t nl = 0;
    a_intfc->ReadRecordData(nl);
    for (std::uint32_t i = 0; i < nl && i < 4096; ++i) {
        std::uint32_t owner = 0;
        std::uint16_t g = 0, k = 0;
        FM::Rel       r;
        a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(g), a_intfc->ReadRecordData(k);
        a_intfc->ReadRecordData(r.x), a_intfc->ReadRecordData(r.y), a_intfc->ReadRecordData(r.z), a_intfc->ReadRecordData(r.yaw);
        if (std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.z) && std::isfinite(r.yaw)) {
            g_layout.Remember(owner, g, k, r);
        }
    }
    std::uint32_t nt = 0;
    a_intfc->ReadRecordData(nt);
    for (std::uint32_t i = 0; i < nt && i < 64; ++i) {
        std::uint32_t owner = 0;
        std::uint8_t  t = 0;
        a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(t);
        g_layout.tier[owner] = t;
    }
    std::uint32_t ns = 0;
    a_intfc->ReadRecordData(ns);
    for (std::uint32_t i = 0; i < ns && i < 8192; ++i) {
        RE::FormID    id = 0, now = 0;
        std::uint16_t g = 0, k = 0;
        a_intfc->ReadRecordData(id), a_intfc->ReadRecordData(g), a_intfc->ReadRecordData(k);
        if (a_intfc->ResolveFormID(id, now) && now) {
            g_slotOf[now] = { g, k };
        }
    }
    a_intfc->ReadRecordData(g_wardColour);
    g_wardColour = std::clamp(g_wardColour, -1, 7);
    logger::info("Co-save: HWF1 v{}: {} foundation(s), {} remembered spot(s), {} built piece spot(s), ward colour {}", a_version, g_found.size(), g_layout.spots.size(),
        g_slotOf.size(), g_wardColour);
    return true;
}
void FoundRevert()
{
    g_found.clear();
    g_foundMigrate.clear();
    g_layout = {};
    g_slotOf.clear();
    g_wardColour = -1;
    g_foundCheckAt = {};
}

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
// raised stone platforms are upgrades crafted at the bench (Structures), sized to the ward bubbles. Only one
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
// 0.43.0: what the plinth cleared and mowed on its stair sides comes back with it (pack-up, a horse journey's breakdown,
// a foundation swap, a camp that is gone): never deleted, only disabled and enabled again
void FoundRestoreGround(FoundState& a_s)
{
    if (!a_s.cleared.empty()) {
        const auto later = Ground::RestoreFlora(a_s.cleared, true);
        logger::info("Foundation: {} ref(s) cleared from the stair sides enabled again{}", a_s.cleared.size() - later.size(),
            later.empty() ? std::string{} : std::format(" ({} in unloaded cells: enabled when they load)", later.size()));
        g_foundPending.insert(g_foundPending.end(), later.begin(), later.end());
        a_s.cleared.clear();
    }
    if (a_s.grassStroke && !a_s.grass.empty()) {
        for (const auto& d : a_s.grass) {
            SkyBuild::Terrain::PaintGrass(a_s.ws, d[0], d[1], d[2], a_s.grassStroke, true);
        }
        logger::info("Foundation: grass on {} stair side(s) grows back", a_s.grass.size());
    }
    a_s.grass.clear();
}
void FoundRemoveParts(FoundState& a_s)
{
    for (const auto id : a_s.parts) {
        if (auto* r = Ref(id)) {
            r->Disable();
            r->SetDelete(true);
        }
    }
    a_s.parts.clear();
    for (const auto id : a_s.dress) {  // 0.53.5 the totem's plinth and dressing go with the foundation
        if (auto* r = Ref(id)) {
            r->Disable();
            r->SetDelete(true);
        }
    }
    a_s.dress.clear();
    FoundRestoreGround(a_s);
}

// ---- 0.43.0 the plinth: the ground it stands on (camp frame, heights above the camp's ground) ----
struct PlinthSurvey
{
    std::function<float(float, float)> at;
    float                              staticHi{ -1.0e9f };  // the highest kept static (a road) under the footprint, a little over the ground
    std::string                        blocker;              // 0.44.0: what keeps the camp from standing here (a building, a door, a quest object, a cliff over the centre)
    std::string                        blockerName;          // its name, for the notice
    std::vector<RE::FormID>            hide;                 // 0.44.0: plants and clutter statics poking up through the floor: hidden while the camp stands
};
// ---- 0.44.0 what stands in a footprint, sorted out: hidden (plants, bushes, clutter: brought back at pack-up), buried (rocks
// the clearing or the drum takes, anything only clipping the outer edge), or blocking (buildings and doors, quest objects,
// a cliff or boulder over a fifth of the centre). Only the blocking kind refuses the camp.
enum class FootKind
{
    kIgnore,
    kHide,
    kBig,
    kHard
};
bool KeptOnPurpose(RE::TESObjectREFR* a_r)
{
    return a_r->IsPersistent() || a_r->HasQuestObject() || a_r->extraList.HasType(RE::ExtraDataType::kAliasInstanceArray) ||
           a_r->extraList.HasType(RE::ExtraDataType::kEnableStateParent);
}
std::string LowerModel(RE::TESForm* a_b)
{
    std::string model;
    if (auto* m = a_b ? a_b->As<RE::TESModel>() : nullptr; m && m->GetModel()) {
        model = m->GetModel();
        std::ranges::transform(model, model.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    }
    return model;
}
FootKind ClassifyFoot(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    if (!b) {
        return FootKind::kIgnore;
    }
    const auto t = b->GetFormType();
    if (t == RE::FormType::Door) {
        return FootKind::kHard;
    }
    if (a_r->HasQuestObject() || a_r->extraList.HasType(RE::ExtraDataType::kAliasInstanceArray)) {
        return FootKind::kHard;  // a quest's object: never hidden, never built over
    }
    const auto model = LowerModel(b);
    if (t == RE::FormType::Static || t == RE::FormType::Activator || t == RE::FormType::Furniture || t == RE::FormType::Container) {
        if (model.find("architecture\\") != std::string::npos || model.find("dungeons\\") != std::string::npos || model.find("_byoh\\") != std::string::npos) {
            return FootKind::kHard;  // a building, a wall, a ruin
        }
    }
    if (t != RE::FormType::Static && t != RE::FormType::MovableStatic && t != RE::FormType::Tree && t != RE::FormType::Flora && t != RE::FormType::Grass) {
        return FootKind::kIgnore;  // items, lights, markers...: nothing that stands in the way
    }
    float half = 0.0f;
    if (auto* bound = b->As<RE::TESBoundObject>()) {
        const auto& bd = bound->boundData;
        half = std::max({ std::abs(static_cast<float>(bd.boundMin.x)), std::abs(static_cast<float>(bd.boundMax.x)), std::abs(static_cast<float>(bd.boundMin.y)),
                   std::abs(static_cast<float>(bd.boundMax.y)) }) * a_r->GetScale();
    }
    if (t == RE::FormType::Static && (PlacementMath::IsRockLike(model) || model.find("landscape\\") != std::string::npos) && half > 300.0f) {
        return FootKind::kBig;  // a boulder, a cliff, a mountain piece: it blocks only if it covers much of the centre
    }
    return KeptOnPurpose(a_r) ? FootKind::kIgnore : FootKind::kHide;
}
std::string FootName(RE::TESObjectREFR* a_r)
{
    auto*       b = a_r ? a_r->GetBaseObject() : nullptr;
    const char* nm = b ? b->GetName() : "";
    if (nm && *nm) {
        return nm;
    }
    if (b && b->GetFormType() == RE::FormType::Door) {
        return "a door";
    }
    const auto model = LowerModel(b);
    if (PlacementMath::IsRockLike(model) || model.find("landscape\\") != std::string::npos) {
        return model.find("cliff") != std::string::npos || model.find("mountain") != std::string::npos ? "a cliff" : "a large boulder";
    }
    const auto slash = model.find_last_of("\\/");
    return std::format("a building ({})", slash == std::string::npos ? model : model.substr(slash + 1));
}
std::string Capitalised(std::string a_s)
{
    if (!a_s.empty()) {
        a_s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(a_s[0])));
    }
    return a_s;
}
template <class Survey>
void FoundScanFootprint(float cx, float cy, float cz, float R, float heading, const std::function<float(float, float)>& a_at, Survey& ps)
{
    std::unordered_map<RE::FormID, int> bigHits;
    int                                 inner = 0;
    std::unordered_set<RE::FormID>      hide;
    for (const float f : { 0.0f, 0.3f, 0.6f, 0.85f, 1.0f }) {
        const int n = f == 0.0f ? 1 : 20;
        for (int i = 0; i < n; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n);
            const float lx = f * R * std::sin(a), ly = f * R * std::cos(a);
            float       wx = 0.0f, wy = 0.0f;
            ToWorld(heading, lx, ly, wx, wy);
            const float ground = a_at(lx, ly);
            inner += f <= 0.6f ? 1 : 0;
            for (const auto& h : Ground::CastDown(RE::NiPoint3{ cx + wx, cy + wy, cz + ground + 700.0f }, 900.0f, 4)) {
                if (h.terrain || !h.ref) {
                    break;
                }
                const float rise = h.z - cz - ground;
                if (rise <= 2.0f) {
                    continue;
                }
                auto*      r = Ref(h.ref);
                const auto k = ClassifyFoot(r);
                if (k == FootKind::kHide) {
                    hide.insert(h.ref);
                    continue;  // (and look under it)
                }
                if (k == FootKind::kIgnore) {
                    continue;
                }
                if (rise <= Plinth::kStaticRiseMax && f <= 0.85f) {
                    ps.staticHi = std::max(ps.staticHi, h.z - cz);  // a road or a low slab: the top goes over it
                    break;
                }
                if (f > 0.85f) {
                    break;  // only clipping the outer edge: the drum goes into it
                }
                if (k == FootKind::kHard && ps.blocker.empty()) {
                    ps.blockerName = FootName(r);
                    ps.blocker = std::format("{:08X} ({}), {:.0f} units over the ground {:.0f} units from the centre", h.ref, ps.blockerName, rise, f * R);
                } else if (k == FootKind::kBig && f <= 0.6f) {
                    ++bigHits[h.ref];
                }
                break;
            }
        }
    }
    if (ps.blocker.empty()) {
        int        total = 0, best = 0;
        RE::FormID most = 0;
        for (const auto& [id, n] : bigHits) {
            total += n;
            if (n > best) {
                best = n, most = id;
            }
        }
        if (total * 5 >= inner && most) {  // a fifth of the centre or more under rock that cannot be cleared
            ps.blockerName = FootName(Ref(most));
            ps.blocker = std::format("{:08X} ({}) and other rock over {} of {} centre probes", most, ps.blockerName, total, inner);
        } else if (total) {
            logger::info("Foundation: rock under {} of {} centre probes: buried under the floor (too little to refuse the camp)", total, inner);
        }
    }
    ps.hide.assign(hide.begin(), hide.end());
}
PlinthSurvey FoundSurvey(const FoundState& a_s, bool a_indoors)
{
    PlinthSurvey ps;
    auto*        tes = RE::TES::GetSingleton();
    const float  cz = a_s.center.z, R = FM::Radius(a_s.tier), heading = a_s.heading;
    const float  ramp = Settings::Get().bundleRampUnits;
    const auto   cx = a_s.center.x, cy = a_s.center.y;
    const bool   lev = a_s.leveled;
    ps.at = [=](float a_x, float a_y) {
        float wx = 0.0f, wy = 0.0f;
        ToWorld(heading, a_x, a_y, wx, wy);
        float h = cz;
        if (a_indoors) {
            const auto hits = Ground::CastDown(RE::NiPoint3{ cx + wx, cy + wy, cz + 160.0f }, 640.0f, 1);
            h = hits.empty() ? cz : hits.front().z;
        } else if (!tes || !tes->GetLandHeight(RE::NiPoint3{ cx + wx, cy + wy, cz + 2000.0f }, h) || std::abs(h - cz) > 4000.0f) {
            h = cz;
        }
        float rel = h - cz;
        if (lev && !a_indoors) {  // the levelled shape (SkyBuild's footprint: flat, then a smoothstep ramp back to the land)
            const float d = std::hypot(a_x, a_y), flat = R + Plinth::kLevelMargin;
            float       w = 1.0f;
            if (d > flat) {
                const float t = std::clamp(1.0f - (d - flat) / std::max(ramp, 1.0f), 0.0f, 1.0f);
                w = t * t * (3.0f - 2.0f * t);
            }
            rel = rel * (1.0f - w);
        }
        return rel;
    };
    FoundScanFootprint(cx, cy, cz, R, heading, ps.at, ps);
    return ps;
}
// 0.44.0 the foundation mesh (Hearthward.esp STAT) of a tier: its floor and size
std::uint32_t FoundMeshOf(int a_tier)
{
    const int m = std::clamp(FM::MaterialOf(a_tier), 0, static_cast<int>(kFoundMeshes.size()) - 1);
    return kFoundMeshes[static_cast<std::size_t>(m)][static_cast<std::size_t>(std::clamp(FM::SizeOf(a_tier), 0, 2))];
}
Plinth::Plan FoundPlan(const FoundState& a_s, bool a_indoors, PlinthSurvey* a_out = nullptr)
{
    auto        ps = FoundSurvey(a_s, a_indoors);
    const float R = FM::Radius(a_s.tier);
    auto        g = Plinth::Probe(ps.at, R);
    g.hi = std::max(g.hi, ps.staticHi);
    const float yaw = Plinth::StairYaw(ps.at, R, Plinth::TopFor(g.hi), 180.0f);  // the camp's open front, if the stairs fit there
    auto        plan = Plinth::Make(R, g, yaw, FoundMeshOf(a_s.tier));
    if (a_out) {
        *a_out = std::move(ps);
    }
    return plan;
}
// people and horses standing where the wall goes up are set on the top
std::size_t FoundLiftActors(const FoundState& a_s)
{
    auto* tes = RE::TES::GetSingleton();
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!tes || !player || !a_s.plinth) {
        return 0;
    }
    const float  R = FM::Radius(a_s.tier), inner = Plinth::InnerRadius(R);
    const float  topZ = a_s.center.z + a_s.top;
    std::size_t  n = 0;
    std::vector<RE::Actor*> who;
    auto consider = [&](RE::Actor* a) {
        if (!a || a->IsDead() || a->IsDisabled() || std::find(who.begin(), who.end(), a) != who.end()) {
            return;
        }
        if (a != player && a->IsHostileToActor(player)) {
            return;
        }
        if (a == player && player->IsOnMount()) {
            return;  // the horse under you is moved (and you with it)
        }
        const auto  pos = a->GetPosition();
        const float d = std::hypot(pos.x - a_s.center.x, pos.y - a_s.center.y);
        if (d > R + 40.0f || pos.z > topZ - 6.0f) {
            return;
        }
        who.push_back(a);
    };
    consider(player);
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        pl->ForEachHighActor([&](RE::Actor* a) {
            consider(a);
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
    for (auto* a : who) {
        auto        pos = a->GetPosition();
        const float dx = pos.x - a_s.center.x, dy = pos.y - a_s.center.y, d = std::hypot(dx, dy), keep = inner - 70.0f;
        if (d > keep && d > 1.0f) {
            pos.x = a_s.center.x + dx * keep / d, pos.y = a_s.center.y + dy * keep / d;
        }
        pos.z = topZ + 6.0f;
        a->SetPosition(pos, true);
        ++n;
    }
    if (n) {
        logger::info("Foundation: {} of you set on the plinth's top (they stood where its wall went up)", n);
    }
    return n;
}
clock::time_point g_foundSpawnedAt{}, g_foundVerifiedAt{};
std::size_t       g_foundWant{ 0 };  // 0.43.0: how many pieces the last spawn laid out (the self-test's count)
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
    const auto& st = Settings::Get();
    const bool  indoors = IsInteriorPlace(a_s.ws);
    struct Want
    {
        std::uint32_t form;
        const char*   plugin;
        float         x, y, z, yawDeg, scale;
    };
    std::vector<Want> want;
    Plinth::Plan      plan;
    std::vector<RE::FormID> hideIds;  // 0.44.0: plants and clutter statics through the floor
    a_s.plinth = !indoors;  // 0.43.0: a cave's floor is its own: indoors the foundation's floor lies just over it (no raised drum)
    a_s.top = 0.0f;
    if (a_s.plinth) {
        PlinthSurvey ps;
        plan = FoundPlan(a_s, indoors, &ps);
        a_s.top = plan.top;
        hideIds = ps.hide;
        for (const auto& q : plan.pieces) {
            want.push_back({ q.form, q.own ? "Hearthward.esp" : "Skyrim.esm", q.x, q.y, q.z, q.yawDeg, q.scale });
        }
        logger::info("Foundation: {} (STAT {:03X}), radius {:.0f}, top {:.0f} over the camp's ground (highest ground under it {:.0f}{}), drum to {:.0f}, "
                     "stairs {:.0f} deg (foot {:.0f} out, ground there {:.0f}: {:.0f} under the last step), levelled {}{}{}",
            FM::Label(a_s.tier), FoundMeshOf(a_s.tier), FM::Radius(a_s.tier), plan.top, plan.top - Plinth::kRise,
            ps.staticHi > -1.0e8f ? std::format(", a road or kept static at {:.0f}", ps.staticHi) : std::string{}, plan.bottom, plan.stairYaw, plan.stairFootDist,
            plan.stairFootGround, plan.top - Plinth::kStairDrop - plan.stairFootGround, a_s.leveled,
            plan.fail != Plinth::Fail::kNone ? std::format("; WARNING {}", Plinth::FailText(plan.fail)) : std::string{},
            ps.blocker.empty() ? std::string{} : std::format("; left standing in the footprint: {}", ps.blocker));
    } else if (FM::MaterialOf(a_s.tier) != FM::kDirt) {
        // indoors: the same mesh with its floor kTopLift over the cave's floor (its drum and stairs go into the rock)
        a_s.top = FM::kTopLift;
        want.push_back({ FoundMeshOf(a_s.tier), "Hearthward.esp", 0.0f, 0.0f, a_s.top, 180.0f, 1.0f });
    }
    for (const auto& part : FM::Parts(a_s.tier)) {  // the tiles (and hides) on the top
        want.push_back({ part.form, "Skyrim.esm", part.x, part.y, a_s.top + part.z, part.yawDeg, part.scale });  // (0.44.0: only hides)
    }
    g_foundWant = want.size();
    for (const auto& w : want) {
        auto* base = AsBound(::HW::Integrations::LookupForm(dh, w.form, w.plugin));
        auto  ref = base ? p->PlaceObjectAtMe(base, true) : RE::NiPointer<RE::TESObjectREFR>{};
        if (!ref) {
            logger::warn("Foundation: {} {:06X} could not be placed ({})", w.plugin, w.form, base ? "the game refused to place it" : "no such form");
            continue;
        }
        float wx = 0.0f, wy = 0.0f;
        ToWorld(a_s.heading, w.x, w.y, wx, wy);
        ref->SetScale(w.scale);
        ref->SetPosition(RE::NiPoint3{ a_s.center.x + wx, a_s.center.y + wy, a_s.center.z + w.z });
        ref->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, a_s.heading + w.yawDeg * kPi / 180.0f });
        ref->Disable();  // load its 3D (and collision) again at its own place and scale
        ref->Enable(false);
        a_s.parts.push_back(ref->GetFormID());
    }
    // the stair sides: their clutter cleared and their grass mown (the footprint itself is cleared, levelled and mown by the camp)
    if (a_s.plinth) {
        for (const auto& d : plan.clear) {
            float wx = 0.0f, wy = 0.0f;
            ToWorld(a_s.heading, d.x, d.y, wx, wy);
            const RE::NiPoint3 c{ a_s.center.x + wx, a_s.center.y + wy, a_s.center.z };
            if (st.clearObjects) {
                std::unordered_set<RE::FormID> keep(a_s.parts.begin(), a_s.parts.end());
                const auto more = Ground::ClearObjects(c, d.r, a_s.center.z - 512.0f, a_s.center.z + 700.0f, st.maxClearObjectUnits, st.clearLooseItems, &keep);
                a_s.cleared.insert(a_s.cleared.end(), more.begin(), more.end());
            }
            if (st.clearGrass) {
                if (!a_s.grassStroke) {
                    a_s.grassStroke = SkyBuild::Terrain::NewStroke();
                }
                if (SkyBuild::Terrain::PaintGrass(a_s.ws, c.x, c.y, d.r, a_s.grassStroke, false)) {
                    a_s.grass.push_back({ c.x, c.y, d.r });
                }
            }
        }
        if (st.clearObjects) {  // 0.44.0: what pokes up through the floor (plants, bushes, clutter statics) is hidden until pack-up
            std::size_t hid = 0;
            for (const auto id : hideIds) {
                auto* r = Ref(id);
                if (r && !r->IsDisabled() && !r->IsDeleted() && std::ranges::find(a_s.parts, id) == a_s.parts.end()) {
                    r->Disable();
                    a_s.cleared.push_back(id);
                    ++hid;
                }
            }
            if (hid) {
                logger::info("Foundation: {} plant(s) or clutter static(s) through its floor hidden (back at pack-up)", hid);
            }
        }
        logger::info("Foundation plinth: stair sides: {} ref(s) cleared, {} disc(s) mown", a_s.cleared.size(), a_s.grass.size());
        FoundLiftActors(a_s);
    }
    logger::info("Foundation: {} ({} of {} piece(s)) at ({:.0f},{:.0f},{:.0f}), walking top {:.0f} above the ground", FM::Label(a_s.tier), a_s.parts.size(),
        want.size(), a_s.center.x, a_s.center.y, a_s.center.z, a_s.top + FM::Lift(a_s.tier));
    return a_s.parts.size();
}
// the walking top above the camp's ground (the plinth's top, plus the tiles on a tiled one)
float FoundLiftOf(const FoundState& a_s) { return a_s.top + FM::Lift(a_s.tier); }  // 0.44.0: indoors too (the floor kTopLift up)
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
    const auto want = g_foundWant;
    const std::string line = std::format("{} of {} platform reference(s) exist, {} enabled, {} with 3D, {} with a collision object on the root", refs, want, enabled, with3D, withCol);
    return (refs == want && enabled == want && with3D == want) ? std::string{} : line;
}
bool FoundPartsMissing(const FoundState& a_s)
{
    if (a_s.parts.empty() && (a_s.plinth || FM::MaterialOf(a_s.tier) != FM::kDirt)) {
        return true;
    }
    return std::ranges::any_of(a_s.parts, [](RE::FormID a_id) {
        auto* r = Ref(a_id);
        return !r || r->IsDeleted();
    });
}
// 0.45.0 (pitch sequence): the camp's foundation is in: laid, every piece enabled with its 3D and a Havok body. A camp without
// a foundation piece (a dirt pad tier with nothing laid, indoors tiles not needed) is ready at once.
bool HasCollision(RE::NiAVObject* a_o, int a_depth = 0)
{
    if (!a_o || a_depth > 6) {
        return false;
    }
    if (a_o->collisionObject) {
        return true;
    }
    if (auto* n = a_o->AsNode()) {
        for (auto& c : n->GetChildren()) {
            if (HasCollision(c.get(), a_depth + 1)) {
                return true;
            }
        }
    }
    return false;
}
bool FoundReadyFor(std::uint32_t a_owner, std::string& a_wait, bool a_collision)
{
    const auto it = g_found.find(a_owner);
    if (it == g_found.end() || !it->second.up) {
        a_wait = "the foundation";
        return false;
    }
    const auto& s = it->second;
    if (FoundPartsMissing(s)) {
        a_wait = "the foundation's pieces";
        return false;
    }
    for (const auto id : s.parts) {
        auto* r = Ref(id);
        if (!r || r->IsDisabled() || !r->Is3DLoaded() || (a_collision && !HasCollision(r->Get3D()))) {
            a_wait = "the foundation's 3D and collision";
            return false;
        }
    }
    return true;
}
// the walking surface of a standing raised foundation under a world point (false: none there)
bool FoundTopAt(float a_x, float a_y, float& a_z)
{
    auto*      p = RE::PlayerCharacter::GetSingleton();
    const auto ws = PlaceOf(p).id;
    for (const auto& [owner, s] : g_found) {
        if (!s.up || s.ws != ws || s.parts.empty() || (!s.plinth && FM::MaterialOf(s.tier) == FM::kDirt)) {
            continue;  // (no platform standing: pieces stand on the ground, never in the air over a platform that is not there)
        }
        float lx = 0.0f, ly = 0.0f, top = 0.0f;
        ToLocal(s.heading, a_x - s.center.x, a_y - s.center.y, lx, ly);
        if (FM::TopAt(s.tier, lx, ly, top)) {
            a_z = s.center.z + s.top + top;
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

// 0.48.0 (GGMA-197 #12, #13): on a raised foundation the camp well stands at the foot of the stairs on the LEFT and the hitching
// post on the RIGHT (as seen from outside, facing the stairs), on the ground beside the stair cheeks, turned to face out the way
// the stairs run. They follow the foundation: pitched, redeployed or moved, they go there again (StairAnchorTick, the pitch check).
// The stairs' world direction is the foundation mesh's own turn (its stairs run along its +y); their foot is Plinth::FootDist(R)
// from the centre, and the stair is StairHalfW(R) + kCheekW wide each side of its middle.
bool StairFoot(std::uint32_t a_owner, RE::NiPoint3& a_foot, float& a_yaw, float& a_side)
{
    const auto it = g_found.find(a_owner);
    if (it == g_found.end() || !it->second.up || !it->second.plinth || it->second.parts.empty()) {
        return false;
    }
    const auto& s = it->second;
    auto*       dh = RE::TESDataHandler::GetSingleton();
    const auto  mesh = dh ? ::HW::Integrations::LookupFormID(dh, FoundMeshOf(s.tier), "Hearthward.esp") : 0;
    RE::TESObjectREFR* m = nullptr;
    for (const auto id : s.parts) {
        auto* r = Ref(id);
        if (r && r->GetBaseObject() && r->GetBaseObject()->GetFormID() == mesh) {
            m = r;
            break;
        }
    }
    if (!m) {
        return false;
    }
    const float R = FM::Radius(s.tier);
    a_yaw = m->GetAngle().z;
    const auto  c = m->GetPosition();
    const float d = Plinth::FootDist(R);
    a_foot = { c.x + std::sin(a_yaw) * d, c.y + std::cos(a_yaw) * d, s.center.z };
    a_side = Plinth::StairHalfW(R) + Plinth::kCheekW;
    return true;
}
// 0 none, 1 the well (left), 2 the hitching post (right)
int StairPieceKind(const Free& a_f)
{
    const auto label = LabelOf(a_f.piece, a_f.form);
    return label == "Camp well" ? 1 : (label == "Hitching post" ? 2 : 0);
}
bool FoundIsPart(RE::FormID a_id);  // below
bool FoundIsDress(RE::FormID a_id);  // 0.53.10: the totem's dais and dressing (below)
// 0.48.2 (Renzo, 1:17 PM: "hitching post sinking into mound"): the ground under a piece outside the foundation is the HIGHEST real
// collision under its footprint (the land, a rock, the gravel mound: rays down at its middle and four points round it, past
// actors such as a horse, the camp's own pieces and the foundation with its stair cheeks), never below the land's own height.
// 0.48.1 used the land height alone, which is under a mound or rock lying on it.
// 0.49.1: a_wide (the well) samples 17 points over its octagonal footprint (the middle, then 16 round it at 0.92 of its half-width, every
// 22.5 degrees: flats and corners) and reports the lowest ground under them in a_lo (NaN otherwise)
float StairGroundZ(RE::TESObjectREFR* a_r, float a_x, float a_y, float a_yaw, float a_half, float a_nearZ, float& a_land, float& a_hit, bool a_wide = false,
    float* a_lo = nullptr)
{
    if (a_lo) {
        *a_lo = std::numeric_limits<float>::quiet_NaN();
    }
    a_land = std::numeric_limits<float>::quiet_NaN();
    a_hit = std::numeric_limits<float>::quiet_NaN();
    auto* cell = a_r->GetParentCell();
    auto* tes = RE::TES::GetSingleton();
    if (tes && cell && !cell->IsInteriorCell()) {
        if (float h = 0.0f; tes->GetLandHeight(RE::NiPoint3{ a_x, a_y, a_nearZ + 1500.0f }, h) && std::abs(h - a_nearZ) < 400.0f) {
            a_land = h;
        }
    }
    const float base = std::isfinite(a_land) ? a_land : a_nearZ;
    auto*       world = cell ? cell->GetbhkWorld() : nullptr;
    if (world) {
        const float sc = RE::bhkWorld::GetWorldScale();
        const float k = 0.6f * a_half;
        std::vector<std::pair<float, float>> pts{ { 0.0f, 0.0f }, { k, k }, { -k, k }, { k, -k }, { -k, -k } };
        if (a_wide) {
            pts.assign(1, { 0.0f, 0.0f });
            for (int i = 0; i < 16; ++i) {
                const float ang = static_cast<float>(i) * 0.3926991f;
                pts.push_back({ 0.92f * a_half * std::cos(ang), 0.92f * a_half * std::sin(ang) });
            }
        }
        float lo = std::numeric_limits<float>::infinity();
        for (const auto& [ox, oy] : pts) {
            float wx = 0.0f, wy = 0.0f;
            ToWorld(a_yaw, ox, oy, wx, wy);
            const float x = a_x + wx, y = a_y + wy;
            float       from = base + 200.0f;
            const float to = base - (a_wide ? 200.0f : 60.0f);
            float       here = std::numeric_limits<float>::quiet_NaN();  // the surface at this point: the land, or what stands on it
            if (a_wide) {
                if (float h = 0.0f; tes->GetLandHeight(RE::NiPoint3{ x, y, a_nearZ + 1500.0f }, h) && std::abs(h - a_nearZ) < 400.0f) {
                    here = h;
                }
            }
            for (int tries = 0; tries < 12 && from > to; ++tries) {
                RE::bhkPickData pick;
                pick.rayInput.from = RE::hkVector4(x * sc, y * sc, from * sc, 0.0f);
                pick.rayInput.to = RE::hkVector4(x * sc, y * sc, to * sc, 0.0f);
                pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
                {
                    RE::BSReadLockGuard lock(world->worldLock);
                    world->PickObject(pick);
                }
                if (!pick.rayOutput.HasHit()) {
                    break;
                }
                const float z = from - (from - to) * pick.rayOutput.hitFraction;
                const auto  layer = pick.rayOutput.rootCollidable ? pick.rayOutput.rootCollidable->GetCollisionLayer() : RE::COL_LAYER::kUnidentified;
                auto*       ref = pick.rayOutput.rootCollidable ? RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable) : nullptr;
                if (!ref && layer != RE::COL_LAYER::kTerrain && layer != RE::COL_LAYER::kGround) {
                    from = z - 1.0f;
                    continue;
                }
                const bool  skip = ref && (ref == a_r || ref->As<RE::Actor>() || g_free.contains(ref->GetFormID()) || g_reg.contains(ref->GetFormID()) ||
                                         FoundIsPart(ref->GetFormID()) || FoundIsDress(ref->GetFormID()));
                if (!skip && z <= base + 120.0f) {  // the top surface here (an overhang or a branch higher up is looked past)
                    a_hit = std::isfinite(a_hit) ? std::max(a_hit, z) : z;
                    here = std::isfinite(here) ? std::max(here, z) : z;
                    break;
                }
                from = z - 1.0f;
            }
            if (std::isfinite(here)) {
                lo = std::min(lo, here);
            }
        }
        if (a_lo && std::isfinite(lo)) {
            *a_lo = lo;
        }
    }
    float g = std::isfinite(a_land) ? a_land : a_nearZ;
    if (std::isfinite(a_hit) && a_hit > g) {
        g = a_hit;  // never below the real surface
    }
    if (!std::isfinite(a_land) && !std::isfinite(a_hit)) {
        g = FloorAt(a_r, a_x, a_y, a_nearZ, true);
    }
    return g;
}
bool StairPieceTarget(RE::TESObjectREFR* a_r, const Free& a_f, RE::NiPoint3& a_at, float& a_yaw)
{
    const int kind = a_r ? StairPieceKind(a_f) : 0;
    RE::NiPoint3 foot;
    float        sy = 0.0f, side = 0.0f;
    if (!kind || !StairFoot(a_f.spot.owner, foot, sy, side)) {
        return false;
    }
    // viewer-left, looking in at the stairs from outside, is (cos, -sin) of the stairs' yaw; right is the opposite
    const float sign = kind == 1 ? 1.0f : -1.0f;
    // 0.48.2 (Renzo, 1:16 PM: "move the well closer to the stairs"): the well's plinth (and its skirt, half-width 181) ends 6 units from
    // the stair cheek's outer face. 0.48.0-0.48.1 used its record bound (192) plus 40, which left about 50 units of grass between them.
    const float half = kind == 1 ? std::min(HalfWidth(a_r), 181.5f * a_r->GetScale()) : HalfWidth(a_r);
    const float lat = side + half + (kind == 1 ? 6.0f : 40.0f);
    const float back = 40.0f;  // a little in from the foot, beside the lowest steps
    a_at = { foot.x + sign * std::cos(sy) * lat - std::sin(sy) * back, foot.y - sign * std::sin(sy) * lat - std::cos(sy) * back, foot.z };
    float land = 0.0f, hit = 0.0f, lo = std::numeric_limits<float>::quiet_NaN();
    float ground = StairGroundZ(a_r, a_at.x, a_at.y, sy, half, foot.z, land, hit, kind == 1, &lo);
    if (kind == 1 && std::isfinite(lo)) {
        // 0.49.1: the well's octagonal plinth is set on the LOWEST ground under it, the high side sunk into the slope (at most 28 units;
        // the well's walls start 17 over the plinth's bottom), and its octagonal skirt fills the low side. 0.48.2 set it on the highest of
        // five rays, so on a slope its low side hung in the air (and the old square skirt's corners stood out of the octagon).
        ground = WellMath::BaseGround(lo, std::max(ground, lo), a_r->GetScale());
    }
    a_at.z = ground + BottomOffset(a_r);  // the hitching post: the highest real surface under it, never the foundation
    a_yaw = sy;
    static std::unordered_map<RE::FormID, std::pair<float, float>> logged;  // the land / ray heights last logged per piece
    auto& lg = logged[a_r->GetFormID()];
    if (std::abs(lg.first - land) > 2.0f || std::abs(lg.second - hit) > 2.0f) {
        lg = { land, hit };
        logger::info("Foundation: {} ground: land height {:.1f}, highest collision under it {:.1f}, lowest ground {:.1f}; set on {:.1f} (side offset {:.0f} from the stairs' middle)",
            kind == 1 ? "Camp well" : "Hitching post", land, hit, lo, ground, lat);
    }
    return std::isfinite(a_at.z);
}
clock::time_point g_stairAnchorAt{};
bool              SurfacesReady(clock::time_point a_now);  // Settle.inl
// sets one well / hitching post at the foot of the stairs; false: not placeable yet (not loaded, no foundation)
bool StairSettleOne(RE::FormID a_id, Free& f)
{
    auto* r = f.placed && !(g_holding && a_id == g_held.ref) ? Ref(a_id) : nullptr;
    if (!r || r->IsDisabled() || !r->Is3DLoaded() || !StairPieceKind(f)) {
        return false;
    }
    const auto id = a_id;
    RE::NiPoint3 at;
    float        yaw = 0.0f;
    if (!StairPieceTarget(r, f, at, yaw)) {
        return false;
    }
    // 0.48.2: settled once; a later reading up to 3 lower keeps the settled height (no flip between two heights, never below the surface)
    if (const auto st = g_stairSettled.find(id); st != g_stairSettled.end() && std::hypot(st->second.x - at.x, st->second.y - at.y) < 2.0f &&
                                                 st->second.z >= at.z && st->second.z - at.z < 3.0f) {
        at.z = st->second.z;
    }
    const auto p = r->GetPosition();
    if (std::hypot(p.x - at.x, p.y - at.y) < 6.0f && std::abs(p.z - at.z) < 1.0f && std::abs(std::remainder(r->GetAngle().z - yaw, 2.0f * kPi)) < 0.02f) {
        g_stairSettled[id] = at;
        return true;
    }
    r->SetPosition(at);
    r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, yaw });
    PinStatic(r);
    Sync3D(r);
    MoveExtras(f, r);
    Changed(r, &p);
    f.spot = SpotOf(r, f.spot.owner, true);
    g_stairSettled[id] = at;
    logger::info("Foundation: {} ({:08X}) set at the foot of the stairs, on the {} ({:.0f},{:.0f},{:.0f}; it was {:.0f} away)", LabelOf(f.piece, f.form), id,
        StairPieceKind(f) == 1 ? "left" : "right", at.x, at.y, at.z, p.GetDistance(at));
    return true;
}
void StairAnchorTick(clock::time_point a_now)
{
    if (a_now < g_stairAnchorAt) {
        return;
    }
    g_stairAnchorAt = a_now + 2s;
    if (!SurfacesReady(a_now)) {
        return;  // 0.48.2: the ground's levelling and the foundation first
    }
    for (auto& [id, f] : g_free) {
        StairSettleOne(id, f);
    }
}
// 0.49.1 (Renzo, 2:20 PM: "when crafted it still ties to place, it should auto place, along with the hitching post"): a crafted well or
// hitching post stands at the foot of the stairs at once (the tick above takes up to 2 s, and the craft used to put the piece in your
// hands, where that tick then took it from you again). False: not one of these, or not placeable yet (the tick settles it later).
bool StairSettleNow(RE::FormID a_id)
{
    const auto it = g_free.find(a_id);
    return it != g_free.end() && StairPieceKind(it->second) && StairSettleOne(a_id, it->second);
}

// 0.53.0 the Hunter's Totem's spot (src/TotemSlotMath.h): on the ground outside the foundation like the well and the hitching post, at
// its own angle round the camp (38 degrees round from the stairs, on the hitching post's side), clear of every slot spot, the stairs
// and the stair pieces. It is a basic camp piece (Bundles), not a crafted one, so Bundles hands it here every 2 s once the ground is
// levelled and the foundation is in (SurfacesReady), the same order the well and the hitching post wait for.
float TotemPieceR(std::string_view a_group)
{
    if (a_group == "halls") return 560.0f;
    if (a_group == "planters") return 170.0f;
    if (a_group == "lights") return 40.0f;
    if (a_group == "seats" || a_group == "decor" || a_group == "totem") return 70.0f;
    if (a_group == "chopping block" || a_group == "training dummy") return 60.0f;
    return 110.0f;
}
// 0.53.3: a base's structures (halls, fence, walls, gate, towers, keep) stand far past any camp ring and are left out of its spacing
bool BaseStructureGroup(std::string_view a_n)
{
    return a_n == "halls" || a_n == "fence" || a_n == "stakes" || a_n == "walls" || a_n == "gate" || a_n == "towers" || a_n == "keep";
}
std::vector<TotemSlot::Circle> TotemPieces(bool a_stairs)
{
    std::vector<TotemSlot::Circle> v;
    for (const auto& g : SlotGroups()) {
        const std::string_view n = g.name;
        if (n == "ward bubble" || n == "cooking" || n == "fire pit" || (a_stairs && (n == "well" || n == "hitching post"))) {
            continue;  // the bubble is over everything; the well and the post go to the stairs' foot (StairPieces) on a raised foundation
        }
        if (RingSlot::Find(n) || BaseStructureGroup(n)) {
            continue;  // 0.53.3: the ring's pieces make room for the totem (RingSlot::Layout), not the other way round
        }
        for (const auto& sp : g.spots) {
            v.push_back({ sp.x, sp.y, TotemPieceR(n) });
        }
    }
    return v;
}
// 0.53.3 the outer ring (src/RingSlotMath.h): the current camp's ring, worked out once per foundation size and stair angle
struct RingCache
{
    float                       R{ -1.0f }, stairDeg{ 0.0f };
    bool                        stairs{ false };
    std::vector<RingSlot::Pick> picks;
};
RingCache g_ring;
bool      StairFoot(std::uint32_t a_owner, RE::NiPoint3& a_foot, float& a_yaw, float& a_side);
const std::vector<RingSlot::Pick>* RingLayoutFor(std::uint32_t a_owner)
{
    const auto it = g_found.find(a_owner);
    if (it == g_found.end() || !it->second.up) {
        return nullptr;
    }
    const auto&  s = it->second;
    const float  R = FM::Radius(s.tier);
    RE::NiPoint3 foot;
    float        sy = 0.0f, side = 0.0f;
    const bool   stairs = StairFoot(a_owner, foot, sy, side);
    const float  stairDeg = stairs ? std::round(std::fmod((sy - s.heading) * 180.0f / kPi + 720.0f, 360.0f)) : 0.0f;
    if (g_ring.R == R && g_ring.stairs == stairs && (!stairs || g_ring.stairDeg == stairDeg)) {
        return &g_ring.picks;
    }
    const float sd = stairs ? stairDeg : std::numeric_limits<float>::quiet_NaN();
    const float ft = Plinth::FootDist(R);
    auto        fixed = TotemPieces(stairs);  // 0.53.5: the totem stands on the foundation's north edge now, off the ring (its 142 slot is free)
    {  // 0.53.10: the totem's dais stands on the ground just north of the wall again, so the ring's pieces (the tanning and drying racks
       // at the back) make room for it
        const auto t = TotemSlot::NorthTotem(R, sd);
        fixed.push_back({ t.x, t.y, TotemSlot::kDressR });
    }
    g_ring = RingCache{ R, stairDeg, stairs, RingSlot::Layout(R, sd, side, ft, fixed) };
    std::string line;
    for (std::size_t i = 0; i < g_ring.picks.size(); ++i) {
        const auto& p = g_ring.picks[i];
        line += std::format("{}{} {:.0f} deg {:.0f}{}{}", i ? ", " : "", RingSlot::kEntries[i].group, p.deg, p.d, p.row ? std::format(" (row {})", p.row + 1) : "", p.ok ? "" : " (CROWDED)");
    }
    logger::info("Ring: camp ring for radius {:.0f}{}: {}", R, stairs ? std::format(", stairs at {:.0f}", stairDeg) : std::string(", no stairs"), line);
    return &g_ring.picks;
}
bool RingSpotNow(const SlotGroup& a_g, SlotSpot& a_out)
{
    if (std::string_view(a_g.name) == "missive board") {  // 0.53.5: on the foundation's west edge, facing the camp
        const auto it = g_found.find(CampOwner());
        if (it == g_found.end() || !it->second.up) {
            return false;
        }
        RE::NiPoint3 foot;
        float        sy = 0.0f, side = 0.0f;
        const bool   stairs = StairFoot(CampOwner(), foot, sy, side);
        const float  sd = stairs ? std::fmod((sy - it->second.heading) * 180.0f / kPi + 720.0f, 360.0f) : std::numeric_limits<float>::quiet_NaN();
        const auto   b = TotemSlot::EdgeBoard(Plinth::InnerRadius(FM::Radius(it->second.tier)), sd);
        a_out.x = b.x, a_out.y = b.y, a_out.yaw = kSlotFace;
        return true;
    }
    const auto* e = RingSlot::Find(a_g.name);
    const auto* v = e ? RingLayoutFor(CampOwner()) : nullptr;
    const auto  i = e ? static_cast<std::size_t>(e - RingSlot::kEntries) : 0;
    if (!v || i >= v->size() || a_g.spots.empty()) {
        return false;
    }
    const auto& p = (*v)[i];
    const auto& old = a_g.spots[0];
    a_out.x = p.x, a_out.y = p.y;
    // facing: as the group's own spot faced the camp (the fire, or its own turn kept relative to its angle round the camp)
    a_out.yaw = old.yaw == kSlotFace ? kSlotFace : old.yaw + (p.deg - std::atan2(old.x, old.y) * 180.0f / kPi);
    return true;
}
// 0.53.5 the edge pieces (src/TotemSlotMath.h EdgeTotem, EdgeBoard): the current camp's frame for them
struct EdgeFrame
{
    bool  ok{ false };
    float floorR{ 0.0f }, stairDeg{ 0.0f }, R{ 0.0f };
};
EdgeFrame EdgeFrameOf(std::uint32_t a_owner)
{
    EdgeFrame  e;
    const auto it = g_found.find(a_owner);
    if (it == g_found.end() || !it->second.up) {
        return e;
    }
    RE::NiPoint3 foot;
    float        sy = 0.0f, side = 0.0f;
    const bool   stairs = StairFoot(a_owner, foot, sy, side);
    e.ok = true;
    e.floorR = Plinth::InnerRadius(FM::Radius(it->second.tier));
    e.R = FM::Radius(it->second.tier);
    e.stairDeg = stairs ? std::fmod((sy - it->second.heading) * 180.0f / kPi + 720.0f, 360.0f) : std::numeric_limits<float>::quiet_NaN();
    return e;
}
std::vector<TotemSlot::Circle> EdgeKeep(const EdgeFrame& a_e)
{
    std::vector<TotemSlot::Circle> v;
    if (!a_e.ok) {
        return v;
    }
    const auto t = TotemSlot::NorthTotem(a_e.R, a_e.stairDeg);  // 0.53.10: on the ground just north of the foundation
    v.push_back({ t.x, t.y, TotemSlot::kDressR });
    if (Missives::Active()) {
        const auto b = TotemSlot::EdgeBoard(a_e.floorR, a_e.stairDeg);
        v.push_back({ b.x, b.y, TotemSlot::kBoardR });
    }
    return v;
}
// another crafted piece's spot pushed out of the totem's and the board's places (shift the other piece, never those two)
bool EdgePush(const SlotGroup& a_g, float& a_x, float& a_y)
{
    const std::string_view n = a_g.name;
    if (n == "missive board" || n == "ward bubble" || n == "fire pit" || n == "cooking" || RingSlot::Find(n) || BaseStructureGroup(n)) {
        return false;
    }
    const auto e = EdgeFrameOf(CampOwner());
    return e.ok && TotemSlot::PushClear(a_x, a_y, TotemPieceR(n), EdgeKeep(e));
}
// ---- 0.53.5 the totem's stone base, dressed (Renzo: "also add a stone base for the totem and make it prettier") ----
// Vanilla Skyrim.esm pieces only, placed as a group with the totem and kept as parts of the camp's foundation (they go when it
// goes: packing up, a re-pitch, a remote break-down). Totem frame: +y toward the foundation's edge, the totem's front (-y) to the
// camp centre; z over the floor. Nothing here is a Hearthward form.
struct TotemDressPiece
{
    RE::FormID  id;
    float       x, y, z, yawDeg, scale;
    const char* what;
};
// 0.53.10: the stand (src/TotemSlotMath.h NorthTotem): a stepped round dais of Skyrim.esm RuinsPuzzlePillarBase on the ground just north of
// the foundation. z is over the ground reference (TotemSlot::DaisGround). 0.53.5-0.53.9's RuinsAltar plinth (0x0289DA) is taken away from
// existing camps by TotemDressSync (it is no longer in this list). The skulls and candles stand on the footing step's ledge (r 95..142.5).
constexpr RE::FormID      kDaisDisc = 0x017179;  // RuinsPuzzlePillarBase (STAT, Clutter\Ruins\RuinsPuzzlePillarBase01.nif)
constexpr float           kLedge = TotemSlot::DaisLedgeZ();
constexpr TotemDressPiece kTotemDress[] = {
    { kDaisDisc, 0.0f, 0.0f, TotemSlot::DaisSkirtZ(), 0.0f, TotemSlot::kDaisFootScale, "RuinsPuzzlePillarBase (the skirt under the footing: buried on level ground, fills a slope's low side)" },
    { kDaisDisc, 0.0f, 0.0f, TotemSlot::DaisFootZ(), 0.0f, TotemSlot::kDaisFootScale, "RuinsPuzzlePillarBase (the footing step, 285 across, 29 high, on the ground)" },
    { kDaisDisc, 0.0f, 0.0f, TotemSlot::DaisUpperZ(), 180.0f, TotemSlot::kDaisTopScale, "RuinsPuzzlePillarBase (the upper step, 190 across, 19.5 high, the totem on it)" },
    { 0x073CC2, -114.0f, -10.0f, kLedge - 2.1f * 0.85f, 90.0f, 0.85f, "BoneDeerSkullHornedStatic (left, on the footing's ledge; NIF base z 2.1)" },
    { 0x073CD8, -106.0f, 46.0f, kLedge - 2.1f, 200.0f, 1.0f, "BoneDeerSkullStatic (left, behind it on the ledge; NIF base z 2.1)" },
    { 0x0C842B, 114.0f, -22.0f, kLedge, 0.0f, 1.0f, "GlazedCandlesStatic02 (right, on the ledge)" },
    { 0x0C841C, 106.0f, 40.0f, kLedge, 30.0f, 1.0f, "GlazedCandlesStatic (right, behind them on the ledge)" },
    { 0x05C677, 112.0f, -8.0f, kLedge + 34.0f, 0.0f, 1.0f, "DefaultCandleLight01_NoMove (the candles' warm glow)" },
};
bool FoundIsDress(RE::FormID a_id)
{
    for (const auto& [owner, s] : g_found) {
        if (std::find(s.dress.begin(), s.dress.end(), a_id) != s.dress.end()) {
            return true;
        }
    }
    return false;
}
std::size_t TotemDressSync(std::uint32_t a_owner, const RE::NiPoint3& a_at, float a_floorZ, float a_yaw)
{
    const auto it = g_found.find(a_owner);
    auto*      dh = RE::TESDataHandler::GetSingleton();
    auto*      p = RE::PlayerCharacter::GetSingleton();
    if (it == g_found.end() || !dh || !p) {
        return 0;
    }
    auto&                   s = it->second;
    std::size_t             moved = 0;
    std::vector<RE::FormID> claimed;
    for (const auto& d : kTotemDress) {
        auto* base = AsBound(::HW::Integrations::LookupForm(dh, d.id, "Skyrim.esm"sv));
        if (!base) {
            continue;
        }
        RE::TESObjectREFR* r = nullptr;
        for (const auto id : s.dress) {  // 0.53.10: each piece claims its own reference (the three discs share one base)
            if (std::find(claimed.begin(), claimed.end(), id) != claimed.end()) {
                continue;
            }
            if (auto* q = Ref(id); q && !q->IsDeleted() && q->GetBaseObject() == base) {
                r = q;
                break;
            }
        }
        float wx = 0.0f, wy = 0.0f;
        ToWorld(a_yaw, d.x, d.y, wx, wy);
        const RE::NiPoint3 want{ a_at.x + wx, a_at.y + wy, a_floorZ + d.z };
        const float        yaw = a_yaw + d.yawDeg * kPi / 180.0f;
        if (!r) {
            auto ref = p->PlaceObjectAtMe(base, true);
            r = ref.get();
            if (!r) {
                continue;
            }
            s.dress.push_back(r->GetFormID());
            if (d.scale != 1.0f) {
                r->SetScale(d.scale);
                r->SetPosition(want);
                r->Disable();
                r->Enable(false);  // 0.53.6: the 3D is built again at its scale, so what was measured is what stands
            }
            logger::info("Foundation: Hunter's Totem dressing {:08X}: {}", r->GetFormID(), d.what);
        }
        claimed.push_back(r->GetFormID());
        if (std::abs(r->GetScale() - d.scale) > 0.001f) {  // a camp from before: put right
            r->SetScale(d.scale);
            r->SetPosition(want);
            r->Disable();
            r->Enable(false);
        }
        const auto pos = r->GetPosition();
        if (pos.GetDistance(want) > 1.0f || std::abs(std::remainder(r->GetAngle().z - yaw, 2.0f * kPi)) > 0.01f) {
            r->SetPosition(want);
            r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, yaw });
            if (base->GetFormType() != RE::FormType::Light) {
                PinStatic(r);
            }
            Sync3D(r);
            ++moved;
        }
    }
    // 0.53.10: what the stand no longer has (0.53.5-0.53.9's RuinsAltar plinth, a spare) is taken away
    for (auto d = s.dress.begin(); d != s.dress.end();) {
        auto* q = std::find(claimed.begin(), claimed.end(), *d) == claimed.end() ? Ref(*d) : nullptr;
        if (!q) {
            ++d;
            continue;
        }
        logger::info("Foundation: Hunter's Totem dressing {:08X} ({:08X}) is no longer part of the stand; removed", q->GetFormID(), q->GetBaseObject() ? q->GetBaseObject()->GetFormID() : 0u);
        q->Disable();
        q->SetDelete(true);
        d = s.dress.erase(d);
        ++moved;
    }
    return moved;
}
std::unordered_map<RE::FormID, RE::NiPoint3> g_totemSettled;
std::string                                  g_totemNote;  // the last spot, for the test mode and the report
bool TotemTarget(std::uint32_t a_owner, RE::TESObjectREFR* a_r, RE::NiPoint3& a_at, float& a_yaw, TotemSlot::Pick& a_pick, float& a_floor)
{
    const auto it = g_found.find(a_owner);
    if (!a_r || it == g_found.end()) {
        return false;
    }
    const auto& s = it->second;
    const float R = FM::Radius(s.tier);
    RE::NiPoint3 foot;
    float        sy = 0.0f, side = 0.0f;
    const bool   stairs = StairFoot(a_owner, foot, sy, side);
    const float  stairDeg = stairs ? std::fmod((sy - s.heading) * 180.0f / kPi + 720.0f, 360.0f) : std::numeric_limits<float>::quiet_NaN();
    // 0.53.10: on the ground just north of the foundation (straight across from the stairs), fully outside its wall, facing the camp centre,
    // on its stepped dais (0.53.5-0.53.9 put it on the floor's north edge)
    a_pick = TotemSlot::NorthTotem(R, stairDeg);
    float wx = 0.0f, wy = 0.0f;
    ToWorld(s.heading, a_pick.x, a_pick.y, wx, wy);
    a_at = { s.center.x + wx, s.center.y + wy, s.center.z };
    a_yaw = s.heading + a_pick.deg * kPi / 180.0f;
    // the ground under the footing: the land and the real collision at its middle and 16 points round it at 0.92 of its radius (a rock or a
    // mound counts; the totem, its dais and dressing, the foundation, the camp's pieces and actors are looked past)
    float       land = 0.0f, hit = 0.0f, lo = std::numeric_limits<float>::quiet_NaN();
    float       hi = StairGroundZ(a_r, a_at.x, a_at.y, a_yaw, TotemSlot::kDaisR, s.center.z, land, hit, true, &lo);
    const char* on = "the ground";
    if (!std::isfinite(hi) && !std::isfinite(lo)) {
        hi = lo = s.center.z;
        on = "the camp's ground (no ground found under it)";
    }
    const float floor = TotemSlot::DaisGround(lo, hi);
    if (!std::isfinite(floor)) {
        return false;
    }
    a_floor = floor;
    a_at.z = floor + TotemSlot::DaisTopZ();  // the footing's base (the NIF's z 0) on the upper step's top; NOT BottomOffset (its stones go lower)
    g_totemNote = std::format("camp frame ({:.0f}, {:.0f}) at {:.0f} degrees (north: {}), {:.0f} from the centre, the dais' edge {:.0f} past the wall ({} foundation, radius {:.0f}{}); dais on {} (lowest {:.1f}, highest {:.1f}, reference {:.1f}), totem on its top at {:.1f}",
        a_pick.x, a_pick.y, a_pick.deg, stairs ? "across from the stairs" : "the camp's own 0", std::hypot(a_pick.x, a_pick.y), std::hypot(a_pick.x, a_pick.y) - TotemSlot::kDaisR - Plinth::OuterRadius(R),
        s.plinth ? "raised" : "flat", R, stairs ? std::format(", stairs at {:.0f}", stairDeg) : std::string(), on, lo, hi, floor, a_at.z);
    return std::isfinite(a_at.z);
}
bool TotemSettleOne(std::uint32_t a_owner, RE::FormID a_id)
{
    auto* r = Ref(a_id);
    if (!r || r->IsDisabled() || !r->Is3DLoaded()) {
        return false;
    }
    RE::NiPoint3    at;
    float           yaw = 0.0f, floor = 0.0f;
    TotemSlot::Pick pk;
    if (!TotemTarget(a_owner, r, at, yaw, pk, floor)) {
        return false;
    }
    const auto dressed = TotemDressSync(a_owner, at, floor, yaw);
    const auto p = r->GetPosition();
    if (std::hypot(p.x - at.x, p.y - at.y) < 6.0f && std::abs(p.z - at.z) < 1.0f && std::abs(std::remainder(r->GetAngle().z - yaw, 2.0f * kPi)) < 0.02f) {
        g_totemSettled[a_id] = at;
        return true;
    }
    SettleForget(a_id);  // 0.53.3: the set-down pin held its old spot and put it back every time (the jump on uneven ground)
    r->SetPosition(at);
    r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, yaw });
    PinStatic(r);
    Sync3D(r);
    Changed(r, &p);
    g_totemSettled[a_id] = at;
    logger::info("Foundation: Hunter's Totem ({:08X}) set just north of the foundation: {} (it was {:.0f} away; {} dressing piece(s) placed)", a_id, g_totemNote, p.GetDistance(at), dressed);
    return true;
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
    if (g && std::string_view(g->name) == "cooking") {  // 0.47.0 (GGMA-196 #6)
        a_why = "The cooking spit stays over your campfire; move the campfire and it follows.";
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
    if (std::string_view(g->name) == "fire pit" || std::string_view(g->name) == "cooking") {  // 0.45.0 (0.47.0: and the spit): the pit's spot is wherever the campfire is; it holds the group's one spot
        g_slotOf[a_id] = { gi, 0 };
        return;
    }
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
    // 0.47.0 (GGMA-196 #14): moved far from every place of its group, it still holds the first free spot (its take-down finds it)
    for (std::size_t k = 0; k < g->spots.size(); ++k) {
        if (!taken[k]) {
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
std::size_t FoundReseat(std::uint32_t a_owner, const Frame& a_fr);
// 0.53.18 (Renzo: "this is where the chopping block for wood goes", screenshot: the block and its log pile by the stairs, clipping
// their wall): a ground piece of the outer ring still on its group's old fixed spot (a camp whose pieces were laid before the ring,
// and never re-pitched) and not set down there by you, so the next load can take it to its ring spot (FoundReseat)
bool RingStale(std::uint32_t a_owner)
{
    for (const auto& [id, f] : g_free) {
        if (!f.placed || f.spot.owner != a_owner || !Ref(id)) {
            continue;
        }
        const auto so = g_slotOf.find(id);
        if (so == g_slotOf.end() || so->second.first >= SlotGroups().size() || so->second.second != 0) {
            continue;
        }
        const auto& g = SlotGroups()[so->second.first];
        SlotSpot    rs;
        if (!RingSlot::Find(g.name) || g_layout.Find(a_owner, so->second.first, 0) || !RingSpotNow(g, rs)) {
            continue;
        }
        const bool posOff = std::hypot(f.spot.x - rs.x, f.spot.y - rs.y) > 4.0f;
        const auto frIt = g_frames.find(a_owner);
        const float wantYaw = (frIt != g_frames.end() ? frIt->second.heading : 0.0f) + SlotYaw(rs);
        const auto* rr = Ref(id);
        const bool yawOff = rr && frIt != g_frames.end() && std::abs(std::remainder(rr->GetAngle().z - wantYaw, 2.0f * kPi)) > 0.25f;
        if (!posOff && !yawOff) {
            continue;
        }
        if (yawOff) {
            return true;
        }
        bool old = std::hypot(f.spot.x - g.spots[0].x, f.spot.y - g.spots[0].y) <= 8.0f;
        for (const auto& lg : SlotLegacies()) {
            old = old || (lg.spot == 0 && std::string_view(lg.group) == g.name && std::hypot(f.spot.x - lg.x, f.spot.y - lg.y) <= 8.0f);
        }
        if (old) {
            return true;
        }
    }
    return false;
}
std::size_t FoundReseat(std::uint32_t a_owner, const Frame& a_fr)
{
    std::size_t n = 0;
    for (auto& [id, f] : g_free) {
        auto* r = f.placed && f.spot.owner == a_owner && !(g_holding && id == g_held.ref) ? Ref(id) : nullptr;
        if (!r) {
            continue;
        }
        auto pos = r->GetPosition();
        float sx = f.spot.x, sy = f.spot.y;
        // 0.53.3: a ground piece not yet on the camp's outer ring goes to its ring spot (one you set down yourself with the move key
        // stays where you put it: its layout spot is remembered)
        if (const auto so = g_slotOf.find(id); so != g_slotOf.end() && so->second.first < SlotGroups().size() && so->second.second == 0) {
            const auto& g = SlotGroups()[so->second.first];
            if (SlotSpot rs; RingSpotNow(g, rs) && !g_layout.Find(a_owner, so->second.first, 0) &&
                (std::hypot(sx - rs.x, sy - rs.y) > 4.0f || std::abs(std::remainder(r->GetAngle().z - (a_fr.heading + SlotYaw(rs)), 2.0f * kPi)) > 0.25f)) {
                float wx = 0.0f, wy = 0.0f;
                ToWorld(a_fr.heading, rs.x, rs.y, wx, wy);
                logger::info("Ring: {} ({:08X}) re-seated ({:.0f}, {:.0f}) -> ({:.0f}, {:.0f}), yaw {:.0f} deg", LabelOf(f.piece, f.form), id, sx, sy, rs.x, rs.y, SlotYaw(rs) * 180.0f / kPi);
                pos.x = a_fr.center.x + wx, pos.y = a_fr.center.y + wy;
                sx = rs.x, sy = rs.y;
                r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, a_fr.heading + SlotYaw(rs) });
                SettleForget(id);
            } else if (RingSlot::WasOnRing(g.name) && !RingSlot::Find(g.name) && !g_layout.Find(a_owner, so->second.first, 0)) {
                // 0.53.4 (Renzo: "just things that dont belong on the foundation"): a piece 0.53.3 moved out to the ring goes back to its
                // own spot (as in 0.53.2), unless it already stands at one of its group's places
                const auto places = SlotPlaces(g, 0);
                if (std::ranges::none_of(places, [&](const auto& a_p) { return std::hypot(sx - a_p.first, sy - a_p.second) <= 8.0f; })) {
                    const auto sp = SlotSpotFor(g, 0, LabelOf(f.piece, f.form), SlotShelterLabel(a_owner));
                    float      wx = 0.0f, wy = 0.0f;
                    ToWorld(a_fr.heading, sp.x, sp.y, wx, wy);
                    logger::info("Ring: {} ({:08X}) leaves the outer ring: from ({:.0f}, {:.0f}) back to its own spot ({:.0f}, {:.0f})", LabelOf(f.piece, f.form), id, sx, sy, sp.x, sp.y);
                    pos.x = a_fr.center.x + wx, pos.y = a_fr.center.y + wy;
                    sx = sp.x, sy = sp.y;
                    r->SetAngle(RE::NiPoint3{ 0.0f, 0.0f, a_fr.heading + SlotYaw(sp) });
                    SettleForget(id);
                }
            }
        }
        if (const auto so = g_slotOf.find(id); so != g_slotOf.end() && so->second.first < SlotGroups().size()) {
            // 0.53.5: a piece standing where the totem or the Missive Board now stands (the foundation's north and west edges) steps aside
            float px = sx, py = sy;
            if (EdgePush(SlotGroups()[so->second.first], px, py)) {
                float wx = 0.0f, wy = 0.0f;
                ToWorld(a_fr.heading, px, py, wx, wy);
                logger::info("Edge: {} ({:08X}) steps aside for the totem / Missive Board: from ({:.0f}, {:.0f}) to ({:.0f}, {:.0f})", LabelOf(f.piece, f.form), id, sx, sy, px, py);
                pos.x = a_fr.center.x + wx, pos.y = a_fr.center.y + wy;
                sx = px, sy = py;
                SettleForget(id);
            }
        }
        const float floor = FoundFloorFor(r, pos.x, pos.y, a_fr.center.z);
        pos.z = floor + BottomOffset(r);
        r->SetPosition(pos);
        auto ang = r->GetAngle();
        if (std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f) {
            ang.x = 0.0f;
            ang.y = 0.0f;
            r->SetAngle(ang);
        }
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
void FoundPitchedImpl(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws, bool a_leveled = false)
{
    auto& s = g_found[a_owner];
    FoundRemoveParts(s);  // (a stale one: its cleared refs come back before the new one clears)
    s.up = true;
    s.leveled = a_leveled;
    s.center = a_center;
    s.heading = a_heading;
    s.ws = a_ws;
    s.tier = static_cast<std::uint8_t>(FM::ClampTier(s.tier));
    FoundSpawnParts(s);
}
std::string FoundCheckImpl(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws, bool a_leveled)
{
    FoundState t;
    if (const auto it = g_found.find(a_owner); it != g_found.end()) {
        t.tier = it->second.tier;
    }
    t.tier = static_cast<std::uint8_t>(FM::ClampTier(t.tier));
    t.center = a_center, t.heading = a_heading, t.ws = a_ws, t.leveled = a_leveled, t.plinth = true;
    if (IsInteriorPlace(a_ws)) {
        return {};
    }
    PlinthSurvey ps;
    const auto   plan = FoundPlan(t, false, &ps);
    if (!ps.blocker.empty()) {
        logger::info("Foundation check: refused: something too big to clear or bury stands in the {} footprint: {}", FM::Label(t.tier), ps.blocker);
        return std::format("{} stands where your {} would go. Pitch a little away from it.", Capitalised(ps.blockerName), FM::Label(t.tier));
    }
    if (plan.fail != Plinth::Fail::kNone) {
        logger::info("Foundation check: refused: {} (top {:.0f}, {} ring(s), stair scale {:.2f}, levelled {})", Plinth::FailText(plan.fail), plan.top, plan.rings, plan.stairScale, a_leveled);
        return std::format("The ground here is too steep for your {} to stand flush. Find flatter ground.", FM::Label(t.tier));
    }
    return {};
}
// 0.44.0 before a camp is pitched outdoors (Bundles, ahead of its clearing): does anything that must not be hidden or built
// over stand in its foundation's footprint here (a building or door, a quest object, a cliff over the centre, someone
// standing there)? Empty when the spot is free. Plants, bushes, clutter and small rocks never count.
std::string FoundClearAtImpl(std::uint32_t a_owner, const RE::NiPoint3& a_center, float a_heading, RE::FormID a_ws)
{
    FoundState t;
    if (const auto it = g_found.find(a_owner); it != g_found.end()) {
        t.tier = it->second.tier;
    }
    t.tier = static_cast<std::uint8_t>(FM::ClampTier(t.tier));
    t.center = a_center, t.heading = a_heading, t.ws = a_ws, t.leveled = false, t.plinth = true;
    if (IsInteriorPlace(a_ws)) {
        return {};
    }
    if (auto* tes = RE::TES::GetSingleton()) {
        float h = 0.0f;
        if (tes->GetLandHeight(RE::NiPoint3{ a_center.x, a_center.y, a_center.z + 2000.0f }, h) && std::abs(h - a_center.z) < 3000.0f) {
            t.center.z = h;
        }
    }
    const auto ps = FoundSurvey(t, false);
    if (!ps.blocker.empty()) {
        logger::info("Foundation spot check at ({:.0f},{:.0f}): {}", a_center.x, a_center.y, ps.blocker);
        return ps.blockerName;
    }
    const float R = FM::Radius(t.tier) * 0.8f;
    auto*       player = RE::PlayerCharacter::GetSingleton();
    std::string who;
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        pl->ForEachHighActor([&](RE::Actor* a) {
            if (!a || a == player || a->IsDead() || a->IsDisabled() || a->IsPlayerTeammate() || a->IsAMount() || a->IsHorse()) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            const auto p = a->GetPosition();
            if (std::hypot(p.x - a_center.x, p.y - a_center.y) < R && std::abs(p.z - t.center.z) < 400.0f) {
                const char* nm = a->GetName();
                who = nm && *nm ? nm : "someone";
                return RE::BSContainer::ForEachResult::kStop;
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
    if (!who.empty()) {
        logger::info("Foundation spot check at ({:.0f},{:.0f}): {} stands in the footprint", a_center.x, a_center.y, who);
    }
    return who;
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
    const float oldLift = FoundLiftOf(s);
    s.tier = static_cast<std::uint8_t>(a_tier);
    if (FoundSpawnParts(s) == 0) {  // the platform could not be placed: nothing is lifted, nothing is lost
        s.tier = static_cast<std::uint8_t>(old);
        FoundSpawnParts(s);
        const auto back = RefundCost(def->cost);
        Notify(std::format("The foundation could not be built (the game would not place it: see the log).{}", back.empty() ? "" : std::format(" Back in your pack: {}.", back)));
        logger::error("Foundation: tier {} could not be placed; the camp stays on tier {}", a_tier, old);
        return false;
    }
    const float dLift = FoundLiftOf(s) - oldLift;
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
    const float oldLift = FoundLiftOf(s);
    s.tier = 0;
    FoundSpawnParts(s);
    const float dLift = FoundLiftOf(s) - oldLift;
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
// ---- 0.44.0 the campfire moves: the move key on it, then again where you want it. It is taken down and laid again there
// (Campfire's flames and light come with it), on the foundation's floor; a stone fire pit round it follows. The spot is kept
// per camp (co-save HWF1 v3), so packing up and pitching again lays it there too; "Reset camp layout" puts it back.
struct FireMoveState
{
    bool              armed{ false };
    std::int32_t      kind{ -1 };
    std::uint32_t     owner{ 0 };
    clock::time_point at{};
    RE::FormID        held{ 0 };  // 0.47.0: the campfire held with the move key like any piece
};
FireMoveState g_fireMove;
float         FireMaxR(std::int32_t a_kind, std::uint32_t a_owner)
{
    if (const auto it = g_found.find(a_owner); it != g_found.end() && it->second.up && !it->second.parts.empty()) {
        return FM::TileRadius(it->second.tier) - 120.0f;  // the fire (flames 100 across) and a fire pit round it stay on the floor
    }
    return std::max(120.0f, Bundles::CampFlatRadius(a_kind) - 100.0f);
}
// 0.47.0 (GGMA-196 #16): the move key on the campfire picks it up like any piece (it follows the crosshair with the green / red
// fit glow, turns, and Esc / the put-back key leave it). Set down, it goes back for a moment and is laid again where you set it
// (Campfire's flames and light come with it), and the stone fire pit and the cooking spit follow it at once and again once the
// relaid fire stands. Its spot is saved in the camp's frame (HWF1), the same frame the spots use.
// 0.48.0 (GGMA-197 #3): the campfire moves as one, as smoothly as a planter: what Campfire keeps for it (its fuel, flames, embers,
// light) and the stone fire pit and cooking spit round it are carried with it every frame, each at its own offset and turn from
// the fire, and set down there: never taken down and laid again (0.47.0's relay, which jumped and jumbled the stones and put out
// the flames). Its spot and turn are saved in the camp's frame (HWF1 v4), so a pitch lays it there, turned the same way.
struct FireCarried
{
    RE::FormID id{ 0 };
    float      lx{ 0 }, ly{ 0 }, dz{ 0 }, dyaw{ 0 };
};
std::vector<FireCarried> g_fireCarry;
void FireCarryCollect(RE::TESObjectREFR* a_fire, std::uint32_t a_owner)
{
    g_fireCarry.clear();
    const auto fp = a_fire->GetPosition();
    const float fy = a_fire->GetAngle().z;
    auto add = [&](RE::TESObjectREFR* r) {
        if (!r || r == a_fire || r->IsDeleted() || std::ranges::any_of(g_fireCarry, [&](const FireCarried& c) { return c.id == r->GetFormID(); })) {
            return;
        }
        const auto p = r->GetPosition();
        FireCarried c{ r->GetFormID() };
        ToLocal(fy, p.x - fp.x, p.y - fp.y, c.lx, c.ly);
        c.dz = p.z - fp.z;
        c.dyaw = r->GetAngle().z - fy;
        g_fireCarry.push_back(c);
    };
    for (const auto id : Bundles::CampfireParts(a_fire)) {
        add(Ref(id));
    }
    // and what stands right on it without Campfire's script (the vanilla fire's flames, embers and light): runtime references within
    // 60 units, not actors, not other camp pieces, not the foundation
    if (auto* tes = RE::TES::GetSingleton()) {
        tes->ForEachReferenceInRange(a_fire, 60.0f, [&](RE::TESObjectREFR* a_o) {
            auto* b = a_o ? a_o->GetBaseObject() : nullptr;
            if (!b || a_o == a_fire || (a_o->GetFormID() >> 24) != 0xFF || a_o->As<RE::Actor>() || a_o->IsDisabled() || a_o->IsDeleted() ||
                g_reg.contains(a_o->GetFormID()) || g_free.contains(a_o->GetFormID()) || FoundIsPart(a_o->GetFormID())) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            switch (b->GetFormType()) {
            case RE::FormType::Activator:
            case RE::FormType::Light:
            case RE::FormType::MovableStatic:
            case RE::FormType::Static:
            case RE::FormType::Hazard:
                add(a_o);
                break;
            default:
                break;
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
    const std::size_t parts = g_fireCarry.size();
    for (auto& [id, f] : g_free) {  // the stone fire pit and the cooking spit on it
        auto* r = f.placed && f.spot.owner == a_owner ? Ref(id) : nullptr;
        if (r && IsFireCentredRef(r)) {
            add(r);
        }
    }
    logger::info("Arrange: campfire {:08X} carries {} of Campfire's own reference(s) and {} fire pit / spit", a_fire->GetFormID(), parts, g_fireCarry.size() - parts);
}
// every frame while the fire is held, and once more when it is put back
void FireCarryFollow(RE::TESObjectREFR* a_fire)
{
    if (!a_fire) {
        return;
    }
    const auto  fp = a_fire->GetPosition();
    const float fy = a_fire->GetAngle().z;
    for (const auto& c : g_fireCarry) {
        auto* r = Ref(c.id);
        if (!r) {
            continue;
        }
        float wx = 0.0f, wy = 0.0f;
        ToWorld(fy, c.lx, c.ly, wx, wy);
        const RE::NiPoint3 at{ fp.x + wx, fp.y + wy, fp.z + c.dz };
        auto               ang = r->GetAngle();
        const bool         tilted = std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f;
        ang.x = 0.0f;
        ang.y = 0.0f;
        ang.z = fy + c.dyaw;
        if (!tilted && r->GetPosition().GetDistance(at) < 0.2f && std::abs(std::remainder(r->GetAngle().z - ang.z, 2.0f * kPi)) < 0.001f) {
            continue;
        }
        r->SetPosition(at);
        r->SetAngle(ang);
        if (r->Get3D()) {
            r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
        }
        Sync3D(r);
        if (const auto fit = g_free.find(c.id); fit != g_free.end()) {
            MoveExtras(fit->second, r);
        }
    }
}
bool FireMoveBegin(RE::TESObjectREFR* a_ref)
{
    std::int32_t kind = -1;
    auto*        p = RE::PlayerCharacter::GetSingleton();
    if (!a_ref || !p || !Bundles::CampfireKindOf(a_ref->GetFormID(), kind)) {
        return false;
    }
    g_fireMove = { false, kind, OwnerId('C', std::to_string(kind)), clock::now(), a_ref->GetFormID() };
    logger::info("Arrange: campfire {:08X} (camp kind {}) picked up to move", a_ref->GetFormID(), kind);
    FireCarryCollect(a_ref, g_fireMove.owner);
    Hold(p, a_ref);
    return true;
}
bool FireHeld() { return g_fireMove.held && g_holding && g_held.ref == g_fireMove.held; }
// the campfire was set down at a_r's place now (a_r stands there with what it carries): its spot and turn are saved, the pit and the
// spit are centred on it. false: too far from the camp (it goes back).
bool FireMoveTo(const FireMoveState& a_m, RE::TESObjectREFR* a_r)
{
    const auto fit = g_frames.find(a_m.owner);
    if (fit == g_frames.end() || !a_r) {
        Notify("The campfire moves only while you are at its camp.");
        return false;
    }
    const auto& fr = fit->second;
    auto        pos = a_r->GetPosition();
    float       lx = 0.0f, ly = 0.0f;
    ToLocal(fr.heading, pos.x - fr.center.x, pos.y - fr.center.y, lx, ly);
    const float d = std::hypot(lx, ly), maxR = FireMaxR(a_m.kind, a_m.owner);
    if (d > maxR + 600.0f) {
        Notify("That is too far from your camp. Set the campfire down on the camp's ground.");
        return false;
    }
    const bool pulled = d > maxR;
    if (pulled) {
        lx *= maxR / d, ly *= maxR / d;
        float wx = 0.0f, wy = 0.0f;
        ToWorld(fr.heading, lx, ly, wx, wy);
        pos.x = fr.center.x + wx, pos.y = fr.center.y + wy;
    }
    pos.z = FoundFloorFor(a_r, pos.x, pos.y, fr.center.z);  // its origin on the floor, exactly (as a pitch lays it: the camp's ground + 0)
    a_r->SetPosition(pos);
    Sync3D(a_r);
    FireCarryFollow(a_r);
    g_fireAt[a_m.owner] = { lx, ly };
    g_fireTurn[a_m.owner] = std::remainder(a_r->GetAngle().z - fr.heading, 2.0f * kPi);
    Changed(a_r, &g_held.fromPos);
    std::size_t pits = CentrePitsOnFire(a_m.owner, "the campfire moved");
    g_pitAfterFireAt = clock::now() + 2s;
    Sounds::Play(Sounds::Cue::Place);
    Notify(std::format("The campfire is moved{}. It is laid there again whenever you pitch this camp (Reset camp layout puts it back).",
        pulled ? " (to the edge of the floor)" : ""));
    logger::info("Arrange: campfire moved to ({:.0f}, {:.0f}) in its camp's frame, turned {:.0f} deg, carried as one{}{}", lx, ly,
        g_fireTurn[a_m.owner] * 180.0f / kPi, pulled ? ", pulled in onto the floor" : "", pits ? ", its fire pit / cooking spit centred" : "");
    return true;
}
// set down (or put back) while the campfire is held: it stays where you set it, with everything it carries
void FireSetDown(bool a_restore, RE::TESObjectREFR* a_r)
{
    const auto m = g_fireMove;
    g_fireMove = {};
    const auto back = [&] {
        if (a_r) {
            a_r->SetPosition(g_held.fromPos);
            a_r->SetAngle(g_held.fromAng);
            Sync3D(a_r);
            FireCarryFollow(a_r);
        }
    };
    if (a_restore || !a_r) {
        back();
        Notify("The campfire stays where it is.");
    } else if (const auto to = a_r->GetPosition(); std::hypot(to.x - g_held.fromPos.x, to.y - g_held.fromPos.y) < 4.0f &&
                                                   std::abs(std::remainder(a_r->GetAngle().z - g_held.fromAng.z, 2.0f * kPi)) < 0.01f) {
        back();
        Notify("The campfire stays where it is.");
    } else if (!FireMoveTo(m, a_r)) {
        back();
    }
    g_fireCarry.clear();
}
// 0.44.0's two-press move (the key again where you stand): the fire goes just in front of you, carried the same way
bool FireMoveToPoint(const FireMoveState& a_m, float a_tx, float a_ty)
{
    RE::NiPoint3 from;
    auto*        r = Bundles::CampfireAtKind(a_m.kind, from) ? Bundles::CampfireRef() : nullptr;
    if (!r) {
        Notify("The campfire moves only while you are at its camp.");
        return false;
    }
    FireCarryCollect(r, a_m.owner);
    const auto was = r->GetPosition();
    r->SetPosition(RE::NiPoint3{ a_tx, a_ty, was.z });
    Sync3D(r);
    FireCarryFollow(r);
    const bool ok = FireMoveTo(a_m, r);
    if (!ok) {
        r->SetPosition(was);
        Sync3D(r);
        FireCarryFollow(r);
    }
    g_fireCarry.clear();
    return ok;
}
bool FireMoveFinish(RE::PlayerCharacter* a_player)
{
    if (!g_fireMove.armed) {
        return false;
    }
    const auto m = g_fireMove;
    g_fireMove = {};
    if (clock::now() - m.at > 180s || !a_player) {
        return false;  // long ago: the key does what it always does
    }
    const auto  pp = a_player->GetPosition();
    const float a = a_player->GetAngleZ();
    FireMoveToPoint(m, pp.x + 110.0f * std::sin(a), pp.y + 110.0f * std::cos(a));  // (0.44.0's two-press move: just in front of you)
    return true;
}

// MCM "Reset camp layout": forget where you put things; crafted pieces and the basic camp go back to their spots
std::size_t ResetLayoutImpl()
{
    const auto owner = CampOwner();
    const auto n = g_layout.Reset(owner);
    g_spitTurn.erase(owner);
    if ((g_fireTurn.erase(owner) | g_fireAt.erase(owner)) != 0) {  // 0.44.0: the campfire back on its own spot (0.48.0: and its turn)
        Bundles::RelayCampfire(4);
        logger::info("Layout: the campfire goes back to its own spot");
    }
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
        moved += EnsureCampBoard(owner);  // 0.55.2: no-op (Missive Board is manual craft only)
        moved += EnsureCampTotems(owner);  // 0.55.2: auto-place Runic Ward & Wayfarer totems on the north arc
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
    // 0.44.0: the foundation meshes (Hearthward.esp, used by nothing else), and 0.43.0's plinth pieces and 0.37.3-0.43.0's floor
    // tiles (HearthFires' tower base, a treasury stair and the vanilla floor statics no other runtime piece of ours uses),
    // anywhere round the centre: their place depends on the ground they were laid on
    auto*                          dh = RE::TESDataHandler::GetSingleton();
    std::unordered_set<RE::FormID> plinthForms;
    if (dh) {
        for (const auto& row : kFoundMeshes) {
            for (const auto id : row) {
                if (const auto f = ::HW::Integrations::LookupFormID(dh, id, "Hearthward.esp")) {
                    plinthForms.insert(f);
                }
            }
        }
        for (const auto& [id, plugin] : { std::pair{ 0x003766u, "HearthFires.esm" }, std::pair{ 0x0B39D5u, "Skyrim.esm" }, std::pair{ FM::kWoodTile, "Skyrim.esm" },
                 std::pair{ FM::kStoneTile, "Skyrim.esm" }, std::pair{ FM::kFineTile, "Skyrim.esm" }, std::pair{ FM::kNordicTile, "Skyrim.esm" } }) {
            if (const auto f = ::HW::Integrations::LookupFormID(dh, id, plugin)) {
                plinthForms.insert(f);
            }
        }
    }
    float            rMax = 0.0f;
    for (const int tier : FM::AllTiers()) {
        rMax = std::max(rMax, FM::Radius(tier));
    }
    tes->ForEachReferenceInRange(p, dist + 2800.0f, [&](RE::TESObjectREFR* a_ref) {
        auto* b = a_ref ? a_ref->GetBaseObject() : nullptr;
        if (b && (a_ref->GetFormID() >> 24) == 0xFF && !a_ref->IsDeleted()) {
            const auto pos = a_ref->GetPosition();
            if (plinthForms.contains(b->GetFormID()) &&
                std::hypot(pos.x - a_s.center.x, pos.y - a_s.center.y) < rMax + 800.0f && std::abs(pos.z - a_s.center.z) < 2500.0f) {
                orphans.push_back(a_ref->GetFormID());
                return RE::BSContainer::ForEachResult::kContinue;
            }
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
// 0.49.0: 60 units past the foundation's radius. At exactly its radius (0.37.3-0.48.2) the shell's lower band ran along the
// stone drum (12 flat faces between radius 676 and 700 on a medium one) and the timber band (+4), crossing them at a grazing
// angle all round the camp; now it stands clear of both and meets the levelled ground (380 out) instead.
float WardFitAt(const RE::NiPoint3& a_pos)
{
    for (const auto& [owner, s] : g_found) {
        if (s.up && std::hypot(a_pos.x - s.center.x, a_pos.y - s.center.y) < 400.0f) {
            return FM::Radius(s.tier) + WardMath::kWardMargin;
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
// 0.53.14: when the camp goes up (pitched, pitched again, or loaded standing) the player can end up inside the raised
// foundation: the dirt foundation or any other. The camp is laid in front of you, past the stairs' foot, but it is moved up to
// 750 units for steep ground or 550 for something in the way, and indoors it can go at your own feet; a save loaded while you
// stand in the camp puts the foundation's collision back around you. FoundLiftActors only runs when the parts are spawned, only
// within the wall + 40, and lifts whoever stands there onto the top even when they are already on the stairs.
// This check runs every frame while a camp stands (SlotsTick): only someone whose feet are below the surface they should stand
// on is moved, straight up onto that surface (the floor inside the drum, the stair ramp on the stairs, the ground or a static
// round it within the levelled disk and its ramp), a few units above it. Someone already on or above a surface is never moved,
// and neither is anyone outside the camp's ground.
void FoundFreeEmbedded(RE::PlayerCharacter* a_p)
{
    if (!a_p || a_p->IsDead() || !Bundles::CampStanding(4)) {
        return;
    }
    // only while the camp's surfaces are settling and for 20 s after: a pitch, a re-pitch, a load, a foundation laid again
    const auto now = clock::now();
    const auto lately = [&](clock::time_point a_t) { return a_t != clock::time_point{} && now - a_t < 20s; };
    if (!lately(g_foundSpawnedAt) && !(lately(g_surf.since) && g_surf.stage == 3) && g_surf.stage != 1 && g_surf.stage != 2) {
        return;
    }
    if (SkyBuild::Terrain::Busy()) {
        return;  // the ground is being reshaped: look once it is done
    }
    const auto it = g_found.find(CampOwner());
    if (it == g_found.end() || !it->second.up) {
        return;
    }
    const auto& s = it->second;
    if (s.ws && s.ws != PlaceOf(a_p).id) {
        return;  // another worldspace or cell
    }
    RE::Actor* who = a_p;
    RE::NiPointer<RE::Actor> mount;
    if (a_p->IsOnMount() && a_p->GetMount(mount) && mount) {
        who = mount.get();  // the horse carries you
    }
    const auto  pos = who->GetPosition();
    const float dx = pos.x - s.center.x, dy = pos.y - s.center.y, d = std::hypot(dx, dy);
    const float R = FM::Radius(s.tier), Ro = Plinth::OuterRadius(R);
    const float reach = s.plinth ? R + Plinth::kLevelMargin + Settings::Get().bundleRampUnits : R + 40.0f;
    if (d > reach + 24.0f) {
        return;
    }
    const float     kUnder = s.plinth ? 10.0f : 2.0f;  // feet this far under the surface: inside it, not standing on it
    constexpr float kAbove = 4.0f;   // set down this far over the surface
    const float     topZ = s.center.z + (s.plinth ? s.top : FM::kTopLift);
    float       surface = std::numeric_limits<float>::quiet_NaN();
    const char* where = "";
    if (!s.plinth) {
        if (d <= R && pos.z < topZ - 2.0f && pos.z > topZ - 200.0f) {
            surface = topZ, where = "its floor";  // indoors: the floor lies kTopLift over the cave floor
        }
    } else if (d <= Ro) {
        if (pos.z > topZ - Plinth::Depth(R)) {
            surface = topZ, where = "its floor";
        }
    } else {
        // on the stairs? (the mesh's own turn: its stairs run along its +y)
        float stairYaw = 0.0f;
        bool  haveYaw = false;
        if (auto* dh = RE::TESDataHandler::GetSingleton()) {
            const auto mesh = ::HW::Integrations::LookupFormID(dh, FoundMeshOf(s.tier), "Hearthward.esp");
            for (const auto id : s.parts) {
                auto* r = Ref(id);
                if (mesh && r && r->GetBaseObject() && r->GetBaseObject()->GetFormID() == mesh) {
                    stairYaw = r->GetAngle().z, haveYaw = true;
                    break;
                }
            }
        }
        bool onStairs = false;
        if (haveYaw) {
            const float sn = std::sin(stairYaw), cs = std::cos(stairYaw);
            const float ly = dx * sn + dy * cs, lx = dx * cs - dy * sn;
            const float hw = Plinth::StairHalfW(R);
            if (std::abs(lx) <= hw + 8.0f && ly > Ro && ly <= Plinth::FootDist(R) + 8.0f) {
                onStairs = true;
                const float yL = Ro + Plinth::kLanding;
                const float y0r = yL - 7.0f * Plinth::kStepRun / Plinth::kStepRise;  // where the collision ramp starts (RAMP_DROP 7)
                const float yEnd = Plinth::FootDist(R);
                const float t = std::clamp((ly - y0r) / std::max(yEnd - y0r, 1.0f), 0.0f, 1.0f);
                surface = topZ - t * (Plinth::kStairDrop + 7.0f);
                where = "its stairs";
            }
        }
        if (!onStairs && d <= reach && s.leveled && pos.z < topZ + FM::kFreeRoundMaxSurfaceOverTop) {
            // 0.53.18: the ground round the foundation (and its stair cheeks): cast from a FIXED ceiling above topZ
            // (never pos.z + 160, which bootstrapped upward every frame on a null-ref collider) and check GetLandHeight first.
            const float from = topZ + FM::kFreeRoundCastAboveTop;
            const float lo = std::min(pos.z - 60.0f, topZ - Plinth::Depth(R));
            float       cand = std::numeric_limits<float>::quiet_NaN();
            if (auto* tes = RE::TES::GetSingleton()) {
                float landH = 0.0f;
                if (tes->GetLandHeight(RE::NiPoint3{ pos.x, pos.y, from }, landH)) {
                    cand = landH;
                }
            }
            for (const auto& h : Ground::CastDown(RE::NiPoint3{ pos.x, pos.y, from }, std::max(from - lo, 64.0f), 4)) {
                if (h.z <= topZ + FM::kFreeRoundMaxSurfaceOverTop && h.z >= topZ - Plinth::Depth(R)) {
                    cand = std::isfinite(cand) ? std::max(cand, h.z) : h.z;
                    break;
                }
            }
            if (FM::ShouldFreeToRoundGround(pos.z, topZ, Plinth::Depth(R), cand, kUnder)) {
                surface = cand, where = "the ground round it";
            }
        }
    }
    if (!std::isfinite(surface) || pos.z >= surface - kUnder) {
        return;
    }
    const float was = pos.z;
    who->SetPosition(RE::NiPoint3{ pos.x, pos.y, surface + kAbove }, true);
    logger::info("Foundation: {} was inside {} ({:.0f} from the centre, feet {:.0f} under it); set on top at {:.0f}",
        who == a_p ? "you" : "your mount", where, d, surface - was, surface + kAbove);
}
void FoundTick(bool a_campUp, clock::time_point a_now)
{
    FoundFreeEmbedded(RE::PlayerCharacter::GetSingleton());  // 0.53.14: every frame (before the 3 s gate)
    if (a_now < g_foundCheckAt) {
        return;
    }
    g_foundCheckAt = a_now + 3s;
    if (!g_foundPending.empty()) {  // 0.43.0: cleared refs whose cell was not loaded when their plinth went
        const auto before = g_foundPending.size();
        g_foundPending = Ground::RestoreFlora(g_foundPending, true);
        if (g_foundPending.size() != before) {
            logger::info("Foundation: {} cleared ref(s) enabled again now their cell is loaded ({} still waiting)", before - g_foundPending.size(), g_foundPending.size());
        }
    }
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
        const float mOld = m->second;
        g_foundMigrate.erase(m);
        FoundSpawnParts(s);  // the old platform's pieces (its saved refs) are deleted, the disc laid
        const float dLift = FoundLiftOf(s) - mOld;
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
            const float oldTop = s.top;
            FoundSpawnParts(s);
            if (const float dLift = s.top - oldTop; std::abs(dLift) >= 0.5f) {
                Bundles::LiftCamp(dLift);
                for (auto& [id, rg] : g_reg) {
                    if (rg.owner == owner) {
                        rg.defPos.z += dLift;
                    }
                }
                const auto n = FoundReseat(owner, f->second);
                FoundRefit(owner);
                logger::info("Foundation: re-placed top shifted {:.0f}; basic camp moved and {} crafted piece(s) re-seated", dLift, n);
            }
        }
    } else if (g_foundVerifiedAt == clock::time_point{} && a_now - g_foundSpawnedAt > 5s && p->GetPosition().GetDistance(s.center) < 3500.0f) {
        const auto bad = FoundVerify(s, true);
        if (bad.empty()) {
            g_foundVerifiedAt = a_now;
            logger::info("Foundation self-test: {} platform reference(s), all enabled with their 3D loaded", s.parts.size());
            if (RingStale(owner)) {  // 0.53.18
                logger::info("Ring: {} ground piece(s) re-seated onto the outer ring (they stood on their old fixed spots)", FoundReseat(owner, f->second));
            }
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
        // v2 (0.43.0): the plinth
        const std::uint8_t pl = s.plinth ? 1 : 0, lv = s.leveled ? 1 : 0;
        a_intfc->WriteRecordData(pl), a_intfc->WriteRecordData(lv), a_intfc->WriteRecordData(s.top), a_intfc->WriteRecordData(s.grassStroke);
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(s.cleared.size()));
        for (const auto id : s.cleared) {
            a_intfc->WriteRecordData(id);
        }
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(s.grass.size()));
        for (const auto& d : s.grass) {
            a_intfc->WriteRecordData(d[0]), a_intfc->WriteRecordData(d[1]), a_intfc->WriteRecordData(d[2]);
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
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_foundPending.size()));  // v2
    for (const auto id : g_foundPending) {
        a_intfc->WriteRecordData(id);
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_fireAt.size()));  // v3 (0.44.0)
    for (const auto& [owner, xy] : g_fireAt) {
        a_intfc->WriteRecordData(owner), a_intfc->WriteRecordData(xy.first), a_intfc->WriteRecordData(xy.second);
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_fireTurn.size()));  // v4 (0.48.0)
    for (const auto& [owner, a] : g_fireTurn) {
        a_intfc->WriteRecordData(owner), a_intfc->WriteRecordData(a);
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_spitTurn.size()));
    for (const auto& [owner, a] : g_spitTurn) {
        a_intfc->WriteRecordData(owner), a_intfc->WriteRecordData(a);
    }
    a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_found.size()));  // v5 (0.53.5): the totem's plinth and dressing
    for (const auto& [owner, s] : g_found) {
        a_intfc->WriteRecordData(owner);
        a_intfc->WriteRecordData(static_cast<std::uint32_t>(s.dress.size()));
        for (const auto id : s.dress) {
            a_intfc->WriteRecordData(id);
        }
    }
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
        for (std::uint32_t k = 0; k < np; ++k) {  // (every id is read: a list longer than any foundation's still parses)
            RE::FormID id = 0, now = 0;
            a_intfc->ReadRecordData(id);
            if (k < 256 && a_intfc->ResolveFormID(id, now) && now) {
                s.parts.push_back(now);
            }
        }
        if (a_version >= 2) {
            std::uint8_t  pl = 0, lv = 0;
            std::uint32_t nc = 0, ng = 0;
            a_intfc->ReadRecordData(pl), a_intfc->ReadRecordData(lv), a_intfc->ReadRecordData(s.top), a_intfc->ReadRecordData(s.grassStroke);
            s.plinth = pl != 0, s.leveled = lv != 0;
            if (!std::isfinite(s.top)) {
                s.top = 0.0f;
            }
            a_intfc->ReadRecordData(nc);
            for (std::uint32_t k = 0; k < nc; ++k) {
                RE::FormID id = 0, now = 0;
                a_intfc->ReadRecordData(id);
                if (k < 8192 && a_intfc->ResolveFormID(id, now) && now) {
                    s.cleared.push_back(now);
                }
            }
            a_intfc->ReadRecordData(ng);
            for (std::uint32_t k = 0; k < ng; ++k) {
                std::array<float, 3> d{};
                a_intfc->ReadRecordData(d[0]), a_intfc->ReadRecordData(d[1]), a_intfc->ReadRecordData(d[2]);
                if (k < 64) {
                    s.grass.push_back(d);
                }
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
        if (int pm = 0, pz = 0; FM::Decode(s.tier, pm, pz) && pm == FM::kPelt) {  // 0.47.0 (GGMA-196 #10)
            logger::info("Foundation: saved {} is retired; it becomes the {} (the hides are not laid)", FM::Label(s.tier), FM::Label(FM::Migrate(s.tier)));
        }
        s.tier = static_cast<std::uint8_t>(FM::ClampTier(s.tier));
        if (a_version < 3 && s.up && !g_foundMigrate.contains(owner)) {
            // 0.44.0: a 0.37.3-0.43.0 foundation (tiles on a HearthFires plinth) becomes Hearthward's own mesh; the camp is moved from
            // the old walking top (the plinth's dirt, plus 5.1 on the tiles) onto the new floor when it next loads
            g_foundMigrate[owner] = (s.plinth ? s.top : 0.0f) + (FM::MaterialOf(s.tier) == FM::kDirt ? 0.0f : 5.1f);
            logger::info("Foundation: saved {} (before 0.44.0) is rebuilt as the new round foundation when the camp next loads", FM::Label(s.tier));
        }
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
    g_foundPending.clear();
    if (a_version >= 2) {
        std::uint32_t np = 0;
        a_intfc->ReadRecordData(np);
        for (std::uint32_t k = 0; k < np; ++k) {
            RE::FormID id = 0, now = 0;
            a_intfc->ReadRecordData(id);
            if (k < 8192 && a_intfc->ResolveFormID(id, now) && now) {
                g_foundPending.push_back(now);
            }
        }
    }
    g_fireAt.clear();
    if (a_version >= 3) {
        std::uint32_t nf = 0;
        a_intfc->ReadRecordData(nf);
        for (std::uint32_t k = 0; k < nf && k < 64; ++k) {
            std::uint32_t owner = 0;
            float         x = 0.0f, y = 0.0f;
            a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(x), a_intfc->ReadRecordData(y);
            if (std::isfinite(x) && std::isfinite(y) && std::hypot(x, y) < 2000.0f) {
                g_fireAt[owner] = { x, y };
            }
        }
    }
    g_fireTurn.clear();
    g_spitTurn.clear();
    if (a_version >= 4) {
        for (auto* m : { &g_fireTurn, &g_spitTurn }) {
            std::uint32_t n = 0;
            a_intfc->ReadRecordData(n);
            for (std::uint32_t k = 0; k < n && k < 64; ++k) {
                std::uint32_t owner = 0;
                float         a = 0.0f;
                a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(a);
                if (std::isfinite(a)) {
                    (*m)[owner] = std::remainder(a, 2.0f * kPi);
                }
            }
        }
    }
    if (a_version >= 5) {
        std::uint32_t nf = 0;
        a_intfc->ReadRecordData(nf);
        for (std::uint32_t k = 0; k < nf && k < 4096; ++k) {
            std::uint32_t owner = 0, nd = 0;
            a_intfc->ReadRecordData(owner), a_intfc->ReadRecordData(nd);
            for (std::uint32_t j = 0; j < nd; ++j) {
                RE::FormID id = 0, now = 0;
                a_intfc->ReadRecordData(id);
                if (j < 64 && a_intfc->ResolveFormID(id, now) && now) {
                    if (const auto it = g_found.find(owner); it != g_found.end()) {
                        it->second.dress.push_back(now);
                    }
                }
            }
        }
    }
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
    g_foundPending.clear();
    g_fireAt.clear();
    g_fireTurn.clear();
    g_spitTurn.clear();
}

// 0.54.0: clamp manually placed camp pieces strictly inside the active foundation deck
bool FoundDeckClamp(std::uint32_t a_owner, float& a_x, float& a_y, float& a_topZ)
{
    const auto fi = g_found.find(a_owner);
    if (fi == g_found.end() || !fi->second.up) {
        return false;
    }
    const auto& s = fi->second;
    const float maxR = std::max(80.0f, FM::Radius(s.tier) - 36.0f);
    const float dx = a_x - s.center.x;
    const float dy = a_y - s.center.y;
    const float d = std::hypot(dx, dy);
    if (d > maxR && d > 1e-3f) {
        a_x = s.center.x + dx * (maxR / d);
        a_y = s.center.y + dy * (maxR / d);
    }
    a_topZ = s.center.z + s.top;
    return true;
}

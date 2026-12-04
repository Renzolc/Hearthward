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

// 0.26.0: the building bench (three decor pieces per site, cross-path elements of other styles), the sleep-buff stack
// (rested blessings from different sites kept at once, each with its own time) and the placement snap pass (pieces
// floating a little above the floor or ground are lowered onto it). Included in Sites.cpp's private namespace after
// ObjectivesSave.inl. Saved in HWS1 v11 (decor and cross with each site's State; the stack at the end of the record).

// ---- the sleep-buff stack ----
struct Carried
{
    RE::FormID spell{ 0 };
    float      until{ 0.0f };  // game hours
};
std::vector<Carried> g_stack;
bool                 g_stackShow{ false };

std::size_t StackCap() { return static_cast<std::size_t>(std::clamp(Settings::Get().sleepBuffStack, 1, 6)); }
// the blessings the camps and the lairs hold themselves (their "current" one), skipping a_skip
std::size_t ModuleCurrents(RE::FormID a_skip, std::vector<std::pair<RE::FormID, float>>* a_out = nullptr)
{
    std::size_t n = 0;
    const auto  now = HoursNow();
    auto        add = [&](RE::FormID a_id, float a_until) {
        if (a_id && a_id != a_skip && a_until > now) {
            ++n;
            if (a_out) {
                a_out->emplace_back(a_id, a_until);
            }
        }
    };
    RE::FormID id = 0;
    float      until = 0.0f;
    Bundles::CurrentSleepBuff(id, until);
    add(id, until);
    Lair::CurrentSleepBuff(id, until);
    add(id, until);
    return n;
}
void StackTrim(std::size_t a_keep)  // keep the a_keep blessings that last longest; the rest end now
{
    std::ranges::sort(g_stack, [](const Carried& a, const Carried& b) { return a.until > b.until; });
    auto* player = RE::PlayerCharacter::GetSingleton();
    while (g_stack.size() > a_keep) {
        const auto c = g_stack.back();
        g_stack.pop_back();
        auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(c.spell);
        if (player && sp && player->HasSpell(sp)) {
            player->RemoveSpell(sp);
        }
        logger::info("Sites: sleep stack full; {:08X} ends ({:.1f} h were left)", c.spell, c.until - HoursNow());
    }
}
void StackAdd(RE::FormID a_spell, float a_until)
{
    for (auto& c : g_stack) {
        if (c.spell == a_spell) {
            c.until = std::max(c.until, a_until);
            return;
        }
    }
    g_stack.push_back(Carried{ a_spell, a_until });
}
// a blessing given straight into the stack (a cross-path element): it ends on its own clock
bool StackGrant(RE::SpellItem* a_sp, float a_hours)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    if (!player || !a_sp || StackCap() <= 1) {
        return false;
    }
    std::vector<std::pair<RE::FormID, float>> cur;
    ModuleCurrents(0, &cur);
    if (std::ranges::any_of(cur, [&](const auto& c) { return c.first == a_sp->GetFormID(); })) {
        return false;  // already the camp's or lair's own blessing
    }
    StackAdd(a_sp->GetFormID(), HoursNow() + a_hours);
    if (!player->HasSpell(a_sp)) {
        player->AddSpell(a_sp);
    }
    const auto cap = StackCap();
    StackTrim(cap > cur.size() ? cap - cur.size() : 0);
    g_stackShow = true;
    return SleepStackHolds(a_sp->GetFormID());
}
void StackTick(RE::PlayerCharacter* a_player)
{
    if (g_stack.empty() && !g_stackShow) {
        return;
    }
    if (StackCap() <= 1) {
        StackTrim(0);
    }
    const auto now = HoursNow();
    for (auto it = g_stack.begin(); it != g_stack.end();) {
        auto* sp = RE::TESForm::LookupByID<RE::SpellItem>(it->spell);
        if (!sp || now >= it->until) {
            if (sp && a_player->HasSpell(sp)) {
                a_player->RemoveSpell(sp);
                Notify(std::format("{} has faded.", sp->GetName()));
            }
            it = g_stack.erase(it);
            continue;
        }
        if (!a_player->HasSpell(sp)) {
            a_player->AddSpell(sp);  // a camp or lair clear-out took it off: it keeps its own time
        }
        ++it;
    }
    if (std::exchange(g_stackShow, false)) {
        Notify(SleepStackText());
    }
}
void StackSave(SKSE::SerializationInterface* a_intfc)
{
    const auto n = static_cast<std::uint32_t>(g_stack.size());
    W(a_intfc, n);
    for (const auto& c : g_stack) {
        W(a_intfc, c.spell), W(a_intfc, c.until);
    }
}
void StackLoad(SKSE::SerializationInterface* a_intfc)
{
    g_stack.clear();
    std::uint32_t n = 0;
    R(a_intfc, n);
    for (std::uint32_t k = 0; k < n && k < 64; ++k) {
        Carried c;
        R(a_intfc, c.spell), R(a_intfc, c.until);
        if (c.spell = Fix(a_intfc, c.spell); c.spell) {
            g_stack.push_back(c);
        }
    }
    logger::info("Co-save: HWS1 sleep stack {} carried blessing(s)", g_stack.size());
}

// ---- the building bench ----
std::int32_t BenchSiteNow()  // HW_BenchSite: 1-10 the ledger site whose bench you stand at, 0 none
{
    auto* g = Own<RE::TESGlobal>(kGlobBenchSite);
    return g ? static_cast<std::int32_t>(g->value) : 0;
}
bool DecorOn() { return Settings::Get().siteDecor; }
std::size_t CrossFree(const State& s)
{
    return static_cast<std::size_t>(std::ranges::count(s.cross, static_cast<std::uint8_t>(0)));
}
// placed with the site (Rebuild): the decor built and the cross-path elements
void PlaceBench(std::size_t a_i, const Frame& f, State& s)
{
    if (!DecorOn() || a_i >= std::size(kDecor)) {
        return;
    }
    for (std::size_t n = 0; n < static_cast<std::size_t>(kDecorN); ++n) {
        if ((s.decor >> n) & 1u) {
            if (const auto id = PlacePiece(f, kDecor[a_i][n].slot)) {
                s.refs.push_back(id);
            }
        }
    }
    for (std::size_t c = 0; c < static_cast<std::size_t>(kCrossSlots); ++c) {
        const auto k = s.cross[c];
        if (k == 0 || k > kN || k - 1u == a_i) {
            continue;
        }
        Piece p = kCrossSlot[a_i][c];
        p.base = kCross[k - 1].base;
        p.scale = kCross[k - 1].scale * kCrossSlot[a_i][c].scale;
        if (const auto id = PlacePiece(f, p)) {
            s.refs.push_back(id);
        }
    }
}
void BenchSyncGlobs(std::int32_t a_site)
{
    const bool atSite = DecorOn() && a_site >= 1 && a_site <= static_cast<std::int32_t>(kN);
    const auto i = atSite ? static_cast<std::size_t>(a_site - 1) : 0;
    for (std::size_t j = 0; j < kN; ++j) {
        SetG(kGlobCrossOk + static_cast<RE::FormID>(j), atSite && j != i && RankNow(j) >= kCrossRank ? 1.0f : 0.0f);
    }
    for (std::uint32_t n = 0; n < static_cast<std::uint32_t>(kDecorN); ++n) {
        SetG(kGlobDecorBuilt + n, atSite && ((g_s[i].decor >> n) & 1u) ? 1.0f : 0.0f);
    }
    SetG(kGlobCrossFree, atSite ? static_cast<float>(CrossFree(g_s[i])) : 0.0f);
}
// crafted at a builder workbench: a decor piece of this site or another style's cross-path element
void OnDecorToken(RE::FormID a_local, std::int32_t a_count)
{
    auto* player = RE::PlayerCharacter::GetSingleton();
    auto* tok = Bound(Form{ kPlugin, a_local });
    if (!player || !tok) {
        return;
    }
    Take(player, tok, a_count);
    if (a_local >= kDecorToken && a_local < kDecorToken + 3 * kN) {
        const auto n = a_local - kDecorToken;
        const auto i = n / 3, b = n % 3;
        g_s[i].decor |= static_cast<std::uint8_t>(1u << b);
        Notify(std::format("{} is placed at the {}.", kDecor[i][b].label, kSites[i].shortName));
        logger::info("Sites: decor {} of the {} built", b, kSites[i].key);
        return;
    }
    const auto j = static_cast<std::size_t>(a_local - kCrossToken);
    const auto site = BenchSiteNow();
    if (j >= kN || site < 1 || site > static_cast<std::int32_t>(kN) || static_cast<std::size_t>(site - 1) == j) {
        return;
    }
    auto& s = g_s[static_cast<std::size_t>(site - 1)];
    for (auto& c : s.cross) {
        if (c == 0) {
            c = static_cast<std::uint8_t>(j + 1);
            Notify(std::format("The {} stands at the {}. Sleep here and you also wake with the {}'s blessing.", kCross[j].label, kSites[site - 1].shortName,
                kSites[j].shortName));
            logger::info("Sites: cross-path element of the {} built at the {}", kSites[j].key, kSites[site - 1].key);
            return;
        }
    }
    Message("Both cross-path slots here are taken. Take one down on the board (Customize) first.");
}
// a night at a site with other styles' elements: their blessings too (into the stack)
void CrossSleep(std::size_t a_i, float a_slept)
{
    if (!DecorOn() || a_slept + 0.05f < Settings::Get().sleepMinHours) {
        return;
    }
    for (const auto k : g_s[a_i].cross) {
        if (k == 0 || k > kN || k - 1u == a_i) {
            continue;
        }
        auto* sp = Own<RE::SpellItem>(kSites[k - 1].baseBuff);
        if (sp && StackGrant(sp, Settings::Get().bundleCampBuffHours)) {
            logger::info("Sites: cross-path blessing {} ({:08X}) from the {} at the {}", sp->GetName(), sp->GetFormID(), kCross[k - 1].label, kSites[a_i].key);
        } else if (sp && StackCap() <= 1) {
            Notify(std::format("The {} hums, but [Bundles] iSleepBuffStack=1 keeps one blessing at a time.", kCross[k - 1].label));
        }
    }
}
std::string BenchText(std::size_t a_i)
{
    const auto& s = g_s[a_i];
    std::string out = std::format("Decor {} of {}", std::popcount(static_cast<unsigned>(s.decor)), kDecorN);
    for (std::size_t c = 0; c < static_cast<std::size_t>(kCrossSlots); ++c) {
        const auto k = s.cross[c];
        out += std::format("; cross-path {}: {}", c + 1, k && k <= kN ? std::format("{} ({})", kCross[k - 1].label, kSites[k - 1].shortName) : std::string("empty"));
    }
    return out;
}

// ---- the placement snap pass ----
struct PieceCheck
{
    bool  has3D{ false };
    bool  hit{ false };
    float gap{ 0.0f };   // bottom of the piece minus what the ray hit under it (> 0: floating)
    float tilt{ 0.0f };  // radians off level
    float sunk{ 0.0f };  // land height minus bottom (exterior pieces; > 0: below the ground)
};
struct SnapStats
{
    std::int32_t checked{ 0 }, snapped{ 0 }, no3D{ 0 }, noHit{ 0 };
    float        maxGap{ 0.0f };
};
SnapStats g_snap;
bool RayDown(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_from, float a_len, float& a_hitZ)
{
    auto* cell = a_ref->GetParentCell();
    auto* world = cell ? cell->GetbhkWorld() : nullptr;
    if (!world) {
        return false;
    }
    const float  sc = RE::bhkWorld::GetWorldScale();
    RE::NiPoint3 from = a_from;
    for (int tries = 0; tries < 6; ++tries) {  // a ray that hits the piece itself goes on below it
        RE::bhkPickData pick;
        pick.rayInput.from = RE::hkVector4(from.x * sc, from.y * sc, from.z * sc, 0.0f);
        pick.rayInput.to = RE::hkVector4(from.x * sc, from.y * sc, (a_from.z - a_len) * sc, 0.0f);
        pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
        {
            RE::BSReadLockGuard lock(world->worldLock);
            world->PickObject(pick);
        }
        if (!pick.rayOutput.HasHit()) {
            return false;
        }
        const float z = from.z - (from.z - (a_from.z - a_len)) * pick.rayOutput.hitFraction;
        auto*       hitRef = RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable);
        if (hitRef != a_ref) {
            a_hitZ = z;
            return true;
        }
        from.z = z - 1.0f;
    }
    return false;
}
PieceCheck CheckPiece(RE::TESObjectREFR* a_ref)
{
    PieceCheck out;
    auto*      base = a_ref->GetBaseObject();
    auto*      bo = base ? base->As<RE::TESBoundObject>() : nullptr;
    out.has3D = a_ref->Get3D() != nullptr;
    if (!bo || !out.has3D) {
        return out;
    }
    const auto  pos = a_ref->GetPosition();
    const float bottom = pos.z + static_cast<float>(bo->boundData.boundMin.z) * a_ref->GetScale();
    const auto  ang = a_ref->GetAngle();
    out.tilt = std::max(std::abs(ang.x), std::abs(ang.y));
    float hz = 0.0f;
    // start above the piece: a ray that starts inside what the piece stands on (a dais, a floor) misses its top
    // and would drop the piece through it to the ground; hits on the piece itself are skipped in RayDown
    const float start = std::max(bottom, pos.z) + 24.0f;
    if (RayDown(a_ref, RE::NiPoint3{ pos.x, pos.y, start }, 400.0f + (start - bottom), hz)) {
        out.hit = true;
        out.gap = bottom - hz;
    }
    if (!a_ref->GetParentCell() || !a_ref->GetParentCell()->IsInteriorCell()) {
        float land = 0.0f;
        if (GroundAt(pos.x, pos.y, pos.z, land)) {
            out.sunk = land - bottom;
        }
    }
    return out;
}
bool Snappable(const PieceCheck& c) { return c.has3D && c.hit && c.gap > 4.0f && c.gap <= 48.0f; }
// lower every floating piece of the site onto what is under it; returns how many moved
std::int32_t SnapSite(std::size_t a_i, std::vector<std::string>* a_log)
{
    std::int32_t moved = 0;
    for (const auto id : g_s[a_i].refs) {
        auto* r = Ref(id);
        if (!r || r->IsDisabled() || r->As<RE::Actor>() || r->GetBaseObject() && r->GetBaseObject()->Is(RE::FormType::Light) || Arrange::IsArranged(id)) {
            continue;  // 0.27.0: a piece the player arranged stays where it was set down
        }
        const auto c = CheckPiece(r);
        ++g_snap.checked;
        if (!c.has3D) {
            ++g_snap.no3D;
            continue;
        }
        if (!c.hit) {
            ++g_snap.noHit;
            continue;
        }
        if (Snappable(c)) {
            auto p = r->GetPosition();
            const float before = p.z;
            p.z -= c.gap;
            r->SetPosition(p);
            ++moved, ++g_snap.snapped;
            g_snap.maxGap = std::max(g_snap.maxGap, c.gap);
            const auto line = std::format("{:08X} {} z {:.1f} -> {:.1f} (gap {:.1f})", id, r->GetBaseObject() ? r->GetBaseObject()->GetName() : "?", before, p.z, c.gap);
            logger::info("Sites: snap {}: {}", kSites[a_i].key, line);
            if (a_log) {
                a_log->push_back(line);
            }
        }
    }
    return moved;
}

// 0.48.0 (GGMA-197 #2, #5, #6): pieces set down stay where they are put, and stand on the surface under them.
//  - #2 the hop after a set-down: the engine's move (Update3DPosition) can give the piece a moving havok body again, which then
//    springs off the floor it touches. Every piece let go is keyframed again at once and pinned for 1.2 s: each frame its 3D
//    and body are put back exactly where it was set down.
//  - #5 / #6 floating: a piece's height comes from its mesh bounds (BottomOffset); some meshes (a firewood pile, a chopping
//    block) have bounds lower than their collision, so they stood above the floor. Once a piece stands on the floor with its
//    collision on, rays go up from just above the floor at five points of its footprint; when they meet the piece itself
//    above the floor everywhere, the lowest gap is how high it floats. The gap is kept per base form (this session) and taken
//    off its BottomOffset from then on, so the redeploy, the pitch check, the snap and the move all put it on the floor.
//  - "Re-snap camp" (Camp options and the MCM): every piece of your camp that stands on the floor is set on the surface again.
struct SettleE
{
    RE::FormID        id{ 0 };
    clock::time_point at{};      // the next step
    clock::time_point expire{};  // given up (3D never loaded)
    clock::time_point pinUntil{};
    RE::NiPoint3      pos{}, ang{};
    std::uint8_t      stage{ 0 };  // 0 keyframe + snap, 1 measure, 2 pinned
    bool              floor{ false };
};
std::vector<SettleE> g_settle;
std::uint32_t        g_settleLogs{ 0 };

bool SettleSkip(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    if (!b || IsWardDome(b) || b->GetFormID() == kFirePitBase) {
        return true;
    }
    const auto a = a_r->GetAngle();
    return std::abs(a.x) > 0.005f || std::abs(a.y) > 0.005f;  // a leaning piece keeps its exact height
}
void SettleLater(RE::TESObjectREFR* a_r, bool a_floor, std::chrono::milliseconds a_delay)
{
    if (!a_r) {
        return;
    }
    const auto now = clock::now();
    const auto id = a_r->GetFormID();
    for (auto& e : g_settle) {
        if (e.id == id) {
            e.floor = e.floor || a_floor;
            e.at = now + a_delay, e.expire = now + 10s, e.stage = 0;
            return;
        }
    }
    if (g_settle.size() < 400) {
        g_settle.push_back(SettleE{ id, now + a_delay, now + 10s, {}, a_r->GetPosition(), a_r->GetAngle(), 0, a_floor });
    }
}
// how high the piece floats above a_floor, measured on its own collision (false: not measurable, or it stands on the floor)
bool MeasureGap(RE::TESObjectREFR* a_r, float a_floor, float& a_gap)
{
    auto* base = a_r->GetBaseObject();
    auto* bo = base ? base->As<RE::TESBoundObject>() : nullptr;
    auto* cell = a_r->GetParentCell();
    if (!bo || !cell) {
        return false;
    }
    const float s = a_r->GetScale();
    const float hx = 0.5f * static_cast<float>(bo->boundData.boundMax.x - bo->boundData.boundMin.x) * s;
    const float hy = 0.5f * static_cast<float>(bo->boundData.boundMax.y - bo->boundData.boundMin.y) * s;
    const float cx = 0.5f * static_cast<float>(bo->boundData.boundMax.x + bo->boundData.boundMin.x) * s;
    const float cy = 0.5f * static_cast<float>(bo->boundData.boundMax.y + bo->boundData.boundMin.y) * s;
    const float height = static_cast<float>(bo->boundData.boundMax.z - bo->boundData.boundMin.z) * s;
    if (hx < 2.0f || hy < 2.0f || height < 4.0f) {
        return false;
    }
    const auto  p = a_r->GetPosition();
    const float yaw = a_r->GetAngle().z;
    const std::array<std::pair<float, float>, 5> pts{ { { 0.0f, 0.0f }, { 0.35f, 0.35f }, { -0.35f, 0.35f }, { 0.35f, -0.35f }, { -0.35f, -0.35f } } };
    int   onMe = 0, touching = 0;
    float best = 1e9f;
    for (const auto& [fx, fy] : pts) {
        float wx = 0.0f, wy = 0.0f;
        ToWorld(yaw, cx + fx * 2.0f * hx, cy + fy * 2.0f * hy, wx, wy);
        RayHit h;
        const RE::NiPoint3 from{ p.x + wx, p.y + wy, a_floor + 0.5f };
        if (!CastRay(cell, from, { from.x, from.y, a_floor + height + 10.0f }, {}, h) || h.ref != a_r) {
            continue;
        }
        ++onMe;
        const float gap = h.p.z - a_floor;
        if (gap < 1.5f) {
            ++touching;
        }
        best = std::min(best, gap);
    }
    // three of five points on the piece itself and none touching: it floats. A gap above a third of its height is a ray from
    // inside a piece sunk into the floor meeting its top, not a float.
    if (onMe < 3 || touching > 0 || best > std::min(40.0f, 0.35f * height)) {
        return false;
    }
    a_gap = best;
    return true;
}
std::unordered_map<RE::FormID, float> g_gapFix;  // base form -> measured float (unscaled), taken off BottomOffset
float GapFix(RE::TESObjectREFR* a_r)
{
    auto*      b = a_r ? a_r->GetBaseObject() : nullptr;
    const auto it = b ? g_gapFix.find(b->GetFormID()) : g_gapFix.end();
    return it != g_gapFix.end() ? it->second * a_r->GetScale() : 0.0f;
}
void PinStatic(RE::TESObjectREFR* a_r)
{
    if (a_r && a_r->Get3D()) {
        a_r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
    }
}
void SettleTick(clock::time_point a_now)
{
    if (g_settle.empty()) {
        return;
    }
    std::erase_if(g_settle, [&](SettleE& e) {
        auto* r = Ref(e.id);
        if (!r || r->IsDisabled() || (g_holding && e.id == g_held.ref)) {
            return true;
        }
        if (!r->Is3DLoaded()) {
            return a_now > e.expire;
        }
        if (e.stage == 2) {  // pinned: put back exactly if the engine moved it
            auto* root = r->Get3D();
            if (root && (root->world.translate.GetDistance(e.pos) > 0.5f)) {
                r->SetPosition(e.pos);
                r->SetAngle(e.ang);
                PinStatic(r);
                Sync3D(r);
                if (g_settleLogs++ < 20) {
                    logger::info("Settle: {:08X} had moved after its set-down; put back", e.id);
                }
            }
            return a_now > e.pinUntil;
        }
        if (a_now < e.at) {
            return false;
        }
        PinStatic(r);
        const bool built = g_free.contains(e.id) && !g_reg.contains(e.id);
        if (e.floor && !SettleSkip(r) && !IsFireCentredRef(r)) {
            auto        p = r->GetPosition();
            const float floor = FloorAt(r, p.x, p.y, p.z - BottomOffset(r), built);
            if (e.stage == 0) {
                const float z = floor + BottomOffset(r);
                if (std::abs(z - p.z) > 0.5f && std::abs(z - p.z) < 120.0f) {
                    p.z = z;
                    r->SetPosition(p);
                    Sync3D(r);
                }
                e.stage = 1;
                e.at = a_now + 250ms;  // its collision where it now is first
                return false;
            }
            if (float gap = 0.0f; MeasureGap(r, floor, gap)) {
                auto* b = r->GetBaseObject();
                auto& fix = g_gapFix[b->GetFormID()];
                fix = std::min(80.0f, fix + gap / std::max(0.01f, r->GetScale()));
                p.z -= gap;
                r->SetPosition(p);
                Sync3D(r);
                logger::info("Settle: {} ({:08X}) stood {:.1f} above the floor ({:.0f}); set on it (its mesh bound is lowered {:.1f} from now on)",
                    b->GetName(), e.id, gap, floor, fix);
            }
        }
        if (const auto fit = g_free.find(e.id); fit != g_free.end()) {
            MoveExtras(fit->second, r);
        }
        e.pos = r->GetPosition();
        e.ang = r->GetAngle();
        e.stage = 2;
        e.pinUntil = a_now + 1200ms;
        return false;
    });
}
// Re-snap camp: every floor piece of the camp you are at goes onto the surface under it again (raised and leaning pieces keep
// their height); the campfire's pit and spit are centred on the fire again
std::size_t ResnapCampImpl()
{
    auto*      pl = RE::PlayerCharacter::GetSingleton();
    const auto owner = pl ? NearestOwner(pl->GetPosition(), 4000.0f) : 0;
    if (!owner) {
        return 0;
    }
    std::size_t n = 0;
    for (auto& [id, f] : g_free) {
        auto* r = f.placed && f.spot.owner == owner && !(g_holding && id == g_held.ref) ? Ref(id) : nullptr;
        if (!r || r->IsDisabled() || SettleSkip(r) || IsFireCentredRef(r)) {
            continue;
        }
        auto        p = r->GetPosition();
        const bool  built = !g_reg.contains(id);
        const float floor = FloorAt(r, p.x, p.y, p.z - BottomOffset(r), built);
        const float raise = p.z - (floor + BottomOffset(r));
        if (!f.spot.floor && raise > 6.0f) {
            continue;  // raised on purpose (a table top, a shelf)
        }
        p.z = floor + BottomOffset(r);
        r->SetPosition(p);
        Sync3D(r);
        MoveExtras(f, r);
        SettleLater(r, true, 100ms);
        ++n;
    }
    for (const auto& [id, reg] : g_reg) {
        auto* r = reg.owner == owner && !g_free.contains(id) ? Ref(id) : nullptr;
        const auto o = r ? g_ovr.find(reg.key) : g_ovr.end();
        if (r && !r->IsDisabled() && !SettleSkip(r) && (o == g_ovr.end() || o->second.floor)) {
            SettleLater(r, true, 100ms);
            ++n;
        }
    }
    CentrePitsOnFire(owner, "re-snap");
    logger::info("Layout: re-snap camp {:08X}: {} piece(s) set on the surface again", owner, n);
    return n;
}

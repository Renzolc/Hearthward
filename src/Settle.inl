// 0.48.1 (GGMA-198 #3 and the acceptance rule "whatever is built on the foundation sits flush every time it is spawned in"):
//  - root cause of the floating that 0.48.0 did not catch: the Settle measure only ran for pieces put through a snap (a spot
//    marked "floor"), and it measured the LOWEST point of the collision. Crafted pieces standing in the camp's slots (the chopping
//    block with its stump, log pile and split-wood stack; the firewood pile; the grindstone) were never measured, and the chopping
//    block's mesh is made for rough ground: its parts' bottoms lie between -12 and +4 round its origin (median -1) while its
//    bound said -12, so most of it stood about 11 above a flat floor. Its support level is now its own (Arrange.cpp KnownMeshZ).
//  - FlushTick: every camp piece resting on a surface is audited after every spawn (first build, camp deploy and redeploy, cell
//    reload, save load, move, Re-snap): its gap to the surface under it is measured on its own collision, closed, measured again,
//    and logged ("Flush: ..." per piece, "Flush audit: ..." with the largest gap before and after).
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
    bool              audit{ false };  // 0.48.1: counted in the flush audit
    std::uint8_t      tries{ 0 };
    float             before{ -1.0f };  // the gap first measured (-1: not measurable)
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
            e.at = now + a_delay, e.expire = now + 10s, e.stage = 0, e.before = -1.0f;
            return;
        }
    }
    if (g_settle.size() < 400) {
        g_settle.push_back(SettleE{ id, now + a_delay, now + 10s, {}, a_r->GetPosition(), a_r->GetAngle(), 0, a_floor });
    }
}
// 0.48.1: how high the piece floats above a_floor, measured on its own collision. Rays go up from just over the floor on a grid of
// its footprint (and at the cooking spit's two legs); each looks past what is in the way (the platform's own collision) to the
// first face of the piece itself. 0: not measurable (no face found above the floor: the piece stands on it, or has no collision);
// 1: on the floor (a_gap is the lowest face's height, under 0.8); 2: floating (a_gap is how high its lowest face is)
constexpr int kGapNone = 0, kGapFlush = 1, kGapFloat = 2;
int MeasureGap(RE::TESObjectREFR* a_r, float a_floor, float& a_gap)
{
    auto* base = a_r->GetBaseObject();
    auto* bo = base ? base->As<RE::TESBoundObject>() : nullptr;
    auto* cell = a_r->GetParentCell();
    if (!bo || !cell) {
        return kGapNone;
    }
    const float s = a_r->GetScale();
    const bool  spit = IsSpitRef(a_r);
    const float hx = 0.5f * static_cast<float>(bo->boundData.boundMax.x - bo->boundData.boundMin.x) * s;
    const float hy = 0.5f * static_cast<float>(bo->boundData.boundMax.y - bo->boundData.boundMin.y) * s;
    const float cx = 0.5f * static_cast<float>(bo->boundData.boundMax.x + bo->boundData.boundMin.x) * s;
    const float cy = 0.5f * static_cast<float>(bo->boundData.boundMax.y + bo->boundData.boundMin.y) * s;
    const float height = std::max(spit ? 105.0f : 0.0f, static_cast<float>(bo->boundData.boundMax.z - bo->boundData.boundMin.z) * s);
    if (hx < 2.0f || hy < 2.0f || height < 4.0f) {
        return kGapNone;
    }
    std::vector<std::pair<float, float>> pts;  // offsets from the origin in the piece's own frame
    for (const float fx : { -0.4f, -0.2f, 0.0f, 0.2f, 0.4f }) {
        for (const float fy : { -0.4f, -0.2f, 0.0f, 0.2f, 0.4f }) {
            pts.emplace_back(cx + fx * 2.0f * hx, cy + fy * 2.0f * hy);
        }
    }
    if (spit) {  // FireSpitCooking.nif: x -129.8..123.5, y -16..31.2; the legs stand at its two ends
        for (const float lx : { -122.0f, 116.0f }) {
            for (const float ly : { 0.0f, 8.0f, 16.0f }) {
                pts.emplace_back(lx * s, ly * s);
            }
        }
    }
    const auto  p = a_r->GetPosition();
    const float yaw = a_r->GetAngle().z;
    int         hits = 0, touching = 0;
    float       best = 1e9f;
    for (const auto& [ox, oy] : pts) {
        float wx = 0.0f, wy = 0.0f;
        ToWorld(yaw, ox, oy, wx, wy);
        const float topZ = a_floor + height + 10.0f;
        RE::NiPoint3 from{ p.x + wx, p.y + wy, a_floor + 0.5f };
        for (int k = 0; k < 4 && from.z < topZ; ++k) {
            RayHit h;
            if (!CastRay(cell, from, { from.x, from.y, topZ }, {}, h)) {
                break;
            }
            if (h.ref == a_r) {
                const float gap = h.p.z - a_floor;
                ++hits;
                if (gap < 0.8f) {
                    ++touching;
                }
                best = std::min(best, gap);
                break;
            }
            from.z = h.p.z + 1.5f;  // the platform's own collision (or another piece) first: look past it
        }
    }
    if (hits < (spit ? 2 : 3)) {
        return kGapNone;
    }
    if (touching > 0) {
        a_gap = std::max(0.0f, best);
        return kGapFlush;
    }
    // a gap above 0.45 of its height is a ray from inside a piece sunk into the floor meeting its top, not a float
    if (best > std::min(40.0f, 0.45f * height)) {
        return kGapNone;
    }
    a_gap = best;
    return kGapFloat;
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
struct FlushSeen
{
    const void*  root{ nullptr };
    RE::NiPoint3 pos{};
};
std::unordered_map<RE::FormID, FlushSeen> g_flushSeen;
clock::time_point                         g_flushScanAt{};
// 0.48.1: the flush audit's numbers (a pass ends when no audited piece is waiting)
struct FlushStats
{
    int         n{ 0 }, floated{ 0 }, none{ 0 };
    float       maxBefore{ 0.0f }, maxAfter{ 0.0f };
    std::string worst;
};
FlushStats       g_flush;
float            g_flushSessionMax{ 0.0f };  // the largest gap left after a pass this session
std::uint32_t    g_flushLogs{ 0 };
std::string PieceName(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    const char* n = b ? b->GetName() : nullptr;
    return n && *n ? n : std::format("{:08X}", b ? b->GetFormID() : 0u);
}
float SpitSurfaceZ(RE::TESObjectREFR* a_spit, const RE::NiPoint3& a_origin, float a_yaw, float a_nearZ);  // Pitch.inl
void SettleFinish(SettleE& e, RE::TESObjectREFR* r, int a_m, float a_gap)
{
    if (!e.audit) {
        return;
    }
    const float after = a_m == kGapFloat ? a_gap : 0.0f;
    const float before = e.before >= 0.0f ? e.before : after;
    ++g_flush.n;
    g_flush.floated += before >= 0.8f ? 1 : 0;
    g_flush.none += a_m == kGapNone && e.before < 0.0f ? 1 : 0;
    g_flush.maxBefore = std::max(g_flush.maxBefore, before);
    if (after > g_flush.maxAfter || g_flush.worst.empty()) {
        g_flush.worst = PieceName(r);
    }
    g_flush.maxAfter = std::max(g_flush.maxAfter, after);
    if (before >= 0.8f || after >= 0.8f || g_flushLogs++ < 60) {
        logger::info("Flush: {} ({:08X}) {}", PieceName(r), e.id,
            before >= 0.8f ? std::format("stood {:.1f} above its surface, now {:.1f}{}", before, after, after >= 0.8f ? " (still off)" : "")
            : a_m == kGapNone ? "on its surface (no gap to measure)" : std::format("flush ({:.1f})", after));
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
        const bool spit = IsSpitRef(r);
        if (e.floor && !SettleSkip(r) && (!IsFireCentredRef(r) || spit)) {
            auto  p = r->GetPosition();
            float floor = spit ? SpitSurfaceZ(r, p, r->GetAngle().z, p.z) : FloorAt(r, p.x, p.y, p.z - BottomOffset(r), built);
            if (!std::isfinite(floor)) {
                floor = p.z - BottomOffset(r);
            }
            if (e.stage == 0) {
                const float z = floor + BottomOffset(r);
                if (!spit && std::abs(z - p.z) > 0.5f && std::abs(z - p.z) < 120.0f) {
                    p.z = z;
                    r->SetPosition(p);
                    Sync3D(r);
                }
                e.stage = 1;
                e.at = a_now + 250ms;  // its collision where it now is first
                return false;
            }
            float     gap = 0.0f;
            const int m = MeasureGap(r, floor, gap);  // stage 1: the first measure; stage 3: the check after a correction
            if (e.stage == 1) {
                e.before = m == kGapFloat ? gap : (m == kGapFlush ? 0.0f : -1.0f);
            }
            if (m == kGapFloat && gap >= 0.8f && e.tries < 3) {
                auto* b = r->GetBaseObject();
                auto& fix = g_gapFix[b->GetFormID()];
                fix = std::min(80.0f, fix + gap / std::max(0.01f, r->GetScale()));
                p.z -= gap;
                r->SetPosition(p);
                Sync3D(r);
                if (const auto fit = g_free.find(e.id); fit != g_free.end()) {
                    MoveExtras(fit->second, r);
                }
                logger::info("Settle: {} ({:08X}) stood {:.1f} above the floor ({:.0f}); set on it (its mesh bound is lowered {:.1f} from now on)", b->GetName(), e.id,
                    gap, floor, fix);
                ++e.tries;
                e.stage = 3;
                e.at = a_now + 300ms;
                return false;
            }
            SettleFinish(e, r, m, gap);
            g_flushSeen[e.id] = { static_cast<const void*>(r->Get3D()), r->GetPosition() };  // what the audit left is not audited again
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
    const bool waiting = std::ranges::any_of(g_settle, [](const SettleE& e) { return e.audit && e.stage != 2; });
    if (g_flush.n > 0 && !waiting) {
        g_flushSessionMax = std::max(g_flushSessionMax, g_flush.maxAfter);
        logger::info("Flush audit: {} piece(s) on a surface; {} stood off it (largest gap before {:.1f}, after {:.1f}{}); {} had no gap to measure; session maximum after {:.1f}",
            g_flush.n, g_flush.floated, g_flush.maxBefore, g_flush.maxAfter, g_flush.maxAfter >= 0.8f ? ", " + g_flush.worst : std::string{}, g_flush.none, g_flushSessionMax);
        g_flush = {};
    }
}
// 0.48.1: the flush audit. Every camp piece in a spot that rests on a surface (a floor spot, or a raise of at most 6 units) is
// audited whenever it is new to this session, its 3D was made again (a cell reload, a save load) or it moved (a deploy, a
// redeploy, a move, Re-snap camp): measured on its own collision, set on the surface, measured again, and logged.
bool HasCollision(RE::NiAVObject* a_o, int a_depth);  // Foundation.inl
void FlushAudit(RE::TESObjectREFR* a_r)
{
    SettleLater(a_r, true, 200ms);
    for (auto& e : g_settle) {
        if (e.id == a_r->GetFormID()) {
            e.audit = true;
            e.tries = 0;
        }
    }
}
void FlushTick(clock::time_point a_now)
{
    if (a_now < g_flushScanAt) {
        return;
    }
    g_flushScanAt = a_now + 750ms;
    auto* pl = RE::PlayerCharacter::GetSingleton();
    if (!pl || !pl->GetParentCell() || !g_pitchChecks.empty() || !g_snapQueue.empty() || g_holding) {
        return;  // the pitch sequence and the snaps place first; the audit looks at what they left
    }
    const auto pp = pl->GetPosition();
    int        budget = 6;
    auto       look = [&](RE::FormID a_id, bool a_floorSpot) {
        auto* r = budget > 0 ? Ref(a_id) : nullptr;
        if (!r || r->IsDisabled() || !r->Is3DLoaded() || SettleSkip(r) || (IsFireCentredRef(r) && !IsSpitRef(r))) {
            return;
        }
        const auto pos = r->GetPosition();
        if (std::hypot(pos.x - pp.x, pos.y - pp.y) > 6000.0f || !HasCollision(r->Get3D(), 0)) {
            return;
        }
        auto& s = g_flushSeen[a_id];
        if (s.root == static_cast<const void*>(r->Get3D()) && s.pos.GetDistance(pos) < 1.0f) {
            return;
        }
        s = { static_cast<const void*>(r->Get3D()), pos };
        --budget;
        if (std::ranges::any_of(g_settle, [&](const SettleE& e) { return e.id == a_id; })) {
            return;
        }
        const bool  built = g_free.contains(a_id) && !g_reg.contains(a_id);
        const bool  spit = IsSpitRef(r);
        const float surface = spit ? SpitSurfaceZ(r, pos, r->GetAngle().z, pos.z) : FloorAt(r, pos.x, pos.y, pos.z - BottomOffset(r), built);
        const float raise = pos.z - (surface + BottomOffset(r));
        if (std::isfinite(raise) && raise >= -8.0f && raise <= (a_floorSpot ? 14.0f : 6.0f)) {
            FlushAudit(r);
        }
    };
    for (const auto& [id, f] : g_free) {
        if (f.placed) {
            look(id, f.spot.floor);
        }
    }
    for (const auto& [id, reg] : g_reg) {
        if (!g_free.contains(id)) {
            const auto o = g_ovr.find(reg.key);
            look(id, o == g_ovr.end() || o->second.floor);
        }
    }
    if (g_flushSeen.size() > 1500) {
        g_flushSeen.clear();
    }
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
    g_flushSeen.clear();  // 0.48.1: and every piece is audited again
    CentrePitsOnFire(owner, "re-snap");
    logger::info("Layout: re-snap camp {:08X}: {} piece(s) set on the surface again", owner, n);
    return n;
}

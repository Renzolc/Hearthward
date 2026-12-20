// 0.48.2 (Renzo, 1:16-1:18 PM: "stuff needs to sit on the foundation, not sink thru it"; "first do the ground flattening, THEN the
// foundation spawns in, then everything else"). Root cause in the 0.48.1 log: the gap "measure" cast rays up from the floor and took
// the first face of the piece's collision it met. Between a bed's or a grindstone's legs that face is the underside of the frame, and
// once a piece had been lowered the rays started inside it and met its top: each measure found a new "gap" (bed 15.5, then 2.8,
// then 21.5), each was taken off the piece AND added to its type's correction, which only grew (bed 39.8, drying rack 80 = the cap),
// so every later spawn of that type went in deeper. The audit also ran 1.4 s before the foundation and campfire were reported in.
// Now: no collision "gap" is learned at all. A piece's height is the surface under it (the foundation's top, else the highest real
// ground) plus its own bottom offset (its mesh bound; a few meshes' own support level, KnownMeshZ). The audit compares each piece
// with that and corrects BOTH ways (a gap or a penetration), never to below the surface, and logs both. Nothing is placed or
// audited before the camp's surfaces are in, in order: 1 the ground's levelling (terrain edit idle), 2 the foundation (3D and
// collision), 3 everything else (SurfacesReady).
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
    float             before{ 0.0f };  // 0.48.2: its offset from the surface when first looked at (+ gap, - penetration)
};
std::vector<SettleE> g_settle;
std::uint32_t        g_settleLogs{ 0 };

bool SettleSkip(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    if (!b || IsWardDome(b) || IsFirePitBase(b) || IsChaliceBase(b)) {  // 0.53.3: the chalice stands on its altar (KnownMeshZ), not on a surface the audit finds
        return true;
    }
    return false;  // all Hearthward items sit level always (never skip tilted pieces)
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
            e.at = now + a_delay, e.expire = now + 10s, e.stage = 0, e.before = 0.0f, e.tries = 0;
            return;
        }
    }
    if (g_settle.size() < 400) {
        g_settle.push_back(SettleE{ id, now + a_delay, now + 10s, {}, a_r->GetPosition(), a_r->GetAngle(), 0, a_floor });
    }
}
// 0.53.3: a placer that set a piece somewhere on purpose (the Hunter's Totem's spot, the chalice onto its stand) drops the piece's old
// set-down pin, or the pin puts it back where it was and the two fight (the totem jumped every 2 s on uneven ground)
void SettleForget(RE::FormID a_id)
{
    std::erase_if(g_settle, [a_id](const SettleE& e) { return e.id == a_id; });
}
float GapFix(RE::TESObjectREFR*) { return 0.0f; }  // 0.48.2: nothing learned from collision rays (they over-corrected); kept for the callers
void PinStatic(RE::TESObjectREFR* a_r)
{
    if (a_r && a_r->Get3D()) {
        a_r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
    }
}
// ---- 0.48.2 the staged surfaces: 1 the ground levelled, 2 the foundation in, 3 everything else ----
struct SurfaceStage
{
    int               stage{ 0 };           // 0 unknown, 1 waiting for the ground, 2 for the foundation, 3 ready
    clock::time_point since{}, groundIdle{}, foundIn{};
    std::uint32_t     owner{ 0 };
};
SurfaceStage g_surf;
bool         FoundReadyFor(std::uint32_t a_owner, std::string& a_wait, bool a_collision);  // Foundation.inl
// the raised foundation near you (0: none standing)
std::uint32_t FoundOwnerNear(const RE::NiPoint3& a_p)
{
    for (const auto& [owner, s] : g_found) {
        if (s.up && !s.parts.empty() && std::hypot(s.center.x - a_p.x, s.center.y - a_p.y) < 6000.0f) {
            return owner;
        }
    }
    return 0;
}
bool SurfacesReady(clock::time_point a_now)
{
    auto*      pl = RE::PlayerCharacter::GetSingleton();
    const auto owner = pl ? FoundOwnerNear(pl->GetPosition()) : 0;
    const bool terrainIdle = !SkyBuild::Terrain::Busy();
    if (!terrainIdle) {
        g_surf.groundIdle = {};
    } else if (g_surf.groundIdle == clock::time_point{}) {
        g_surf.groundIdle = a_now;
    }
    std::string wait;
    const bool  found = !owner || FoundReadyFor(owner, wait, true);
    if (!found) {
        g_surf.foundIn = {};
    } else if (g_surf.foundIn == clock::time_point{}) {
        g_surf.foundIn = a_now;
    }
    const bool groundOk = terrainIdle && a_now - g_surf.groundIdle >= 750ms;
    const bool foundOk = groundOk && found && a_now - std::max(g_surf.foundIn, g_surf.groundIdle) >= 750ms;
    int stage = !groundOk ? 1 : (!foundOk ? 2 : 3);
    if (g_surf.stage == 0 || (stage < 3 && g_surf.stage == 3)) {
        g_surf.since = a_now;  // a new sequence (a load, a pitch, a levelling, a foundation laid again)
    }
    const bool timedOut = stage < 3 && a_now - g_surf.since > 25s;
    if (timedOut) {
        stage = 3;
    }
    if (stage != g_surf.stage || owner != g_surf.owner) {
        const float t = std::chrono::duration<float>(a_now - g_surf.since).count();
        if (stage == 1) {
            logger::info("Surfaces: stage 1 (the ground's levelling) started");
        } else if (stage == 2) {
            logger::info("Surfaces: stage 1 done ({:.1f} s); stage 2 (the foundation {:08X}: 3D and collision) started", t, owner);
        } else if (timedOut) {
            logger::warn("Surfaces: still waiting after 25 s (stage {}: {}); placing anyway", g_surf.stage, g_surf.stage == 1 ? "the ground's levelling" : wait);
        } else {
            logger::info("Surfaces: stage {} done ({:.1f} s after the sequence began; foundation {:08X}); stage 3: pieces placed and audited", owner ? 2 : 1, t, owner);
        }
        g_surf.stage = stage;
        g_surf.owner = owner;
    }
    return stage == 3;
}
// the flush audit's numbers (a pass ends when no audited piece is waiting). Gap: above the surface; penetration: below it.
struct FlushSeen
{
    const void*  root{ nullptr };
    RE::NiPoint3 pos{};
};
std::unordered_map<RE::FormID, FlushSeen> g_flushSeen;
std::unordered_map<RE::FormID, RE::NiPoint3> g_stairSettled;  // 0.48.2: the well's and the hitching post's settled spots (Foundation.inl)
clock::time_point                         g_flushScanAt{};
struct FlushStats
{
    int         n{ 0 }, moved{ 0 };
    float       gapBefore{ 0.0f }, penBefore{ 0.0f }, gapAfter{ 0.0f }, penAfter{ 0.0f };
    std::string worst;
};
FlushStats    g_flush;
float         g_flushSessionMax{ 0.0f };  // the largest |offset| left after a pass this session
std::uint32_t g_flushLogs{ 0 };
std::string PieceName(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    const char* n = b ? b->GetName() : nullptr;
    return n && *n ? n : std::format("{:08X}", b ? b->GetFormID() : 0u);
}
float SpitSurfaceZ(RE::TESObjectREFR* a_spit, const RE::NiPoint3& a_origin, float a_yaw, float a_nearZ);  // Pitch.inl
int   StairPieceKind(const Free& a_f);                                                                   // Foundation.inl
bool  IsStairPieceRef(RE::FormID a_id)
{
    const auto it = g_free.find(a_id);
    return it != g_free.end() && StairPieceKind(it->second) != 0;
}
// where a piece resting on a surface belongs: the surface under it plus its bottom offset (the spit: under its two feet, 0.3 in).
// Never lower than that: the clamp every correction goes through. NaN: no surface found.
float FlushTarget(RE::TESObjectREFR* a_r, bool a_built, float& a_surface)
{
    const auto p = a_r->GetPosition();
    if (IsSpitRef(a_r)) {
        a_surface = SpitSurfaceZ(a_r, p, a_r->GetAngle().z, p.z);
        return a_surface + BottomOffset(a_r) - 0.3f;
    }
    a_surface = FloorAt(a_r, p.x, p.y, p.z - BottomOffset(a_r), a_built);
    return a_surface + BottomOffset(a_r);
}
void SettleFinish(SettleE& e, RE::TESObjectREFR* r, float a_after)
{
    if (!e.audit) {
        return;
    }
    const float before = e.before;  // signed: + a gap, - a penetration
    ++g_flush.n;
    g_flush.moved += std::abs(before) >= 0.8f ? 1 : 0;
    g_flush.gapBefore = std::max(g_flush.gapBefore, before);
    g_flush.penBefore = std::max(g_flush.penBefore, -before);
    if (std::abs(a_after) > std::max(g_flush.gapAfter, g_flush.penAfter) || g_flush.worst.empty()) {
        g_flush.worst = PieceName(r);
    }
    g_flush.gapAfter = std::max(g_flush.gapAfter, a_after);
    g_flush.penAfter = std::max(g_flush.penAfter, -a_after);
    if (std::abs(before) >= 0.8f || std::abs(a_after) >= 0.8f || g_flushLogs++ < 60) {
        logger::info("Flush: {} ({:08X}) {}", PieceName(r), e.id,
            std::abs(before) < 0.8f ? std::format("flush ({:+.1f})", a_after)
                                    : std::format("{} {:.1f} {} its surface, now {:+.1f}{}", before > 0 ? "stood" : "was sunk", std::abs(before), before > 0 ? "above" : "into",
                                          a_after, std::abs(a_after) >= 0.8f ? " (still off)" : ""));
    }
}
void SettleTick(clock::time_point a_now)
{
    if (g_settle.empty()) {
        return;
    }
    const bool ready = SurfacesReady(a_now);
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
        if (e.floor && !SettleSkip(r) && (!IsFireCentredRef(r) || spit) && !IsStairPieceRef(e.id)) {
            if (!ready) {  // the ground and the foundation first
                e.at = a_now + 250ms;
                e.expire = a_now + 30s;
                return false;
            }
            auto        p = r->GetPosition();
            float       surface = 0.0f;
            const float z = FlushTarget(r, built, surface);
            if (std::isfinite(z)) {
                const float off = p.z - z;  // + a gap, - a penetration
                if (e.stage == 0) {
                    e.before = off;
                }
                auto       ang = r->GetAngle();
                const bool tilted = std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f;
                const bool moveZ = std::abs(off) > 0.5f && std::abs(off) < 200.0f;
                if ((moveZ || tilted) && e.tries < 3) {
                    if (moveZ) {
                        p.z = z;  // the target is the surface plus the piece's bottom: never under the surface
                        r->SetPosition(p);
                    }
                    if (tilted) {
                        ang.x = 0.0f;
                        ang.y = 0.0f;
                        r->SetAngle(ang);
                    }
                    Sync3D(r);
                    if (const auto fit = g_free.find(e.id); fit != g_free.end()) {
                        MoveExtras(fit->second, r);
                    }
                    ++e.tries;
                    e.stage = 1;
                    e.at = a_now + 300ms;  // checked again once its 3D is there
                    return false;
                }
                SettleFinish(e, r, off);
            }
            g_flushSeen[e.id] = { static_cast<const void*>(r->Get3D()), r->GetPosition() };  // what the audit left is not audited again
        }
        if (const auto fit = g_free.find(e.id); fit != g_free.end()) {
            MoveExtras(fit->second, r);
        }
        e.pos = r->GetPosition();
        e.ang = r->GetAngle();
        if (std::abs(e.ang.x) > 0.005f || std::abs(e.ang.y) > 0.005f) {
            e.ang.x = 0.0f;
            e.ang.y = 0.0f;
            r->SetAngle(e.ang);
            Sync3D(r);
        }
        e.stage = 2;
        e.pinUntil = a_now + 1200ms;
        return false;
    });
    const bool waiting = std::ranges::any_of(g_settle, [](const SettleE& e) { return e.audit && e.stage != 2; });
    if (g_flush.n > 0 && !waiting) {
        g_flushSessionMax = std::max({ g_flushSessionMax, g_flush.gapAfter, g_flush.penAfter });
        logger::info("Flush audit: {} piece(s) on a surface, {} moved; largest gap before {:.1f} after {:.1f}; largest penetration before {:.1f} after {:.1f}{}; session maximum after {:.1f}",
            g_flush.n, g_flush.moved, g_flush.gapBefore, g_flush.gapAfter, g_flush.penBefore, g_flush.penAfter,
            std::max(g_flush.gapAfter, g_flush.penAfter) >= 0.8f ? " (" + g_flush.worst + ")" : std::string{}, g_flushSessionMax);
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
    if (!pl || !pl->GetParentCell() || !g_pitchChecks.empty() || !g_snapQueue.empty() || g_holding || !SurfacesReady(a_now)) {
        return;  // the ground, the foundation, the pitch sequence and the snaps first; the audit looks at what they left
    }
    const auto pp = pl->GetPosition();
    int        budget = 6;
    auto       look = [&](RE::FormID a_id, bool a_floorSpot) {
        auto* r = budget > 0 ? Ref(a_id) : nullptr;
        if (!r || r->IsDisabled() || !r->Is3DLoaded() || SettleSkip(r) || (IsFireCentredRef(r) && !IsSpitRef(r)) || IsStairPieceRef(a_id)) {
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
        const auto  ang = r->GetAngle();
        const bool  tilted = std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f;
        float       surface = 0.0f;
        const float target = FlushTarget(r, g_free.contains(a_id) && !g_reg.contains(a_id), surface);
        const float off = pos.z - target;  // + a gap, - a penetration (0.48.1 sank some pieces up to 80 into the floor)
        if (tilted || (std::isfinite(off) && off >= -120.0f && off <= (a_floorSpot ? 200.0f : 6.0f))) {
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
    // 0.48.2: the same staged order as a pitch: every floor piece is audited (set on its surface, both ways) once the ground and the
    // foundation are in; raised pieces (a table top, a shelf) keep their height
    std::size_t n = 0;
    for (auto& [id, f] : g_free) {
        auto* r = f.placed && f.spot.owner == owner && !(g_holding && id == g_held.ref) ? Ref(id) : nullptr;
        if (!r || r->IsDisabled() || SettleSkip(r) || IsFireCentredRef(r) || StairPieceKind(f)) {
            continue;
        }
        float       surface = 0.0f;
        const float off = r->GetPosition().z - FlushTarget(r, !g_reg.contains(id), surface);
        if (!std::isfinite(off) || (!f.spot.floor && off > 6.0f)) {
            continue;
        }
        FlushAudit(r);
        ++n;
    }
    for (const auto& [id, reg] : g_reg) {
        auto* r = reg.owner == owner && !g_free.contains(id) ? Ref(id) : nullptr;
        const auto o = r ? g_ovr.find(reg.key) : g_ovr.end();
        if (r && !r->IsDisabled() && !SettleSkip(r) && (o == g_ovr.end() || o->second.floor)) {
            FlushAudit(r);
            ++n;
        }
    }
    g_flushSeen.clear();
    g_stairSettled.clear();  // the well and the hitching post are grounded again
    CentrePitsOnFire(owner, "re-snap");
    logger::info("Layout: re-snap camp {:08X}: {} piece(s) audited onto their surface (after the ground and the foundation)", owner, n);
    return n;
}

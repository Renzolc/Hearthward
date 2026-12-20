// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
//
// 0.45.0, included by Arrange.cpp after FoundationState.inl.
//  * Bug 1, the pitch sequence. Before 0.45.0 a pitched camp's remembered pieces came back on three clocks that knew nothing
//    of each other: PutBackRemembered 3 s after the frame appeared (while FoundTick could still be laying, raising or levelling
//    the plinth), a floor snap for floor pieces once their 3D loaded, and SlotRelayout 15 s later moving some again. Now one
//    sequence: wait until the foundation's pieces are in with their 3D and collision and the campfire stands (then 1 s more,
//    20 s at most), put the pieces back in order (structures, floors, stations and furniture, lights and decor, the stone fire
//    pit last, on the campfire), run the layout pass at once, then check every piece against its target (8 units across,
//    4 in height, its yaw) and set it again, up to 3 times. A piece still off is logged and named in one message.
//  * Bug 5, the stone fire pit. Its saved spot is now the fire's own spot, and wherever it is laid (crafted, put back after a
//    pitch, a layout pass, a campfire move) it is centred on the campfire that stands, with no distance limit.
float FoundFloorFor(RE::TESObjectREFR* a_ref, float a_x, float a_y, float a_groundZ);  // Foundation.inl
bool  FoundReadyFor(std::uint32_t a_owner, std::string& a_wait, bool a_collision);                         // Foundation.inl

bool IsFirePitRef(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    return IsFirePitBase(b);
}
// 0.47.0 (GGMA-196 #6): the cooking spit (CraftingCookingFireSpit) snaps onto the campfire as the stone fire pit does: centred on the
// fire, square to the camp, standing on the fire's floor. It is never placed by hand. FireSpitCooking.nif's bounds are
// x -129.8..123.5, y -16.0..31.2, z 0..105.2: its middle is (-3.2, 7.6) from its origin, so the origin goes that far the other way.
constexpr RE::FormID kSpitBase = 0x068ADB;
bool IsSpitRef(RE::TESObjectREFR* a_r)
{
    auto* b = a_r ? a_r->GetBaseObject() : nullptr;
    return b && b->GetFormID() == kSpitBase && !g_reg.contains(a_r->GetFormID());
}
bool IsFireCentredRef(RE::TESObjectREFR* a_r) { return IsFirePitRef(a_r) || IsSpitRef(a_r); }
// every stone fire pit and cooking spit of the camp onto the campfire that stands now; its spot becomes the fire's. 0 when no fire stands.
// 0.48.0 (GGMA-197 #4, #15): both stand on the floor the fire stands on (the fire's own height: a ray down at the fire's middle met
// its logs and stones, and the spit floated); the spit is centred over the fire whatever its turn, and its turn is the fire's
// plus the one you gave it (it turns freely round the fire's middle; square to the fire by default), so it keeps it when the
// fire moves or turns.
float FireFloorZ(RE::TESObjectREFR* a_fire, const Frame& a_fr)
{
    const auto fp = a_fire->GetPosition();
    const float own = fp.z;  // the fire's origin is its floor (a pitch lays it at the camp's ground + 0; a move sets it on the floor)
    const float ray = FoundFloorFor(a_fire, fp.x, fp.y, a_fr.center.z);
    return std::isfinite(ray) && std::abs(ray - own) > 1.0f && std::abs(ray - own) < 60.0f && ray < own ? ray : own;
}
void NoteSpitTurn(std::uint32_t a_owner, float a_rad)
{
    g_spitTurn[a_owner] = a_rad;
    logger::info("Arrange: cooking spit turned {:.0f} deg on its fire", a_rad * 180.0f / kPi);
}
float SpitYawOn(std::uint32_t a_owner, RE::TESObjectREFR* a_fire)
{
    const auto it = g_spitTurn.find(a_owner);
    return a_fire->GetAngle().z + (it != g_spitTurn.end() ? it->second : 0.0f);
}
RE::NiPoint3 SpitAt(RE::TESObjectREFR* a_fire, float a_yaw)
{
    const auto fp = a_fire->GetPosition();
    float      wx = 0.0f, wy = 0.0f;
    ToWorld(a_yaw, 3.2f, -7.6f, wx, wy);  // its middle (-3.2, 7.6 from its origin) over the fire's middle
    return { fp.x + wx, fp.y + wy, fp.z };
}
// 0.48.1 (GGMA-198 #2): the cooking spit's feet land on the surface under THEM (the platform's top, else the ground there), not
// on the height of the fire's origin: the lower of the surfaces under its two ends, so a foot on a slope never hangs. NaN: none found.
float SpitSurfaceZ(RE::TESObjectREFR* a_spit, const RE::NiPoint3& a_origin, float a_yaw, float a_nearZ)
{
    float lo = std::numeric_limits<float>::infinity();
    for (const float lx : { -122.0f, 116.0f }) {  // FireSpitCooking.nif's legs: its two ends (x -129.8..123.5), y about 7.6
        float wx = 0.0f, wy = 0.0f;
        ToWorld(a_yaw, lx, 7.6f, wx, wy);
        const float z = FoundFloorFor(a_spit, a_origin.x + wx, a_origin.y + wy, a_nearZ);
        if (std::isfinite(z) && std::abs(z - a_nearZ) < 60.0f) {
            lo = std::min(lo, z);
        }
    }
    return std::isfinite(lo) ? lo : std::numeric_limits<float>::quiet_NaN();
}
// the height the spit's origin takes over this fire: its feet a hair into the surface (0.3), never above the fire's own floor
float SpitOriginZ(RE::TESObjectREFR* a_spit, RE::TESObjectREFR* a_fire, const Frame& a_fr, const RE::NiPoint3& a_at, float a_yaw)
{
    const float floorZ = FireFloorZ(a_fire, a_fr);
    const float sz = SpitSurfaceZ(a_spit, a_at, a_yaw, floorZ);
    return (std::isfinite(sz) ? std::min(floorZ, sz) : floorZ) + BottomOffset(a_spit) - 0.3f;
}
std::size_t CentrePitsOnFire(std::uint32_t a_owner, const char* a_why)
{
    auto* fireRef = a_owner == OwnerId('C', "4") ? Bundles::CampfireRef() : nullptr;
    if (!fireRef) {
        return 0;
    }
    const auto fit = g_frames.find(a_owner);
    if (fit == g_frames.end()) {
        return 0;
    }
    const auto  fire = fireRef->GetPosition();
    const float floorZ = FireFloorZ(fireRef, fit->second);
    std::size_t n = 0;
    for (auto& [id, f] : g_free) {
        auto* r = f.placed && f.spot.owner == a_owner && !(g_holding && id == g_held.ref) ? Ref(id) : nullptr;
        if (!r || r->IsDeleted() || !IsFireCentredRef(r)) {
            continue;
        }
        const bool  spit = IsSpitRef(r);
        const float yaw = spit ? SpitYawOn(a_owner, fireRef) : r->GetAngle().z;
        RE::NiPoint3 at = spit ? SpitAt(fireRef, yaw) : RE::NiPoint3{ fire.x, fire.y, 0.0f };
        const auto  rp = r->GetPosition();
        auto        ang = r->GetAngle();
        at.z = spit ? SpitOriginZ(r, fireRef, fit->second, at, yaw) : floorZ + BottomOffset(r);
        const bool tilted = std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f;
        const bool turn = spit && std::abs(std::remainder(ang.z - yaw, 2.0f * kPi)) > 0.01f;
        if (std::hypot(rp.x - at.x, rp.y - at.y) >= 1.0f || std::abs(rp.z - at.z) >= 1.0f || turn || tilted) {
            r->SetPosition(at);
            if (spit || tilted) {
                ang.x = ang.y = 0.0f;
                if (spit) {
                    ang.z = yaw;
                }
                r->SetAngle(ang);
            }
            if (r->Get3D()) {
                r->SetMotionType(RE::hkpMotion::MotionType::kKeyframed, true);
            }
            Sync3D(r);
            MoveExtras(f, r);
            Changed(r);
            ++n;
            logger::info("{}: {:08X} centred on the campfire at ({:.0f},{:.0f},{:.0f}), yaw {:.0f} ({}; it was {:.0f} units away)", spit ? "Cooking spit" : "Fire pit", id, at.x,
                at.y, at.z, yaw * 180.0f / kPi, a_why, std::hypot(rp.x - at.x, rp.y - at.y));
        }
        f.spot = SpotOf(r, a_owner, true);  // its own spot is the fire's: a pack-up stashes it there, a pitch puts it back there
    }
    return n;
}
// 0.48.0: each frame while you hold the campfire (what it carries comes along) or the cooking spit (it stays centred over the fire
// and only turns: the wheel or your own turn)
void FireCarryFollow(RE::TESObjectREFR* a_fire);  // Foundation.inl
bool FireHeld();
void HeldCarry()
{
    auto* r = g_holding ? Ref(g_held.ref) : nullptr;
    if (!r) {
        return;
    }
    if (FireHeld()) {
        FireCarryFollow(r);
        return;
    }
    if (!IsSpitRef(r)) {
        return;
    }
    const auto it = g_free.find(g_held.ref);
    auto*      fire = it != g_free.end() && it->second.spot.owner == OwnerId('C', "4") ? Bundles::CampfireRef() : nullptr;
    const auto fit = g_frames.find(OwnerId('C', "4"));
    if (!fire || fit == g_frames.end()) {
        return;
    }
    auto ang = r->GetAngle();
    ang.x = ang.y = 0.0f;
    auto at = SpitAt(fire, ang.z);
    at.z = SpitOriginZ(r, fire, fit->second, at, ang.z);
    r->SetPosition(at);
    r->SetAngle(ang);
    Sync3D(r);
    MoveExtras(it->second, r);
}

// ---- the pitch sequence ----
// order in which put-back pieces are laid: structures (tents, halls, walls, the style pieces), floors, stations and furniture,
// lights and decor, the stone fire pit last (it is centred on the campfire)
int PitchRank(const Stashed& a_s)
{
    if (!IsCat(a_s.piece)) {
        return 0;  // a style piece (a whole building)
    }
    const auto& p = Catalog::kPieces[a_s.piece];
    if (p.id == kFirePitBase || p.id == kSpitBase) {
        return 5;
    }
    const std::string_view cat = Catalog::kCats[p.cat].name;
    if (cat.starts_with("Tents") || cat.starts_with("Halls") || cat.starts_with("Palisade") || cat.starts_with("Walls") || cat.starts_with("Towers") ||
        cat.starts_with("Keep") || cat.starts_with("Foundations")) {
        return 0;
    }
    if (cat.starts_with("Floors")) {
        return 1;
    }
    if (cat.starts_with("Crafting") || cat.starts_with("Furniture") || cat.starts_with("Camp basics")) {
        return 2;
    }
    return 3;  // lights, decor, the ward and the lair heart
}
struct PitchCheck
{
    RE::FormID        id{ 0 };
    clock::time_point next{};
    int               tries{ 0 };
};
std::vector<PitchCheck>  g_pitchChecks;
std::vector<std::string> g_pitchOff;   // pieces still off after 3 tries (named once when the checks are done)
std::size_t              g_pitchFixed{ 0 };
clock::time_point        g_pitchStart{}, g_pitchReadyAt{};
clock::time_point        g_pitAfterFireAt{};  // a campfire move: centre the pit again once the relaid fire stands
// 0.47.0 (GGMA-196 #3): a second settle pass 10 s later, after the camp's ground has been levelled (the levelling lands after the
// first checks, and a piece checked before it was left standing on the old ground height)
void PitchCheckQueue(RE::FormID a_id)
{
    g_pitchChecks.push_back({ a_id, clock::now() + 1500ms, 0 });
    g_pitchChecks.push_back({ a_id, clock::now() + 10s, 0 });
}
// where a put-back piece should stand: its spot in the camp's frame now (the frame may have risen with the foundation)
bool StairPieceTarget(RE::TESObjectREFR* a_r, const Free& a_f, RE::NiPoint3& a_at, float& a_yaw);  // 0.48.0 Foundation.inl
bool PitchTarget(RE::TESObjectREFR* a_r, const Free& a_f, RE::NiPoint3& a_at, float& a_yaw)
{
    if (StairPieceTarget(a_r, a_f, a_at, a_yaw)) {
        return true;  // 0.48.0 (GGMA-197 #12, #13): the well and the hitching post at the stairs' foot
    }
    const auto fit = g_frames.find(a_f.spot.owner);
    if (fit == g_frames.end()) {
        return false;
    }
    const auto& fr = fit->second;
    float       wx = 0.0f, wy = 0.0f;
    ToWorld(fr.heading, a_f.spot.x, a_f.spot.y, wx, wy);
    a_at = { fr.center.x + wx, fr.center.y + wy, fr.center.z + a_f.spot.z };
    const bool built = g_free.contains(a_r->GetFormID()) && !g_reg.contains(a_r->GetFormID());
    if (a_f.spot.floor) {  // on the floor: the same floor the snap finds (the foundation's top, else the ground; not other camp pieces)
        a_at.z = FloorAt(a_r, a_at.x, a_at.y, a_r->GetPosition().z - BottomOffset(a_r), built) + BottomOffset(a_r);
    } else if (const auto so = g_slotOf.find(a_r->GetFormID()); built && so != g_slotOf.end()) {
        // 0.47.0 (GGMA-196 #3): a crafted piece in a spot is never left floating after a redeploy: its height is the floor under it
        // now (the ground there may have been levelled lower than where it was packed up) plus the raise you gave it (the layout's
        // saved offset; 0 when you never raised it), not the frame's old height plus the old offset
        const auto* rel = g_layout.Find(a_f.spot.owner, so->second.first, so->second.second);
        const float raise = rel ? std::max(0.0f, rel->z) : 0.0f;
        const float floor = FoundFloorFor(a_r, a_at.x, a_at.y, fr.center.z);  // the foundation's top, else the ground under it
        if (std::isfinite(floor)) {
            a_at.z = floor + raise + BottomOffset(a_r);
        }
    }
    a_yaw = fr.heading + a_f.spot.yaw;
    return true;
}
void PitchCheckTick(clock::time_point a_now)
{
    if (g_pitchChecks.empty()) {
        return;
    }
    std::erase_if(g_pitchChecks, [&](PitchCheck& c) {
        if (a_now < c.next) {
            return false;
        }
        auto* r = Ref(c.id);
        const auto fit = g_free.find(c.id);
        if (!r || r->IsDeleted() || fit == g_free.end() || (g_holding && c.id == g_held.ref)) {
            return true;  // gone, or you picked it up
        }
        if (!r->Is3DLoaded() && c.tries == 0 && a_now - g_pitchStart < 30s) {
            c.next = a_now + 1s;
            return false;  // its 3D first
        }
        auto&        f = fit->second;
        RE::NiPoint3 at;
        float        yaw = 0.0f;
        if (IsFireCentredRef(r)) {
            CentrePitsOnFire(f.spot.owner, "pitch check");
            return true;
        }
        if (!PitchTarget(r, f, at, yaw)) {
            return true;
        }
        const auto  pos = r->GetPosition();
        auto        ang = r->GetAngle();
        const float dxy = std::hypot(pos.x - at.x, pos.y - at.y), dz = std::abs(pos.z - at.z);
        const float dyaw = std::abs(std::remainder(ang.z - yaw, 2.0f * kPi));
        const bool  tilted = std::abs(ang.x) > 0.005f || std::abs(ang.y) > 0.005f;
        if (dxy <= 8.0f && dz <= 4.0f && dyaw <= 0.035f && !tilted) {
            return true;  // where it belongs
        }
        if (c.tries >= 3) {
            const auto label = std::string(LabelOf(f.piece, f.form));
            logger::warn("Pitch check: {} ({:08X}) still off after 3 tries: {:.0f} across, {:.0f} in height, {:.1f} deg (target {:.0f},{:.0f},{:.0f})", label, c.id, dxy, dz,
                dyaw * 180.0f / kPi, at.x, at.y, at.z);
            g_pitchOff.push_back(label);
            return true;
        }
        ++c.tries;
        ++g_pitchFixed;
        logger::info("Pitch check: {} ({:08X}) was {:.0f} across, {:.0f} in height, {:.1f} deg off; set again (try {})", LabelOf(f.piece, f.form), c.id, dxy, dz,
            dyaw * 180.0f / kPi, c.tries);
        r->SetPosition(at);
        ang.x = 0.0f;
        ang.y = 0.0f;
        ang.z = yaw;
        r->SetAngle(ang);
        Sync3D(r);
        MoveExtras(f, r);
        Changed(r);
        c.next = a_now + 1500ms;
        return false;
    });
    if (g_pitchChecks.empty()) {
        logger::info("Pitch check: done; {} correction(s), {} piece(s) still off", g_pitchFixed, g_pitchOff.size());
        if (!g_pitchOff.empty()) {
            std::string names;
            for (std::size_t i = 0; i < g_pitchOff.size() && i < 6; ++i) {
                names += (i ? ", " : "") + g_pitchOff[i];
            }
            if (g_pitchOff.size() > 6) {
                names += std::format(" and {} more", g_pitchOff.size() - 6);
            }
            Notify(std::format("Some camp pieces did not settle in their spots: {}. Use the move key to set them down.", names));
        }
        g_pitchOff.clear();
        g_pitchFixed = 0;
    }
}
// true once the camp can take its pieces: the foundation in (3D and collision) and the campfire standing, then 1 s more.
// After 20 s it goes ahead anyway (logged), so a camp never waits forever.
bool SurfacesReady(clock::time_point a_now);  // 0.48.2 Settle.inl
bool PitchReady(clock::time_point a_now)
{
    if (!SurfacesReady(a_now)) {  // 0.48.2: stage 1 the ground's levelling, stage 2 the foundation, then the pieces
        g_pitchReadyAt = {};
        return a_now - g_pitchStart > 30s;
    }
    std::string wait;
    RE::NiPoint3 fire;
    // collision is waited for 8 s; a foundation piece whose 3D is in but shows no Havok body by then is taken as it is
    const bool  found = FoundReadyFor(OwnerId('C', "4"), wait, a_now - g_pitchStart < 8s);
    const bool  lit = Bundles::CampfireAt(fire);
    if (!lit) {
        wait = wait.empty() ? "the campfire" : wait + " and the campfire";
    }
    if (found && lit) {
        if (g_pitchReadyAt == clock::time_point{}) {
            g_pitchReadyAt = a_now;
        }
        if (a_now - g_pitchReadyAt >= 1s) {
            logger::info("Pitch: the foundation and the campfire are in ({:.1f} s after the pitch); putting the pieces back", std::chrono::duration<float>(a_now - g_pitchStart).count());
            return true;
        }
        return false;
    }
    g_pitchReadyAt = {};
    if (a_now - g_pitchStart > 20s) {
        logger::warn("Pitch: still waiting for {} after 20 s; putting the pieces back anyway", wait);
        return true;
    }
    return false;
}

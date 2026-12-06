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

// 0.32.0 live placement, Fallout 4 workshop style. Included inside HW::Arrange's anonymous namespace (Arrange.cpp),
// after the keyboard poll. The held piece follows the crosshair every frame (PlayerCharacter::Update, main thread): a
// havok ray from the camera finds the surface you look at (land, a rock top, another piece), the piece rests on it,
// small props lean with it, and the fit (overlap, people, slope, water, reach) tints it green or red. The wheel turns
// it (Shift: fine), Ctrl+wheel pushes and pulls, Alt+wheel raises and lowers; a click or G sets it down only where it
// fits; Backspace or Esc puts it back. The input dispatch hook sees the wheel and the mouse buttons before any other
// mod's input sink (Hotkey Central takes the keyboard first) and keeps attack, block, zoom, activate, shout, sneak and
// sprint from reaching the game only while a piece is held.
//
// 0.32.1 (Fallout 4 workshop, rebuilt from how the workshop behaves in play; no Fallout 4 code): the piece is held by
// its middle on the crosshair at a fixed distance from the camera, glides there smoothly at any frame rate, drops onto
// the surface under it when close, snaps flush and square to a nearby piece's edge, glows green or red (an effect
// shader on the piece itself), and E sets it down, Tab puts it back. Its 3D and havok body now move with it every frame:
// SetPosition alone only moved the stored position, which is why nothing moved on screen before.

struct LiveState
{
    bool              snap{ false };
    bool              align{ true };
    std::vector<std::pair<RE::NiPointer<RE::NiAVObject>, RE::COL_LAYER>> layers;  // collision switched off while held, restored in this order
    LivePlace::Fit    fit{ LivePlace::Fit::kOk };
    std::string       fitWhy;
    bool              fitKnown{ false };
    int               tint{ -1 };  // -1 none, 0 red, 1 green
    clock::time_point toldAt{};
    LivePlace::Fit    told{ LivePlace::Fit::kOk };
    // the last frame's lean, for the sign calibration
    bool              leaned{ false };
    float             leanYaw{ 0 };
    PlacementMath::Local leanWant{};
    std::uint32_t     frames{ 0 };
    // 0.32.1: the glide (where it is drawn now, where it is headed), the shader-less tint, the diagnostics
    bool              shown{ false };
    RE::NiPoint3      cur{}, want{};
    float             curYaw{ 0 }, curTx{ 0 }, curTy{ 0 };
    float             wantYaw{ 0 }, wantTx{ 0 }, wantTy{ 0 };
    clock::time_point last{}, diagAt{};
    bool              tinted{ false };
    bool              rests{ true };  // 0.32.2: standing on the surface under it this frame (not floating)
};
LiveState g_live;
struct TiltSign
{
    float x{ 1 }, y{ 1 };
    bool  xKnown{ false }, yKnown{ false };
};
TiltSign g_tiltSign;
bool         g_testAim{ false };  // test mode: aim from g_testEye along g_testDir instead of the camera
RE::NiPoint3 g_testEye{}, g_testDir{};

enum class Act : std::uint8_t
{
    kConfirm,
    kCancel,
    kWheelUp,
    kWheelDown,
    // 0.35.0 the workshop (Workshop.inl)
    kWsEnter,
    kWsExit,
    kWsLeft,
    kWsRight,
    kWsUp,
    kWsDown,
    kWsSelect,
    kWsBack,
    kWsStore,
    kWsScrap,
    kWsTransfer,
    kWsNearer,
    kWsFarther
};
std::mutex                 g_actLock;
std::vector<Act>           g_acts;
std::atomic<bool>          g_hookOn{ false };
std::atomic<std::uint32_t> g_hookKeys{ 0 }, g_hookEaten{ 0 };

bool Down(int a_vk)
{
    const auto& api = Api();
    return api.state && (api.state(a_vk) & 0x8000) != 0;
}

float Comp(const RE::hkVector4& a_v, int a_i)
{
    float f[4];
    std::memcpy(f, &a_v.quad, sizeof f);
    return f[a_i];
}

struct RayHit
{
    float              t{ 0 };
    RE::NiPoint3       p{};
    RE::NiPoint3       n{ 0, 0, 1 };
    RE::TESObjectREFR* ref{ nullptr };
};
// a havok ray; skips the held piece and its extras and every actor (the player, NPCs, horses)
bool CastRay(RE::TESObjectCELL* a_cell, const RE::NiPoint3& a_from, const RE::NiPoint3& a_to, const std::array<RE::FormID, 3>& a_skip, RayHit& a_out)
{
    auto* world = a_cell ? a_cell->GetbhkWorld() : nullptr;
    if (!world) {
        return false;
    }
    const float sc = RE::bhkWorld::GetWorldScale();
    RE::NiPoint3 d = a_to - a_from;
    const float  len = d.Length();
    if (len < 1.0f) {
        return false;
    }
    d = d / len;
    RE::NiPoint3 a = a_from;
    for (int tries = 0; tries < 8; ++tries) {
        RE::bhkPickData pick;
        pick.rayInput.from = RE::hkVector4(a.x * sc, a.y * sc, a.z * sc, 0.0f);
        pick.rayInput.to = RE::hkVector4(a_to.x * sc, a_to.y * sc, a_to.z * sc, 0.0f);
        pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
        {
            RE::BSReadLockGuard lock(world->worldLock);
            world->PickObject(pick);
        }
        if (!pick.rayOutput.HasHit()) {
            return false;
        }
        const RE::NiPoint3 p = a + (a_to - a) * pick.rayOutput.hitFraction;
        auto*              hitRef = pick.rayOutput.rootCollidable ? RE::TESHavokUtilities::FindCollidableRef(*pick.rayOutput.rootCollidable) : nullptr;
        if (hitRef && (std::ranges::find(a_skip, hitRef->GetFormID()) != a_skip.end() || hitRef->As<RE::Actor>())) {
            a = p + d * 2.0f;
            if ((a - a_from).Length() >= len) {
                return false;
            }
            continue;
        }
        RE::NiPoint3 n{ Comp(pick.rayOutput.normal, 0), Comp(pick.rayOutput.normal, 1), Comp(pick.rayOutput.normal, 2) };
        const float  nl = n.Length();
        n = nl > 1e-3f ? n / nl : RE::NiPoint3{ 0, 0, 1 };
        if (n.x * d.x + n.y * d.y + n.z * d.z > 0.0f) {
            n = n * -1.0f;  // facing the ray
        }
        a_out.p = p;
        a_out.t = (p - a_from).Length();
        a_out.n = n;
        a_out.ref = hitRef;
        return true;
    }
    return false;
}

// where the crosshair looks from and along: the camera (first or third person), else the player's own view
void ViewRay(RE::PlayerCharacter* a_player, RE::NiPoint3& a_eye, RE::NiPoint3& a_dir)
{
    if (g_testAim) {
        a_eye = g_testEye;
        a_dir = g_testDir;
        return;
    }
    const float az = a_player->GetAngleZ(), ax = a_player->GetAngleX();
    a_dir = { std::sin(az) * std::cos(ax), std::cos(az) * std::cos(ax), -std::sin(ax) };
    a_eye = a_player->GetPosition();
    a_eye.z += 120.0f;
    auto* cam = RE::PlayerCamera::GetSingleton();
    if (cam && cam->cameraRoot) {
        const auto&        m = cam->cameraRoot->world.rotate;
        const RE::NiPoint3 f{ m.entry[0][1], m.entry[1][1], m.entry[2][1] };  // the camera node looks along its own +y
        const float        fl = f.Length();
        if (std::isfinite(fl) && fl > 0.5f && fl < 1.5f) {
            a_dir = f / fl;
            a_eye = cam->cameraRoot->world.translate;
        }
    }
}

LivePlace::Box BoxAt(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, float a_yaw)
{
    LivePlace::Box b;
    auto*          base = a_ref->GetBaseObject();
    auto*          bo = base ? base->As<RE::TESBoundObject>() : nullptr;
    const float    s = a_ref->GetScale();
    b.x = a_pos.x, b.y = a_pos.y, b.yaw = a_yaw;
    if (bo) {
        const auto& bd = bo->boundData;
        b.minX = bd.boundMin.x * s, b.maxX = bd.boundMax.x * s, b.minY = bd.boundMin.y * s, b.maxY = bd.boundMax.y * s;
        b.zLo = a_pos.z + bd.boundMin.z * s, b.zHi = a_pos.z + bd.boundMax.z * s;
    } else {
        b.zLo = b.zHi = a_pos.z;
    }
    return b;
}
float HalfWidth(RE::TESObjectREFR* a_ref)
{
    const auto b = BoxAt(a_ref, {}, 0.0f);
    return std::max({ std::abs(b.minX), b.maxX, std::abs(b.minY), b.maxY });
}
// small props lean with the surface; furniture, containers, crafting stations, doors and big pieces stay upright
bool Leans(RE::TESObjectREFR* a_ref)
{
    auto* base = a_ref->GetBaseObject();
    if (!base || !Settings::Get().arrangeAlign) {
        return false;
    }
    using FT = RE::FormType;
    const auto t = base->GetFormType();
    if (t == FT::Furniture || t == FT::Container || t == FT::Door || t == FT::Activator || t == FT::NPC || t == FT::Light) {
        return false;
    }
    return HalfWidth(a_ref) <= Settings::Get().arrangeAlignSize;
}
std::array<RE::FormID, 3> SkipOf(RE::FormID a_ref)
{
    std::array<RE::FormID, 3> s{ a_ref, 0, 0 };
    if (const auto it = g_free.find(a_ref); it != g_free.end()) {
        s[1] = it->second.extras[0], s[2] = it->second.extras[1];
    }
    return s;
}

// is the held piece at a_pos (yaw a_yaw) somewhere it may be set down?
const Sites::BuildArea* AreaFor();  // Workshop.inl (0.35.0)
LivePlace::Fit CheckFit(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, float a_yaw, bool a_surface, float a_slopeDeg, std::string& a_why)
{
    using namespace LivePlace;
    const auto& st = Settings::Get();
    FitInput    in;
    in.surface = a_surface;
    in.slopeDeg = a_slopeDeg;
    in.maxSlopeDeg = st.arrangeMaxSlope;
    in.raised = g_held.raise >= 1.0f;
    in.free = st.arrangeFreePlace;  // 0.32.2: place anywhere, only reach counts
    const float maxDist = st.arrangeMaxMeters * Settings::kUnitsPerMeter;
    if (const auto it = g_reg.find(a_ref->GetFormID()); it != g_reg.end()) {
        in.inReach = std::hypot(a_pos.x - it->second.center.x, a_pos.y - it->second.center.y) <= ReachOf(it->second.owner, maxDist);
    } else if (g_free.contains(a_ref->GetFormID())) {
        in.inReach = NearestOwner(a_pos, maxDist) != 0;
    }
    a_why.clear();
    if (const auto* ar = in.inReach ? AreaFor() : nullptr; ar && std::hypot(a_pos.x - ar->center.x, a_pos.y - ar->center.y) > ar->radius) {
        in.inReach = false;  // 0.35.0: never outside the build circle
        a_why = std::format("outside the build circle, {:.0f} m", ar->radius / Settings::kUnitsPerMeter);
    }
    const auto held = BoxAt(a_ref, a_pos, a_yaw);
    in.bottomZ = held.zLo;
    if (auto* cell = a_ref->GetParentCell()) {
        float wh = 0.0f;
        if (cell->GetWaterHeight(a_pos, wh) && wh > -1.0e6f && wh < 1.0e6f) {
            in.hasWater = true;
            in.waterZ = wh;
        }
    }
    if (in.free || !in.inReach) {
        return Judge(in);
    }
    a_why.clear();
    // people: the player and every actor loaded near it
    const auto person = [&](RE::Actor* a_actor) {
        if (!a_actor || a_actor->IsDisabled() || in.actor) {
            return;
        }
        const auto p = a_actor->GetPosition();
        if (std::hypot(p.x - a_pos.x, p.y - a_pos.y) < 500.0f && ActorInside(held, p.x, p.y, p.z)) {
            in.actor = true;
            a_why = a_actor->GetDisplayFullName();
        }
    };
    person(RE::PlayerCharacter::GetSingleton());
    if (auto* pl = RE::ProcessLists::GetSingleton()) {
        for (auto& h : pl->highActorHandles) {
            if (auto a = h.get()) {
                person(a.get());
            }
        }
    }
    // the other pieces of camps, sites and bases (layout pieces and built ones)
    const auto skip = SkipOf(a_ref->GetFormID());
    const auto test = [&](RE::FormID a_id) {
        if (in.overlap || std::ranges::find(skip, a_id) != skip.end()) {
            return;
        }
        auto* r = Ref(a_id);
        if (!r || r->IsDisabled() || !r->Is3DLoaded()) {
            return;
        }
        const auto p = r->GetPosition();
        if (std::hypot(p.x - a_pos.x, p.y - a_pos.y) > 700.0f) {
            return;
        }
        if (Blocks(held, BoxAt(r, p, r->GetAngle().z))) {
            in.overlap = true;
            if (!in.actor) {
                auto* b = r->GetBaseObject();
                a_why = b && *b->GetName() ? b->GetName() : std::format("{:08X}", a_id);
            }
        }
    };
    for (const auto& kv : g_reg) {
        test(kv.first);
    }
    for (const auto& kv : g_free) {
        test(kv.first);
    }
    return Judge(in);
}

// 0.32.1: the fit shows on the piece itself, as in Fallout 4: an edge glow (a vanilla Skyrim.esm effect shader, green
// when it fits, red when it does not). Without the shaders (iArrangeShaderOk/Bad = 0, or not found) the scene graph tint
// of 0.32.0 is used instead.
RE::TESEffectShader* FitShader(int a_state)
{
    const int id = a_state == 1 ? Settings::Get().arrangeShaderOk : Settings::Get().arrangeShaderBad;
    auto*     dh = RE::TESDataHandler::GetSingleton();
    if (id <= 0 || !dh) {
        return nullptr;
    }
    return dh->LookupForm<RE::TESEffectShader>(static_cast<RE::FormID>(id), "Skyrim.esm");
}
void StopShader(RE::TESObjectREFR* a_ref, RE::TESEffectShader* a_shader)
{
    auto* pl = RE::ProcessLists::GetSingleton();
    if (!pl || !a_ref || !a_shader) {
        return;
    }
    pl->ForEachShaderEffect([&](RE::ShaderReferenceEffect* a_e) {
        if (a_e && a_e->effectData == a_shader && a_e->target.get().get() == a_ref) {
            a_e->finished = true;
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
}
void Tint(RE::TESObjectREFR* a_ref, int a_state)
{
    if (!a_ref || g_live.tint == a_state) {
        return;
    }
    auto* root = a_ref->Get3D();
    if (!root) {
        return;
    }
    const int was = g_live.tint;
    g_live.tint = a_state;
    for (const int s : { 0, 1 }) {  // the other glow off
        if (s != a_state && (was == s || was == 99)) {
            StopShader(a_ref, FitShader(s));
        }
    }
    auto* sh = a_state == 0 || a_state == 1 ? FitShader(a_state) : nullptr;
    if (sh) {
        a_ref->ApplyEffectShader(sh, -1.0f);
        if (g_live.tinted) {
            root->TintScenegraph(RE::NiColorA{ 0.0f, 0.0f, 0.0f, 0.0f });
            g_live.tinted = false;
        }
        return;
    }
    if (a_state == 1) {
        root->TintScenegraph(RE::NiColorA{ 0.15f, 0.95f, 0.25f, 0.45f });
        g_live.tinted = true;
    } else if (a_state == 0) {
        root->TintScenegraph(RE::NiColorA{ 1.0f, 0.12f, 0.1f, 0.6f });
        g_live.tinted = true;
    } else if (g_live.tinted) {
        root->TintScenegraph(RE::NiColorA{ 0.0f, 0.0f, 0.0f, 0.0f });  // no colour, no strength: the plain piece again
        g_live.tinted = false;
    }
}

// a piece picked up: no collision while it moves (it must not shove you, NPCs or loose items), the lean and snap state
// reset. Every collision node of its 3D goes to the non-collidable layer; the set-down puts each back on its own layer.
// 0.32.1: the hold distance is the camera's distance to the piece as it was picked up (Fallout 4: it stays where it was
// on the crosshair), 120 to 450 units.
void BeginLive(RE::TESObjectREFR* a_ref)
{
    g_live = {};
    g_live.align = Settings::Get().arrangeAlign;
    if (auto* pc = RE::PlayerCharacter::GetSingleton(); pc && !g_testAim) {
        RE::NiPoint3 eye, dir;
        ViewRay(pc, eye, dir);
        g_held.dist = std::clamp(eye.GetDistance(a_ref->GetPosition()), 120.0f, 450.0f);
    }
    auto* root = Settings::Get().arrangeNoCollision ? a_ref->Get3D() : nullptr;
    if (!root) {
        return;
    }
    RE::BSVisit::TraverseScenegraphObjects(root, [](RE::NiAVObject* a_o) {
        if (a_o && a_o->collisionObject) {
            const auto l = a_o->GetCollisionLayer();
            if (l != RE::COL_LAYER::kUnidentified && l != RE::COL_LAYER::kNonCollidable && g_live.layers.size() < 64) {
                g_live.layers.emplace_back(RE::NiPointer<RE::NiAVObject>(a_o), l);
            }
        }
        return RE::BSVisit::BSVisitControl::kContinue;
    });
    for (auto& [o, l] : g_live.layers) {
        o->SetCollisionLayer(RE::COL_LAYER::kNonCollidable);
    }
}
std::size_t LiveCollisionNodes() { return g_live.layers.size(); }
bool CollisionOff()
{
    if (g_live.layers.empty()) {
        return false;
    }
    for (auto& [o, l] : g_live.layers) {
        if (o->GetCollisionLayer() != RE::COL_LAYER::kNonCollidable) {
            return false;
        }
    }
    return true;
}
// the held piece is let go (set down, put back, stored, saved): glow off, collision back, its havok body moved to where
// it now stands
void Release()
{
    auto* r = Ref(g_held.ref);
    if (r && !r->IsDisabled()) {
        if (g_live.tint != -1) {
            g_live.tint = 99;
            Tint(r, -1);
        }
    }
    for (auto& [o, l] : g_live.layers) {  // parents first: a parent's layer change may reach its children, which then get their own back
        if (o) {
            o->SetCollisionLayer(l);
        }
    }
    if (r && !r->IsDisabled()) {
        Sync3D(r);
    }
    g_live = {};
    g_held = {};
    g_holding = false;
}

void SayFit(bool a_force)
{
    const auto now = clock::now();
    if (g_live.fit == LivePlace::Fit::kOk) {
        g_live.told = g_live.fit;
        return;
    }
    if (!a_force && g_live.told == g_live.fit && now - g_live.toldAt < 4s) {
        return;
    }
    if (!a_force && now - g_live.toldAt < 1500ms) {
        return;
    }
    g_live.told = g_live.fit;
    g_live.toldAt = now;
    Notify(std::format("Can't set it down here: {}{}.", LivePlace::FitText(g_live.fit), g_live.fitWhy.empty() ? "" : " (" + g_live.fitWhy + ")"));
}

// the frame snap is measured in: the piece's own site, else the nearest camp, site or base, else the world
bool SnapFrame(RE::FormID a_ref, const RE::NiPoint3& a_at, RE::NiPoint3& a_c, float& a_h)
{
    if (const auto it = g_reg.find(a_ref); it != g_reg.end()) {
        a_c = it->second.center, a_h = it->second.heading;
        return true;
    }
    if (const auto o = NearestOwner(a_at, 6000.0f)) {
        a_c = g_frames[o].center, a_h = g_frames[o].heading;
        return true;
    }
    return false;
}

// the centre of the piece's bounds above its origin (the crosshair holds the piece by its middle, as in Fallout 4)
float MidOffset(RE::TESObjectREFR* a_ref)
{
    auto* base = a_ref->GetBaseObject();
    auto* bo = base ? base->As<RE::TESBoundObject>() : nullptr;
    return bo ? 0.5f * static_cast<float>(bo->boundData.boundMin.z + bo->boundData.boundMax.z) * a_ref->GetScale() : 0.0f;
}

// another camp piece's edge within reach: the held piece slides flush and squares up (the closest snap wins)
bool EdgeSnapNear(RE::TESObjectREFR* a_r, RE::NiPoint3& a_pos, float& a_yaw)
{
    const auto& st = Settings::Get();
    const auto  skip = SkipOf(a_r->GetFormID());
    const auto  me = BoxAt(a_r, a_pos, a_yaw);
    LivePlace::EdgeFit best;
    const auto  test = [&](RE::FormID a_id) {
        if (std::ranges::find(skip, a_id) != skip.end()) {
            return;
        }
        auto* o = Ref(a_id);
        if (!o || o->IsDisabled() || !o->Is3DLoaded()) {
            return;
        }
        const auto p = o->GetPosition();
        if (std::hypot(p.x - a_pos.x, p.y - a_pos.y) > 500.0f) {
            return;
        }
        const auto ob = BoxAt(o, p, o->GetAngle().z);
        if (std::abs(ob.zLo - me.zLo) > 40.0f || ob.zHi - ob.zLo < 10.0f) {
            return;  // a different level (stacked, or on a rock), or a rug
        }
        const auto e = LivePlace::EdgeSnap(me, ob, st.arrangeEdgeGap, st.arrangeEdgeTol);
        if (e.ok && (!best.ok || e.shift < best.shift)) {
            best = e;
        }
    };
    for (const auto& kv : g_reg) {
        test(kv.first);
    }
    for (const auto& kv : g_free) {
        test(kv.first);
    }
    if (!best.ok) {
        return false;
    }
    a_pos.x = best.x, a_pos.y = best.y, a_yaw = best.yaw;
    return true;
}

// one frame of a held piece (0.32.1: Fallout 4 workshop). The piece is held by its middle on the crosshair, at the hold
// distance from the camera; a surface the crosshair meets closer than that takes it (a wall pushes it back toward you).
// When its bottom comes within fArrangeDrop of what is under it (land, a floor, a rock top, another piece's top) it
// drops onto it; higher up it floats in front of you and shows red (nothing to stand on). A nearby piece's edge snaps it
// flush and square. It glides there frame-rate independently (fArrangeSmooth per second), and the 3D and the havok body
// are moved with it every frame (Sync3D).
void LiveFollow(RE::PlayerCharacter* a_player)
{
    auto* r = Ref(g_held.ref);
    if (!r) {
        Release();
        return;
    }
    const auto& st = Settings::Get();
    auto*       cell = r->GetParentCell() ? r->GetParentCell() : a_player->GetParentCell();
    const auto  pp = a_player->GetPosition();
    const auto  skip = SkipOf(g_held.ref);
    const auto  now = clock::now();
    float       dt = g_live.last == clock::time_point{} ? 0.0f : std::chrono::duration<float>(now - g_live.last).count();
    g_live.last = now;
    dt = std::clamp(dt, 0.0f, 0.1f);
    RE::NiPoint3 eye, dir;
    ViewRay(a_player, eye, dir);
    const float halfW = HalfWidth(r);
    const float bo = BottomOffset(r), mid = MidOffset(r);
    RayHit      hit;
    const bool  got = CastRay(cell, eye, eye + dir * (g_held.dist + halfW + 60.0f), skip, hit);
    const auto  h = LivePlace::HoldPoint(eye.x, eye.y, eye.z, dir.x, dir.y, dir.z, g_held.dist, got, hit.t, hit.n.z, halfW);
    float       x = h.x, y = h.y;
    // never on top of you: at least its half width plus a step in front of the player
    if (const float d = std::hypot(x - pp.x, y - pp.y), want = halfW + 40.0f; d < want) {
        const float hl = std::max(1e-3f, std::hypot(dir.x, dir.y));
        x = pp.x + dir.x / hl * want, y = pp.y + dir.y / hl * want;
    }
    float yaw = a_player->GetAngleZ() + g_held.yawOff;
    if (g_live.snap) {
        RE::NiPoint3 c;
        float        hd = 0.0f;
        if (SnapFrame(g_held.ref, { x, y, pp.z }, c, hd)) {
            auto l = PlacementMath::ToLocalFrame(hd, x - c.x, y - c.y);
            l.x = LivePlace::SnapGrid(l.x, st.arrangeGrid), l.y = LivePlace::SnapGrid(l.y, st.arrangeGrid);
            const auto w = PlacementMath::ToWorldOffset(hd, l.x, l.y);
            x = c.x + w.x, y = c.y + w.y;
            yaw = hd + LivePlace::SnapAngle(yaw - hd, st.arrangeSnapAngle);
        } else {
            x = LivePlace::SnapGrid(x, st.arrangeGrid), y = LivePlace::SnapGrid(y, st.arrangeGrid);
            yaw = LivePlace::SnapAngle(yaw, st.arrangeSnapAngle);
        }
    }
    // where the crosshair holds it: its middle on the hold point, or (a floor or a piece's top under the crosshair)
    // standing on that hit
    const bool   onTop = h.onHit && !h.wall && !g_live.snap;
    const float  holdZ = onTop ? hit.p.z + bo : h.z - mid;  // the origin's height
    // the surface under it: a ray straight down from above the held point
    bool         surface = false;
    float        sz = holdZ - bo;
    RE::NiPoint3 n{ 0, 0, 1 };
    if (onTop) {
        surface = true;
        sz = hit.p.z;
        n = hit.n;
    } else {
        const float top = holdZ - bo + std::max(2.0f * (mid + bo), 40.0f);  // from the piece's own top: never a roof or a canopy above it
        RayHit      down;
        if (CastRay(cell, { x, y, top }, { x, y, top - 2400.0f }, skip, down)) {
            surface = true;
            sz = down.p.z;
            n = down.n;
        }
    }
    const bool rests = surface && LivePlace::Drops(holdZ - bo, sz, st.arrangeDrop);
    g_live.rests = rests;
    const float slope = LivePlace::SlopeDeg(n.z);
    LivePlace::Tilt tilt;
    const bool      leans = rests && g_live.align && Leans(r) && g_held.raise < 1.0f;
    if (leans) {
        tilt = LivePlace::TiltFor(n.x, n.y, n.z, yaw, st.arrangeMaxTilt, g_tiltSign.x, g_tiltSign.y);
    }
    // the lean's signs follow the engine: compare the piece's real up axis (last frame) with the surface it leaned on
    if (g_live.leaned && r->Get3D()) {
        const auto& m = r->Get3D()->world.rotate;
        const auto  up = PlacementMath::ToLocalFrame(g_live.leanYaw, m.entry[0][2], m.entry[1][2]);
        const auto  want = g_live.leanWant;
        if (!g_tiltSign.xKnown && std::abs(want.y) > 0.06f && std::abs(up.y) > 0.03f) {
            g_tiltSign.xKnown = true;
            if ((up.y > 0) != (want.y > 0)) {
                g_tiltSign.x = -g_tiltSign.x;
            }
            logger::info("Arrange: forward lean sign {} (up {:.2f}, surface {:.2f})", g_tiltSign.x, up.y, want.y);
        }
        if (!g_tiltSign.yKnown && std::abs(want.x) > 0.06f && std::abs(up.x) > 0.03f) {
            g_tiltSign.yKnown = true;
            if ((up.x > 0) != (want.x > 0)) {
                g_tiltSign.y = -g_tiltSign.y;
            }
            logger::info("Arrange: side lean sign {} (up {:.2f}, surface {:.2f})", g_tiltSign.y, up.x, want.x);
        }
    }
    g_live.leaned = leans && (std::abs(tilt.x) > 0.02f || std::abs(tilt.y) > 0.02f);
    g_live.leanYaw = yaw;
    g_live.leanWant = PlacementMath::ToLocalFrame(yaw, n.x, n.y);
    // a leaning piece's low edge would sink: lift it by its half width times the lean
    const float  lift = leans ? halfW * std::sin(std::max(std::abs(tilt.x), std::abs(tilt.y))) * 0.5f : 0.0f;
    RE::NiPoint3 want{ x, y, rests ? sz + bo + g_held.raise + lift : holdZ };
    bool         snapped = false;
    if (rests && st.arrangeEdgeSnap && !g_live.snap) {
        snapped = EdgeSnapNear(r, want, yaw);
    }
    // glide there (a jump of more than 8 m, the first frame of a test, or fArrangeSmooth 0: at once)
    if (!g_live.shown) {
        g_live.cur = r->GetPosition();
        const auto a = r->GetAngle();
        g_live.curYaw = a.z, g_live.curTx = a.x, g_live.curTy = a.y;
        g_live.shown = true;
    }
    float f = LivePlace::SmoothFactor(dt, st.arrangeSmooth);
    if (g_testAim || g_live.cur.GetDistance(want) > 800.0f) {
        f = 1.0f;
    }
    g_live.cur = g_live.cur + (want - g_live.cur) * f;
    g_live.curYaw = LivePlace::LerpAngle(g_live.curYaw, yaw, f);
    g_live.curTx += (tilt.x - g_live.curTx) * f;
    g_live.curTy += (tilt.y - g_live.curTy) * f;
    g_live.want = want, g_live.wantYaw = yaw, g_live.wantTx = tilt.x, g_live.wantTy = tilt.y;
    r->SetPosition(g_live.cur);
    r->SetAngle(RE::NiPoint3{ g_live.curTx, g_live.curTy, g_live.curYaw });
    Sync3D(r);
    if (const auto fit = g_free.find(g_held.ref); fit != g_free.end()) {
        MoveExtras(fit->second, r);
    }
    g_live.fit = CheckFit(r, want, yaw, rests, slope, g_live.fitWhy);
    g_live.fitKnown = true;
    if (st.arrangeTint) {
        Tint(r, g_live.fit == LivePlace::Fit::kOk ? 1 : 0);
    }
    if (++g_live.frames > 20) {  // not while it glides under the crosshair after the pick-up
        SayFit(false);
    }
    if (now - g_live.diagAt > 2s) {  // the reference, its drawn 3D and the target, every 2 s while held
        g_live.diagAt = now;
        const auto* root = r->Get3D();
        const auto  w = root ? root->world.translate : RE::NiPoint3{};
        logger::info("Arrange: live {:08X} at {:.0f},{:.0f},{:.0f}, 3D {}{:.0f},{:.0f},{:.0f}, target {:.0f},{:.0f},{:.0f}, hold {:.0f}, {}{}{}, {}", g_held.ref, g_live.cur.x,
            g_live.cur.y, g_live.cur.z, root ? "" : "(none) ", w.x, w.y, w.z, want.x, want.y, want.z, g_held.dist, rests ? "resting" : "floating", onTop ? " on the crosshair's surface" : "",
            snapped ? ", edge snapped" : "", LivePlace::FitText(g_live.fit));
    }
}

// 0.32.2: free placement lowers a piece into the surface (Alt+wheel, Page Down) down to fArrangeMaxSink
float MinRaise() { return Settings::Get().arrangeFreePlace ? -Settings::Get().arrangeMaxSink : 0.0f; }
// set down standing on the floor (a rebuild snaps it onto the floor again): not raised, not sunk, not floating
bool OnFloorNow() { return std::abs(g_held.raise) < 1.0f && (!Settings::Get().arrangeLive || !g_live.fitKnown || g_live.rests); }

// 0.32.2: activating a Hearthward builder workbench (E) opens the building menu (build a piece, place one, the bench's
// own recipes) instead of the game's crafting menu, whose list holds only the bench's style dedications, base upgrades
// and lair upgrades and is empty at a plain camp. NPCs using the bench and the menu's "Workbench recipes" pass through.
RE::FormID g_benchPass{ 0 };
void       SyncKitGlobals();       // BuildKits.inl (0.33.0)
bool       OpenCampCraftingNow();  // BuildKits.inl
RE::FormID g_fireAsk{ 0 };
void       OnFireChoice(std::uint8_t a_button)
{
    const auto id = std::exchange(g_fireAsk, 0);
    if (a_button == 0) {
        SKSE::GetTaskInterface()->AddTask([] { OpenCampCraftingNow(); });
    } else if (a_button == 1) {
        SKSE::GetTaskInterface()->AddTask([] { Sites::OpenBuilding(0); });
    } else if (a_button == 2 && id) {
        OpenBenchRecipes(id);  // the fire's own activation (Campfire: light it, add fuel, cook)
    }
}
void PushAct(Act a_a);
struct BenchActivate
{
    static bool Thunk(RE::TESFurniture* a_this, RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_activator, std::uint8_t a_arg3, RE::TESBoundObject* a_obj, std::int32_t a_count)
    {
        const auto& st = Settings::Get();
        if (a_this && a_target && a_activator && a_activator->IsPlayerRef() && st.arrange && st.arrangeWorkbenchMenu && a_target->GetFormID() != g_benchPass &&
            std::ranges::find(g_benches, a_this->GetFormID()) != g_benches.end()) {
            // 0.35.0: E on the workbench opens the workshop (sneaking: the game's crafting menu, the bench's own recipes)
            if (auto* who = a_activator->As<RE::Actor>(); st.workshop && !(who && who->IsSneaking())) {
                logger::info("Arrange: workbench {:08X} activated: the workshop", a_target->GetFormID());
                PushAct(Act::kWsEnter);
                return true;
            }
            // 0.33.0: the game's crafting menu with every camp piece (BuildKits.inl); the recipe GLOBs first
            logger::info("Arrange: workbench {:08X} activated: the building menu", a_target->GetFormID());
            SyncKitGlobals();
            return func(a_this, a_target, a_activator, a_arg3, a_obj, a_count);
        }
        // 0.32.2: the camp's fire (Campfire mod) is the camp's workshop too, as in Fallout 4
        if (a_target && a_activator && a_activator->IsPlayerRef() && st.arrange && st.campFireMenu && a_target->GetFormID() != g_benchPass &&
            Bundles::IsCampFire(a_target->GetFormID()) && !g_holding) {
            const auto id = a_target->GetFormID();
            SKSE::GetTaskInterface()->AddTask([id] {
                g_fireAsk = id;
                Sounds::Play(Sounds::Cue::MenuOpen);
                if (!RE::MessageBoxMenu::Create("The camp fire", OnFireChoice, 0, 4, 10, "Camp crafting", "Building options", "Tend the fire", "Cancel")) {
                    g_fireAsk = 0;
                    OpenCampCraftingNow();
                }
            });
            return true;
        }
        return func(a_this, a_target, a_activator, a_arg3, a_obj, a_count);
    }
    static inline REL::Relocation<decltype(Thunk)> func;
};
void InstallBenchHook()
{
    REL::Relocation<std::uintptr_t> vt{ RE::VTABLE_TESFurniture[0] };
    BenchActivate::func = vt.write_vfunc(0x37, BenchActivate::Thunk);
    logger::info("Arrange: workbench activation hook installed (TESFurniture::Activate); E on a builder workbench opens the building menu ({})",
        Settings::Get().arrangeWorkbenchMenu ? "on" : "off: bArrangeWorkbenchMenu=0");
}

// a set-down goes where the piece is headed, not where the glide has got to
void LiveSettle()
{
    auto* r = Ref(g_held.ref);
    if (!r || !g_live.shown) {
        return;
    }
    g_live.cur = g_live.want, g_live.curYaw = g_live.wantYaw, g_live.curTx = g_live.wantTx, g_live.curTy = g_live.wantTy;
    r->SetPosition(g_live.cur);
    r->SetAngle(RE::NiPoint3{ g_live.curTx, g_live.curTy, g_live.curYaw });
    Sync3D(r);
    if (const auto fit = g_free.find(g_held.ref); fit != g_free.end()) {
        MoveExtras(fit->second, r);
    }
}

// the held piece's verdict where it stands now (a confirm before the first frame, test mode)
LivePlace::Fit FitNow(RE::TESObjectREFR* a_ref)
{
    if (g_live.fitKnown) {
        return g_live.fit;
    }
    const auto p = a_ref->GetPosition();
    const float floor = FloorAt(a_ref, p.x, p.y, p.z - BottomOffset(a_ref));
    g_live.fit = CheckFit(a_ref, p, a_ref->GetAngle().z, true, 0.0f, g_live.fitWhy);
    (void)floor;
    g_live.fitKnown = true;
    return g_live.fit;
}

std::string LiveHelp()
{
    const auto& st = Settings::Get();
    const auto  k = [](int a_code) -> std::string {
        switch (a_code) {
        case 0x22: return "G";
        case 0x2C: return "Z";
        case 0x2D: return "X";
        case 0x30: return "B";
        case 0x31: return "N";
        case 0x1A: return "[";
        case 0x1B: return "]";
        case 0xC9: return "PgUp";
        case 0xD1: return "PgDn";
        case 0xC7: return "Home";
        case 0xCF: return "End";
        case 0x0E: return "Backspace";
        case 0xD3: return "Del";
        default: return std::format("key {:02X}", a_code);
        }
    };
    const bool hook = g_hookOn;
    const bool fo4 = hook && st.arrangeActivatePlace;
    return std::format("{}{}: set down (green glow = fits). {}{}{}: put back. {}Shift: fine. {}{} {}: turn. {}{} {}: height. {}{} {}: distance. {}: snap to grid. {}: lean. {}: own spot.",
        hook ? (fo4 ? "Click, E or " : "Click or ") : "", k(st.arrangeKey), fo4 ? "Tab, " : "", k(st.arrangeCancel), hook ? " or Esc" : "", hook ? "Wheel: turn, " : "", "", k(st.arrangeTurnLeft),
        k(st.arrangeTurnRight), hook ? "Alt+wheel or " : "", k(st.arrangeRaise), k(st.arrangeLower), hook ? "Ctrl+wheel or " : "", k(st.arrangeNearer), k(st.arrangeFarther),
        k(st.arrangeSnap), k(st.arrangeAlignKey), k(st.arrangeReset));
}

// ---- the input dispatch hook ----
bool IsGameAction(const RE::ButtonEvent* a_b)
{
    auto* ue = RE::UserEvents::GetSingleton();
    if (!ue) {
        return false;
    }
    const auto& e = a_b->QUserEvent();
    return e == ue->leftAttack || e == ue->rightAttack || e == ue->activate || e == ue->readyWeapon || e == ue->shout || e == ue->sneak || e == ue->sprint ||
           e == ue->zoomIn || e == ue->zoomOut || e == ue->togglePOV;
}
bool IsModifier(std::uint32_t a_code) { return a_code == 0x2A || a_code == 0x36 || a_code == 0x1D || a_code == 0x9D || a_code == 0x38 || a_code == 0xB8; }
void PushAct(Act a_a)
{
    std::scoped_lock l(g_actLock);
    if (g_acts.size() < 64) {
        g_acts.push_back(a_a);
    }
}
bool IsOurs(std::uint32_t a_code);
int  WsEat(RE::ButtonEvent* a_b, std::uint32_t a_code, bool a_mouse);  // Workshop.inl (0.35.0)
// true: the event is ours and the game (and every other mod) does not see it
bool Eat(RE::InputEvent* a_e)
{
    if (a_e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) {
        return false;  // mouse look and thumbsticks always pass: you can look around while holding
    }
    auto* b = a_e->AsButtonEvent();
    if (!b) {
        return false;
    }
    const bool holding = g_holding;
    const auto code = b->GetIDCode();
    if (a_e->GetDevice() == RE::INPUT_DEVICE::kKeyboard || a_e->GetDevice() == RE::INPUT_DEVICE::kMouse) {  // 0.35.0 the workshop first
        if (const int w = WsEat(b, code, a_e->GetDevice() == RE::INPUT_DEVICE::kMouse); w >= 0) {
            return w == 1;
        }
    }
    if (a_e->GetDevice() == RE::INPUT_DEVICE::kKeyboard) {
        if (b->IsDown() && IsOurs(code)) {
            ++g_hookKeys;
            std::scoped_lock l(g_keyLock);
            g_keys.push_back(code);  // the same path as the input sink's keys (the poll's copy is dropped as a duplicate)
        }
        if (!holding) {
            return false;
        }
        if (Settings::Get().arrangeActivatePlace) {  // 0.32.1, Fallout 4: Activate (E) sets it down, Tab puts it back
            auto* ue = RE::UserEvents::GetSingleton();
            if (ue && b->QUserEvent() == ue->activate && !IsOurs(code)) {
                if (b->IsDown()) {
                    PushAct(Act::kConfirm);
                }
                return b->IsPressed();
            }
            if (code == 0x0F) {
                if (b->IsDown()) {
                    PushAct(Act::kCancel);
                }
                return b->IsPressed();
            }
        }
        if (code == 0x01) {  // Esc: put it back instead of opening the menu
            if (b->IsDown()) {
                PushAct(Act::kCancel);
            }
            return b->IsPressed();
        }
        return b->IsPressed() && (IsOurs(code) || IsModifier(code) || IsGameAction(b));  // releases always pass
    }
    if (a_e->GetDevice() == RE::INPUT_DEVICE::kMouse) {
        if (!holding) {
            return false;
        }
        if (code == 8 || code == 9) {  // the wheel
            if (b->IsPressed()) {
                PushAct(code == 8 ? Act::kWheelUp : Act::kWheelDown);
            }
            return true;
        }
        if (code == 0) {
            if (b->IsDown()) {
                PushAct(Act::kConfirm);
            }
            return b->IsPressed();
        }
        return b->IsPressed() && (code == 1 || IsGameAction(b));
    }
    return false;
}
struct DispatchHook
{
    static void Thunk(RE::BSTEventSource<RE::InputEvent*>* a_src, RE::InputEvent* const* a_events)
    {
        if (!a_events || !*a_events || !Settings::Get().arrange) {
            return func(a_src, a_events);
        }
        RE::InputEvent* head = nullptr;
        RE::InputEvent* tail = nullptr;
        std::array<std::pair<RE::InputEvent*, RE::InputEvent*>, 64> relink{};
        std::size_t     nRelink = 0;
        bool            ate = false;
        for (auto* e = *a_events; e;) {
            auto* next = e->next;
            if (Eat(e)) {
                ate = true;
                ++g_hookEaten;
            } else {
                if (!head) {
                    head = e;
                } else if (tail->next != e && nRelink < relink.size()) {
                    relink[nRelink++] = { tail, tail->next };
                    tail->next = e;
                }
                tail = e;
            }
            e = next;
        }
        if (!ate) {
            return func(a_src, a_events);
        }
        if (tail && tail->next && nRelink < relink.size()) {
            relink[nRelink++] = { tail, tail->next };
            tail->next = nullptr;
        }
        RE::InputEvent* const list[1] = { head };
        func(a_src, list);
        while (nRelink > 0) {  // the engine owns the events: their links go back as they were
            --nRelink;
            relink[nRelink].first->next = relink[nRelink].second;
        }
    }
    static inline REL::Relocation<decltype(Thunk)> func;
};
void InstallDispatchHook()
{
    if (!Settings::Get().arrangeInputHook) {
        logger::info("Arrange: input dispatch hook off (bArrangeInputHook=0); the wheel and the mouse buttons are not read");
        return;
    }
    REL::Relocation<std::uintptr_t> site{ RELOCATION_ID(67315, 68617), 0x7B };
    const auto*                     b = reinterpret_cast<const std::uint8_t*>(site.address());
    if (b[0] != 0xE8) {
        logger::error("Arrange: the input dispatch call is not where it should be ({:02X} at +{:X}); the wheel and the mouse buttons are not read", b[0],
            site.address() - REL::Module::get().base());
        return;
    }
    DispatchHook::func = SKSE::GetTrampoline().write_call<5>(site.address(), DispatchHook::Thunk);
    g_hookOn = true;
    logger::info("Arrange: input dispatch hook installed at +{:X} (wheel, mouse buttons, Esc; attack/zoom/activate blocked only while holding)",
        site.address() - REL::Module::get().base());
}

// the wheel and the clicks, on the main thread
void HandleAct(RE::PlayerCharacter* a_player, Act a_a);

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
    kWheelDown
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
LivePlace::Fit CheckFit(RE::TESObjectREFR* a_ref, const RE::NiPoint3& a_pos, float a_yaw, bool a_surface, float a_slopeDeg, std::string& a_why)
{
    using namespace LivePlace;
    const auto& st = Settings::Get();
    FitInput    in;
    in.surface = a_surface;
    in.slopeDeg = a_slopeDeg;
    in.maxSlopeDeg = st.arrangeMaxSlope;
    in.raised = g_held.raise >= 1.0f;
    const float maxDist = st.arrangeMaxMeters * Settings::kUnitsPerMeter;
    if (const auto it = g_reg.find(a_ref->GetFormID()); it != g_reg.end()) {
        in.inReach = std::hypot(a_pos.x - it->second.center.x, a_pos.y - it->second.center.y) <= ReachOf(it->second.owner, maxDist);
    } else if (g_free.contains(a_ref->GetFormID())) {
        in.inReach = NearestOwner(a_pos, maxDist) != 0;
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
    // people: the player and every actor loaded near it
    a_why.clear();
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

void Tint(RE::TESObjectREFR* a_ref, int a_state)
{
    if (!a_ref || g_live.tint == a_state) {
        return;
    }
    auto* root = a_ref->Get3D();
    if (!root) {
        return;
    }
    g_live.tint = a_state;
    if (a_state == 1) {
        root->TintScenegraph(RE::NiColorA{ 0.15f, 0.95f, 0.25f, 0.45f });
    } else if (a_state == 0) {
        root->TintScenegraph(RE::NiColorA{ 1.0f, 0.12f, 0.1f, 0.6f });
    } else {
        root->TintScenegraph(RE::NiColorA{ 0.0f, 0.0f, 0.0f, 0.0f });  // no colour, no strength: the plain piece again
    }
}

// a piece picked up: no collision while it moves (it must not shove you, NPCs or loose items), the lean and snap state
// reset. Every collision node of its 3D goes to the non-collidable layer; the set-down puts each back on its own layer.
void BeginLive(RE::TESObjectREFR* a_ref)
{
    g_live = {};
    g_live.align = Settings::Get().arrangeAlign;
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
// the held piece is let go (set down, put back, stored, saved): tint off, collision back
void Release()
{
    if (auto* r = Ref(g_held.ref); r && !r->IsDisabled()) {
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

// one frame of a held piece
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
    RE::NiPoint3 eye, dir;
    ViewRay(a_player, eye, dir);
    RayHit     hit;
    const bool got = CastRay(cell, eye, eye + dir * 1500.0f, skip, hit);
    const auto aim = LivePlace::AimPoint(eye.x, eye.y, eye.z, dir.x, dir.y, dir.z, pp.x, pp.y, g_held.dist, got, hit.t);
    float      x = aim.x, y = aim.y;
    float      yaw = a_player->GetAngleZ() + g_held.yawOff;
    if (g_live.snap) {
        RE::NiPoint3 c;
        float        h = 0.0f;
        if (SnapFrame(g_held.ref, { x, y, pp.z }, c, h)) {
            auto l = PlacementMath::ToLocalFrame(h, x - c.x, y - c.y);
            l.x = LivePlace::SnapGrid(l.x, st.arrangeGrid), l.y = LivePlace::SnapGrid(l.y, st.arrangeGrid);
            const auto w = PlacementMath::ToWorldOffset(h, l.x, l.y);
            x = c.x + w.x, y = c.y + w.y;
            yaw = h + LivePlace::SnapAngle(yaw - h, st.arrangeSnapAngle);
        } else {
            x = LivePlace::SnapGrid(x, st.arrangeGrid), y = LivePlace::SnapGrid(y, st.arrangeGrid);
            yaw = LivePlace::SnapAngle(yaw, st.arrangeSnapAngle);
        }
    }
    // the surface under the target: the crosshair's own hit when the piece goes there and it is not a wall, else a
    // ray straight down (land, a rock top, a floor, another piece's top)
    bool         surface = false;
    float        sz = pp.z;
    RE::NiPoint3 n{ 0, 0, 1 };
    if (aim.onHit && !g_live.snap && hit.n.z >= 0.45f) {
        surface = true;
        sz = hit.p.z;
        n = hit.n;
    } else {
        const float top = std::max(aim.onHit ? hit.p.z : aim.z, pp.z) + 120.0f;
        RayHit      down;
        if (CastRay(cell, { x, y, top }, { x, y, top - 1600.0f }, skip, down)) {
            surface = true;
            sz = down.p.z;
            n = down.n;
        }
    }
    const float slope = LivePlace::SlopeDeg(n.z);
    LivePlace::Tilt tilt;
    const bool      leans = g_live.align && Leans(r) && g_held.raise < 1.0f && surface;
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
    const float lift = leans ? HalfWidth(r) * std::sin(std::max(std::abs(tilt.x), std::abs(tilt.y))) * 0.5f : 0.0f;
    const RE::NiPoint3 pos{ x, y, sz + BottomOffset(r) + g_held.raise + lift };
    r->SetPosition(pos);
    r->SetAngle(RE::NiPoint3{ tilt.x, tilt.y, yaw });
    if (const auto fit = g_free.find(g_held.ref); fit != g_free.end()) {
        MoveExtras(fit->second, r);
    }
    g_live.fit = CheckFit(r, pos, yaw, surface, slope, g_live.fitWhy);
    g_live.fitKnown = true;
    if (st.arrangeTint) {
        Tint(r, g_live.fit == LivePlace::Fit::kOk ? 1 : 0);
    }
    if (++g_live.frames > 20) {  // not while it settles under the crosshair after the pick-up
        SayFit(false);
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
    return std::format("{}{}: set down (green = fits). {}{}: put back. {}Shift: fine. {}{} {}: turn. {}{} {}: height. {}{} {}: distance. {}: snap. {}: lean. {}: own spot.",
        hook ? "Click or " : "", k(st.arrangeKey), k(st.arrangeCancel), hook ? " or Esc" : "", hook ? "Wheel: turn, " : "", "", k(st.arrangeTurnLeft), k(st.arrangeTurnRight),
        hook ? "Alt+wheel or " : "", k(st.arrangeRaise), k(st.arrangeLower), hook ? "Ctrl+wheel or " : "", k(st.arrangeNearer), k(st.arrangeFarther), k(st.arrangeSnap),
        k(st.arrangeAlignKey), k(st.arrangeReset));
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
    if (a_e->GetDevice() == RE::INPUT_DEVICE::kKeyboard) {
        if (b->IsDown() && IsOurs(code)) {
            ++g_hookKeys;
            std::scoped_lock l(g_keyLock);
            g_keys.push_back(code);  // the same path as the input sink's keys (the poll's copy is dropped as a duplicate)
        }
        if (!holding) {
            return false;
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

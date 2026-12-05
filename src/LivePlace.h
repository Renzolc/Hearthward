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

#pragma once
// 0.32.0: the pure parts of live placement (Fallout 4 workshop style): footprint overlap, actor clearance, surface
// tilt, grid and angle snap, wheel steps and the placement verdict. No game types, so tests/test_live_place.cpp checks
// them on the host.
#include "PlacementMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace LivePlace
{
    constexpr float kPi = 3.14159265358979f;

    // a piece's bound box standing in the world: origin (x, y), yaw (Skyrim: clockwise from north), its own-frame bounds
    // (already scaled) and its height range in world z
    struct Box
    {
        float x{ 0 }, y{ 0 }, yaw{ 0 };
        float minX{ 0 }, maxX{ 0 }, minY{ 0 }, maxY{ 0 };
        float zLo{ 0 }, zHi{ 0 };
    };
    inline std::array<PlacementMath::Local, 4> Corners(const Box& a_b)
    {
        std::array<PlacementMath::Local, 4> c{};
        const float xs[4] = { a_b.minX, a_b.maxX, a_b.maxX, a_b.minX }, ys[4] = { a_b.minY, a_b.minY, a_b.maxY, a_b.maxY };
        for (int i = 0; i < 4; ++i) {
            const auto w = PlacementMath::ToWorldOffset(a_b.yaw, xs[i], ys[i]);
            c[i] = { a_b.x + w.x, a_b.y + w.y };
        }
        return c;
    }
    // separating axes: the two boxes' own x and y axes. a_shrink lets pieces touch (units each side).
    inline bool FootprintsOverlap(const Box& a_a, const Box& a_b, float a_shrink = 2.0f)
    {
        const auto ca = Corners(a_a), cb = Corners(a_b);
        for (const float yaw : { a_a.yaw, a_b.yaw }) {
            for (int axis = 0; axis < 2; ++axis) {
                const auto  d = PlacementMath::ToWorldOffset(yaw, axis == 0 ? 1.0f : 0.0f, axis == 0 ? 0.0f : 1.0f);
                float       aLo = 1e30f, aHi = -1e30f, bLo = 1e30f, bHi = -1e30f;
                for (int i = 0; i < 4; ++i) {
                    const float pa = ca[i].x * d.x + ca[i].y * d.y, pb = cb[i].x * d.x + cb[i].y * d.y;
                    aLo = std::min(aLo, pa), aHi = std::max(aHi, pa), bLo = std::min(bLo, pb), bHi = std::max(bHi, pb);
                }
                if (aHi - a_shrink <= bLo + a_shrink || bHi - a_shrink <= aLo + a_shrink) {
                    return false;
                }
            }
        }
        return true;
    }
    // a piece blocks another when their footprints overlap and their heights overlap. Stacking is allowed (one stands on
    // top of the other, a_stack units of give) and thin pieces (rugs, pelts: under a_thin units tall) never block.
    inline bool Blocks(const Box& a_held, const Box& a_other, float a_stack = 6.0f, float a_thin = 10.0f)
    {
        if (a_other.zHi - a_other.zLo < a_thin || a_held.zHi - a_held.zLo < a_thin) {
            return false;
        }
        if (a_held.zLo >= a_other.zHi - a_stack || a_other.zLo >= a_held.zHi - a_stack) {
            return false;
        }
        return FootprintsOverlap(a_held, a_other);
    }
    // an actor (a standing cylinder at (x, y), feet at z) inside the box
    inline bool ActorInside(const Box& a_b, float a_x, float a_y, float a_z, float a_radius = 28.0f, float a_height = 120.0f)
    {
        if (a_z + a_height < a_b.zLo || a_z > a_b.zHi) {
            return false;
        }
        return PlacementMath::FootprintTouchesDisk(a_b.x, a_b.y, a_b.yaw, a_b.minX, a_b.maxX, a_b.minY, a_b.maxY, a_x, a_y, a_radius);
    }

    // slope of a surface normal, degrees from level
    inline float SlopeDeg(float a_nz) { return std::acos(std::clamp(a_nz, -1.0f, 1.0f)) * 180.0f / kPi; }

    // tilt to stand on a surface: the normal in the piece's own frame (yaw), split into a forward lean (about the
    // piece's x axis) and a side lean (about its y axis), each capped. The signs follow the engine and are calibrated in
    // game (a_sx, a_sy = +1 or -1).
    struct Tilt
    {
        float x{ 0 }, y{ 0 };
    };
    inline Tilt TiltFor(float a_nx, float a_ny, float a_nz, float a_yaw, float a_maxDeg, float a_sx = 1.0f, float a_sy = 1.0f)
    {
        if (a_nz <= 0.05f) {
            return {};
        }
        const auto  l = PlacementMath::ToLocalFrame(a_yaw, a_nx, a_ny);  // l.x: along the piece's right, l.y: along its forward
        const float cap = a_maxDeg * kPi / 180.0f;
        Tilt        t;
        t.x = std::clamp(a_sx * std::atan2(l.y, a_nz), -cap, cap);
        t.y = std::clamp(a_sy * std::atan2(l.x, a_nz), -cap, cap);
        return t;
    }

    // snap a coordinate to a grid of a_step, and an angle to a_stepDeg
    inline float SnapGrid(float a_v, float a_step) { return a_step > 0.5f ? std::round(a_v / a_step) * a_step : a_v; }
    inline float SnapAngle(float a_rad, float a_stepDeg)
    {
        if (a_stepDeg < 0.5f) {
            return a_rad;
        }
        const float step = a_stepDeg * kPi / 180.0f;
        return std::round(a_rad / step) * step;
    }

    // what one wheel notch does, by the modifier held
    enum class Wheel
    {
        kTurn,
        kTurnFine,
        kDistance,
        kHeight
    };
    inline Wheel WheelMode(bool a_shift, bool a_ctrl, bool a_alt)
    {
        if (a_ctrl) {
            return Wheel::kDistance;
        }
        if (a_alt) {
            return Wheel::kHeight;
        }
        return a_shift ? Wheel::kTurnFine : Wheel::kTurn;
    }
    struct HeldState
    {
        float yawOff{ 0 }, dist{ 180 }, raise{ 0 };
    };
    // one notch (a_dir +1 up, -1 down); turn steps in degrees, distance 60..800, height 0..400
    inline void ApplyWheel(HeldState& a_s, Wheel a_mode, int a_dir, float a_turnDeg, float a_fineDeg, float a_distStep = 20.0f, float a_heightStep = 4.0f, float a_minRaise = 0.0f)
    {
        switch (a_mode) {
        case Wheel::kTurn: a_s.yawOff += a_dir * a_turnDeg * kPi / 180.0f; break;
        case Wheel::kTurnFine: a_s.yawOff += a_dir * a_fineDeg * kPi / 180.0f; break;
        case Wheel::kDistance: a_s.dist = std::clamp(a_s.dist + a_dir * a_distStep, 60.0f, 800.0f); break;
        case Wheel::kHeight: a_s.raise = std::clamp(a_s.raise + a_dir * a_heightStep, std::min(0.0f, a_minRaise), 400.0f); break;
        }
    }

    // the verdict, in priority order
    enum class Fit
    {
        kOk,
        kNoSurface,
        kTooFar,
        kWater,
        kSlope,
        kActor,
        kOverlap
    };
    inline const char* FitText(Fit a_f)
    {
        switch (a_f) {
        case Fit::kOk: return "fits";
        case Fit::kNoSurface: return "nothing to stand on";
        case Fit::kTooFar: return "too far from your camp, site or base";
        case Fit::kWater: return "in water";
        case Fit::kSlope: return "the ground is too steep";
        case Fit::kActor: return "someone is standing there";
        case Fit::kOverlap: return "it overlaps another piece";
        }
        return "?";
    }
    struct FitInput
    {
        bool  surface{ true };
        bool  inReach{ true };
        float bottomZ{ 0 };
        bool  hasWater{ false };
        float waterZ{ 0 };
        float slopeDeg{ 0 };
        float maxSlopeDeg{ 35 };
        bool  raised{ false };  // lifted off the surface: the slope under it does not matter
        bool  actor{ false };
        bool  overlap{ false };
        bool  free{ false };  // 0.32.2 place anywhere: only too far from the site is refused
    };
    inline Fit Judge(const FitInput& a_in)
    {
        if (a_in.free) {
            return a_in.inReach ? Fit::kOk : Fit::kTooFar;
        }
        if (!a_in.surface) {
            return Fit::kNoSurface;
        }
        if (!a_in.inReach) {
            return Fit::kTooFar;
        }
        if (a_in.hasWater && a_in.bottomZ < a_in.waterZ - 4.0f) {
            return Fit::kWater;
        }
        if (!a_in.raised && a_in.slopeDeg > a_in.maxSlopeDeg) {
            return Fit::kSlope;
        }
        if (a_in.actor) {
            return Fit::kActor;
        }
        if (a_in.overlap) {
            return Fit::kOverlap;
        }
        return Fit::kOk;
    }

    // where along the crosshair ray the piece goes: the first surface hit within reach, else the point at reach (then
    // dropped onto what is under it). Reach is measured horizontally from the player; a hit closer than a_minDist is pushed
    // out to it. Returns the horizontal target and whether the ray's hit is used as the surface.
    struct Aim
    {
        float x{ 0 }, y{ 0 }, z{ 0 };
        bool  onHit{ false };
    };
    inline Aim AimPoint(float a_ex, float a_ey, float a_ez, float a_dx, float a_dy, float a_dz, float a_px, float a_py, float a_reach, bool a_hit, float a_hitT,
        float a_minDist = 60.0f)
    {
        // t at which the ray is a_reach from the player horizontally (the ray starts at the camera, maybe behind the player)
        const float hx = a_dx, hy = a_dy;
        const float hl2 = hx * hx + hy * hy;
        float       tReach = a_reach;
        if (hl2 > 1e-6f) {
            const float ox = a_ex - a_px, oy = a_ey - a_py;
            const float b = 2.0f * (ox * hx + oy * hy), c = ox * ox + oy * oy - a_reach * a_reach;
            const float disc = b * b - 4.0f * hl2 * c;
            if (disc >= 0.0f) {
                tReach = std::max(0.0f, (-b + std::sqrt(disc)) / (2.0f * hl2));
            }
        }
        tReach = std::min(tReach, 1500.0f);
        Aim a;
        const float t = a_hit && a_hitT <= tReach ? a_hitT : tReach;
        a.onHit = a_hit && a_hitT <= tReach;
        a.x = a_ex + a_dx * t, a.y = a_ey + a_dy * t, a.z = a_ez + a_dz * t;
        const float rx = a.x - a_px, ry = a.y - a_py, d = std::hypot(rx, ry);
        if (d < a_minDist) {
            const float hl = std::max(1e-3f, std::sqrt(hl2));
            const bool  ahead = d > 1e-3f && rx * a_dx + ry * a_dy > 0.0f;  // behind the player (third-person camera): use the view direction
            const float ux = ahead ? rx / d : a_dx / hl, uy = ahead ? ry / d : a_dy / hl;
            a.x = a_px + ux * a_minDist, a.y = a_py + uy * a_minDist;
            a.onHit = false;  // pushed off the hit: drop onto what is under the new point
        }
        return a;
    }
    // ---- 0.32.1: the Fallout 4 workshop hold ----
    // the held piece floats at a fixed distance in front of the camera, on the crosshair; a surface hit closer than that
    // distance takes it (a wall: pulled back toward you by a_backOff so it does not sink into the wall)
    struct HoldAt
    {
        float x{ 0 }, y{ 0 }, z{ 0 };
        bool  onHit{ false };
        bool  wall{ false };
    };
    inline HoldAt HoldPoint(float a_ex, float a_ey, float a_ez, float a_dx, float a_dy, float a_dz, float a_dist, bool a_hit, float a_hitT, float a_hitNz, float a_backOff)
    {
        HoldAt h;
        float  t = a_dist;
        if (a_hit && a_hitT < a_dist) {
            h.onHit = true;
            h.wall = a_hitNz < 0.45f;
            t = h.wall ? std::max(0.0f, a_hitT - a_backOff) : a_hitT;
        }
        h.x = a_ex + a_dx * t, h.y = a_ey + a_dy * t, h.z = a_ez + a_dz * t;
        return h;
    }
    // close enough to drop onto the surface under it (the bottom at most a_drop above it, or below it)
    inline bool Drops(float a_bottomZ, float a_surfaceZ, float a_drop) { return a_bottomZ - a_surfaceZ <= a_drop; }
    // frame-rate independent smoothing: the share of the way to go this frame (a_rate per second)
    inline float SmoothFactor(float a_dt, float a_rate)
    {
        if (a_rate <= 0.0f) {
            return 1.0f;
        }
        return 1.0f - std::exp(-std::max(0.0f, a_dt) * a_rate);
    }
    inline float WrapPi(float a_a)
    {
        while (a_a > kPi) {
            a_a -= 2.0f * kPi;
        }
        while (a_a < -kPi) {
            a_a += 2.0f * kPi;
        }
        return a_a;
    }
    inline float LerpAngle(float a_from, float a_to, float a_f) { return a_from + WrapPi(a_to - a_from) * a_f; }

    // snapping to another piece's edge: when the two are nearly square to each other (within a_tolDeg of a multiple of
    // 90 degrees) and a face of the held piece is within a_gap of a face of the other (overlapping it a little counts:
    // it is pushed out), the held piece turns square and slides flush; a side edge within a_gap lines up too.
    struct EdgeFit
    {
        bool  ok{ false };
        float x{ 0 }, y{ 0 }, yaw{ 0 };
        float shift{ 0 };
    };
    inline EdgeFit EdgeSnap(const Box& a_me, const Box& a_o, float a_gap, float a_tolDeg)
    {
        EdgeFit     r;
        const float q = kPi / 2.0f;
        const float d = WrapPi(a_me.yaw - a_o.yaw);
        const float k = std::round(d / q);
        if (std::abs(d - k * q) > a_tolDeg * kPi / 180.0f) {
            return r;
        }
        Box m = a_me;
        m.yaw = a_o.yaw + k * q;
        float lx = 1e30f, hx = -1e30f, ly = 1e30f, hy = -1e30f;
        for (const auto& c : Corners(m)) {
            const auto l = PlacementMath::ToLocalFrame(a_o.yaw, c.x - a_o.x, c.y - a_o.y);
            lx = std::min(lx, l.x), hx = std::max(hx, l.x), ly = std::min(ly, l.y), hy = std::max(hy, l.y);
        }
        float best = 1e30f, dx = 0.0f, dy = 0.0f;
        const auto offer = [&](float a_dx, float a_dy) {
            const float s = std::abs(a_dx) + std::abs(a_dy);
            if (s < best) {
                best = s, dx = a_dx, dy = a_dy;
            }
        };
        const bool overlapY = ly < a_o.maxY - 1.0f && hy > a_o.minY + 1.0f;
        const bool overlapX = lx < a_o.maxX - 1.0f && hx > a_o.minX + 1.0f;
        const auto side = [&](float a_lo, float a_hi, float a_oLo, float a_oHi) {  // line a side edge up when it is close
            if (std::abs(a_lo - a_oLo) <= a_gap) {
                return a_oLo - a_lo;
            }
            if (std::abs(a_hi - a_oHi) <= a_gap) {
                return a_oHi - a_hi;
            }
            return 0.0f;
        };
        if (overlapY) {
            if (const float g = lx - a_o.maxX; g >= -a_gap && g <= a_gap) {
                offer(-g, side(ly, hy, a_o.minY, a_o.maxY));
            }
            if (const float g = a_o.minX - hx; g >= -a_gap && g <= a_gap) {
                offer(g, side(ly, hy, a_o.minY, a_o.maxY));
            }
        }
        if (overlapX) {
            if (const float g = ly - a_o.maxY; g >= -a_gap && g <= a_gap) {
                offer(side(lx, hx, a_o.minX, a_o.maxX), -g);
            }
            if (const float g = a_o.minY - hy; g >= -a_gap && g <= a_gap) {
                offer(side(lx, hx, a_o.minX, a_o.maxX), g);
            }
        }
        if (best > 1e29f) {
            return r;
        }
        const auto w = PlacementMath::ToWorldOffset(a_o.yaw, dx, dy);
        r.ok = true;
        r.x = a_me.x + w.x, r.y = a_me.y + w.y, r.yaw = m.yaw;
        r.shift = best;
        return r;
    }
}


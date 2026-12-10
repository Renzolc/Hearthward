// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.49.0: the ward's numbers, kept free of the game so tests/test_ward_math.cpp checks them (and tools/art/ward_preview.py
// renders with the same curve).
#include <algorithm>
#include <array>
#include <cmath>

namespace HW::WardMath
{
    constexpr std::size_t kRipples = 4;
    constexpr float       kWispsRise = 0.03f;   // the wisps' upward scroll, texture heights per second
    constexpr float       kPale = 0.35f;        // the chosen colour is shown this far toward white
    constexpr float       kRingLift = 3.0f;     // the rune ring lies this far over the ground (world units)
    constexpr float       kWardMargin = 60.0f;  // a bubble's radius past its foundation's (clear of the timber band at +4)

    struct Colour
    {
        float r{ 1.0f }, g{ 1.0f }, b{ 1.0f };
    };
    inline Colour Pale(const Colour& c) { return { c.r + (1.0f - c.r) * kPale, c.g + (1.0f - c.g) * kPale, c.b + (1.0f - c.b) * kPale }; }

    // a ripple a_age seconds after the hit: flares in 60 ms, the hex patch opens from a third of its size over 0.35 s (uv scale
    // 3 -> 1, clamped texture), whiter at first, faded out by 1.0 s
    struct RippleState
    {
        float  alpha{ 0.0f }, uvScale{ 1.0f };
        Colour colour{};
    };
    inline RippleState RippleCurve(float a_age, const Colour& a_c)
    {
        if (a_age < 0.0f || a_age >= 1.0f) {
            return {};
        }
        float rise = std::min(1.0f, a_age / 0.06f);
        rise = rise * rise * (3.0f - 2.0f * rise);
        const float fade = std::pow(1.0f - a_age, 1.6f);
        const float k = std::min(1.0f, a_age / 0.35f);
        const float open = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);
        const float w = 0.45f * (1.0f - std::min(1.0f, a_age / 0.25f));
        return { rise * fade, 3.0f - 2.0f * open, { a_c.r + (1.0f - a_c.r) * w, a_c.g + (1.0f - a_c.g) * w, a_c.b + (1.0f - a_c.b) * w } };
    }

    // the rotation (row-major) that turns the ripple cap (built round +x) to face direction d (unit)
    inline std::array<float, 9> Basis(float dx, float dy, float dz)
    {
        float ux = 0.0f, uy = 0.0f, uz = 1.0f;
        if (std::abs(dz) > 0.95f) {
            uy = 1.0f, uz = 0.0f;
        }
        float yx = uy * dz - uz * dy, yy = uz * dx - ux * dz, yz = ux * dy - uy * dx;  // up x d
        const float yl = std::sqrt(yx * yx + yy * yy + yz * yz);
        yx /= yl, yy /= yl, yz /= yl;
        const float zx = dy * yz - dz * yy, zy = dz * yx - dx * yz, zz = dx * yy - dy * yx;  // d x y
        return { dx, yx, zx, dy, yy, zy, dz, yz, zz };  // columns: d, y, z
    }

    // where the rune ring goes in the mesh: a_groundBelow is the ground under the rim minus the ward's centre (world units),
    // a_scale the reference's scale; the ring node sits at that height (+ the lift) and is scaled so the ring meets the shell
    struct Base
    {
        float z{ 0.0f }, scale{ 1.0f };
    };
    inline Base BasePlacement(float a_groundBelow, float a_scale, float a_modelR)
    {
        float z = (a_groundBelow + kRingLift) / std::max(a_scale, 0.01f);
        z = std::clamp(z, -0.30f * a_modelR, 0.05f * a_modelR);
        const float f = std::sqrt(std::max(0.0f, 1.0f - (z / a_modelR) * (z / a_modelR)));
        return { z, f };
    }

    // does the segment p0 -> p1 (relative to the centre) cross the sphere of radius r? where (the first crossing)
    inline bool SegmentCrossesSphere(float x0, float y0, float z0, float x1, float y1, float z1, float r, float& hx, float& hy, float& hz)
    {
        const float d0 = std::sqrt(x0 * x0 + y0 * y0 + z0 * z0), d1 = std::sqrt(x1 * x1 + y1 * y1 + z1 * z1);
        if ((d0 - r) * (d1 - r) > 0.0f) {
            return false;
        }
        const float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
        const float a = dx * dx + dy * dy + dz * dz;
        if (a < 1e-6f) {
            return false;
        }
        const float b = 2.0f * (x0 * dx + y0 * dy + z0 * dz), c = x0 * x0 + y0 * y0 + z0 * z0 - r * r;
        const float disc = std::max(0.0f, b * b - 4.0f * a * c);
        const float sq = std::sqrt(disc);
        float       t = (-b - sq) / (2.0f * a);
        if (t < 0.0f || t > 1.0f) {
            t = (-b + sq) / (2.0f * a);
        }
        t = std::clamp(t, 0.0f, 1.0f);
        hx = x0 + t * dx, hy = y0 + t * dy, hz = z0 + t * dz;
        return true;
    }
}

// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Host test for the 0.43.0 plinth (src/PlinthMath.h) on sloped and bumpy ground, levelled the way the camp levels it
// (flat to R + kLevelMargin, a smoothstep ramp, drawn through the game's 128-unit LAND triangles) and not levelled:
//  - the walking top is 64-128 units (3-6 ft) over the highest ground under it (80 by default)
//  - the wall's foot is at least kSkirtMargin under the LOWEST ground round it (no floating edge, no underside on any side)
//  - every stair flight that is placed meets the ground: no daylight under it, its foot at or under the ground
//  - the main stairs face the lowest side
//  - ground too steep to stand flush is refused (Fail), never placed with a gap
#include "../src/PlinthMath.h"
#include <cstdio>

using namespace Plinth;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s  [%s]\n", __FILE__, __LINE__, #c, g_case); ++fails; } } while (0)
static char  g_case[160];
static float g_R, g_slope, g_syaw, g_bump;
static bool  g_lev;
static float Orig(float x, float y)
{
    float dx, dy;
    Dir(g_syaw, dx, dy);
    return -(x * dx + y * dy) * std::tan(g_slope * kPi / 180.0f) + g_bump * std::sin(x / 230.0f) * std::cos(y / 310.0f);
}
static float Vtx(float x, float y)
{
    const float o = Orig(x, y);
    if (!g_lev) return o;
    const float d = std::hypot(x, y), flat = g_R + kLevelMargin, ramp = 192.0f;
    float       w = 1.0f;
    if (d > flat) { const float t = std::clamp(1.0f - (d - flat) / ramp, 0.0f, 1.0f); w = t * t * (3 - 2 * t); }
    return o * (1.0f - w);
}
static float Land(float x, float y)
{
    const float S = 128.0f, ox = 37.0f, oy = -51.0f;
    const float gx = (x - ox) / S, gy = (y - oy) / S, fx = std::floor(gx), fy = std::floor(gy), u = gx - fx, v = gy - fy;
    const float x0 = fx * S + ox, y0 = fy * S + oy;
    const float h00 = Vtx(x0, y0), h10 = Vtx(x0 + S, y0), h01 = Vtx(x0, y0 + S), h11 = Vtx(x0 + S, y0 + S);
    return u + v <= 1.0f ? h00 + (h10 - h00) * u + (h01 - h00) * v : h11 + (h01 - h11) * (1 - u) + (h10 - h11) * (1 - v);
}

static int Run(float R, float slope, float syaw, float bump, bool lev, bool expectOk)
{
    g_R = R, g_slope = slope, g_syaw = syaw, g_bump = bump, g_lev = lev;
    std::snprintf(g_case, sizeof g_case, "R%.0f slope %.0f@%.0f bump %.0f %s", R, slope, syaw, bump, lev ? "levelled" : "unlevelled");
    const auto at = [](float x, float y) { return Land(x, y); };
    const auto g = Probe(at, R);
    const float yaw = StairYaw(at, R);
    const auto p = Make(R, g, yaw);
    if (!expectOk) {
        CHECK(p.fail != Fail::kNone);
        return 0;
    }
    CHECK(p.fail == Fail::kNone);
    // the top: 3-6 ft over the highest ground anywhere under the plinth (a fine scan, not only the probe's samples)
    float hi = -1e9f, lo = 1e9f;
    for (float r = 0; r <= R + 0.5f; r += 16.0f)
        for (int i = 0; i < 128; ++i) { const float a = 2 * kPi * i / 128; hi = std::max(hi, Land(r * std::sin(a), r * std::cos(a))); }
    for (const float r : { R - 30.0f, R, R + 24.0f })  // the wall's face and just outside it
        for (int i = 0; i < 256; ++i) { const float a = 2 * kPi * i / 256; lo = std::min(lo, Land(r * std::sin(a), r * std::cos(a))); }
    CHECK(p.top - hi >= kRiseMin - 4.0f && p.top - hi <= kRiseMax);
    // the skirt: the wall's foot under the lowest ground round it, with the margin (allow the probe's sampling a few units)
    CHECK(p.bottom <= lo - kSkirtMargin + 8.0f);
    // the wall: rings of two halves; every ring's halves centred on the camp
    int walls = 0, stairs = 0;
    for (const auto& q : p.pieces) {
        if (q.form == kBaseForm) {
            ++walls;
            float cx, cy;
            Rot(q.yawDeg, 0.0f, kBaseCy * q.scale, cx, cy);
            CHECK(std::hypot(q.x + cx, q.y + cy) < 0.5f);
        } else if (q.form == kStairForm) {
            ++stairs;
            CHECK(q.scale >= 1.0f - 1e-3f && q.scale <= kStairMaxScale + 1e-3f);
        }
    }
    CHECK(walls == 2 * p.rings && p.rings >= 1 && p.rings <= kMaxRings);
    CHECK(stairs >= 3 - p.sidesDropped && p.sidesDropped == 0);
    // every flight: the step where it meets the ground is at or under the ground, its underside never shows before that
    for (const auto& q : p.pieces) {
        if (q.form != kStairForm) continue;
        float dx, dy;
        Dir(q.yawDeg + 180.0f, dx, dy);  // down the flight, outward
        const float topZ = q.z + kStairTop * q.scale;
        const float bottomZ = q.z + kStairBottom * q.scale;
        const float d0 = std::hypot(q.x, q.y) - kStairLandingNear * q.scale;
        bool        met = false;
        for (int i = 0; i <= 32 && !met; ++i) {
            const float t = i / 32.0f, d = d0 + (kStairLandingNear - kStairFootY) * q.scale * t;
            const float gr = Land(dx * d, dy * d), step = topZ - kStairRise * q.scale * t;
            met = gr >= step - 14.0f;
            if (!met) CHECK(gr >= bottomZ - 14.0f);  // the flat underside is under the ground until then
        }
        // a chained (upper) flight ends on the next one's landing; only flights whose foot is near the ground must meet it
        bool upper = false;
        for (const auto& o : p.pieces)
            upper = upper || (o.form == kStairForm && &o != &q && std::fabs(o.yawDeg - q.yawDeg) < 0.1f && std::hypot(o.x, o.y) > std::hypot(q.x, q.y));
        if (!upper) CHECK(met);
    }
    // the main stairs face (one of) the lowest side(s)
    float dx, dy;
    Dir(p.stairYaw, dx, dy);
    const float gStairs = Land(dx * (R + 200), dy * (R + 200)), gFar = Land(-dx * (R + 200), -dy * (R + 200));
    CHECK(gStairs <= gFar + 14.0f);
    // the clearing reaches past each flight
    CHECK(p.clear.size() == 3u);
    return 1;
}

int main()
{
    int n = 0;
    for (const float R : { 435.0f, 696.0f, 1044.0f })
        for (const float slope : { 0.0f, 4.0f, 8.0f, 12.0f, 15.0f })
            for (const float syaw : { 0.0f, 37.0f, 135.0f, 250.0f })
                for (const float bump : { 0.0f, 24.0f }) n += Run(R, slope, syaw, bump, true, true);
    for (const float R : { 435.0f })
        for (const float syaw : { 0.0f, 90.0f, 200.0f }) n += Run(R, 18.0f, syaw, 24.0f, true, true);
    // not levelled (terrain shaping off, or the level could not be queued): gentle ground still stands flush on a deep skirt
    for (const float slope : { 0.0f, 5.0f, 10.0f })
        for (const float syaw : { 0.0f, 120.0f }) n += Run(435.0f, slope, syaw, 16.0f, false, true);
    // too steep without levelling: refused, never left floating
    Run(435.0f, 25.0f, 0.0f, 0.0f, false, false);
    Run(1044.0f, 22.0f, 70.0f, 0.0f, false, false);
    std::printf("test_plinth: %d placement(s) checked, %s\n", n, fails ? "FAILED" : "all checks passed");
    return fails ? 1 : 0;
}

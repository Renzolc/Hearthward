// Hearthward 0.43.0: print a plinth plan (src/PlinthMath.h) over a synthetic terrain, for render.py and the flush checks.
// usage: plan <radius> <slopeDeg> <slopeYawDeg> <bump> <levelled 0|1>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "../../src/PlinthMath.h"
#include <cstdio>
#include <cstdlib>
static float g_R, g_slope, g_syaw, g_bump;
static bool  g_lev;
static float Orig(float x, float y)  // a plane tilted toward g_syaw plus rolling bumps
{
    float dx, dy;
    Plinth::Dir(g_syaw, dx, dy);
    const float t = std::tan(g_slope * Plinth::kPi / 180.0f);
    return -(x * dx + y * dy) * t + g_bump * std::sin(x / 230.0f) * std::cos(y / 310.0f);
}
static float Vtx(float x, float y)  // a LAND vertex after the camp's levelling (flat R + kLevelMargin, smoothstep ramp 192)
{
    const float o = Orig(x, y);
    if (!g_lev) return o;
    const float d = std::hypot(x, y), flat = g_R + Plinth::kLevelMargin, ramp = 192.0f;
    float w = 1.0f;
    if (d > flat) { const float t = std::clamp(1.0f - (d - flat) / ramp, 0.0f, 1.0f); w = t * t * (3 - 2 * t); }
    return o + (0.0f - o) * w;  // the camp's ground is 0 (the centre)
}
static float Land(float x, float y)  // the 128-unit LAND grid, two triangles per square (as the game draws it)
{
    const float S = 128.0f, ox = 37.0f, oy = -51.0f;  // grid not centred on the camp
    const float gx = (x - ox) / S, gy = (y - oy) / S, fx = std::floor(gx), fy = std::floor(gy), u = gx - fx, v = gy - fy;
    const float x0 = fx * S + ox, y0 = fy * S + oy;
    const float h00 = Vtx(x0, y0), h10 = Vtx(x0 + S, y0), h01 = Vtx(x0, y0 + S), h11 = Vtx(x0 + S, y0 + S);
    return u + v <= 1.0f ? h00 + (h10 - h00) * u + (h01 - h00) * v : h11 + (h01 - h11) * (1 - u) + (h10 - h11) * (1 - v);
}
int main(int argc, char** argv)
{
    if (argc < 6) return 2;
    g_R = std::atof(argv[1]), g_slope = std::atof(argv[2]), g_syaw = std::atof(argv[3]), g_bump = std::atof(argv[4]), g_lev = std::atoi(argv[5]) != 0;
    // what the game sees when it plans: levelled -> the planned shape (Vtx through the grid); else the land as it is
    const auto at = [](float x, float y) { return Land(x, y); };
    const auto g = Plinth::Probe(at, g_R);
    const float yaw = Plinth::StairYaw(at, g_R, Plinth::TopFor(g.hi));
    const auto p = Plinth::Make(g_R, g, yaw, 0xD9Du);  // 0.44.0: the medium-size dirt foundation mesh stands for any
    std::printf("{\"R\":%g,\"hi\":%g,\"lo\":%g,\"top\":%g,\"rimTop\":%g,\"bottom\":%g,\"rings\":%d,\"flights\":%d,\"stairYaw\":%g,\"stairScale\":%g,\"footDist\":%g,\"footGround\":%g,\"fail\":%d,\"pieces\":[",
        g_R, g.hi, g.lo, p.top, p.rimTop, p.bottom, p.rings, p.flights, p.stairYaw, p.stairScale, p.stairFootDist, p.stairFootGround, int(p.fail));
    for (std::size_t i = 0; i < p.pieces.size(); ++i) {
        const auto& q = p.pieces[i];
        std::printf("%s{\"form\":%u,\"own\":%d,\"x\":%g,\"y\":%g,\"z\":%g,\"yaw\":%g,\"s\":%g}", i ? "," : "", q.form, int(q.own), q.x, q.y, q.z, q.yawDeg, q.scale);
    }
    std::printf("],\"grid\":{\"step\":32,\"half\":%d,\"h\":[", int(g_R + 900));
    const int half = int(g_R + 900);
    bool first = true;
    for (int y = -half; y <= half; y += 32) for (int x = -half; x <= half; x += 32) { std::printf("%s%.1f", first ? "" : ",", Land(float(x), float(y))); first = false; }
    std::printf("]}}\n");
}

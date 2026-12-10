// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Host test for 0.45.0 bug 7 (src/skybuild/terrain/HearthwardFootprint.h RestoreDensityArea): ground levelled under a
// camp, saved and loaded (the density co-save drops the stroke history), then packed up.
//  - after the load, removing the camp's stroke by id finds nothing (the 0.44 bug)
//  - restoring by area puts every sample inside the disk back to the original ground: no terrain change is left
//  - a kept disk (another standing site) inside the area is left levelled; outside the kept disk the ground is back
//  - a second area restore is a no-op
#include "terrain/TerrainDensitySerialization.h"
#include "terrain/TerrainStroke.h"
#include "terrain/HearthwardFootprint.h"
#include <cstdio>

using namespace SkyBuild::Terrain;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static Volume Slope()
{
    Volume v;
    v.origin = { 4096.F, -8192.F, 0.F };
    for (int y = 0; y < Side; ++y)
        for (int x = 0; x < Side; ++x)
            v.heights[y * Side + x] = 1000.F + 0.35F * x * Step + 30.F * std::sin(y * 0.3F);  // a slope with bumps
    v.SetBounds();
    return v;
}
static Volume SaveLoad(const Volume& a_v)
{
    auto       bytes = EncodeDensity(a_v);
    Volume     out;
    const bool ok = DecodeDensity(bytes, out);
    CHECK(ok);
    return out;
}
static std::size_t Modified(const Volume& a_v, float a_x, float a_y, float a_r, bool a_inside)
{
    std::size_t n = 0;
    for (int y = 0; y < DensitySide; ++y)
        for (int x = 0; x < DensitySide; ++x) {
            const float wx = a_v.origin.x + (x - 1) * Step, wy = a_v.origin.y + (y - 1) * Step;
            const bool  in = std::hypot(wx - a_x, wy - a_y) <= a_r;
            if (in == a_inside && a_v.density->modified[y * DensitySide + x]) {
                ++n;
            }
        }
    return n;
}
int main()
{
    const Vec   camp{ 4096.F + 2048.F, -8192.F + 2048.F, 0.F };
    const float flat = 600.F, ramp = 384.F, target = 1000.F + 0.35F * 32 * Step;
    const std::uint64_t stroke = 41;
    {  // (a) level, save, load, pack up
        auto v = Slope();
        CHECK(ApplyDensityFootprint(v, camp, flat, ramp, target, stroke));
        CHECK(HasTerrainChanges(v));
        CheckpointDensity(v);
        auto loaded = SaveLoad(v);
        CHECK(HasTerrainChanges(loaded));
        CHECK(loaded.density->strokes.empty());  // the history is gone after a load
        const Brush sel{ {}, 160, false, 0, stroke };
        CHECK(RemoveStroke(loaded, sel).empty());  // 0.44: the stroke-id restore removes nothing
        CHECK(HasTerrainChanges(loaded));
        const auto n = RestoreDensityArea(loaded, camp, flat + ramp, {});
        CHECK(n > 0);
        CHECK(!HasTerrainChanges(loaded));  // the ground is back
        CHECK(RestoreDensityArea(loaded, camp, flat + ramp, {}) == 0);  // again: nothing to do
        // and it survives another save and load unchanged
        CheckpointDensity(loaded);
        auto again = SaveLoad(loaded);
        CHECK(!HasTerrainChanges(again));
        std::printf("  restore after reload: %zu samples reset, no change left\n", n);
    }
    {  // (b) a lair stands overlapping the camp's disk: its part stays levelled
        auto v = Slope();
        const Vec lair{ camp.x + 700.F, camp.y, 0.F };
        CHECK(ApplyDensityFootprint(v, camp, flat, ramp, target, stroke));
        CHECK(ApplyDensityFootprint(v, lair, 300.F, ramp, target + 40.F, stroke + 1));
        CheckpointDensity(v);
        auto       loaded = SaveLoad(v);
        const auto keepR = 300.F + ramp;
        const auto n = RestoreDensityArea(loaded, camp, flat + ramp, { KeptDisk{ lair.x, lair.y, keepR } });
        CHECK(n > 0);
        CHECK(Modified(loaded, lair.x, lair.y, keepR, true) > 0);  // the lair's ground is untouched
        // outside the lair's disk, inside the camp's: back to the original
        std::size_t left = 0;
        for (int y = 0; y < DensitySide; ++y)
            for (int x = 0; x < DensitySide; ++x) {
                const float wx = loaded.origin.x + (x - 1) * Step, wy = loaded.origin.y + (y - 1) * Step;
                if (std::hypot(wx - camp.x, wy - camp.y) <= flat + ramp && std::hypot(wx - lair.x, wy - lair.y) > keepR &&
                    loaded.density->modified[y * DensitySide + x]) {
                    ++left;
                }
            }
        CHECK(left == 0);
        std::printf("  restore beside a standing lair: %zu samples reset, the lair's disk kept\n", n);
    }
    {  // (c) same session (history kept): stroke removal and the area pass agree
        auto v = Slope();
        CHECK(ApplyDensityFootprint(v, camp, flat, ramp, target, stroke));
        const Brush sel{ {}, 160, false, 0, stroke };
        CHECK(!RemoveStroke(v, sel).empty());
        CHECK(!HasTerrainChanges(v));
        CHECK(RestoreDensityArea(v, camp, flat + ramp, {}) == 0);
    }
    if (fails) {
        std::printf("test_terrain_restore: %d FAILED\n", fails);
        return 1;
    }
    std::printf("test_terrain_restore: OK\n");
    return 0;
}

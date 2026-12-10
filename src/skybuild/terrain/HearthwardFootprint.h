// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo (port and modifications)
// Based on SkyBuild by Sokco, https://github.com/Sokco/SkyBuild - Copyright (C) 2026 sokco816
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

// Hearthward addition to the SkyBuild terrain port. Derived from
// SkyBuild's ApplyDensitySurface (src/terrain/TerrainDensity.h, (c) Sokco,
// GPL-3.0-or-later). Written by Renzo, 2026; distributed under
// GPL-3.0-or-later.
//
// SkyBuild's level brush moves the surface toward a height by a strength per
// pulse with a fixed falloff and a 512-unit radius. A lair needs one exact,
// repeatable edit: a fully flat disk at the floor height plus a smooth ramp
// back to the original ground. The density writing rules (sweep only the cells
// between the old and new surface, keep cave air when cutting, merge into one
// named stroke, record a valid marker brush) are SkyBuild's, unchanged.
#pragma once
#include "terrain/TerrainDensity.h"

namespace SkyBuild::Terrain {
inline bool ApplyDensityFootprint(Volume &volume, Vec center, float flatRadius,
                                  float ramp, float target,
                                  std::uint64_t strokeId) {
  const Brush marker{{center.x, center.y, target}, 512.F, true, 1.F, strokeId};
  if (!Finite(marker.center) || !std::isfinite(flatRadius) ||
      !std::isfinite(ramp) || flatRadius < 0 || ramp < Step ||
      flatRadius + ramp > 3 * CellSize || !strokeId ||
      strokeId >= (std::uint64_t(1) << 62) - 1)
    throw std::runtime_error("Invalid lair footprint");
  InitializeDensity(volume);
  volume.bottom =
      std::min(volume.bottom, std::floor((target - 2 * Step) / Step) * Step);
  volume.top = std::max(volume.top, std::ceil((target + 2 * Step) / Step) * Step);
  if (!volume.Valid())
    throw std::runtime_error("Terrain level height limit reached");
  GrowDensity(volume);
  const auto &grid = *volume.density->current;
  const float bound = volume.density->bound;
  const auto &strokes = volume.density->strokes;
  const auto *stroke =
      !strokes.empty() && strokes.back()->marker.stroke == strokeId
          ? strokes.back().get()
          : nullptr;
  std::vector<DensityChange> updates;
  for (int y = 0; y < DensitySide; ++y)
    for (int x = 0; x < DensitySide; ++x) {
      const float dx = volume.origin.x + (x - 1) * Step - center.x;
      const float dy = volume.origin.y + (y - 1) * Step - center.y;
      const float distance = std::sqrt(dx * dx + dy * dy);
      if (distance >= flatRadius + ramp)
        continue;
      const unsigned xy = unsigned(y * DensitySide + x);
      const auto height = HighestDensityColumn(grid, xy);
      if (!height)
        continue;
      const auto initial = stroke ? LevelColumnStart(grid, xy, stroke) : height;
      if (!initial)
        continue;
      float weight = 1;
      if (distance > flatRadius) {
        const float t = std::clamp(1 - (distance - flatRadius) / ramp, 0.F, 1.F);
        weight = t * t * (3 - 2 * t);
      }
      const float next = *initial + (target - *initial) * weight;
      if (std::abs(next - *height) < 0.5F)
        continue;
      const bool raising = next > *height;
      const int low =
          std::max(grid.low, int(std::floor(std::min(*height, next) / Step)));
      const int high =
          std::min(grid.high, int(std::ceil(std::max(*height, next) / Step)));
      for (int z = low; z <= high; ++z) {
        const DensityNode node{z, xy};
        const auto before = grid.At(node);
        const float plane = std::clamp(z * Step - next, -bound, bound);
        const float after =
            !raising && before > 0 && z * Step < *height ? before : plane;
        if (after != before)
          updates.push_back({node, before, after});
      }
    }
  std::sort(updates.begin(), updates.end(),
            [](const auto &a, const auto &b) { return a.node < b.node; });
  return CommitDensityChanges(volume, marker, updates);
}
// Hearthward 0.45.0 (bug 7): restore by area, not by stroke history. Loading a save starts a new undo session (the stroke
// list is dropped), so a pack-up after a reload found no stroke to remove and left the ground levelled. This puts every
// sample inside the disk (centre, radius: the footprint's flat disk plus its ramp) back to the cell's original grid,
// except samples inside any kept disk (another standing site's footprint). It records one marker stroke like any edit.
// Returns the number of samples reset (0: nothing differed).
struct KeptDisk {
  float x{}, y{}, radius{};
};
inline std::size_t RestoreDensityArea(Volume &volume, Vec center, float radius,
                                      const std::vector<KeptDisk> &keep) {
  if (!volume.density || !Finite(center) || !std::isfinite(radius) ||
      radius <= 0)
    return 0;
  const auto &cache = *volume.density;
  const auto &grid = *cache.current;
  const auto &original = *cache.original;
  if (original.low != grid.low || original.high != grid.high)
    throw std::runtime_error("Terrain original grid does not match");
  std::vector<DensityChange> updates;
  for (int y = 0; y < DensitySide; ++y)
    for (int x = 0; x < DensitySide; ++x) {
      const unsigned xy = unsigned(y * DensitySide + x);
      if (!cache.modified[xy])
        continue;
      const float wx = volume.origin.x + (x - 1) * Step;
      const float wy = volume.origin.y + (y - 1) * Step;
      if (std::hypot(wx - center.x, wy - center.y) > radius)
        continue;
      if (std::any_of(keep.begin(), keep.end(), [&](const KeptDisk &k) {
            return std::hypot(wx - k.x, wy - k.y) <= k.radius;
          }))
        continue;
      for (int z = grid.low; z <= grid.high; ++z) {
        const DensityNode node{z, xy};
        const auto before = grid.At(node), after = original.At(node);
        if (before != after)
          updates.push_back({node, before, after});
      }
    }
  if (updates.empty())
    return 0;
  std::sort(updates.begin(), updates.end(),
            [](const auto &a, const auto &b) { return a.node < b.node; });
  const Brush marker{{center.x, center.y, (grid.low + grid.high) * 0.5F * Step},
                     std::clamp(radius, 16.F, 512.F), false, 1.F, 0};
  CommitDensityChanges(volume, marker, updates);
  return updates.size();
}
} // namespace SkyBuild::Terrain


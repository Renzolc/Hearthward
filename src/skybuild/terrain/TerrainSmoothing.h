// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

#pragma once
#include "terrain/TerrainDensity.h"
#include <map>
namespace SkyBuild::Terrain {
struct DensitySnapshot {
  std::vector<Volume> volumes;
  std::map<std::tuple<float, float, float>, std::optional<float>> samples;
  std::optional<float> CanonicalSample(Vec world) {
    const auto value = Sample(world);
    if (!value)
      return {};
    return CanonicalDensityValue(*value, [&](int x, int y, int z) {
      return Sample(world + Vec{x * Step, y * Step, z * Step});
    });
  }
  std::optional<float> Sample(Vec world) {
    const auto key = std::tuple{world.x, world.y, world.z};
    if (const auto found = samples.find(key); found != samples.end())
      return found->second;
    std::optional<float> result;
    for (const auto &volume : volumes) {
      if (!volume.density || world.x < volume.origin.x ||
          world.y < volume.origin.y || world.x >= volume.origin.x + CellSize ||
          world.y >= volume.origin.y + CellSize)
        continue;
      const auto &grid = *volume.density->current;
      const int z = int(std::lround(world.z / Step));
      if (z < grid.low || z > grid.high)
        break;
      const unsigned x =
          unsigned(std::lround((world.x - volume.origin.x) / Step)) + 1;
      const unsigned y =
          unsigned(std::lround((world.y - volume.origin.y) / Step)) + 1;
      result = grid.At({z, y * DensitySide + x});
      break;
    }
    samples.emplace(key, result);
    return result;
  }
};
} // namespace SkyBuild::Terrain

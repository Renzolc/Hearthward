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
#include "terrain/TerrainVolume.h"
namespace SkyBuild::Terrain {
struct LandscapeGeometry {
  std::vector<Vec> vertices;
  std::vector<std::array<std::uint16_t, 3>> triangles;
};
// Borrow the exact native index list, validating the shared LAND index buffer
// identity when Skyrim omits per-shape CPU indices. Use only during capture.
const std::uint16_t *LandscapeIndices(RE::BSTriShape *geometry,
                                      const RE::BSGraphics::TriShape *renderer);
// Positions/triangles only. No material, UV, texture weights, bins or logging.
LandscapeGeometry CaptureLandscapeGeometry(RE::BSTriShape *geometry);
} // namespace SkyBuild::Terrain

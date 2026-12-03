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
#include "navmesh/generation/MeshBuilder.h"

namespace SkyBuild::Navmesh {
struct SpatialIndex {
  std::uint32_t size{};
  Point minimum{}, maximum{};
  float columnLength{}, rowLength{};
  std::vector<std::vector<std::uint16_t>> buckets;
  [[nodiscard]] const std::vector<std::uint16_t> *At(Point point) const;
};
struct IndexResult {
  SpatialIndex index;
  std::string error;
  [[nodiscard]] bool Valid() const { return error.empty(); }
};
[[nodiscard]] IndexResult BuildSpatialIndex(const Mesh &mesh,
                                            std::uint32_t size = 16);
} // namespace SkyBuild::Navmesh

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
inline constexpr float RECAST_CELL_SIZE = 8.0F;
inline constexpr int RECAST_RADIUS_CELLS = 2;
inline constexpr int RECAST_BORDER_CELLS = RECAST_RADIUS_CELLS + 1;
inline constexpr float RECAST_CONTOUR_ERROR_CELLS = 1.0F;
// Border/erosion plus one contour-error cell: the simplified raster boundary
// must remain outside the actual replacement footprint.
inline constexpr float RECAST_CONTEXT_HALO =
    (RECAST_BORDER_CELLS + RECAST_CONTOUR_ERROR_CELLS) * RECAST_CELL_SIZE;
[[nodiscard]] BuildResult
GenerateRecast(const BuildInput &input,
               const std::function<bool()> &cancelled = {});
// Rasterize owned collision polygons and original walkable context. Skyrim
// retains responsibility for pathfinding and all runtime navigation.
[[nodiscard]] BuildResult
BuildRecast(const BuildInput &input,
            const std::function<bool()> &cancelled = {});
[[nodiscard]] BuildResult
RecastSampledSurface(const Mesh &mesh,
                     const std::function<bool()> &cancelled = {});
} // namespace SkyBuild::Navmesh

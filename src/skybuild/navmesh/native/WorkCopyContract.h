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
#include "navmesh/generation/AuthoredTopology.h"
namespace SkyBuild::Navmesh {
// Full graph materialization is stricter than the engine's worker copy30245.
// Keep every owned topology field visible rather than accepting count equality.
inline std::vector<std::string> WorkCopyDifferences(const AuthoredMesh &source,
                                                    const AuthoredMesh &work) {
  std::vector<std::string> differences;
  if (source.formID != work.formID)
    differences.emplace_back("identity");
  if (source.nativeDependencies != work.nativeDependencies)
    differences.emplace_back("cut-dependencies");
  if (source.vertices != work.vertices)
    differences.emplace_back("vertices");
  if (source.triangles != work.triangles)
    differences.emplace_back("triangles");
  if (source.portals != work.portals)
    differences.emplace_back("portals");
  if (source.coverTriangles != work.coverTriangles)
    differences.emplace_back("cover");
  if (source.doorTriangles != work.doorTriangles)
    differences.emplace_back("door-portals");
  if (source.closedDoorTriangles != work.closedDoorTriangles)
    differences.emplace_back("closed-doors");
  return differences;
}
} // namespace SkyBuild::Navmesh

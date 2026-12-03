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
struct IndexRemap {
  // Complete old-to-new permutations. Empty means preserve existing indices.
  std::vector<std::uint16_t> vertices, triangles;
};
struct RemappedTopology {
  std::map<std::uint32_t, AuthoredMesh> meshes;
  std::string error;
  [[nodiscard]] bool Valid() const { return error.empty(); }
};
// Detached, all-or-nothing graph remapping. Retains directed portals and opaque
// traversal words. Does not register forms, publish buffers or modify
// originals. Index-changing edits with native overlap/special-link dependencies
// are rejected until their auxiliary native records have a verified remapping
// implementation.
[[nodiscard]] RemappedTopology
RemapAuthoredIndices(const std::map<std::uint32_t, AuthoredMesh> &originals,
                     const std::map<std::uint32_t, IndexRemap> &changes);
} // namespace SkyBuild::Navmesh

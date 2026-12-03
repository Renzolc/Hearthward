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
struct DeferredPortal {
  std::uint32_t sourceMesh{};
  std::uint16_t sourceTriangle{};
  unsigned sourceSide{};
  AuthoredPortal destination;
  Point a, b;
};
struct DoorRecordSources {
  std::vector<std::uint16_t> doors, closedDoors;
};
struct PartitionedMesh {
  // Each output door record explicitly names its original native record.
  // A subdivided unresolved placeholder can retain all authored descendants.
  std::map<std::uint32_t, DoorRecordSources> doorRecordSources;
  std::map<std::uint32_t, AuthoredMesh> meshes;
  // Generated triangle -> owning native form/local triangle. Explicit mapping
  // is required: sampled surfaces cannot silently inherit an arbitrary form.
  std::vector<std::pair<std::uint32_t, std::uint16_t>> triangles;
  // A boundary split can create multiple native faces for one generated face.
  // Empty means no splits; otherwise entries include the first face above.
  std::vector<std::vector<std::pair<std::uint32_t, std::uint16_t>>>
      triangleFragments;
  // Owned descriptors only. Native edges stay closed until a fresh loaded
  // neighbor permits reconstruction; these are never native pointer bindings.
  std::vector<DeferredPortal> deferredPortals;
  std::string error;
  [[nodiscard]] bool Valid() const { return error.empty(); }
};
// Converts local generated adjacency into per-form local adjacency and ordinary
// reciprocal portals. Ownership is supplied by the caller. Does not restore
// authored doors/cover/undo records or publish anything into the engine.
[[nodiscard]] PartitionedMesh
PartitionGeneratedMesh(const Mesh &mesh,
                       const std::vector<std::uint32_t> &owners);
} // namespace SkyBuild::Navmesh

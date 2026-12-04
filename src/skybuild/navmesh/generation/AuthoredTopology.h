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
#include <map>

namespace SkyBuild::Navmesh {
struct AuthoredTriangle {
  std::array<std::uint16_t, 3> vertices{};
  // Link flag set: extra-edge record index. Otherwise: local triangle index.
  std::array<std::uint16_t, 3> edges{0xFFFF, 0xFFFF, 0xFFFF};
  std::uint16_t flags{}, traversal{};
  bool operator==(const AuthoredTriangle &) const = default;
};
struct AuthoredPortal {
  std::uint32_t type{}, targetMesh{};
  std::uint16_t targetTriangle{};
  // Reserved slot in historical diagnostic files. Native93306/91274 load only
  // type, target form and target face;30266 copies those same ten bytes. The
  // final two native bytes are not portable topology, including special links.
  std::uint16_t auxiliary{};
  bool operator==(const AuthoredPortal &other) const {
    return type == other.type && targetMesh == other.targetMesh &&
           targetTriangle == other.targetTriangle;
  }
};
// Owned, per-form metadata. No engine pointers enter worker code.
struct AuthoredMesh {
  std::uint32_t formID{};
  bool nativeDependencies{};
  std::vector<Point> vertices;
  std::vector<AuthoredTriangle> triangles;
  std::vector<AuthoredPortal> portals;
  std::vector<std::uint16_t> coverTriangles;
  std::vector<std::uint16_t> doorTriangles, closedDoorTriangles;
  bool operator==(const AuthoredMesh &) const = default;
};
struct TopologyAudit {
  std::size_t localEdges{}, externalEdges{}, reciprocalPortals{};
  std::size_t unloadedTargets{}, specialLinks{}, coverRecords{}, errors{};
  std::size_t overlappingTriangles{}, asymmetricPortals{};
  std::string firstError;
  std::map<std::string, std::size_t> errorCounts;
  [[nodiscard]] bool Valid() const { return errors == 0; }
  [[nodiscard]] bool OrdinaryReciprocalTopology() const {
    return Valid() && unloadedTargets == 0 && specialLinks == 0 &&
           asymmetricPortals == 0 && overlappingTriangles == 0;
  }
};
// Hearthward 0.24.5: some authored navmeshes (0401B42B in Solstheim cell
// 0400EE0C) carry a local edge whose neighbour does not link back. The game
// tolerates that; the audit below rejects it. This repairs the WORKING COPY
// only: such an edge becomes a border (unlinked) edge, so the copy stays
// internally consistent. The game's records and the engine's navmesh are never
// written. Out-of-range links and every other defect are left for the audit.
// Returns the number of edges turned into borders.
std::size_t RepairNonReciprocalLocalEdges(AuthoredMesh &mesh);
// Hearthward 0.24.5: a portal edge whose destination triangle does not exist
// in the (loaded) target mesh (0403C69F) is turned into a border edge in the
// working copy, and so is any portal edge of the target mesh that points back at
// it, so the repair introduces no one-sided portal. Works on the whole map;
// nothing in the game is written. Returns the number of edges cleared.
std::size_t
RepairDanglingPortalDestinations(
    std::map<std::uint32_t, AuthoredMesh> &meshes,
    std::map<std::uint32_t, std::size_t> *report = nullptr); // edges per mesh
// Missing target meshes are reported separately, never treated as verified.
[[nodiscard]] TopologyAudit
AuditAuthoredTopology(const std::map<std::uint32_t, AuthoredMesh> &meshes);
// Mirrors native builder 91071: cover candidates are selected by traversal
// bits in the combined flag word, excluding overlapping triangles.
[[nodiscard]] std::vector<std::uint16_t>
BuildAuthoredCover(const std::vector<AuthoredTriangle> &triangles);
// Native cutting can compact extra-edge slots without changing surface links.
// Compare referenced portal values rather than their transient array indices.
[[nodiscard]] bool SameAuthoredSurface(const AuthoredMesh &a,
                                       const AuthoredMesh &b);
} // namespace SkyBuild::Navmesh

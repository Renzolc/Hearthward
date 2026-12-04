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
#include "navmesh/generation/AuthoredBasisStore.h"
#include "navmesh/generation/AuthoredSourceCompatibility.h"
#include <format>
#include <mutex>
#include <set>
namespace SkyBuild::Navmesh {
// Geometry source only. Native cut inputs, bindings and publication authority
// belong to a different transaction; they cannot be inferred from this result.
struct AuthoredGenerationBasis {
  std::map<std::uint32_t, AuthoredMesh> topology;
  std::map<std::uint32_t, std::shared_ptr<const Baseline>> baselines;
  std::map<std::uint32_t, std::pair<std::string, std::uint64_t>> provenance;
  // Runtime annotation witnesses; never serialized as geometry or authority
  // to ignore arbitrary triangle flags.
  std::map<std::uint32_t, std::set<std::uint32_t>> doorFaces;
  std::string error;
  bool Valid() const { return error.empty(); }
};
// Hearthward 0.24.5: repair flawed authored portals in a working copy and say so
// once per navmesh.
inline void RepairAndReportPortals(std::map<std::uint32_t, AuthoredMesh> &meshes) {
  std::map<std::uint32_t, std::size_t> repaired;
  if (!RepairDanglingPortalDestinations(meshes, &repaired))
    return;
  static std::mutex warnedMutex;
  static std::set<std::uint32_t> warned;
  const std::scoped_lock lock(warnedMutex);
  for (const auto &[id, count] : repaired)
    if (warned.insert(id).second)
      spdlog::warn("Navmesh {:08X}: {} portal edge(s) lead to a triangle that "
                   "does not exist in the target navmesh (flawed authored "
                   "data); treating them as unlinked borders in the working "
                   "copy. The game's record is not modified.",
                   id, count);
}
inline AuthoredGenerationBasis PrepareAuthoredGenerationBasis(
    const std::map<std::uint32_t, std::shared_ptr<const AuthoredBasisRecord>>
        &records,
    const std::set<std::uint32_t> &selected) {
  AuthoredGenerationBasis result;
  auto fail = [](std::string error) {
    AuthoredGenerationBasis failed;
    failed.error = std::move(error);
    return failed;
  };
  for (const auto &[id, record] : records) {
    if (!record || !id || id != record->mesh.formID || id >= 0xFF000000 ||
        record->mesh.nativeDependencies || record->plugin.empty() ||
        !record->loadSequence)
      return fail("Missing or invalid authored record provenance");
    result.topology.emplace(id, record->mesh);
    for (const auto *faces :
         {&record->mesh.doorTriangles, &record->mesh.closedDoorTriangles})
      for (const auto face : *faces)
        result.doorFaces[id].insert(face);
    result.provenance.emplace(id,
                              std::pair{record->plugin, record->loadSequence});
  }
  // Hearthward 0.24.5: flawed authored portals become borders in this copy.
  RepairAndReportPortals(result.topology);
  const auto audit = AuditAuthoredTopology(result.topology);
  if (!audit.Valid()) {
    std::string detail;
    for (const auto &[reason, count] : audit.errorCounts)
      detail += std::format("{}{} x{}", detail.empty() ? "" : ", ", reason, count);
    return fail("Authored record topology: " + audit.firstError + " (" +
                detail + ")");
  }
  if (audit.overlappingTriangles)
    return fail("Authored overlap requires explicit source semantics");
  for (auto id : selected) {
    const auto found = result.topology.find(id);
    if (found == result.topology.end())
      return fail("Selected authored record is unavailable");
    auto baseline = std::make_shared<Baseline>();
    baseline->formID = id;
    baseline->mesh.vertices = found->second.vertices;
    for (std::size_t index = 0; index < found->second.triangles.size();
         ++index) {
      const auto &face = found->second.triangles[index];
      Triangle triangle;
      triangle.flags = face.flags;
      triangle.source = {id, static_cast<std::uint32_t>(index)};
      for (unsigned side = 0; side < 3; ++side) {
        triangle.vertices[side] = face.vertices[side];
        triangle.neighbors[side] =
            (face.flags & (1U << side)) || face.edges[side] == 0xFFFF
                ? -1
                : face.edges[side];
      }
      baseline->mesh.triangles.push_back(triangle);
    }
    result.baselines.emplace(id, std::move(baseline));
  }
  return result;
}
// Runtime doors are bindings over authored faces, not generation geometry.
// Keep baselines immutable; only the topology passed to native reconstruction
// receives this explicitly witnessed overlay. Appended cut faces need an
// independently resolved door anchor and are rejected rather than guessed.
inline std::string ApplyAuthoredDoorBindings(
    AuthoredGenerationBasis &basis,
    const std::map<std::uint32_t, AuthoredMesh> &observed) {
  auto topology = basis.topology;
  auto doorFaces = basis.doorFaces;
  for (auto &[id, source] : topology) {
    const auto live = observed.find(id);
    if (live == observed.end())
      return "Missing live binding source";
    const auto prefix = CompareAuthoredGeometryPrefix(source, live->second);
    if (!prefix.Matches())
      return "Authored source geometry changed: " + prefix.error;
    for (const auto *bindings :
         {&live->second.doorTriangles, &live->second.closedDoorTriangles})
      for (const auto face : *bindings) {
        if (face >= source.triangles.size())
          return "Runtime door binding requires an authored-face anchor";
        doorFaces[id].insert(face);
      }
    source.doorTriangles = live->second.doorTriangles;
    source.closedDoorTriangles = live->second.closedDoorTriangles;
    for (const auto face : source.closedDoorTriangles)
      source.triangles[face].flags |= 0x1000U;
  }
  basis.topology = std::move(topology);
  basis.doorFaces = std::move(doorFaces);
  return {};
}
} // namespace SkyBuild::Navmesh

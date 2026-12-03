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
#include "navmesh/publication/NativeFormOwnership.h"
#include <set>
namespace SkyBuild::Navmesh {
// Synchronous, thread-local query overlay. Owns scratch lists; never changes
// TESObjectCELL::navMeshes. Outside cells are excluded; a missing or aliased
// declared cell remains an explicit cohort coverage failure.
class NativeCellQueryView {
public:
  // Native path searches may encounter pinned, unbound predecessors. Give
  // each search an owned eligible-only snapshot without editing live lists.
  NativeCellQueryView();
  static void Initialize();
  explicit NativeCellQueryView(
      const std::map<RE::TESObjectCELL *, RE::NavMeshArray> &cells);
  ~NativeCellQueryView();
  NativeCellQueryView(const NativeCellQueryView &) = delete;
  NativeCellQueryView &operator=(const NativeCellQueryView &) = delete;
  [[nodiscard]] std::size_t Hits() const { return hits; }
  [[nodiscard]] std::size_t Misses() const { return misses; }
  [[nodiscard]] std::size_t CohortMisses() const { return cohortMisses; }
  [[nodiscard]] std::size_t OutsideQueries() const {
    return misses - cohortMisses;
  }

private:
  static RE::NavMeshArray *Lookup(RE::TESObjectCELL *cell);
  std::map<RE::TESObjectCELL *, RE::NavMeshArray> cells;
  std::set<RE::FormID> cellIDs;
  std::size_t hits{}, misses{}, cohortMisses{};
  bool pathQuery{};
  NativeCellQueryView *previous{};
};
} // namespace SkyBuild::Navmesh

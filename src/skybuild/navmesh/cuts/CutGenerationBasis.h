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
#include "navmesh/cuts/CutUndoReplay.h"
#include <set>
namespace SkyBuild::Navmesh {
// Owned preparation data only. Portable metadata has no native cut bookkeeping;
// pendingCutMeshes MUST be reapplied before any native publication is
// permitted.
struct CutGenerationBasis {
  std::map<std::uint32_t, AuthoredMesh> portableTopology;
  std::map<std::uint32_t, std::shared_ptr<const Baseline>> baselines;
  std::set<std::uint32_t> pendingCutMeshes;
  std::size_t pendingCuts{};
  std::string error;
  [[nodiscard]] bool Valid() const { return error.empty(); }
};
[[nodiscard]] CutGenerationBasis PrepareCutGenerationBasis(
    const std::map<std::uint32_t, AuthoredMesh> &originals,
    const NativeCutSnapshot &cuts, const std::set<std::uint32_t> &cellMeshes,
    const std::map<std::uint32_t, AuthoredMesh> *validatedSessionBasis =
        nullptr);
} // namespace SkyBuild::Navmesh

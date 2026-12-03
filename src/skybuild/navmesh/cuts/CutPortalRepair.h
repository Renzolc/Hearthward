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
namespace SkyBuild::Navmesh {
struct CutPortalRepair {
  std::map<std::uint32_t, AuthoredMesh> meshes;
  std::size_t redirected{}, closed{};
  std::string error;
  [[nodiscard]] bool Valid() const { return error.empty(); }
};
// Repairs only existing authored connections, using explicit native face/edge
// replacement records. One authored edge can have several surviving segments;
// match them within that provenance by boundary intervals. No proximity search
// or new authored connections. Ambiguous many-to-one segments remain rejected.
[[nodiscard]] CutPortalRepair RepairCutPortals(
    const std::map<std::uint32_t, AuthoredMesh> &before,
    const std::map<std::uint32_t, AuthoredMesh> &cut,
    const std::map<std::uint32_t, std::vector<CutUndoRecord>> &records);
} // namespace SkyBuild::Navmesh

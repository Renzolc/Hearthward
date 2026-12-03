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
#include <cstdint>
namespace SkyBuild::Navmesh {
struct EngineBoundaryEvidence {
  bool expectedManager{}, pauseReady{}, publicationWriteOwned{},
      workerAuditAvailable{};
  std::uint32_t submitted{}, completed{}, activeWorkers{}, activeLoads{};
  std::uint32_t preparedWork{};
  bool preparedWorkObserved{};
  bool loadAuditAvailable{}, observationsStable{};
  // Evidence classification only, not a native lifetime/exclusion certificate.
  bool Candidate() const {
    return expectedManager && pauseReady && publicationWriteOwned &&
           workerAuditAvailable && loadAuditAvailable && observationsStable &&
           preparedWorkObserved && !preparedWork && !submitted && !completed &&
           !activeWorkers && !activeLoads;
  }
};
} // namespace SkyBuild::Navmesh

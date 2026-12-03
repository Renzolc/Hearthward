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
#include <set>
#include <string>
namespace SkyBuild::Navmesh {
struct NativeOriginalView;
}
namespace SkyBuild::Navmesh::NativeReplacement {
[[nodiscard]] bool CopyOriginalView(NativeOriginalView &out,
                                    std::string &error);
[[nodiscard]] bool Prepare();
[[nodiscard]] bool Install(void *) noexcept;
[[nodiscard]] bool Restore(void *) noexcept;
[[nodiscard]] bool RestoreForStreaming(void *) noexcept;
[[nodiscard]] bool ReconcileMembership(void *) noexcept;
[[nodiscard]] bool NeedsMembershipReconciliation();
[[nodiscard]] bool Installed();
[[nodiscard]] bool DependsOnCell(RE::FormID cell);
[[nodiscard]] std::set<RE::FormID>
ReadyDeferredConnections(const std::set<RE::FormID> &cells);
// Cohort association, including native successors not yet strongly retained.
[[nodiscard]] bool TracksMesh(const RE::NavMesh *mesh);
[[nodiscard]] bool TracksRetiredMesh(const RE::NavMesh *mesh);
void SceneReset();
void FinishPending();
void SceneLoaded();
[[nodiscard]] std::string Status();
[[nodiscard]] std::string RetirementStatus();
[[nodiscard]] bool ReclaimRetired(void *) noexcept;
} // namespace SkyBuild::Navmesh::NativeReplacement

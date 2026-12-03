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
// Same ready pause and publication lock as CaptureNativeTopology. Neither
// establishes all native-writer exclusion. Raw shared status is separated from
// mesh-local materialization using geometry and ownership witnesses. Owns only
// decoded values: no native undo, clone, reference retention or publication.
[[nodiscard]] NativeCutSnapshot CaptureNativeCuts(
    const RE::BSTArray<RE::BSTSmartPointer<RE::BSNavmesh>> &loaded);
// Borrowed-target census permits distinct native instances with the same ID.
// Caller owns every source and holds the publication pause/lock. Returned
// pointers are comparison tokens only; target memory is never dereferenced.
[[nodiscard]] std::set<const RE::BSNavmesh *>
CaptureCutBorrowedTargets(const std::vector<const RE::BSNavmesh *> &sources);
} // namespace SkyBuild::Navmesh

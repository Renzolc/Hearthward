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
#include <optional>
namespace SkyBuild::Navmesh {
// Legacy decoded record values. CutMaterialization independently models
// mesh-local effects; publication integration awaits full binding validation.
// 93310 writes 1 before construction completes. 93311 writes 3 before the
// enclosing 91152 removal/compaction/reapplication transaction completes.
// Interpreting them requires a separately established coherent capture.
// See RuntimeRedesign.md; DecodeCutLifecycle alone provides no such proof.
enum class CutLifecycle : std::uint32_t { Applied = 1, Undone = 3 };
[[nodiscard]] inline std::optional<CutLifecycle>
DecodeCutLifecycle(std::uint32_t value) {
  switch (value) {
  case 1:
    return CutLifecycle::Applied;
  case 3:
    return CutLifecycle::Undone;
  default:
    return std::nullopt;
  }
}
} // namespace SkyBuild::Navmesh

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
namespace SkyBuild::Navmesh {
// 93329/93311 emit borrowed BSNavmesh pointers during direct cut operations.
// 30612 subsequently converts them to BSNavmeshInfo pointers before queueing
// its task. At that later boundary use NativeDerivedWork::Edge instead; equal
// record sizes do not make the pointer domains interchangeable.
struct NativeCutEdge {
  RE::BSNavmesh *mesh{};
  std::uint16_t triangle{};
  std::array<std::byte, 6> padding{};
  std::uint32_t edge{};
  std::array<std::byte, 4> tail{};
};
static_assert(sizeof(NativeCutEdge) == 24);
static_assert(offsetof(NativeCutEdge, triangle) == 8);
static_assert(offsetof(NativeCutEdge, edge) == 16);
struct NativeCutEffects {
  RE::BSTArray<NativeCutEdge> first, second;
  [[nodiscard]] bool Empty() const { return first.empty() && second.empty(); }
};
static_assert(sizeof(NativeCutEffects) == 48);
static_assert(offsetof(NativeCutEffects, second) == 24);
} // namespace SkyBuild::Navmesh

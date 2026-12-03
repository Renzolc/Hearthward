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
enum class CutEffectDomain { Invalid, BeforeOnly, AfterOnly, Both };
// Effects describe an operation transition, not necessarily surviving geometry.
// A missing bound means the mesh was outside the retained operation cohort;
// zero is a known empty mesh. No earlier generation's maximum is accepted.
inline CutEffectDomain ClassifyCutEffect(std::uint32_t triangle,
                                         std::uint32_t edge,
                                         std::optional<std::uint32_t> before,
                                         std::optional<std::uint32_t> after) {
  if (edge >= 3 || !before || !after)
    return CutEffectDomain::Invalid;
  const bool inBefore = triangle < *before, inAfter = triangle < *after;
  if (inBefore && inAfter)
    return CutEffectDomain::Both;
  if (inBefore)
    return CutEffectDomain::BeforeOnly;
  if (inAfter)
    return CutEffectDomain::AfterOnly;
  return CutEffectDomain::Invalid;
}
} // namespace SkyBuild::Navmesh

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
#include <array>
#include <cstddef>
#include <cstdint>
namespace SkyBuild::Terrain::Grass {
// Bottled/Community Shaders Common/GrassInstance.hlsli CullGroup layout.
struct PackedGrassGroup {
  std::array<float, 3> origin;
  float fadeStart;
  std::uint32_t sourceStart, count;
  bool Valid(std::size_t available) const {
    return count > 0 && count <= 64 && sourceStart <= available &&
           count <= available - sourceStart;
  }
};
static_assert(sizeof(PackedGrassGroup) == 24);
static_assert(offsetof(PackedGrassGroup, sourceStart) == 16);
} // namespace SkyBuild::Terrain::Grass

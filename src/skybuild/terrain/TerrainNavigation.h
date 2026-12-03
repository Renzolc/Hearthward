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
#include "terrain/TerrainSurface.h"
#include <memory>
namespace SkyBuild::Terrain {
// Game-thread capture; workers retain immutable published geometry only.
struct NavigationCell {
  std::uint32_t cellID{};
  Volume volume;
  std::array<std::shared_ptr<const TerrainSurface>, 16> surfaces;
};
std::vector<NavigationCell> CaptureNavigation(std::uint32_t worldspaceID);
bool NavigationBusy();
} // namespace SkyBuild::Terrain

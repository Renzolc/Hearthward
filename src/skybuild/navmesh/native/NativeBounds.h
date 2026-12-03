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
// Conservative native search bounds. Optional reduced surface arrays stay
// empty; the engine's point/distance queries then use their AABB fallback.
[[nodiscard]] std::array<float, 6> BuildNativeBounds(RE::BSNavmeshInfo &info,
                                                     const RE::BSNavmesh &mesh);
[[nodiscard]] std::string
ValidateNativeBounds(const RE::BSNavmeshInfo &info, const RE::BSNavmesh &mesh,
                     const std::array<float, 6> &expected);
} // namespace SkyBuild::Navmesh

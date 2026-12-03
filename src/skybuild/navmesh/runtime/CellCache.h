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
#include "navmesh/generation/MeshBuilder.h"
#include <map>
#include <span>
#include <set>

namespace SkyBuild::Navmesh {
struct PlacementStamp {
  std::uint32_t reference{}, base{};
  std::array<float, 7> transform{}; // position, rotation, scale
  bool operator==(const PlacementStamp &) const = default;
};
struct CachedCell {
  std::vector<Baseline> originals; // uncut, immutable, authored form IDs
  Mesh modified;                   // owned geometry; no runtime form IDs
  std::vector<PlacementStamp> placements;
};
using CellCache = std::map<std::uint32_t, CachedCell>;
inline constexpr std::size_t MAX_CELL_CACHE_BYTES = 64 * 1024 * 1024;
// Committed navigation survives placement edits. Only the original basis
// determines whether its saved geometry can be restored into this scene.
// A caller may supply checked authored/runtime door-face witnesses. Only the
// native door-state bit on those exact source faces is then an annotation.
[[nodiscard]] bool CacheOriginalsMatch(
    const CachedCell &cache,
    const std::vector<std::shared_ptr<const Baseline>> &originals,
    const std::map<std::uint32_t, std::set<std::uint32_t>> &doorFaces = {});
[[nodiscard]] std::string CacheOriginalsMismatch(
    const CachedCell &cache,
    const std::vector<std::shared_ptr<const Baseline>> &originals,
    const std::map<std::uint32_t, std::set<std::uint32_t>> &doorFaces = {});
[[nodiscard]] std::vector<std::uint8_t> EncodeCellCache(const CellCache &cache);
// Decode into a new map so malformed/unresolved records cannot partially
// overwrite the current save's cache. IDs resolve through SKSE on load.
[[nodiscard]] CellCache DecodeCellCache(
    std::span<const std::uint8_t> bytes,
    const std::function<std::optional<std::uint32_t>(std::uint32_t)> &resolve);
} // namespace SkyBuild::Navmesh

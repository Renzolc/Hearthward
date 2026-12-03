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
#include <span>
#include <stdexcept>
#include <vector>
namespace SkyBuild::Navmesh {
// Geometry-derived work is version-specific. Registration retries are NOT
// supplied here: they express persistent intent and must not be discarded.
template <class Record, class Identity>
std::vector<Record>
PreserveOutsideGeometryWork(std::span<const Record> records,
                            const std::set<Identity> &changed) {
  std::vector<Record> kept;
  kept.reserve(records.size());
  for (const auto &record : records) {
    if (!record.info)
      throw std::runtime_error("Geometry work has a null navigation identity");
    if (!changed.contains(record.info))
      kept.push_back(record); // Outside identities remain opaque.
  }
  return kept;
}
} // namespace SkyBuild::Navmesh

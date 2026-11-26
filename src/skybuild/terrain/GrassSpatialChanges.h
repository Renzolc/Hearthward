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
#include <algorithm>
#include <cstdint>
#include <deque>
#include <optional>

namespace SkyBuild::Terrain::Grass {
struct GrassBounds {
  float left, bottom, right, top;
  bool Overlaps(const GrassBounds &b) const {
    return left <= b.right && right >= b.left && bottom <= b.top &&
           top >= b.bottom;
  }
  void Include(const GrassBounds &b) {
    left = std::min(left, b.left);
    bottom = std::min(bottom, b.bottom);
    right = std::max(right, b.right);
    top = std::max(top, b.top);
  }
};
// A short, bounded journal lets infrequently drawn buffers catch up safely.
// Falling behind the journal or switching worlds deliberately forces refresh.
struct SpatialChanges {
  struct Change {
    std::uint64_t revision;
    std::optional<GrassBounds> area;
    bool full;
  };
  std::deque<Change> journal;
  void Add(std::uint64_t revision, std::optional<GrassBounds> area, bool full) {
    journal.push_back({revision, area, full});
    if (journal.size() > 32)
      journal.pop_front();
  }
  bool AffectsSince(std::uint64_t revision, const GrassBounds &area) const {
    if (!revision || journal.empty() || revision < journal.front().revision - 1)
      return true;
    for (const auto &change : journal)
      if (change.revision > revision &&
          (change.full || (change.area && change.area->Overlaps(area))))
        return true;
    return false;
  }
};
} // namespace SkyBuild::Terrain::Grass

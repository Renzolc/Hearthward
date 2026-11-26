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

namespace SkyBuild::Terrain {
// One bounded collision stage per cell. Brush input waits for the complete
// visual/collision cycle; there is no FIFO of brush pulses.
struct CollisionQueue {
  std::array<bool, 16> dirty{}, changed{};
  unsigned cursor{};
  bool Pending() const {
    for (bool value : dirty)
      if (value)
        return true;
    return false;
  }
  void Queue(unsigned index) { dirty[index] = changed[index] = true; }
  int Next() const {
    for (unsigned i = 0; i < dirty.size(); ++i) {
      const auto index = (cursor + i) % dirty.size();
      if (dirty[index])
        return static_cast<int>(index);
    }
    return -1;
  }
  void Complete(unsigned index) {
    dirty[index] = false;
    cursor = (index + 1) % dirty.size();
  }
  void Published() { changed.fill(false); }
};
} // namespace SkyBuild::Terrain

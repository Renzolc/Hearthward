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
#include <chrono>
#include <cstdint>
#include <map>
#include <set>

namespace SkyBuild::Navmesh {
// Attachment notifications can precede cell readiness. Coalesce bursts and
// allow a short retry window, without polling historical caches while idle.
class AttachmentRestoreSchedule {
public:
  using Clock = std::chrono::steady_clock;
  void Wake(std::uint32_t cell) {
    if (cell)
      pending[cell] = 4;
  }
  bool Due(Clock::time_point now) const {
    return !pending.empty() && now >= next;
  }
  std::set<std::uint32_t> Cells() const {
    std::set<std::uint32_t> cells;
    for (const auto &[cell, attempts] : pending)
      cells.insert(cell);
    return cells;
  }
  void Scanned(Clock::time_point now) {
    for (auto it = pending.begin(); it != pending.end();) {
      if (--it->second == 0)
        it = pending.erase(it);
      else
        ++it;
    }
    next = now + std::chrono::milliseconds(250);
  }

private:
  std::map<std::uint32_t, unsigned> pending;
  Clock::time_point next{};
};
} // namespace SkyBuild::Navmesh

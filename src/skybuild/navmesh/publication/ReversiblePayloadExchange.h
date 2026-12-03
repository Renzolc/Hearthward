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
#include <span>
#include <type_traits>
namespace SkyBuild::Navmesh {
// All exchanges and rollback are allocation-free and noexcept. Inspection may
// fail at any point; exact reverse-order restoration runs before it propagates.
template <class Entry, class Exchange, class Inspect>
void WithExchangedPayloads(std::span<Entry> entries, Exchange exchange,
                           Inspect inspect) {
  static_assert(std::is_nothrow_invocable_v<Exchange &, Entry &>);
  struct Rollback {
    std::span<Entry> entries;
    Exchange &exchange;
    std::size_t changed{};
    ~Rollback() noexcept {
      while (changed)
        exchange(entries[--changed]);
    }
  } rollback{entries, exchange};
  for (auto &entry : entries) {
    exchange(entry);
    ++rollback.changed;
  }
  inspect();
}
} // namespace SkyBuild::Navmesh

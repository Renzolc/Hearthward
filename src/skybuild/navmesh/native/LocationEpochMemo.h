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
#include <type_traits>
namespace SkyBuild::Navmesh {
// Value memo, not object ownership. A reused address can hit only if its
// complete semantic state was observed after native resolution in the same
// geometry epoch. Fixed storage avoids allocation/failure and locks in pathing
// callbacks.
template <class State, std::size_t Capacity = 4096> class LocationEpochMemo {
  static_assert(Capacity > 0 && std::is_trivially_copyable_v<State>);

public:
  bool NeedsResolution(std::uint64_t epoch, std::uintptr_t location,
                       const State &state) const noexcept {
    if (!epoch)
      return false;
    const auto &entry = entries[Index(location)];
    return entry.epoch != epoch || entry.location != location ||
           entry.state != state;
  }
  void Resolved(std::uint64_t epoch, std::uintptr_t location,
                const State &state) noexcept {
    if (epoch)
      entries[Index(location)] = {location, epoch, state};
  }

private:
  static std::size_t Index(std::uintptr_t location) noexcept {
    return ((location >> 4) ^ (location >> 16)) % Capacity;
  }
  struct Entry {
    std::uintptr_t location{};
    std::uint64_t epoch{};
    State state{};
  };
  std::array<Entry, Capacity> entries{};
};
} // namespace SkyBuild::Navmesh

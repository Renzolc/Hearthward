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
#include <atomic>
#include <cstdint>
namespace SkyBuild::Navmesh {
struct WriterObservation {
  std::uint64_t epoch{}, calls{};
  std::uint32_t active{};
  bool operator==(const WriterObservation &) const = default;
};
// Passive evidence only. An unchanged observation is not an exclusion lock.
class WriterObserver {
public:
  void Enter() noexcept {
    epoch.fetch_add(1);
    active.fetch_add(1);
    calls.fetch_add(1);
  }
  void Leave() noexcept {
    active.fetch_sub(1);
    epoch.fetch_add(1);
  }
  [[nodiscard]] WriterObservation Snapshot() const noexcept {
    return {epoch.load(), calls.load(), active.load()};
  }
  [[nodiscard]] static bool Changed(WriterObservation before,
                                    WriterObservation after) noexcept {
    return before.active || after.active || before.epoch != after.epoch ||
           before.calls != after.calls;
  }

private:
  std::atomic_uint64_t epoch{}, calls{};
  std::atomic_uint32_t active{};
};
} // namespace SkyBuild::Navmesh

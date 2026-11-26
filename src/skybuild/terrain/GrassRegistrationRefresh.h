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
#include <cstdint>
#include <optional>

namespace SkyBuild::Terrain::Grass {
// Installed rendering hooks observe AddGroup's returned ID and capture that
// group's data. A refresh replays this notification for an existing group;
// the native insertion is intercepted so its identity and owners stay intact.
class RegistrationRefresh {
public:
  RegistrationRefresh(const void *shape, std::uint32_t index)
      : shape(shape), index(index), previous(current) {
    current = this;
  }
  ~RegistrationRefresh() { current = previous; }
  RegistrationRefresh(const RegistrationRefresh &) = delete;
  RegistrationRefresh &operator=(const RegistrationRefresh &) = delete;
  static std::optional<std::uint32_t> Reuse(const void *shape) {
    if (!current || current->shape != shape)
      return {};
    current->observed = true;
    return current->index;
  }
  bool Observed() const { return observed; }

private:
  const void *shape;
  std::uint32_t index;
  RegistrationRefresh *previous;
  bool observed{};
  inline static thread_local RegistrationRefresh *current{};
};
} // namespace SkyBuild::Terrain::Grass

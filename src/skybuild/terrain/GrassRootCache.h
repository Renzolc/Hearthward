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
#include <cstring>

namespace SkyBuild::Terrain::Grass {
// Only root position affects terrain height. Renderer changes to blade flags,
// spawn times, etc. must be preserved without repeating a surface query.
struct RootHeightCache {
  std::array<std::byte, 18> key{};
  std::uint16_t height{};
  bool valid{};
  float x{}, y{};
  bool Matches(const void *position, const void *origin) const {
    return valid && !std::memcmp(key.data(), position, 6) &&
           !std::memcmp(key.data() + 6, origin, 12);
  }
  template <class Evaluate>
  std::uint16_t Resolve(const void *position, const void *origin, bool refresh,
                        Evaluate evaluate) {
    if (refresh || !Matches(position, origin)) {
      height = evaluate();
      std::memcpy(key.data(), position, 6);
      std::memcpy(key.data() + 6, origin, 12);
      valid = true;
    }
    return height;
  }
};
} // namespace SkyBuild::Terrain::Grass

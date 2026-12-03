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
#include <cstring>
namespace SkyBuild::Navmesh {
// Cut data +0x20: XYZ, quaternion, inverse transform and local/world bounds.
// XYZ's fourth word and the trailing alignment bytes are uninitialized in
// constructor 91378. +0x94 is native processing bookkeeping; +0x98/99 are
// flags. A transfer also requires the exact retained collision body and
// auxiliary.
inline bool SameCutTransferShape(const std::array<std::byte, 0x80> &a,
                                 const std::array<std::byte, 0x80> &b) {
  return !std::memcmp(a.data(), b.data(), 0x0C) &&
         !std::memcmp(a.data() + 0x10, b.data() + 0x10, 0x64) &&
         !std::memcmp(a.data() + 0x78, b.data() + 0x78, 2);
}
} // namespace SkyBuild::Navmesh

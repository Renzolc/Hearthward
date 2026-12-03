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
#include <cassert>
#include <cstring>
namespace SkyBuild::Navmesh {
// Native single-pointer strong-reference ABI. Caller exclusively owns the slot
// and retains BOTH inputs separately, so releasing its old reference cannot
// destroy an object or run a native callback. Not an engine exclusion
// mechanism.
template <class T>
void ReplaceRetainedReferenceSlot(void *storage, T *replacement) noexcept {
  T *prior{};
  std::memcpy(&prior, storage, sizeof(prior));
  assert(prior && replacement);
  replacement->IncRefCount();
  std::memcpy(storage, &replacement, sizeof(replacement));
  prior->DecRefCount();
}
} // namespace SkyBuild::Navmesh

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
// NavMesh inherits two allocator families. A final full-form intrusive release
// must dispatch its primary TESForm destructor, as native cell arrays do.
namespace SkyBuild::Navmesh {
inline void ReleaseNativeFormReference(RE::NavMesh *value) {
  if (value->DecRef() == 0)
    delete static_cast<RE::TESForm *>(value);
}
} // namespace SkyBuild::Navmesh

template <>
inline void
RE::BSTSmartPointerIntrusiveRefCount<RE::NavMesh>::Release(RE::NavMesh *value) {
  SkyBuild::Navmesh::ReleaseNativeFormReference(value);
}

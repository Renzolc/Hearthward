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
#include <set>
namespace SkyBuild::Navmesh::NativeLocationCache {
// Hooks delegate normally unless a publication marks an info obsolete.
// Retired forms and infos remain pinned. Pointer guards do not establish
// a safe runtime FormID-reuse boundary.
[[nodiscard]] bool Initialize();
[[nodiscard]] bool Available();
[[nodiscard]] bool HasObsoleteInfos() noexcept;
using Obsolete = std::set<const RE::BSNavmeshInfo *>;
[[nodiscard]] std::shared_ptr<const Obsolete>
Prepare(const Obsolete &infos, const Obsolete &revived = {});
void Publish(std::shared_ptr<const Obsolete> infos) noexcept;
// Published generated infos stay pinned. Classify tokens without dereferencing
// obsolete engine pointers. Caller holds the publication write lock.
void RememberGenerated(const Obsolete &infos);
[[nodiscard]] Obsolete ObsoleteGenerated();
// Native-pause diagnostics restore this exact cohort, including a null one.
[[nodiscard]] std::shared_ptr<const Obsolete> CaptureObsolete() noexcept;
// Future stable-identity backend only: call inside the verified publication
// barrier after changing geometry. No object pointer/lifetime is used as a
// generation stamp. The legacy backend leaves this tracking disabled.
void PublishGeometryChange() noexcept;
void DisableGeometryTracking() noexcept;
} // namespace SkyBuild::Navmesh::NativeLocationCache

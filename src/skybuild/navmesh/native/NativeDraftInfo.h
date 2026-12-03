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
namespace SkyBuild::Navmesh {
class NativeGraphDraft;
// Navigation-detached info for a just-created island form. Never inserted into
// NavMeshInfoMap or a cell's navmesh list; destroyed before its owning form.
class NativeDraftInfo {
public:
  ~NativeDraftInfo();
  [[nodiscard]] static std::unique_ptr<NativeDraftInfo>
  Create(RE::NavMesh &form, std::string &error);
  [[nodiscard]] bool Matches(const RE::NavMesh &form) const;
  [[nodiscard]] std::string ValidationError(const RE::NavMesh &form,
                                            bool published = false) const;
  [[nodiscard]] static bool Registered(RE::FormID id);
  [[nodiscard]] bool Refresh(RE::NavMesh &form, std::string &error);

private:
  friend class NativeGraphDraft;
  friend class NativePublication;
  void PopulateConnected(RE::NavMesh &form);
  void PrepareBounds(RE::NavMesh &form);
  std::optional<std::array<float, 6>> bounds;
  bool connected{};
  RE::BSNavmeshInfo *info{};
};
} // namespace SkyBuild::Navmesh

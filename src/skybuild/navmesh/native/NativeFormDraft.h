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
#include "navmesh/generation/MeshBuilder.h"
#include "navmesh/publication/NativeFormOwnership.h"
namespace SkyBuild::Navmesh {
class NativeGeometry;
class NativeDraftInfo;
class NativeGraphDraft;
class NativePublication;
// Game-thread owned native form. The engine factory assigns a runtime ID and
// enters the general TESForm lookup, but this draft is never added to a cell or
// navigation registry. Its native destructor removes the general lookup entry.
class NativeFormDraft {
public:
  ~NativeFormDraft();
  static std::unique_ptr<NativeFormDraft>
  Create(const Mesh &mesh, const RE::BSTSmartPointer<RE::BSPathingCell> &parent,
         std::string &error);
  [[nodiscard]] RE::FormID ID() const { return runtimeID; }
  [[nodiscard]] bool Matches() const;
  [[nodiscard]] std::string ValidationError(bool published = false) const;

private:
  friend class NativeGraphDraft;
  friend class NativePublication;
  struct FormDeleter {
    void operator()(RE::NavMesh *value) const;
  };
  std::unique_ptr<RE::NavMesh, FormDeleter> form;
  RE::FormID runtimeID{};
  std::unique_ptr<NativeGeometry> expected;
  // Destroy info first: its native destructor clears the form's backlink.
  std::unique_ptr<NativeDraftInfo> navigationInfo;
};
namespace NativeFormPreparation {
[[nodiscard]] std::unique_ptr<NativeGraphDraft> TakeGraphForReplacement();
[[nodiscard]] bool Prepare();
[[nodiscard]] bool Pending();
[[nodiscard]] bool PendingReady();
void Clear();
void Finish();
[[nodiscard]] std::string Status();
} // namespace NativeFormPreparation
} // namespace SkyBuild::Navmesh

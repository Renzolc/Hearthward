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
#include <map>
#include <set>
#include <vector>
namespace SkyBuild::Navmesh {
// Caller holds the native pause/locks and has validated the cohort with
// CaptureNativeCutReferences. Prepare every slot before Apply; Commit keeps
// the exchange, otherwise destruction restores all original references.
class NativeCutOwnerTransfer {
public:
  using Mapping = std::map<RE::NiRefObject *, RE::NiRefObject *>;
  NativeCutOwnerTransfer(
      const RE::BSTArray<RE::BSTSmartPointer<RE::BSNavmesh>> &cohort,
      const Mapping &mapping);
  ~NativeCutOwnerTransfer();
  NativeCutOwnerTransfer(const NativeCutOwnerTransfer &) = delete;
  NativeCutOwnerTransfer &operator=(const NativeCutOwnerTransfer &) = delete;
  void Apply() noexcept;
  void Commit() noexcept;
  [[nodiscard]] std::size_t Size() const { return slots.size(); }

private:
  struct Slot {
    void *storage;
    RE::NiPointer<RE::NiRefObject> before, after;
  };
  std::vector<Slot> slots;
  bool applied{};
};
} // namespace SkyBuild::Navmesh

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
#include "navmesh/generation/AuthoredBasisStore.h"
#include "navmesh/generation/AuthoredSourceCompatibility.h"
namespace SkyBuild::Navmesh {
// Ownership reconciliation follows native full-form transfers. Both retained
// and current forms may contain different cut epochs. Identity is established
// by the same pinned authored surface, not by reversing either epoch's shared
// undo objects. This does NOT validate live bindings, cut owners or cell lists;
// the native transaction checks those independently before changing journals.
inline std::string
ValidateAuthoredTransfer(const AuthoredBasisSnapshot &records,
                         const std::map<std::uint32_t, AuthoredMesh> &before,
                         const std::map<std::uint32_t, AuthoredMesh> &after) {
  if (!records.Complete() || before.empty() || before.size() != after.size())
    return "Authored transfer cohort is incomplete";
  for (const auto &[id, prior] : before) {
    const auto source = records.records.find(id);
    const auto current = after.find(id);
    if (source == records.records.end() || !source->second ||
        current == after.end())
      return "Authored transfer source identity is missing: " +
             std::to_string(id);
    for (const auto *view : {&prior, &current->second}) {
      const auto prefix =
          CompareAuthoredGeometryPrefix(source->second->mesh, *view);
      if (!prefix.Matches())
        return "Authored transfer surface " + std::to_string(id) + ": " +
               prefix.error;
    }
  }
  return {};
}
} // namespace SkyBuild::Navmesh

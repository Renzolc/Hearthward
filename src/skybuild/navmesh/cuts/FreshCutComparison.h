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
#include "navmesh/cuts/CutUndoReplay.h"
#include <set>
namespace SkyBuild::Navmesh {
// Compare private rebuilds across fresh input allocation. Tokens may change;
// topology, lifecycle evidence and ownership relationships must not change.
// This is owned evidence comparison, never an authorization to publish.
inline bool FreshCutResultsMatch(
    const NativeCutSnapshot &before, const NativeCutSnapshot &after,
    const std::map<std::uint64_t, std::uint64_t> &inputRenaming) {
  std::set<std::uint64_t> destinations;
  for (const auto &[source, destination] : inputRenaming)
    if (!source || !destination || source == destination ||
        !destinations.insert(destination).second)
      return false;
  auto renamed = before;
  auto rename = [&](std::uint64_t &identity) {
    const auto found = inputRenaming.find(identity);
    if (found == inputRenaming.end())
      return false;
    identity = found->second;
    return true;
  };
  for (auto &[id, records] : renamed.records)
    for (auto &record : records)
      if (!rename(record.observedDataIdentity))
        return false;
  for (auto &[id, owners] : renamed.ownership)
    for (auto &owner : owners)
      if (!rename(owner.dataIdentity))
        return false;
  if (renamed != after)
    return false;
  // CutUndoRecord equality intentionally ignores observation-only tokens.
  // Compare them explicitly here so a wrong rebuilt owner cannot be accepted.
  for (const auto &[id, records] : renamed.records) {
    const auto &actual = after.records.at(id);
    for (std::size_t index = 0; index < records.size(); ++index)
      if (records[index].observedDataIdentity !=
              actual[index].observedDataIdentity ||
          records[index].observedMaterialization !=
              actual[index].observedMaterialization)
        return false;
  }
  return true;
}
} // namespace SkyBuild::Navmesh

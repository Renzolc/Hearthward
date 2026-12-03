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
#include <cstdint>
#include <map>
#include <set>
namespace SkyBuild::Navmesh {
// Only classifies scheduler observations. This is not writer exclusion or
// permission to release memory; callers still validate native observation
// epochs.
inline bool CanInspectRetirementWork(std::uint32_t prepared,
                                     std::uint32_t dispatched) {
  return prepared == 0 && dispatched == 0;
}
struct RetirementEligibility {
  bool sealed{}, identityMatches{}, infoUnregistered{}, noLiveMembership{};
  bool noCutState{}, noDoorState{}, noUndoBorrowers{},
      noRegisteredCutMembership{};
  bool noDerivedWorkBorrowers{};
  std::uint32_t strongReferences{};
};
// Necessary ownership conditions only, NOT destruction authorization. Native
// destruction recycles IDs; stale ID consumers are not yet retired.
inline bool IsRetirementCandidate(const RetirementEligibility &v) {
  return v.sealed && v.identityMatches && v.infoUnregistered &&
         v.noLiveMembership && v.noCutState && v.noDoorState &&
         v.noUndoBorrowers && v.noRegisteredCutMembership &&
         v.noDerivedWorkBorrowers && v.strongReferences == 1;
}
// Retained geometry must not keep portal IDs into a reclaimed component.
// Source keys are opaque native tokens; IDs remain the portal lookup domain.
inline std::set<std::uint32_t> CloseRetirementCandidates(
    const std::map<std::uintptr_t, std::uint32_t> &eligible,
    const std::map<std::uintptr_t, std::set<std::uint32_t>> &portals) {
  std::set<std::uint32_t> result;
  for (const auto &[token, id] : eligible)
    result.insert(id);
  bool changed;
  do {
    changed = false;
    for (const auto &[source, targets] : portals) {
      const auto owner = eligible.find(source);
      if (owner != eligible.end() && result.contains(owner->second))
        continue;
      for (const auto target : targets)
        changed |= result.erase(target) != 0;
    }
  } while (changed);
  return result;
}
} // namespace SkyBuild::Navmesh

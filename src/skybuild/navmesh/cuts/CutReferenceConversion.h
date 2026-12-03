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
#include "navmesh/cuts/CutReferenceGraph.h"
#include <memory>
#include <type_traits>
namespace SkyBuild::Navmesh {
static_assert(std::is_nothrow_swappable_v<CutReferenceGraph>);
// Owned reference-graph transaction. Exact before-images are required because
// clone-to-canonical substitution is many-to-one and cannot be inverted.
// Native adapters must supply a verified capture/lifetime boundary separately;
// equal graph values do not certify epochs or exclude ABA. No engine writes.
class CutReferenceConversion {
public:
  enum class State { Prepared, Published, Restored };
  [[nodiscard]] static std::unique_ptr<CutReferenceConversion>
  Prepare(const CutReferenceGraph &source,
          const std::map<std::uint64_t, std::uint64_t> &mapping,
          std::string &error,
          const std::map<std::uint64_t, std::uint64_t> &infoMapping = {}) {
    auto transaction =
        std::unique_ptr<CutReferenceConversion>(new CutReferenceConversion);
    if (!RemapCutReferences(source, mapping, transaction->after, error,
                            infoMapping))
      return nullptr;
    transaction->before = source;
    return transaction;
  }
  bool Commit(CutReferenceGraph &actual, std::string &error) {
    if (state != State::Prepared || actual != before) {
      error = "Cut reference source changed or transaction already consumed";
      return false;
    }
    // Allocate before changing any destination. Eventual native adapters must
    // preallocate their own slot journal within a verified engine boundary.
    auto replacement = after;
    using std::swap;
    swap(actual, replacement);
    state = State::Published;
    error.clear();
    return true;
  }
  bool Restore(CutReferenceGraph &actual, std::string &error) {
    if (state != State::Published || actual != after) {
      error =
          "Published cut references changed or restoration already consumed";
      return false;
    }
    auto replacement = before;
    using std::swap;
    swap(actual, replacement);
    state = State::Restored;
    error.clear();
    return true;
  }
  [[nodiscard]] const CutReferenceGraph &Before() const { return before; }
  [[nodiscard]] const CutReferenceGraph &After() const { return after; }
  [[nodiscard]] State CurrentState() const { return state; }

private:
  CutReferenceConversion() = default;
  CutReferenceGraph before, after;
  State state{State::Prepared};
};
} // namespace SkyBuild::Navmesh

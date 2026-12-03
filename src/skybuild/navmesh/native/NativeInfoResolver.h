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
namespace SkyBuild::Navmesh {
// Scoped lookup isolation, not registration/publication. Only this thread and
// these FF IDs can see the detached infos; unknown IDs fail closed in scope.
class NativeInfoResolver {
public:
  explicit NativeInfoResolver(
      const std::map<std::uint32_t, RE::BSNavmeshInfo *> &infos,
      bool allowClearedIdentity = false);
  ~NativeInfoResolver();
  NativeInfoResolver(const NativeInfoResolver &) = delete;
  NativeInfoResolver &operator=(const NativeInfoResolver &) = delete;
  [[nodiscard]] std::size_t Hits() const { return hits; }
  [[nodiscard]] std::size_t Misses() const { return misses; }
  [[nodiscard]] std::uint32_t LastMissingID() const { return lastMissingID; }
  [[nodiscard]] bool Contains(std::uint32_t id, RE::BSNavmeshInfo *info) const {
    const auto found = infos.find(id);
    return found != infos.end() && found->second == info;
  }
  // Authoritative native registration, never the thread's private lookup view.
  // Preserves the native lookup's locking and any pre-existing hook chain.
  [[nodiscard]] static RE::BSNavmeshInfo *
  LookupRegistered(RE::BSNavmeshInfoMap *registry, std::uint32_t id);

private:
  static RE::BSNavmeshInfo *Lookup(RE::BSNavmeshInfoMap *, std::uint32_t,
                                   unsigned);
  static RE::BSNavmeshInfo *FixLookup(RE::BSNavmeshInfoMap *, std::uint32_t);
  static RE::BSNavmeshInfo *ExactLookup(RE::BSNavmeshInfoMap *, std::uint32_t);
  RE::BSNavmeshInfoMap *registry{};
  const std::map<std::uint32_t, RE::BSNavmeshInfo *> &infos;
  std::size_t hits{}, misses{};
  std::uint32_t lastMissingID{};
  // Native30339 clears a private form's ID by explicitly looking up zero.
  // Only the isolated identity protocol opts in; cut lookups stay strict.
  bool allowClearedIdentity{};
};
} // namespace SkyBuild::Navmesh

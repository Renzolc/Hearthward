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
#include <utility>

namespace SkyBuild::Terrain::WeldingPolicy {
struct State {
  const void *mesh{};
  bool honorDisabled{};
};
inline thread_local State *current{};
class Scope {
  State *previous;

public:
  explicit Scope(State *state) : previous(std::exchange(current, state)) {}
  Scope(const Scope &) = delete;
  Scope &operator=(const Scope &) = delete;
  ~Scope() { current = previous; }
};
inline State *For(const void *mesh) {
  return current && current->mesh == mesh ? current : nullptr;
}
// Native WeldingType::None is a supported initializer path, not a fabricated
// "already welded" marker. Restrict the policy to our explicit mesh scope.
inline int EffectiveType(const void *mesh, bool disabled, int requested) {
  const auto state = For(mesh);
  return state && state->honorDisabled && disabled && requested == 0
             ? 6
             : requested;
}
} // namespace SkyBuild::Terrain::WeldingPolicy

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
enum class NavigationCommand { Generate, ApplyCache };
constexpr bool RequiresGameplayPause(NavigationCommand command) {
  return command == NavigationCommand::Generate;
}
struct GenerationWork {
  bool command{}, capture{}, baseline{}, geometryWorker{}, nativePreparation{},
      navigationWaiting{}, requested{};
  [[nodiscard]] constexpr bool Pending() const {
    return command || capture || baseline || geometryWorker ||
           nativePreparation || navigationWaiting || requested;
  }
};
constexpr bool ReleaseGenerationPause(bool owned, bool sceneLoaded,
                                      const GenerationWork &work) {
  return owned && (!sceneLoaded || !work.Pending());
}
} // namespace SkyBuild::Navmesh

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
#include <optional>
#include <utility>
namespace SkyBuild::Navmesh {
// Tracks a request across a native pause that may complete on a later frame
// and the owned worker that follows it. No engine state or worker ownership.
template <class Action> class PreparationHandoff {
public:
  void Begin(Action action) { executing = action; }
  void CompletePause(bool waiting, bool preparationPending) {
    if (waiting)
      return;
    if (preparationPending && executing)
      preparing = executing;
    executing.reset();
  }
  std::optional<Action> TakeReady(bool pending, bool ready) {
    if (!pending)
      preparing.reset();
    if (!ready)
      return std::nullopt;
    return std::exchange(preparing, std::nullopt);
  }
  void Cancel() {
    executing.reset();
    preparing.reset();
  }

private:
  std::optional<Action> executing, preparing;
};
} // namespace SkyBuild::Navmesh

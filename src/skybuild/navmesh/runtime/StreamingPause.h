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
#include "navmesh/runtime/PauseProbe.h"
namespace SkyBuild::Navmesh {
// Synchronous cell teardown cannot yield to the game task queue. Pump the
// native coordinator under our owned request, with no navigation locks held.
template <class Pump, class Clock, class Yield, class Action>
bool WithStreamingPause(SearchPauseAPI api, Pump pump, Clock clock, Yield yield,
                        Action action) {
  if (!api.Valid())
    return false;
  api.request(api.instance);
  struct Release {
    SearchPauseAPI api;
    ~Release() { api.release(api.instance); }
  } release{api};
  const auto started = clock();
  while (!api.ready(api.instance)) {
    if (clock() - started >= 2000)
      return false;
    pump();
    if (!api.ready(api.instance))
      yield();
  }
  return action();
}
} // namespace SkyBuild::Navmesh

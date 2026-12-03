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

#include "navmesh/publication/InPlaceUpdate.h"

#include <utility>

namespace SkyBuild::Navmesh {
InPlaceUpdate::InPlaceUpdate(std::unique_ptr<PreparedUpdate> update, Tick limit)
    : prepared(std::move(update)), timeout(limit) {}

void InPlaceUpdate::Finish(UpdateState result) noexcept {
  state = result;
  lease.reset();
}

UpdateState InPlaceUpdate::Step(UpdateBackend &backend, Tick now) {
  if (state == UpdateState::kPrepared) {
    if (!prepared) {
      Finish(UpdateState::kFailed);
      return state;
    }
    try {
      lease = backend.RequestPause(*prepared);
    } catch (...) {
      Finish(UpdateState::kFailed);
      return state;
    }
    if (!lease) {
      Finish(UpdateState::kUnavailable);
      return state;
    }
    started = now;
    state = UpdateState::kWaiting;
  }
  if (state != UpdateState::kWaiting)
    return state;
  if (now < started || now - started >= timeout) {
    Finish(UpdateState::kTimedOut);
    return state;
  }
  const auto pause = lease->Poll();
  if (pause == PauseState::kWaiting)
    return state;
  if (pause == PauseState::kFailed) {
    Finish(UpdateState::kFailed);
    return state;
  }
  if (!lease->StillCurrent(*prepared)) {
    Finish(UpdateState::kStale);
    return state;
  }
  if (!lease->Commit(*prepared)) {
    Finish(UpdateState::kFailed);
    return state;
  }
  if (!lease->InvalidatePaths(*prepared)) {
    lease->Restore(*prepared);
    Finish(UpdateState::kFailed);
    return state;
  }
  Finish(UpdateState::kApplied);
  return state;
}

void InPlaceUpdate::Cancel() noexcept {
  if (state == UpdateState::kPrepared || state == UpdateState::kWaiting)
    Finish(UpdateState::kCancelled);
}

std::unique_ptr<PreparedUpdate> InPlaceUpdate::TakeAppliedBackup() noexcept {
  return state == UpdateState::kApplied ? std::move(prepared) : nullptr;
}
} // namespace SkyBuild::Navmesh

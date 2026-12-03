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
#include <string>

namespace SkyBuild::Navmesh::NativeSynchronization {
void Initialize();
void SetSceneLoaded(bool loaded);
void Update();
void CancelPending();
[[nodiscard]] bool PendingAction();
[[nodiscard]] bool RetireBeforeStreaming();
void DeferStreamingPathRefresh();
void RequestReplacement();
void RequestOriginalRestore();
void RequestCommittedRestore();
[[nodiscard]] bool RequestBaselineCapture();
[[nodiscard]] bool Available();
[[nodiscard]] PauseProbeState ProbeState();
[[nodiscard]] const char *StatusText();
} // namespace SkyBuild::Navmesh::NativeSynchronization

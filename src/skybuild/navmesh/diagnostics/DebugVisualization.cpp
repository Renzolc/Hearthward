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


// Renzo-Hearthward: replaces SkyBuild's navmesh/diagnostics/DebugVisualization.cpp.
// SkyBuild draws the generated navmesh with ImGui; Hearthward has no ImGui
// overlay, so these are no-ops (generation results are logged instead).
#include "navmesh/diagnostics/DebugVisualization.h"
namespace SkyBuild::Navmesh::DebugVisualization {
void Initialize() {}
void SetSceneLoaded(bool) {}
void Update() {}
void RefreshInstalledGeometry() {}
void __stdcall RenderNavigationSettings() {}
} // namespace SkyBuild::Navmesh::DebugVisualization

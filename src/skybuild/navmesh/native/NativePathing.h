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
#include <string>

namespace SkyBuild::Navmesh::NativePathing {
// Route invalidation, called on the SKSE task thread with an owned, ready
// native search pause. It never writes mesh geometry or registry records.
[[nodiscard]] bool RefreshPaths(void *) noexcept;
// Deferred streaming refresh covers currently attached high-process actors,
// not borrowed cell pointers from the departed publication.
[[nodiscard]] bool RefreshLoadedPaths(void *) noexcept;
[[nodiscard]] std::string Status();
} // namespace SkyBuild::Navmesh::NativePathing

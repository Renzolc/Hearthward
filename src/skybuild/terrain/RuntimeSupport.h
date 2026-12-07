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

// 0.39.0 (Renzo-Hearthward): which runtime family the native terrain patches are tried on. One DLL loads on SE 1.5.97, AE 1.6.x
// (1.6.629 and later: 1.6.640, 1.6.659, 1.6.1130, 1.6.1170, 1.6.1179) and 1.7.x. Each patch still checks the bytes at its site (call
// target, instruction prefixes, function prologue) before it writes anything, and skips itself with a log line when they differ, so a
// runtime whose layout was not verified only loses that one terrain refinement; nothing is patched blind.
#pragma once

namespace SkyBuild::Terrain {
enum class RuntimeFamily { Unsupported, SE, AE16, AE17 };
inline RuntimeFamily TerrainRuntime() {
  const auto v = REL::Module::get().version();
  if (v == REL::Version(1, 5, 97, 0))
    return RuntimeFamily::SE;
  if (v.major() == 1 && v.minor() == 6 && v.patch() >= 629)
    return RuntimeFamily::AE16;
  if (v.major() == 1 && v.minor() == 7)
    return RuntimeFamily::AE17;
  return RuntimeFamily::Unsupported;
}
} // namespace SkyBuild::Terrain

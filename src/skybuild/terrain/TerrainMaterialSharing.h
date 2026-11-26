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
#include <stdexcept>
namespace SkyBuild::Terrain {
// The source is already registered and owned by an engine shader property.
// SetMaterial(non-null, false) is a hash-map Link operation, not an AddRef:
// it can clone/canonicalize unique extension materials. Retain the exact
// registered object instead, and let the property's normal native teardown
// release that reference through the same material manager.
template <class Property, class Material>
void RetainTerrainMaterial(Property &property, Material *source) {
  if (!source)
    throw std::runtime_error("Missing source terrain material");
  if (property.material == source)
    return;
  source->IncRef();
  property.SetMaterial(nullptr, false); // Native release of any old material.
  property.material = source;
}
} // namespace SkyBuild::Terrain

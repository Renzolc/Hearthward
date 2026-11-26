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

// From SkyBuild (c) Sokco, GPL-3.0-or-later, https://github.com/Sokco/SkyBuild
// (commit 802b7a1). Modified by Renzo for Renzo-Hearthward, 2026 (see
// src/skybuild/README.md). Distributed under GPL-3.0-or-later.
#pragma once
#include "terrain/LandscapeSampling.h"

namespace SkyBuild::Terrain {
class TerrainSurface;
struct TerrainTextures {
  RE::NiPointer<RE::BSLightingShaderProperty> property;
  LandscapeSurface surface;
  Vec renderOrigin;
};
TerrainTextures CaptureTerrainTextures(RE::BSTriShape *geometry);
void InitializeTerrainWeldingPolicy();
class NativeChunk {
public:
  static std::shared_ptr<NativeChunk> Create(const Mesh &mesh, Vec origin,
                                             const TerrainTextures &textures);
  static std::shared_ptr<NativeChunk>
  CreateCollision(const Mesh &mesh, Vec origin, RE::bhkRigidBody *sourceBody);
  ~NativeChunk();
  void StampOverlay(std::uint32_t cell, unsigned chunk,
                    std::shared_ptr<const TerrainSurface> surface);
  RE::NiNode *Root() const;
  RE::bhkRigidBody *Body() const;
  void Attach(RE::NiNode *parent, RE::bhkWorld *world, Vec origin);
  void Detach();

private:
  NativeChunk();
  struct Data;
  std::unique_ptr<Data> data;
};
} // namespace SkyBuild::Terrain

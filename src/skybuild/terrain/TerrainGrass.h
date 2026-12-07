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
#include "terrain/GrassHeightSnapshot.h"
#include <memory>
#include <string>
namespace SkyBuild::Terrain::Grass {
std::shared_ptr<const HeightSnapshot> CaptureHeights();
inline constexpr std::uint32_t ClearSaveRecord = 0x524C4347; // GCLR
void Initialize();
void SetWorld(RE::FormID world);
bool Paint(RE::FormID world, const Brush &brush, bool restore);
std::uint64_t UndoStroke(RE::FormID world);
std::uint64_t RedoStroke(RE::FormID world);
void History(RE::FormID world, bool redo);
void ClearRedo();
void ResetPersistent();
void Save(SKSE::SerializationInterface *serialization);
void Load(SKSE::SerializationInterface *serialization, std::uint32_t version,
          std::uint32_t length);
void Publish(RE::TESObjectCELL *cell, const Surfaces &surfaces,
             const Volume &volume);
void BrushArea(const Brush &brush);
void FinishBrush(std::uint64_t heldStroke, bool building);
void Remove(RE::FormID cell);
void Clear();

void Update();
// Hearthward 0.37.4: what the grass hider is doing, for the log (hooks, GPU path, cleared tiles, tracked buffers)
std::string Status();
} // namespace SkyBuild::Terrain::Grass

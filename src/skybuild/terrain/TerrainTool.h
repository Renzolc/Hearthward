// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

// Hearthward port of SkyBuild's terrain tool (src/terrain/TerrainTool.h).
// SkyBuild (c) Sokco, GPL-3.0-or-later: https://github.com/Sokco/SkyBuild
// Modified by Renzo, 2026: the interactive brush, UI, input, undo/redo and
// navigation capture were removed; a scripted footprint API was added for
// Hearthward's lairs. This file is distributed under GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <string>

namespace SkyBuild::Terrain {
constexpr std::uint32_t SaveRecord = 0x4E525254; // TRRN
void Initialize();
void SetSceneLoaded(bool loaded);
void Update(RE::PlayerCharacter *player);
void Reset(bool preserveGrass = false);
void Save(SKSE::SerializationInterface *serialization);
void Load(SKSE::SerializationInterface *serialization, std::uint32_t version,
          std::uint32_t length);

// ---- Hearthward footprint API (main thread) ----
struct FootprintRequest {
  RE::FormID world{};
  float x{}, y{};       // centre
  float flatRadius{};   // fully levelled disk
  float height{};       // target ground height inside the disk
  float ramp{384};      // blend width outside the disk
  std::uint64_t stroke{};
};
// Queue a level of the footprint. Cells are converted to SkyBuild's native
// terrain (render, collision, LAND height envelope) over the next frames.
bool QueueLevel(const FootprintRequest &request, std::string &error);
// Queue the removal of every edit made with this stroke. Cells left with no
// edits are given back to the game's own landscape (render, LAND, collision).
void QueueRestore(std::uint64_t stroke);
// Hide (restore=false) or bring back (restore=true) grass in a disk.
bool PaintGrass(RE::FormID world, float x, float y, float radius,
                std::uint64_t stroke, bool restore);
// Hearthward co-save: write the terrain (TRRN) and grass (GCLR) records, and
// read one of them back. LoadRecord returns false for other record types.
void SaveAll(SKSE::SerializationInterface *serialization);
bool LoadRecord(SKSE::SerializationInterface *serialization, std::uint32_t type,
                std::uint32_t version, std::uint32_t length);
// Hearthward 0.37.4: the grass hider's state as one log line
std::string GrassStatus();
bool Busy();
// True if the stroke is in an edited cell or still queued.
bool HasStroke(std::uint64_t stroke);
std::uint64_t NewStroke();
// 0.45.0: a standing site whose ground edit predates the footprint registry (a base from an older save): its disk is kept
// out of any area restore. Does nothing if the stroke is already known.
void KeepFootprint(std::uint64_t stroke, RE::FormID world, float x, float y, float radius);
std::size_t EditedCells();
std::string Summary();
} // namespace SkyBuild::Terrain

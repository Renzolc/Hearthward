// Renzo-Hearthward port of SkyBuild's terrain tool (src/terrain/TerrainTool.h).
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
bool Busy();
// True if the stroke is in an edited cell or still queued.
bool HasStroke(std::uint64_t stroke);
std::uint64_t NewStroke();
std::size_t EditedCells();
std::string Summary();
} // namespace SkyBuild::Terrain

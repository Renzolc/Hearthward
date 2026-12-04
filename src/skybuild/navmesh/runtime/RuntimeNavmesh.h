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
#include "navmesh/generation/AuthoredTopology.h"
#include "navmesh/cuts/CutUndoReplay.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
namespace SkyBuild::Navmesh {
struct Mesh;
struct SurfaceOwnership;
struct NativeCutDataSource;
enum class RuntimeStage {
  kAwaitingEngineBackend,
  kIdle,
  kCapturing,
  kBuilding,
  kGenerated,
  kFailed
};
struct RuntimeStatus {
  RuntimeStage stage{RuntimeStage::kAwaitingEngineBackend};
  std::size_t sampled{}, total{}, generatedCells{}, cachedCells{};
  float
      progress{}; // Fraction of generation steps; not elapsed-time prediction.
  std::size_t completedCells{}, commandCells{};
  bool generationSucceeded{};
  bool generating{}; // Explicit command, through native publication.
  bool installedInEngine{};
  std::size_t vertices{}, triangles{};
  std::size_t pendingNativeForms{};
  std::string message;
};
void Initialize();
void SetSceneLoaded(bool loaded);
void Reset();
void ReferenceChanged(RE::TESObjectREFR *reference);
void ReferenceRemoved(RE::FormID id);
void Update();
void AbortGeneration(std::string_view reason);
void NotifyStreamingDetach();
[[nodiscard]] std::map<std::uint32_t, AuthoredMesh> CopyValidatedSessionBasis();
void RequestGeneration();
void RequestCachedApply();
void SuppressCommittedRestoration();
void SaveCache(SKSE::SerializationInterface *serialization);
void LoadCache(SKSE::SerializationInterface *serialization,
               std::uint32_t version, std::uint32_t length);
inline constexpr std::uint32_t CELL_CACHE_RECORD = 0x4843564E; // NVCH
void ConfirmInstalledCache();
// Hearthward: drop the committed per-cell navigation cache (in memory), so a
// cell that attaches later keeps the game's own navmesh. Used after a lair is
// dismissed while its cell could not be regenerated in place.
void ForgetCommittedCache();
[[nodiscard]] bool CopyGeneratedForPreparation(
    Mesh &mesh, SurfaceOwnership &ownership,
    std::map<std::uint32_t, AuthoredMesh> *topology = nullptr,
    NativeCutSnapshot *cuts = nullptr,
    std::vector<NativeCutDataSource> *cutData = nullptr,
    std::vector<RE::FormID> *islandCells = nullptr,
    std::set<RE::FormID> *replacedCells = nullptr);
// Internal ready-pause callback. Captures immutable native baseline data only.
[[nodiscard]] bool CapturePendingBaseline(void *) noexcept;
[[nodiscard]] bool RestoreCommittedNavigation(void *) noexcept;
[[nodiscard]] RuntimeStatus GetStatus();
// Hearthward 0.24.5: generations that were picked up (capture started) and generations cut off
// (the player left, or an abort while one was running). Safe from any thread.
struct GenerationCounters {
  unsigned started{}, cancelled{};
};
[[nodiscard]] GenerationCounters GetGenerationCounters() noexcept;
[[nodiscard]] bool GenerationPresentationActive() noexcept;
// Hearthward 0.25.0 test mode only: runs once on the main thread right after the next explicit
// generation has taken SkyBuild's gameplay pause and chosen its command cell (where a player who
// leaves is cut off). Empty = disarm.
void SetTestAfterPauseBegin(std::function<void()> fn);
} // namespace SkyBuild::Navmesh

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

// Hearthward port of SkyBuild's terrain tool (src/terrain/TerrainTool.cpp).
// SkyBuild (c) Sokco, GPL-3.0-or-later: https://github.com/Sokco/SkyBuild
// (upstream commit 802b7a1). Modified by Renzo, 2026: the interactive brush,
// camera ray, HUD/ImGui UI, input bindings, brush overlay, undo/redo and
// navigation capture were removed; a queued footprint API (level, restore,
// grass) was added so Hearthward's lairs can drive the same native terrain
// conversion. This file is distributed under GPL-3.0-or-later.
#include "terrain/TerrainTool.h"
#include "terrain/RuntimeSupport.h"
#include "terrain/TerrainNavigation.h"
#include "RE/C/CellMopp.h"
#include "RE/E/ExtraHavok.h"
#include "terrain/NativeTerrainChunk.h"
#include "terrain/TerrainBuffers.h"
#include "terrain/TerrainCollisionQueue.h"
#include "terrain/TerrainDensitySerialization.h"
#include "terrain/TerrainGrass.h"
#include "terrain/TerrainHeightQueries.h"
#include "terrain/TerrainLoadRecovery.h"
#include "terrain/TerrainSmoothing.h"
#include "terrain/TerrainStroke.h"
#include "terrain/HearthwardFootprint.h"
#include <atomic>
#include <chrono>
#include <deque>
#include <format>
#include <map>

namespace SkyBuild::Terrain {
namespace {
constexpr std::size_t MaxCells = 64;
bool sceneLoaded{};
std::atomic<std::shared_ptr<const RecoverySnapshot>> loadRecovery;
void RemoveLoadRecovery(RE::FormID id) {
  loadRecovery.store(WithoutRecoveryCell(loadRecovery.load(), id));
}
void PublishLoadRecovery(RE::FormID id, const Volume &volume) {
  const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
  const auto world = cell ? cell->GetRuntimeData().worldSpace : nullptr;
  loadRecovery.store(WithRecoveryCell(loadRecovery.load(), id,
                                      world ? world->GetFormID() : 0, volume));
}
__declspec(noinline) bool
RecoveryHeightQuery(void *owner, const RE::NiPoint3 &position, float &height) {
  const RE::NiPoint3 input = position;
  using Query = bool (*)(void *, const RE::NiPoint3 &, float &);
  static const REL::Relocation<Query> original{REL::RelocationID(13198, 13344)};
  bool result = original(owner, position, height);
  {
    const auto snapshot = loadRecovery.load();
    const auto tes = static_cast<RE::TES *>(owner);
    const auto world = tes ? tes->GetRuntimeData2().worldSpace : nullptr;
    if (snapshot && world)
      for (const auto &saved : *snapshot) {
        const auto &entry = *saved;
        if (entry.world != world->GetFormID())
          continue;
        // The native recovery caller ignores the query's success flag. Supply
        // our known floor even if freshly streamed LAND is not queryable yet.
        const float nativeHeight =
            result ? height : std::numeric_limits<float>::max();
        if (const auto recovery = LoadRecoveryHeight(
                entry.volume, {input.x, input.y, input.z}, nativeHeight)) {
          height = *recovery;
          result = true;
          break;
        }
      }
  }
  return result;
}
void InstallLoadRecoveryHook() {
  // Each site passes XYZ to TES::GetLandHeight before correcting player height.
  // 0.39.0: by runtime family; the call below is verified (E8 to GetLandHeight) before it is patched.
  std::uintptr_t offset{};
  switch (TerrainRuntime()) {
  case RuntimeFamily::SE: offset = 0xB39; break;
  case RuntimeFamily::AE16: offset = 0xCD9; break;
  case RuntimeFamily::AE17: offset = 0xCEA; break;
  default: return;
  }
  const auto site = REL::RelocationID(36507, 37507).address() + offset;
  std::int32_t displacement{};
  std::memcpy(&displacement, reinterpret_cast<void *>(site + 1),
              sizeof(displacement));
  if (*reinterpret_cast<const std::uint8_t *>(site) != 0xE8 ||
      site + 5 + displacement != REL::RelocationID(13198, 13344).address()) {
    spdlog::warn(
        "Terrain load recovery skipped modified call site (+0x{:X}).",
        offset);
    return;
  }
  SKSE::GetTrampoline().write_call<5>(site, RecoveryHeightQuery);
  spdlog::info("Installed edited-terrain below-ground recovery query hook.");
}
std::atomic_bool ready{}, converted{}, busy{}, collisionBusy{};
std::atomic_int progress{};
std::atomic_uint64_t nextStroke{1};

using Chunks = std::array<std::shared_ptr<NativeChunk>, 16>;
struct RetiredChunk {
  std::shared_ptr<NativeChunk> chunk;
  unsigned frames = 3;
};
std::vector<RetiredChunk> retired;

struct Original {
  RE::NiPointer<RE::NiAVObject> node;
  bool culled{};
};
struct Live {
  RE::NiPointer<RE::NiNode> parent;
  RE::TESObjectLAND::LoadedLandData
      *land{}; // dereference only after current cell/owner identity checks
  RE::NiPointer<RE::CellMopp> collisionOwner;
  Chunks chunks;
  Chunks colliders, nextColliders;
  CollisionQueue collisionQueue;
  bool collisionReady{};
  Grass::Surfaces surfaces;
  std::vector<Original> originals;
  std::vector<RE::NiPointer<RE::bhkRigidBody>> bodies;
  LandHeights originalHeights{};
  float heightBase{};
};
struct Cell {
  Volume volume;
  std::optional<Live> live;
  bool failed{};
  std::chrono::steady_clock::time_point nextPreparation{};
};
std::map<RE::FormID, Cell> cells;
bool CollisionPending() { return collisionBusy.load(); }
void RefreshCollisionState() {
  collisionBusy.store(
      std::any_of(cells.begin(), cells.end(), [](const auto &item) {
        return item.second.live && item.second.live->collisionQueue.Pending();
      }));
}
struct Pending {
  RE::FormID cell{};
  Volume volume;
  RE::NiPointer<RE::NiNode> parent;
  RE::TESObjectLAND::LoadedLandData *land{}; // identity only
  RE::NiPointer<RE::CellMopp> collisionOwner;
  Chunks chunks;
  Grass::Surfaces surfaces;
  ChunkMask dirty;
  std::vector<TerrainTextures> textures;
  int next{};
};
std::optional<Pending> pending;
std::vector<std::pair<RE::FormID, Volume>> batch;
std::size_t batchNext{};
std::vector<Pending> staged;
std::optional<bool> restoreAfterBatch;
using StrokeRecord = std::map<RE::FormID, std::vector<RemovedBrush>>;
std::vector<StrokeRecord> redoHistory;
enum class HistoryAction { None, Edit, Undo, Redo, Restore };
HistoryAction pendingHistory{};
StrokeRecord pendingUndo;

// Hearthward: SkyBuild shows HUD messages; the lair code reports to the
// player itself, so terrain messages go to the log only.
void Notify(const char *message) { spdlog::warn("Terrain: {}", message); }
RE::TESObjectCELL *CurrentCell() {
  const auto p = RE::PlayerCharacter::GetSingleton();
  return p ? p->GetParentCell() : nullptr;
}
RE::NiNode *Parent(RE::TESObjectCELL *cell) {
  const auto data = cell ? cell->GetRuntimeData().loadedData : nullptr;
  return cell && cell->IsAttached() && data ? data->cell3D.get() : nullptr;
}
RE::TESObjectLAND::LoadedLandData *Land(RE::TESObjectCELL *cell) {
  const auto land = cell ? cell->GetRuntimeData().cellLand : nullptr;
  return land ? land->loadedData : nullptr;
}
RE::CellMopp *CollisionOwner(RE::TESObjectCELL *cell) {
  const auto extra =
      cell ? cell->extraList.GetByType<RE::ExtraHavok>() : nullptr;
  return extra ? extra->cellMopp.get() : nullptr;
}
RE::bhkRigidBody *Body(RE::NiAVObject *node) {
  const auto collision = node && node->collisionObject
                             ? node->collisionObject->AsBhkNiCollisionObject()
                             : nullptr;
  return collision && collision->body ? collision->body->AsBhkRigidBody()
                                      : nullptr;
}
void Retire(std::shared_ptr<NativeChunk> &chunk) {
  if (!chunk)
    return;
  chunk->Detach();
  retired.push_back({std::move(chunk), 3});
}
void RemoveChunks(Chunks &chunks) {
  for (auto &chunk : chunks)
    Retire(chunk);
}
void Release(RE::FormID id, Cell &entry) {
  // Streaming detaches geometry, not the edited surface. Fast travel can query
  // LAND before that geometry/collision has been reconstructed on arrival.
  if (sceneLoaded)
    PublishLoadRecovery(id, entry.volume);
  if (!entry.live)
    return;
  auto &live = *entry.live;
  const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
  RemoveChunks(live.chunks);
  RemoveChunks(live.colliders);
  RemoveChunks(live.nextColliders);
  for (auto &original : live.originals)
    original.node->SetAppCulled(original.culled);
  // Never insert old collision into a newly streamed instance of this cell.
  if (Parent(cell) == live.parent.get() && Land(cell) == live.land &&
      CollisionOwner(cell) == live.collisionOwner.get()) {
    std::memcpy(live.land->heights, live.originalHeights.data(),
                sizeof(live.land->heights));
    if (const auto world = cell->GetbhkWorld())
      for (auto &body : live.bodies)
        if (body && !body->GetWorld1())
          body->MoveToWorld(world);
  }
  entry.live.reset();
  RefreshCollisionState();
  Grass::Remove(id);
}
void CancelPending() {
  if (pending)
    RemoveChunks(pending->chunks);
  pending.reset();
  for (auto &work : staged)
    RemoveChunks(work.chunks);
  staged.clear();
  batch.clear();
  batchNext = 0;
  restoreAfterBatch.reset();
  pendingHistory = HistoryAction::None;
  pendingUndo.clear();
  busy.store(false);
  progress.store(0);
}
void SuppressOriginalCollision(RE::FormID id, Live &live) {
  for (const auto &body : live.bodies) {
    if (!body || !body->GetWorld1())
      continue;
    spdlog::warn("Terrain cell {:08X}: original ground body was reinserted; "
                 "removing it again.",
                 id);
    body->RemoveFromCurrentWorld();
    if (body->GetWorld1())
      spdlog::error(
          "Terrain cell {:08X}: original ground body removal did not complete.",
          id);
  }
}

Live CaptureOriginals(RE::TESObjectCELL *cell);
void BeginUnchecked(RE::FormID id, const Volume &volume) {
  if (pending)
    return;
  const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
  if (!cell || !cell->IsAttached() || !Parent(cell) || !Land(cell) ||
      !cell->GetbhkWorld())
    return;
  const auto coordinates = cell->GetCoordinates();
  if (!coordinates || coordinates->worldX != volume.origin.x ||
      coordinates->worldY != volume.origin.y)
    return;
  Pending work;
  work.cell = id;
  work.volume = volume;
  work.parent = RE::NiPointer<RE::NiNode>(Parent(cell));
  work.land = Land(cell);
  work.collisionOwner = RE::NiPointer<RE::CellMopp>(CollisionOwner(cell));
  const auto found = cells.find(id);
  const bool live = found != cells.end() && found->second.live.has_value();
  {
    work.dirty = DirtyChunks(live ? &found->second.volume : nullptr, volume);
  }
  std::optional<Live> captured;
  if (!live)
    captured.emplace(CaptureOriginals(cell));
  const auto &source = live ? *found->second.live : *captured;
  // LAND's retained geom[] can be an unmaterialized construction template.
  // Its attached render geometry owns the live layered material. Capture the
  // actual scene leaves, including replacements installed by other mods.
  for (const auto &original : source.originals) {
    const auto geometry =
        netimmerse_cast<RE::BSTriShape *>(original.node.get());
    if (!geometry)
      continue;
    const auto property = netimmerse_cast<RE::BSLightingShaderProperty *>(
        geometry->GetGeometryRuntimeData().shaderProperty.get());
    if (!property || !property->material)
      continue;
    const auto feature = property->material->GetFeature();
    if (feature != RE::BSShaderMaterial::Feature::kMultiTexLand &&
        feature != RE::BSShaderMaterial::Feature::kMultiTexLandLODBlend)
      continue; // Borders and auxiliary terrain geometry are not texture
                // sources.
    work.textures.push_back(CaptureTerrainTextures(geometry));
  }
  // Validate coverage now, before accepting any brush work. Do not require
  // four templates or select materials by their order in the scene graph.
  for (unsigned index = 0; index < 16; ++index) {
    const auto center = volume.origin + Vec{float(index % 4) * 1024 + 512,
                                            float(index / 4) * 1024 + 512, 0};
    if (std::none_of(work.textures.begin(), work.textures.end(),
                     [&](const auto &candidate) {
                       return candidate.surface.Contains(center);
                     }))
      throw std::runtime_error(
          std::format("Landscape material coverage missing for chunk {} ({} "
                      "rendered sources)",
                      index, work.textures.size()));
  }

  pending = std::move(work);
  busy.store(true);
  progress.store(0);
}
void Begin(RE::FormID id, const Volume &volume, bool quiet = false) {
  try {
    auto prepared = volume;
    InitializeDensity(prepared);
    BeginUnchecked(id, prepared);
  } catch (const std::exception &error) {
    if (!quiet) {
      spdlog::error("Terrain preparation for cell {:08X}: {}", id,
                    error.what());
      Notify("Terrain preparation failed. See the Hearthward log.");
    }
  }
}
Live CaptureOriginals(RE::TESObjectCELL *cell) {
  Live live;
  live.parent = RE::NiPointer<RE::NiNode>(Parent(cell));
  const auto land = Land(cell);
  live.land = land;
  live.collisionOwner = RE::NiPointer<RE::CellMopp>(CollisionOwner(cell));
  if (!land)
    throw std::runtime_error("Landscape unloaded during conversion");
  std::memcpy(live.originalHeights.data(), land->heights,
              sizeof(land->heights));
  // Native LAND height interpolation (AE 18763) adds the float at +49C0
  // to the quadrant samples. Preserve this base and all original samples.
  std::memcpy(&live.heightBase, &land->unk49C0, sizeof(live.heightBase));
  if (!std::isfinite(live.heightBase))
    throw std::runtime_error("Invalid landscape height base");
  std::vector<RE::NiAVObject *> stack;
  std::set<RE::NiAVObject *> seen;
  std::set<RE::bhkRigidBody *> bodies;
  const auto addBody = [&](RE::bhkRigidBody *body, bool cellOwned) {
    if (!body || !body->GetWorld1())
      return;
    const auto native = body->GetRigidBody();
    if (!native)
      return;
    const auto layer = native->collidable.GetCollisionLayer();
    // The cell's heightfield bodies use Ground on the tested 1.6.1170
    // runtime. Only accept that layer from this cell's authoritative owner;
    // a Ground body on an arbitrary visual node is not ownership evidence.
    if ((layer == RE::COL_LAYER::kTerrain ||
         (cellOwned && layer == RE::COL_LAYER::kGround)) &&
        bodies.insert(body).second)
      live.bodies.emplace_back(body);
  };
  // LAND's renderer nodes do not own its landscape collision. ExtraHavok's
  // CellMopp holds the cell's heightfield bodies independently of that graph.
  std::size_t cellBodies{};
  if (live.collisionOwner) {
    const auto &array = live.collisionOwner->rigidBodies;
    if (array.free_idx() > array.capacity() || array.capacity() > 4096)
      throw std::runtime_error("Invalid CellMopp rigid-body array");
    for (std::uint16_t i = 0; i < array.free_idx(); ++i) {
      if (const auto &body = array[i]; body) {
        ++cellBodies;
        addBody(body.get(), true);
      }
    }
  }
  for (auto mesh : land->mesh)
    if (mesh)
      stack.push_back(mesh);
  for (const auto &geom : land->geom)
    if (geom)
      stack.push_back(geom.get());
  if (land->border)
    stack.push_back(land->border.get());
  // Cull only landscape geometry. Keep ancestor nodes updating normally.
  while (!stack.empty()) {
    const auto node = stack.back();
    stack.pop_back();
    if (!seen.insert(node).second)
      continue;
    if (node->AsGeometry())
      live.originals.push_back(
          {RE::NiPointer<RE::NiAVObject>(node), node->GetAppCulled()});
    addBody(Body(node), false);
    if (const auto group = node->AsNode())
      for (const auto &child : group->GetChildren())
        if (child)
          stack.push_back(child.get());
  }

  if (live.originals.empty() || live.bodies.empty())
    throw std::runtime_error(
        std::format("Landscape capture found {} geometries and {} terrain "
                    "bodies (CellMopp {}, {} entries)",
                    live.originals.size(), live.bodies.size(),
                    live.collisionOwner ? "present" : "missing", cellBodies));
  return live;
}
// Process the next dirty chunk only while its original cell owners remain
// valid.
void BuildNext() {
  if (!pending)
    return;
  const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(pending->cell);
  if (Parent(cell) != pending->parent.get() || Land(cell) != pending->land ||
      CollisionOwner(cell) != pending->collisionOwner.get() ||
      !cell->GetbhkWorld()) {
    CancelPending();
    return;
  }
  try {
    auto &work = *pending;
    while (work.next < 16 && !work.dirty[work.next])
      ++work.next;
    if (work.next < 16) {
      const int index = work.next;

      auto mesh = Polygonize(work.volume, (index % 4) * 16, (index / 4) * 16);

      if (!mesh.triangles.empty()) {
        const auto center =
            work.volume.origin + Vec{float(index % 4) * 1024 + 512,
                                     float(index / 4) * 1024 + 512, 0};
        const auto texture =
            std::find_if(work.textures.begin(), work.textures.end(),
                         [&](const auto &candidate) {
                           return candidate.surface.Contains(center);
                         });
        if (texture == work.textures.end())
          throw std::runtime_error(
              "No original landscape material covers terrain chunk");
        work.chunks[index] =
            NativeChunk::Create(mesh, work.volume.origin, *texture);
      }

      if (!mesh.triangles.empty()) {
        work.surfaces[index] = std::make_shared<TerrainSurface>(
            std::move(mesh),
            work.volume.origin +
                Vec{float(index % 4) * 1024, float(index / 4) * 1024, 0});
      }
      progress.store(++work.next);
      while (work.next < 16 && !work.dirty[work.next])
        ++work.next;
      if (work.next < 16)
        return;
    }
    staged.push_back(std::move(*pending));
    pending.reset();
    if (batchNext < batch.size()) {
      const auto &[id, volume] = batch[batchNext++];
      BeginUnchecked(id, volume);
      if (!pending)
        throw std::runtime_error("Terrain batch preparation did not start");
      return;
    }
    // Capture and validate the entire batch before changing any visible state.
    std::vector<std::optional<Live>> captures;
    std::vector<LandHeights> recoveries;
    {
      for (auto &built : staged) {
        const auto target =
            RE::TESForm::LookupByID<RE::TESObjectCELL>(built.cell);
        if (Parent(target) != built.parent.get() ||
            Land(target) != built.land ||
            CollisionOwner(target) != built.collisionOwner.get() ||
            !target->GetbhkWorld())
          throw std::runtime_error(
              "An affected terrain cell unloaded during preparation");
        const auto existing = cells.find(built.cell);
        auto &original = captures.emplace_back(
            existing != cells.end() && existing->second.live
                ? std::optional<Live>{}
                : std::optional<Live>{CaptureOriginals(target)});
        const auto &source = original ? *original : *existing->second.live;
        recoveries.push_back(RecoveryHeights(
            built.volume, source.originalHeights, source.heightBase));
      }
    }
    // Any failed attachment is detached by CancelPending; originals are intact.
    for (auto &built : staged) {
      const auto target =
          RE::TESForm::LookupByID<RE::TESObjectCELL>(built.cell);
      for (auto &chunk : built.chunks)
        if (chunk)
          chunk->Attach(built.parent.get(), target->GetbhkWorld(),
                        built.volume.origin);
    }
    {
      for (std::size_t builtIndex = 0; builtIndex < staged.size();
           ++builtIndex) {
        auto &work = staged[builtIndex];
        const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(work.cell);
        auto originals = std::move(captures[builtIndex]);
        const auto &recovery = recoveries[builtIndex];
        auto &entry = cells[work.cell];
        if (!entry.live) {
          entry.live = std::move(originals);
          for (auto &original : entry.live->originals)
            original.node->SetAppCulled(true);
        }
        for (int i = 0; i < 16; ++i)
          if (work.dirty[i]) {
            Retire(entry.live->chunks[i]);
            // Discard an unpublished collider for this chunk if newer geometry
            // supersedes it. The currently active collider stays in the world.
            Retire(entry.live->nextColliders[i]);
            entry.live->collisionQueue.Queue(unsigned(i));
            collisionBusy.store(true);
            entry.live->chunks[i] = std::move(work.chunks[i]);
            entry.live->surfaces[i] = std::move(work.surfaces[i]);
          }
        entry.volume = std::move(work.volume);
        // During collider lag, keep a conservative recovery envelope: raising
        // it early could fight the previous (lower) collider every physics
        // tick.
        for (std::size_t i = 0; i < recovery.size(); ++i)
          entry.live->land->heights[i / 289][i % 289] = std::min(
              entry.live->land->heights[i / 289][i % 289], recovery[i]);

        entry.failed = false;
        Grass::Publish(cell, entry.live->surfaces, entry.volume);
      }
    }
    if (pendingHistory == HistoryAction::Undo)
      redoHistory.push_back(std::move(pendingUndo));
    else if (pendingHistory == HistoryAction::Redo) {
      if (!redoHistory.empty())
        redoHistory.pop_back();
    } else if (pendingHistory == HistoryAction::Edit ||
               pendingHistory == HistoryAction::Restore) {
      redoHistory.clear();
      Grass::ClearRedo();
    }
    pendingHistory = HistoryAction::None;
    pendingUndo.clear();
    staged.clear();
    batch.clear();
    batchNext = 0;
    // Hearthward: a restore can leave several cells with no edits at all.
    // Give those back to the game's own landscape, as SkyBuild's Restore does.
    if (restoreAfterBatch) {
      restoreAfterBatch.reset();
      for (auto found = cells.begin(); found != cells.end();) {
        if (HasTerrainChanges(found->second.volume)) {
          ++found;
          continue;
        }
        const auto id = found->first;
        Release(id, found->second);
        RemoveLoadRecovery(id);
        found = cells.erase(found);
      }
    }
    busy.store(false);
  } catch (const std::exception &error) {
    spdlog::error("Terrain conversion: {}", error.what());
    Notify("Terrain conversion failed; previous terrain retained.");
    if (pending)
      if (const auto found = cells.find(pending->cell); found != cells.end())
        found->second.failed = true;
    CancelPending();
  }
}
// Keep scene/Havok mutation on the existing game-thread update. Each update
// performs one native collider build; visual publication is a separate stage.
void BuildNextCollision() {
  if (!CollisionPending())
    return;
  for (auto &[id, entry] : cells) {
    if (!entry.live || !entry.live->collisionQueue.Pending())
      continue;
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    auto &live = *entry.live;
    if (Parent(cell) != live.parent.get() || Land(cell) != live.land ||
        CollisionOwner(cell) != live.collisionOwner.get() ||
        !cell->GetbhkWorld()) {
      Release(id, entry);
      return;
    }
    try {
      const auto index = unsigned(live.collisionQueue.Next());
      if (live.surfaces[index])
        live.nextColliders[index] = NativeChunk::CreateCollision(
            live.surfaces[index]->Geometry(), entry.volume.origin,
            live.bodies.front().get());
      live.collisionQueue.Complete(index);
      if (live.collisionQueue.Pending())
        return;
      // Attach every replacement before removing any current collider. If
      // attachment fails, Release restores original terrain and world bodies.
      for (unsigned i = 0; i < 16; ++i)
        if (live.collisionQueue.changed[i] && live.nextColliders[i])
          live.nextColliders[i]->Attach(live.parent.get(), cell->GetbhkWorld(),
                                        entry.volume.origin);
      const auto recovery =
          RecoveryHeights(entry.volume, live.originalHeights, live.heightBase);
      for (unsigned i = 0; i < 16; ++i)
        if (live.collisionQueue.changed[i]) {
          Retire(live.colliders[i]);
          live.colliders[i] = std::move(live.nextColliders[i]);
        }
      for (auto &body : live.bodies)
        if (body && body->GetWorld1())
          body->RemoveFromCurrentWorld();
      std::memcpy(live.land->heights, recovery.data(),
                  sizeof(live.land->heights));
      live.collisionReady = true;
      PublishLoadRecovery(id, entry.volume);
      live.collisionQueue.Published();
      RefreshCollisionState();
    } catch (const std::exception &error) {
      spdlog::error("Terrain collision pipeline failed for {:08X}: {}", id,
                    error.what());
      CancelPending();
      Release(id, entry);
      entry.failed = true;
      Notify("Terrain collision failed; original terrain restored.");
    }
    return;
  }
}
void StartBatch(std::vector<std::pair<RE::FormID, Volume>> jobs) {
  if (jobs.empty())
    return;

  for (auto &[id, volume] : jobs)
    InitializeDensity(volume);
  std::size_t memory{};
  for (const auto &[id, entry] : cells) {
    const auto next =
        std::find_if(jobs.begin(), jobs.end(),
                     [&](const auto &job) { return job.first == id; });
    memory += DensityMemory(next == jobs.end() ? entry.volume : next->second);
  }
  for (const auto &[id, volume] : jobs)
    if (!cells.contains(id))
      memory += DensityMemory(volume);
  if (memory > MaxDensitySaveBytes)
    throw std::runtime_error(
        "Terrain density memory limit reached; undo or restore terrain");
  // Preflight every participant before allocating replacements or publishing.
  for (const auto &[id, volume] : jobs) {
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    if (!Parent(cell) || !Land(cell) || !cell->GetbhkWorld() || !volume.Valid())
      throw std::runtime_error("All affected terrain cells must be loaded");
    if (const auto found = cells.find(id);
        found == cells.end() || !found->second.live)
      (void)CaptureOriginals(cell);
  }
  batch = std::move(jobs);
  batchNext = 1;
  try {
    BeginUnchecked(batch.front().first, batch.front().second);
    if (!pending)
      throw std::runtime_error("Terrain batch preparation did not start");
  } catch (...) {
    CancelPending();
    throw;
  }
}
Volume SampleLandscape(RE::TESObjectCELL *cell) {
  Volume volume;
  const auto coordinates = cell->GetCoordinates();
  const auto tes = RE::TES::GetSingleton();
  if (!coordinates || !tes)
    throw std::runtime_error("Landscape coordinates unavailable");
  volume.origin = {coordinates->worldX, coordinates->worldY, 0};
  auto halo = std::make_shared<DensityHalo>();
  for (int y = -1; y <= Side; ++y)
    for (int x = -1; x <= Side; ++x) {
      const float wx = volume.origin.x + x * Step,
                  wy = volume.origin.y + y * Step;
      std::optional<float> original;
      // Converted neighboring LAND contains the recovery envelope. Sample its
      // retained original landscape, never that lowered envelope, at shared
      // edges.
      for (const auto &[id, known] : cells) {
        const auto owner = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
        const auto p = known.volume.origin;
        if (owner &&
            owner->GetRuntimeData().worldSpace ==
                cell->GetRuntimeData().worldSpace &&
            wx >= p.x && wy >= p.y && wx <= p.x + CellSize &&
            wy <= p.y + CellSize) {
          original = known.volume.Height(wx, wy);
          break;
        }
      }
      float height{};
      if (original)
        height = *original;
      else if (!tes->GetLandHeight({wx, wy, 0}, height))
        throw std::runtime_error(
            "Landscape sampling failed; load neighboring cells and retry");
      if (!std::isfinite(height))
        throw std::runtime_error("Invalid landscape height");
      (*halo)[(y + 1) * DensitySide + x + 1] = height;
      if (x >= 0 && x < Side && y >= 0 && y < Side)
        volume.heights[y * Side + x] = height;
    }
  volume.densityHeights = halo;
  volume.SetBounds();
  InitializeDensity(volume);
  return volume;
}
// The overlay only snapshots terrain. It never converts a cell or touches
// materials/collision merely because the shovel is aimed at it.
// ---- Hearthward footprint requests (Renzo, 2026) ----
// Lair raise/pack-up arrive as queued requests and run on the game-thread
// update once SkyBuild's batch and collider queues are idle, using the same
// StartBatch / restore-after-batch machinery as SkyBuild's brush and Restore.
struct NotLoaded : std::runtime_error {
  using std::runtime_error::runtime_error;
};
// Hearthward 0.45.0 (bug 7): every levelled footprint by its stroke id (world, centre, flat disk + ramp). Saved in the co-save
// (record TRFP), so a restore after a reload, or with its cells unloaded, still knows the area even though the stroke history
// is gone. A restore removes its entry; the entries left are the standing sites whose ground a restore must not touch.
struct Footprint {
  RE::FormID world{};
  float x{}, y{}, radius{};
};
std::map<std::uint64_t, Footprint> footprints;
struct Request {
  bool restore{};
  FootprintRequest footprint;
  std::uint64_t stroke{};
  int failures{};
  std::chrono::steady_clock::time_point notBefore{};
  std::optional<Footprint> area; // 0.45.0: a restore's footprint, when known
};
std::deque<Request> requests;

void ProcessLevel(const FootprintRequest &r) {
  const auto tes = RE::TES::GetSingleton();
  const auto world = RE::TESForm::LookupByID<RE::TESWorldSpace>(r.world);
  if (!tes || !world)
    throw std::runtime_error("Lair worldspace unavailable");
  const float ramp = std::clamp(r.ramp, 2 * Step, 1024.F);
  const Brush area{{r.x, r.y, r.height}, r.flatRadius + ramp, true, 1.F,
                   r.stroke};
  float support = Step;
  for (const auto &[id, entry] : cells) {
    const auto owner = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    if (owner && owner->GetRuntimeData().worldSpace == world &&
        entry.volume.density)
      support = std::max(support, entry.volume.density->bound);
  }
  std::vector<RE::TESObjectCELL *> participants;
  for (const auto &[x, y] : BrushCells(area, Step + 1)) {
    const auto cell =
        tes->GetCell({(x + .5F) * CellSize, (y + .5F) * CellSize, r.height});
    if (!cell || cell->IsInteriorCell() || !Parent(cell) || !Land(cell) ||
        !cell->GetbhkWorld() || cell->GetRuntimeData().worldSpace != world)
      throw NotLoaded("A cell under the lair is not loaded");
    participants.push_back(cell);
  }
  std::vector<std::pair<RE::FormID, Volume>> jobs;
  std::size_t newCells{};
  for (const auto cell : participants) {
    const auto found = cells.find(cell->GetFormID());
    auto volume =
        found != cells.end() ? found->second.volume : SampleLandscape(cell);
    if (!ApplyDensityFootprint(volume, {r.x, r.y, r.height}, r.flatRadius,
                               ramp, r.height, r.stroke))
      continue;
    if (found == cells.end())
      ++newCells;
    jobs.emplace_back(cell->GetFormID(), std::move(volume));
  }
  (void)support;
  if (cells.size() + newCells > MaxCells)
    throw std::runtime_error("Terrain cell limit reached (64)");
  if (jobs.empty()) {
    spdlog::info("Terrain: footprint {} already level.", r.stroke);
    return;
  }
  const auto count = jobs.size();
  StartBatch(std::move(jobs));
  pendingHistory = HistoryAction::Edit;
  spdlog::info("Terrain: levelling footprint {} at ({:.0f},{:.0f}) z {:.0f}, "
               "flat radius {:.0f} + ramp {:.0f}, {} cell(s).",
               r.stroke, r.x, r.y, r.height, r.flatRadius, ramp, count);
}

RE::FormID WorldOf(RE::TESObjectCELL *cell) {
  const auto world = cell ? cell->GetRuntimeData().worldSpace : nullptr;
  return world ? world->GetFormID() : 0;
}
void ProcessRestore(std::uint64_t stroke, const std::optional<Footprint> &area) {
  std::vector<std::pair<RE::FormID, Volume>> jobs;
  std::size_t offline{}, byHistory{}, byArea{}, samples{};
  std::vector<KeptDisk> keep;
  if (area)
    for (const auto &[other, fp] : footprints)
      if (other != stroke && fp.world == area->world)
        keep.push_back({fp.x, fp.y, fp.radius});
  const Brush selected{{}, 160, false, 0, stroke};
  for (auto it = cells.begin(); it != cells.end();) {
    auto &[id, entry] = *it;
    auto volume = entry.volume;
    bool changed = false;
    while (!RemoveStroke(volume, selected).empty())
      changed = true;
    if (changed)
      ++byHistory;
    // 0.45.0: whatever the history says, the footprint's area goes back to the cell's original ground (a reload dropped the
    // history; a level re-queued on load found the ground already level and recorded nothing).
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    // An unloaded exterior cell may have no CELL form in memory: then only its position decides (the disk test is per sample).
    if (area && volume.density && (!cell || WorldOf(cell) == area->world)) {
      if (const auto n = RestoreDensityArea(volume, {area->x, area->y, 0},
                                            area->radius, keep)) {
        changed = true;
        ++byArea;
        samples += n;
      }
    }
    if (!changed) {
      ++it;
      continue;
    }
    volume.SetBounds();
    if (entry.live && Parent(cell) == entry.live->parent.get() &&
        Land(cell) == entry.live->land && cell->GetbhkWorld()) {
      jobs.emplace_back(id, std::move(volume));
      ++it;
      continue;
    }
    // Not loaded: SkyBuild rebuilds a cell from its stored volume when it
    // streams in, so editing the stored volume is enough.
    ++offline;
    Release(id, entry);
    entry.volume = std::move(volume);
    if (HasTerrainChanges(entry.volume)) {
      if (sceneLoaded)
        PublishLoadRecovery(id, entry.volume);
      ++it;
    } else {
      RemoveLoadRecovery(id);
      it = cells.erase(it);
    }
  }
  const auto count = jobs.size();
  if (!jobs.empty()) {
    StartBatch(std::move(jobs));
    restoreAfterBatch = true;
    pendingHistory = HistoryAction::Restore;
  }
  spdlog::info("Terrain: restoring footprint {}: {} loaded cell(s) rebuilt, {} "
               "unloaded cell(s) updated ({} by stroke history, {} by area: {} "
               "sample(s) reset{}; {} other standing footprint(s) kept).",
               stroke, count, offline, byHistory, byArea, samples,
               area ? std::format(", disk ({:.0f},{:.0f}) r {:.0f}", area->x,
                                  area->y, area->radius)
                    : std::string(", area unknown (older save)"),
               keep.size());
}

void ProcessRequests() {
  if (requests.empty() || pending || busy.load() || CollisionPending() ||
      !sceneLoaded)
    return;
  const auto now = std::chrono::steady_clock::now();
  auto &request = requests.front();
  if (now < request.notBefore)
    return;
  try {
    if (request.restore)
      ProcessRestore(request.stroke, request.area);
    else
      ProcessLevel(request.footprint);
    requests.pop_front();
  } catch (const NotLoaded &error) {
    // Wait for the cells (e.g. after a load far from the lair).
    request.notBefore = now + std::chrono::seconds(2);
    if (request.failures++ % 30 == 0)
      spdlog::info("Terrain: waiting: {}", error.what());
  } catch (const std::exception &error) {
    CancelPending();
    request.notBefore = now + std::chrono::seconds(1);
    if (++request.failures >= 10) {
      spdlog::error("Terrain: giving up on footprint {}: {}",
                    request.restore ? request.stroke : request.footprint.stroke,
                    error.what());
      requests.pop_front();
    } else
      spdlog::warn("Terrain: footprint request failed (try {}): {}",
                   request.failures, error.what());
  }
}
} // namespace

void Initialize() {
  InstallLoadRecoveryHook();
  InitializeTerrainWeldingPolicy();
  Grass::Initialize();
  spdlog::info("Terrain: SkyBuild terrain port ready (level, collision, grass, "
               "load recovery).");
}
void SetSceneLoaded(bool loaded) {
  if (!loaded)
    loadRecovery.store(nullptr);
  sceneLoaded = loaded;
  // PostLoadGame can precede Havok world admission. Restore from Update after
  // the cell is attached; publication here can fail and disable saved terrain.
  if (!loaded) {
    ready.store(false);
    CancelPending();
    for (auto &[id, cell] : cells) {
      CheckpointDensity(cell.volume);
      Release(id, cell);
    }
    Grass::Clear();
  }
}
void Update(RE::PlayerCharacter *player) {
  std::erase_if(retired,
                [](RetiredChunk &entry) { return --entry.frames == 0; });
  const auto grassCell =
      sceneLoaded && player ? player->GetParentCell() : nullptr;
  const auto grassWorld = grassCell && !grassCell->IsInteriorCell()
                              ? grassCell->GetRuntimeData().worldSpace
                              : nullptr;
  Grass::SetWorld(grassWorld ? grassWorld->GetFormID() : 0);
  if (!sceneLoaded)
    return;
  const auto ui = RE::UI::GetSingleton();
  if (!ui || !ui->GameIsPaused()) {
    const bool visualStage = busy.load();
    if (visualStage) {
      // Several cheap visual chunks can fit into one update. This is a soft
      // budget: an individual chunk or atomic publication is never interrupted.
      const auto deadline =
          std::chrono::steady_clock::now() + std::chrono::milliseconds(2);
      do {
        BuildNext();
      } while (pending && busy.load() &&
               std::chrono::steady_clock::now() < deadline);
    }
    if (!visualStage && !busy.load())
      BuildNextCollision();
  }
  for (auto &[id, entry] : cells) {
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    if (entry.live &&
        (Parent(cell) != entry.live->parent.get() ||
         Land(cell) != entry.live->land ||
         CollisionOwner(cell) != entry.live->collisionOwner.get()))
      Release(id, entry);
    if (entry.live && entry.live->collisionReady)
      SuppressOriginalCollision(id, *entry.live);
    if (!entry.live && !entry.failed && !pending && cell &&
        cell->IsAttached() && Parent(cell) && Land(cell) &&
        std::chrono::steady_clock::now() >= entry.nextPreparation) {
      entry.nextPreparation =
          std::chrono::steady_clock::now() + std::chrono::seconds(1);
      Begin(id, entry.volume, true);
    }
  }
  if (!busy.load())
    for (auto &[id, entry] : cells)
      if (entry.volume.density)
        CheckpointDensity(entry.volume);
  ProcessRequests();
  Grass::Update();
}
bool QueueLevel(const FootprintRequest &request, std::string &error) {
  if (!request.world || !request.stroke || !std::isfinite(request.x) ||
      !std::isfinite(request.y) || !std::isfinite(request.height) ||
      !std::isfinite(request.flatRadius) || request.flatRadius < 64 ||
      request.flatRadius > 2048) {
    error = "invalid footprint";
    return false;
  }
  Request r;
  r.footprint = request;
  r.stroke = request.stroke;
  requests.push_back(r);
  nextStroke.store(std::max(nextStroke.load(), request.stroke + 1));
  // 0.45.0: remember the area (a camp that grows keeps the larger disk)
  auto &fp = footprints[request.stroke];
  const float radius = request.flatRadius + std::max(request.ramp, Step);
  if (fp.world != request.world || std::hypot(fp.x - request.x, fp.y - request.y) > 1.F)
    fp = {request.world, request.x, request.y, radius};
  else
    fp.radius = std::max(fp.radius, radius);
  return true;
}
void QueueRestore(std::uint64_t stroke) {
  if (!stroke)
    return;
  // A level that never ran (cells never loaded) has nothing to undo.
  std::erase_if(requests, [&](const Request &r) {
    return !r.restore && r.footprint.stroke == stroke;
  });
  Request r;
  r.restore = true;
  r.stroke = stroke;
  if (const auto fp = footprints.find(stroke); fp != footprints.end()) {
    r.area = fp->second;
    footprints.erase(fp);  // no longer a standing site
  }
  requests.push_back(r);
}
bool PaintGrass(RE::FormID world, float x, float y, float radius,
                std::uint64_t stroke, bool restore) {
  try {
    return Grass::Paint(world, Brush{{x, y, 0}, radius, !restore, 1.F, stroke},
                        restore);
  } catch (const std::exception &error) {
    spdlog::warn("Terrain: grass {} failed: {}", restore ? "restore" : "clear",
                 error.what());
    return false;
  }
}
// 0.45.0: the footprint registry and any restore still queued (TRFP v1): u32 count, then per footprint u64 stroke, u32 world,
// f32 x, y, radius; then u32 count of queued area restores, each the same five fields. Written after TRRN, so it is read
// after the terrain record (whose load resets the terrain state).
constexpr std::uint32_t FootprintRecord = 0x50465254; // TRFP
void SaveFootprints(SKSE::SerializationInterface *s) {
  std::vector<std::pair<std::uint64_t, Footprint>> queued;
  for (const auto &r : requests)
    if (r.restore && r.area)
      queued.emplace_back(r.stroke, *r.area);
  if (!s->OpenRecord(FootprintRecord, 1))
    return;
  const auto put = [&](const std::uint64_t stroke, const Footprint &fp) {
    s->WriteRecordData(&stroke, sizeof(stroke));
    s->WriteRecordData(&fp.world, sizeof(fp.world));
    s->WriteRecordData(&fp.x, sizeof(fp.x));
    s->WriteRecordData(&fp.y, sizeof(fp.y));
    s->WriteRecordData(&fp.radius, sizeof(fp.radius));
  };
  auto count = std::uint32_t(footprints.size());
  s->WriteRecordData(&count, sizeof(count));
  for (const auto &[stroke, fp] : footprints)
    put(stroke, fp);
  count = std::uint32_t(queued.size());
  s->WriteRecordData(&count, sizeof(count));
  for (const auto &[stroke, fp] : queued)
    put(stroke, fp);
}
void LoadFootprints(SKSE::SerializationInterface *s, std::uint32_t version,
                    std::uint32_t length) {
  if (version != 1)
    return;
  const auto get = [&](auto &v) {
    if (length < sizeof(v) || s->ReadRecordData(&v, sizeof(v)) != sizeof(v))
      return false;
    length -= std::uint32_t(sizeof(v));
    return true;
  };
  const auto one = [&](std::uint64_t &stroke, Footprint &fp) {
    RE::FormID world{};
    if (!get(stroke) || !get(world) || !get(fp.x) || !get(fp.y) || !get(fp.radius))
      return false;
    fp.world = 0;
    if (world && !s->ResolveFormID(world, fp.world))
      fp.world = 0;
    return std::isfinite(fp.x) && std::isfinite(fp.y) && std::isfinite(fp.radius) &&
           fp.radius > 0 && fp.radius < 3 * CellSize;
  };
  std::uint32_t count{};
  if (!get(count) || count > 4096)
    return;
  for (std::uint32_t i = 0; i < count; ++i) {
    std::uint64_t stroke{};
    Footprint fp;
    if (!one(stroke, fp))
      return;
    if (fp.world)
      footprints[stroke] = fp;
  }
  std::size_t restored{};
  if (get(count) && count <= 4096)
    for (std::uint32_t i = 0; i < count; ++i) {
      std::uint64_t stroke{};
      Footprint fp;
      if (!one(stroke, fp))
        break;
      if (!fp.world)
        continue;
      Request r;
      r.restore = true;
      r.stroke = stroke;
      r.area = fp;
      requests.push_back(r);
      ++restored;
    }
  spdlog::info("Terrain: {} standing footprint(s) known, {} ground restore(s) "
               "still to do from the co-save.",
               footprints.size(), restored);
}
void SaveAll(SKSE::SerializationInterface *serialization) {
  Save(serialization);
  SaveFootprints(serialization);
  Grass::Save(serialization);
}
bool LoadRecord(SKSE::SerializationInterface *serialization, std::uint32_t type,
                std::uint32_t version, std::uint32_t length) {
  if (type == SaveRecord)
    Load(serialization, version, length);
  else if (type == FootprintRecord)
    LoadFootprints(serialization, version, length);
  else if (type == Grass::ClearSaveRecord)
    Grass::Load(serialization, version, length);
  else
    return false;
  return true;
}
std::string GrassStatus() { return Grass::Status(); }
bool Busy() {
  return busy.load() || CollisionPending() || !requests.empty();
}
bool HasStroke(std::uint64_t stroke) {
  for (const auto &[id, entry] : cells)
    for (const auto &brush : entry.volume.edits)
      if (brush.stroke == stroke)
        return true;
  return std::any_of(requests.begin(), requests.end(), [&](const Request &r) {
    return !r.restore && r.footprint.stroke == stroke;
  });
}
std::uint64_t NewStroke() { return nextStroke.fetch_add(1); }
void KeepFootprint(std::uint64_t stroke, RE::FormID world, float x, float y,
                   float radius) {
  if (stroke && world && std::isfinite(x) && std::isfinite(y) && radius > 0)
    footprints.try_emplace(stroke, Footprint{world, x, y, radius});
}
std::size_t EditedCells() { return cells.size(); }
std::string Summary() {
  std::size_t live{};
  for (const auto &[id, entry] : cells)
    live += entry.live.has_value();
  return std::format("{} edited cell(s), {} converted now, {} request(s) "
                     "queued, batch {}",
                     cells.size(), live, requests.size(),
                     busy.load() ? "building" : CollisionPending() ? "collision" : "idle");
}
void Reset(bool preserveGrass) {
  loadRecovery.store(nullptr);
  redoHistory.clear();
  requests.clear();
  CancelPending();
  for (auto &[id, cell] : cells)
    Release(id, cell);
  loadRecovery.store(nullptr);
  cells.clear();
  Grass::Clear();
  if (!preserveGrass) {
    Grass::ResetPersistent();
    footprints.clear();  // 0.45.0: a revert (new game, another save); a terrain record load keeps them (TRFP comes after it)
  }
  converted.store(false);
}
void Save(SKSE::SerializationInterface *s) {
  if (!s)
    return;
  try {
    // Save the last published state, including a completed prefix of a held
    // stroke. Unpublished batch work never enters a checkpoint or co-save.
    std::vector<std::pair<RE::FormID, std::vector<std::byte>>> payloads;
    std::size_t bytes = sizeof(std::uint32_t);
    for (auto &[id, cell] : cells) {
      InitializeDensity(cell.volume);
      CheckpointDensity(cell.volume);
      auto payload = EncodeDensity(cell.volume);
      bytes += sizeof(id) + sizeof(std::uint32_t) + payload.size();
      if (bytes > MaxDensitySaveBytes)
        throw std::runtime_error("Terrain density save limit reached");
      payloads.emplace_back(id, std::move(payload));
    }
    if (!s->OpenRecord(SaveRecord, 3))
      return;
    const auto count = std::uint32_t(payloads.size());
    if (!s->WriteRecordData(&count, sizeof(count)))
      return;
    for (const auto &[id, payload] : payloads) {
      const auto size = std::uint32_t(payload.size());
      if (!s->WriteRecordData(&id, sizeof(id)) ||
          !s->WriteRecordData(&size, sizeof(size)) ||
          !s->WriteRecordData(payload.data(), size))
        return;
    }
  } catch (const std::exception &error) {
    spdlog::error("Terrain density save failed: {}", error.what());
    Notify("Terrain density could not be saved.");
  }
}
void Load(SKSE::SerializationInterface *s, std::uint32_t version,
          std::uint32_t length) {
  if (!s || (version != 1 && version != 2 && version != 3) ||
      length > MaxDensitySaveBytes ||
      (version < 3 && length > 16 * 1024 * 1024))
    return;
  const auto get = [&](auto &v) {
    if (length < sizeof(v))
      return false;
    if (s->ReadRecordData(&v, sizeof(v)) != sizeof(v))
      return false;
    length -= static_cast<std::uint32_t>(sizeof(v));
    return true;
  };
  std::uint32_t count{};
  if (!get(count) || count > MaxCells)
    return;
  std::map<RE::FormID, Cell> loaded;
  std::size_t memory{};
  for (std::uint32_t i = 0; i < count; ++i) {
    RE::FormID id{}, resolved{};
    Volume v;
    if (version == 3) {
      std::uint32_t size{};
      if (!get(id) || !get(size) || size > length || size > MaxDensitySaveBytes)
        return;
      std::vector<std::byte> payload(size);
      if (s->ReadRecordData(payload.data(), size) != size ||
          !DecodeDensity(payload, v))
        return;
      length -= size;
      memory += DensityMemory(v);
      if (memory > MaxDensitySaveBytes)
        return;
      if (s->ResolveFormID(id, resolved)) {
        if (loaded.contains(resolved))
          return;
        loaded.emplace(resolved, Cell{std::move(v), {}, false});
      }
      continue;
    }

    std::uint32_t edits{};
    if (!get(id) || !get(v.origin) || !get(v.bottom) || !get(v.top) ||
        !get(v.heights) || !get(edits) || edits > MaxEdits)
      return;
    for (std::uint32_t e = 0; e < edits; ++e) {
      Brush brush;
      std::uint8_t add{};
      if (!get(brush.center) || !get(brush.radius) || !get(add) || add > 1)
        return;
      if (version >= 2 && (!get(brush.strength) || !get(brush.stroke)))
        return;
      if (brush.stroke >= (std::uint64_t(1) << 62) - 1)
        return;
      brush.add = add != 0;
      v.edits.push_back(brush);
    }
    if (!v.Valid())
      return;
    try {
      InitializeDensity(v);
      auto cache = std::make_shared<DensityCache>(*v.density);
      cache->baseline = cache->current;
      cache->strokes.clear();
      v.edits.clear();
      v.density = std::move(cache);
    } catch (const std::exception &error) {
      spdlog::warn("Terrain legacy density upgrade failed: {}", error.what());
      return;
    }
    memory += DensityMemory(v);
    if (memory > MaxDensitySaveBytes)
      return;
    if (s->ResolveFormID(id, resolved))
      loaded.emplace(resolved, Cell{std::move(v), {}, false});
  }
  if (length != 0)
    return;
  Reset(true);
  cells = std::move(loaded);
  std::shared_ptr<const RecoverySnapshot> recovery;
  for (const auto &[id, entry] : cells) {
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    const auto world = cell ? cell->GetRuntimeData().worldSpace : nullptr;
    if (world && HasTerrainChanges(entry.volume))
      recovery =
          WithRecoveryCell(recovery, id, world->GetFormID(), entry.volume);
  }
  loadRecovery.store(recovery);
  for (const auto &[id, entry] : cells)
    for (const auto &brush : entry.volume.edits)
      nextStroke.store(std::max(nextStroke.load(), brush.stroke + 1));
  spdlog::info("Terrain: loaded {} edited cell(s) from the co-save.",
               cells.size());
}
// Hearthward 0.16.4: navigation capture restored from SkyBuild (upstream
// TerrainTool.cpp, CaptureNavigation/NavigationBusy) for the vendored runtime
// navmesh, so lair navmesh generation sees the levelled ground.
std::vector<NavigationCell> CaptureNavigation(std::uint32_t worldspaceID) {
  std::vector<NavigationCell> result;
  for (const auto &[id, entry] : cells) {
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    const auto world = cell ? cell->GetRuntimeData().worldSpace : nullptr;
    if (entry.live && cell && cell->IsAttached() && world &&
        world->GetFormID() == worldspaceID && HasTerrainChanges(entry.volume))
      result.push_back({id, entry.volume, entry.live->surfaces});
  }
  return result;
}
bool NavigationBusy() {
  if (pending)
    return true;
  for (const auto &[id, entry] : cells) {
    const auto cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(id);
    if (!entry.live && !entry.failed && Parent(cell) && Land(cell))
      return true;
  }
  return false;
}
} // namespace SkyBuild::Terrain

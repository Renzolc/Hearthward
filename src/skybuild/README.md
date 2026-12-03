# SkyBuild terrain port

Source: **SkyBuild** by Sokco, https://github.com/Sokco/SkyBuild (upstream commit 802b7a1,
Nexus 196275 v0.0.3b). License: GPL-3.0-or-later. Copyright (C) 2026 sokco816.

## What is here

`terrain/` is SkyBuild's `src/terrain` directory, except:

- `brush-overlay/` (the brush preview renderer) - not ported.
- `TerrainNavigation.h` - ported in 0.16.4 (with `CaptureNavigation`/`NavigationBusy` in `TerrainTool.cpp`) for the navmesh port.
- `TerrainTool.cpp` / `TerrainTool.h` - rewritten around SkyBuild's code (see below).

`PCH.h` is SkyBuild's `src/PCH.h` plus a few standard includes.

## Changes (Renzo, 2026)

- `TerrainTool.cpp`/`.h`: kept SkyBuild's cell bookkeeping, `CaptureOriginals`, `BeginUnchecked`,
  `BuildNext`, `BuildNextCollision`, `StartBatch`, `SampleLandscape`, `Release`, load-recovery hook,
  `Reset`, `Save` and `Load` (TRRN record) as they were. Removed the interactive brush, camera ray, HUD
  and ImGui UI, input bindings, brush overlay, undo/redo and navigation capture. HUD messages go to the
  log. Added a queued footprint API (`QueueLevel`, `QueueRestore`, `PaintGrass`, `HasStroke`,
  `NewStroke`, `SaveAll`, `LoadRecord`, `Summary`); the restore-after-batch step now releases every cell
  left without edits (SkyBuild's Restore released one cell).
- `HearthwardFootprint.h` (new): `ApplyDensityFootprint`, an exact flat-disk-plus-ramp level edit derived
  from SkyBuild's `ApplyDensitySurface`, using the same density writing rules and stroke merging.
- `NativeTerrainChunk.cpp`/`.h`: brush-overlay stamping removed (`StampOverlay` is a no-op).
- `TerrainMesher.cpp`: MC33 include path.
- `PersistentGrass.h`: grass clearing disk limit raised from 512 to 2048 units (one disk per lair).

Every other file is unmodified.

## Navmesh port (0.16.4)

`navmesh/` is SkyBuild's `src/navmesh` directory at upstream commit 802b7a1 (Recast generation from
collision, seam stitching to the cell's own navmesh, native NavMesh/NavMeshInfo publication, cuts,
the per-cell cache and its attach/detach restore). Hearthward feeds it the summoned lair's references
instead of SkyBuild's building pieces (`src/NavmeshBridge.cpp`) and asks for a generation a couple of
seconds after a lair has loaded, and again (to put the cell's own navmesh back) after it is dismissed.
Recast 1.6.0 is vendored in `third_party/recast` (SkyBuild takes it from vcpkg).

Changes (Renzo, 2026), each marked `Hearthward:` in the source:

- `generation/recast/RecastBuilder.cpp`: `walkableClimb` 26 instead of 32 (the Sanctuary's 32-unit
  tier walls must not become steps); a short steep upward face (at most 24 units tall, up to ~75
  degrees: a step lip or a dais edge) counts as walkable, so raised floors are not islanded by the
  one-cell unwalkable ring Recast leaves at 55 degrees.
- `generation/recast/SceneCapture.cpp`: an unsupported havok shape is skipped (logged at debug level)
  instead of failing the whole capture.
- `runtime/RuntimeNavmesh.cpp`/`.h`: new `ForgetCommittedCache()` (drops the in-memory per-cell
  cache after a dismiss away from the player).
- `runtime/GenerationGameplayPause.cpp`: the pause menu is named `HearthwardNavigationGeneration`.
- `diagnostics/DebugVisualization.cpp`: replaced by no-ops (SkyBuild draws the navmesh with ImGui).
- New shims: `building/BuildingManager.h` (placed objects = the lair's references, implemented in
  `src/NavmeshBridge.cpp`) and `SkyBuildPaths.h` (diagnostics next to the SKSE log, in
  `Renzo-Hearthward-navmesh/`).
- Not used: `SaveCache`/`LoadCache`. Hearthward does not keep generated navmesh in the co-save; a lair
  standing in a save gets its navmesh rebuilt after the load.

Every other navmesh file is unmodified apart from the license notice at the top.

# SkyBuild terrain port

Source: **SkyBuild** by Sokco, https://github.com/Sokco/SkyBuild (upstream commit 802b7a1,
Nexus 196275 v0.0.3b). License: GPL-3.0-or-later. Copyright (C) 2026 sokco816.

## What is here

`terrain/` is SkyBuild's `src/terrain` directory, except:

- `brush-overlay/` (the brush preview renderer) - not ported.
- `TerrainNavigation.h` - not ported (Hearthward does not rebuild navmesh; see the README).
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

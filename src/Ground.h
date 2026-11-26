// Renzo-Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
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
// Hearthward's own files are also available under the MIT license (LICENSE-MIT).

#pragma once
#include "Terrain.h"

namespace HW::Ground
{
    // Flora: disable TREE/FLOR references inside the footprint, remember them, re-enable on dismiss.
    // Must run on the main thread.
    std::vector<RE::FormID> ClearFlora(RE::TESObjectREFR* a_center, float a_radius);
    // Re-enable refs; returns the ones whose cell isn't in memory right now (retry them later).
    std::vector<RE::FormID> RestoreFlora(const std::vector<RE::FormID>& a_refs, bool a_quiet = false);

    // 0.5.1: disable every placed reference whose bounds would intersect the lair: statics, movable statics,
    // trees, flora, furniture and activators (logs, rocks, stumps, bushes, fences, clutter...) inside the disk
    // a_radius around a_center and between a_zLow and a_zHigh. Skips actors, doors, containers, items, refs made
    // at run time (the player's own and Hearthward's), persistent/quest/alias refs, enable-parented refs,
    // player-owned refs, scripted furniture/activators, trigger volumes, markers and anything larger than
    // a_maxHalf. Returns the refs it disabled (re-enable with RestoreFlora).
    std::vector<RE::FormID> ClearObjects(const RE::NiPoint3& a_center, float a_radius, float a_zLow, float a_zHigh, float a_maxHalf, bool a_items = true,
        const std::unordered_set<RE::FormID>* a_keep = nullptr);  // 0.5.2: Hearthward's own refs, never touched

    // Grass cull prototype. Walks the loaded cells' ExtraCellGrassData instance groups and moves every
    // grass instance inside the footprint 30000 units underground (CPU copy + GPU buffer upload).
    // Culled instances carry a marker in an unused halfword, so restore and re-apply never need to
    // remember buffer pointers (cells unload and reload grass freely).
    struct CullStats
    {
        std::uint32_t cells{ 0 };
        std::uint32_t groupsNear{ 0 };
        std::uint32_t culled{ 0 };
        std::uint32_t restored{ 0 };
        std::uint32_t noCpuCopy{ 0 };
        std::uint32_t immutable{ 0 };
        std::uint32_t uploadFailed{ 0 };
        std::uint32_t paddingNonZero{ 0 };
        std::uint32_t uploads{ 0 };
        std::uint32_t lastUsage{ 0 };
    };
    CullStats CullGrass(const RE::NiPoint3& a_center, float a_radius, bool a_restore);
    const char* GrassVerdict();

    // 0.3.0 grass: Community Shaders' grass path keeps its own copy of each instance group, captured when
    // the engine adds the group, so editing the engine's buffer in place (CullGrass) can't reach what is
    // drawn. Learned from SkyBuild (Nexus 196275), technique only: re-register the group. Hearthward
    // removes each group that overlaps the lair and adds it back through the shape's own AddGroup with
    // the instances under the floor left out and those on the blend ring moved to the shaped ground;
    // the original instance data is kept and re-added the same way on pack-up.
    bool        InstallGrassHook();  // call at plugin load, before any grass exists
    std::size_t RegroupGrass(const Terrain::Footprint& a_fp);
    std::size_t RestoreGrass();
    void        TickGrass(const Terrain::Footprint& a_fp);  // after a load with a lair standing: filter + reload once
    void        ClearGrassFilter();                         // on load: no lair until the co-save says so  // regroup grass that streamed in while the lair stands
}

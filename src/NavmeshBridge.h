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

// 0.16.4: real navmesh for summoned lairs.
// Hearthward vendors SkyBuild's runtime navmesh (src/skybuild/navmesh, GPL-3.0-or-later, by Sokco):
// it captures the lair's havok collision (floor, stairs, furniture), builds a Recast navmesh for the
// footprint, stitches it into the host cell's own navmesh and publishes it in the engine, so followers
// path up the stairs and onto the platform. This file feeds it the lair's references and drives it
// from the lair's lifecycle (raise, standing after a load, dismiss).
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace HW::Navmesh
{
    void Install();                 // SKSEPluginLoad: navmesh load observer (before forms load)
    void OnDataLoaded();            // kDataLoaded
    void SetSceneLoaded(bool a_loaded);
    void Update();                  // every player update
    void LairRaised(const std::vector<RE::FormID>& a_objects, RE::FormID a_dome, const RE::NiPoint3& a_centre, float a_radius, bool a_afterLoad);
    void LairDismissed();
    // 0.21.0 permanent bases (lower priority than a standing lair): the base the player is at, and leaving it
    void BaseNear(std::int32_t a_base, const std::vector<RE::FormID>& a_objects, const RE::NiPoint3& a_centre, float a_radius);
    void BaseLeft(std::int32_t a_base);  // 0: whichever base has it
    // 0.30.0: pieces of that base (or the camp, id kCampNav) were placed or moved: generate again with this set (a
    // generation already running finishes first, then runs again). False when the navmesh is off or a lair owns it.
    constexpr std::int32_t kCampNav = 100;
    bool Refresh(std::int32_t a_base, const std::vector<RE::FormID>& a_objects, const RE::NiPoint3& a_centre, float a_radius);
    [[nodiscard]] std::int32_t OwnerBase();  // the base (or kCampNav) the navmesh is for, 0 none
    [[nodiscard]] int          TestRefreshCount();  // Refresh calls taken
    [[nodiscard]] bool LairOwned();
    [[nodiscard]] bool Enabled();
    [[nodiscard]] bool Installed();  // the lair's navmesh is published in the engine
    // 0.24.4 test mode (main thread)
    [[nodiscard]] int         TestGeneratedCount();  // requests that reached stage "generated"
    [[nodiscard]] int         TestLeaveCount();      // requests dropped because the player left mid-generation
    [[nodiscard]] unsigned    TestStartedCount();      // generations SkyBuild picked up (capture started); any thread
    [[nodiscard]] unsigned    TestCancelledCount();    // generations SkyBuild cut off (player left / abort); any thread
    void                      TestOnNextRequest(std::function<void()> a_fn);  // runs once on the main thread right after the next request
    void                      TestOnPauseBegin(std::function<void()> a_fn);   // 0.25.0: runs once inside SkyBuild right after the next generation takes its pause
    [[nodiscard]] std::string TestState();
    bool                      TestRegenerate();      // ask again for the standing lair's navmesh
}

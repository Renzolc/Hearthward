// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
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

#include "NavmeshBridge.h"
#include "Settings.h"
#include "building/BuildingManager.h"         // shim: SkyBuild's placed objects = the lair's references
#include "terrain/RuntimeSupport.h"            // 0.39.0: runtime family (SE / AE 1.6 / 1.7)
#include "navmesh/runtime/RuntimeNavmesh.h"    // SkyBuild runtime navmesh (GPL-3.0-or-later)
#include "navmesh/runtime/GenerationGameplayPause.h"
#include "navmesh/runtime/NativeSynchronization.h"
#include "navmesh/native/NativeAuthoredBasis.h"
#include "terrain/TerrainNavigation.h"
#include <Windows.h>

namespace
{
    using clock = std::chrono::steady_clock;
    enum class Phase { kIdle, kWaitRaise, kRequested, kInstalled, kWaitRestore, kRestoreRequested };
    const char* Name(Phase a_p)
    {
        switch (a_p) {
        case Phase::kIdle: return "idle";
        case Phase::kWaitRaise: return "waiting for the lair to load";
        case Phase::kRequested: return "generating";
        case Phase::kInstalled: return "installed";
        case Phase::kWaitRestore: return "waiting to restore";
        case Phase::kRestoreRequested: return "restoring";
        }
        return "?";
    }
    const char* StageName(SkyBuild::Navmesh::RuntimeStage a_s)
    {
        using S = SkyBuild::Navmesh::RuntimeStage;
        switch (a_s) {
        case S::kAwaitingEngineBackend: return "awaiting engine";
        case S::kIdle: return "idle";
        case S::kCapturing: return "capturing";
        case S::kBuilding: return "building";
        case S::kGenerated: return "generated";
        case S::kFailed: return "failed";
        }
        return "?";
    }

    bool                    g_enabled{ false };
    bool                    g_initialized{ false };
    bool                    g_sceneLoaded{ false };
    std::mutex              g_lock;  // the lair set is read by SkyBuild under its own mutex
    std::vector<RE::FormID> g_objects;
    std::set<RE::FormID>    g_ids;
    RE::NiPoint3            g_centre{};
    float                   g_radius{ 0.0f };
    Phase                   g_phase{ Phase::kIdle };
    clock::time_point       g_since{};
    int                     g_tries{ 0 };
    bool                    g_installed{ false };
    bool                    g_sawWork{ false };  // the request was taken (a stale "generated" status is not a result)
    std::string             g_lastStatus;
    // 0.21.0: who the navmesh is for. A standing lair always wins; a permanent base gets it when no lair stands
    // and the player is at the base. A base spans more than one cell: the runtime regenerates around the
    // player's cell, so crossing into another of the base's cells asks again (rebuilt on approach, not cached).
    enum class Owner { kNone, kLair, kBase };
    Owner        g_owner{ Owner::kNone };
    std::int32_t g_baseId{ 0 };
    RE::FormID   g_genCell{ 0 };
    // 0.24.4: leaving mid-generation (walked off, cell change, fast travel) and the test mode's view of it
    int  g_leaves{ 0 };          // requests dropped because the player left, since the lair last stood
    int  g_leavesTotal{ 0 };     // ever (test mode)
    std::function<void()> g_testOnRequest;  // test mode: runs once, on the main thread, right after the next request is made
    int  g_generatedCount{ 0 };  // requests that reached SkyBuild stage "generated" (test mode)
    bool g_refreshPending{ false };  // 0.30.0: pieces moved while a generation ran: generate again once it is in
    int  g_refreshCount{ 0 };
    bool g_genSeen{ false };     // this request already counted

    RE::FormID PlayerCellID()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cell = player ? player->GetParentCell() : nullptr;
        return cell ? cell->GetFormID() : 0;
    }

    void SetPhase(Phase a_p)
    {
        if (g_phase != a_p) {
            logger::info("Navmesh: {} -> {}", Name(g_phase), Name(a_p));
        }
        g_phase = a_p;
        g_since = clock::now();
    }

    bool GamePaused()
    {
        auto* ui = RE::UI::GetSingleton();
        return !ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME);
    }

    // The player is close enough that the lair's cells are the player's cell or its attached neighbours.
    bool PlayerNearLair(float a_extra)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* cell = player ? player->GetParentCell() : nullptr;
        if (!cell || !cell->IsAttached() || cell->IsInteriorCell()) {
            return false;
        }
        const auto p = player->GetPosition();
        return std::hypot(p.x - g_centre.x, p.y - g_centre.y) <= g_radius + a_extra;
    }

    // Every lair reference with a model has its 3D (and therefore its collision) in the world.
    bool LairLoaded(std::size_t& a_with3D, std::size_t& a_total)
    {
        std::scoped_lock l(g_lock);
        a_with3D = a_total = 0;
        for (const auto id : g_objects) {
            auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
            if (!ref || ref->IsDisabled() || ref->IsDeleted()) {
                continue;
            }
            ++a_total;
            if (ref->Get3D()) {
                ++a_with3D;
            }
        }
        return a_total > 0 && a_with3D == a_total;
    }

    void LogStatus()
    {
        const auto st = SkyBuild::Navmesh::GetStatus();
        auto line = std::format("stage {}, installed {}, {} vertices, {} triangles, {} new forms, sampled {}/{}: {}", StageName(st.stage), st.installedInEngine,
            st.vertices, st.triangles, st.pendingNativeForms, st.sampled, st.total, st.message);
        if (line != g_lastStatus) {
            g_lastStatus = line;
            logger::info("Navmesh: {}", line);
        }
    }

    void Request(const char* a_why)
    {
        ++g_tries;
        logger::info("Navmesh: {} (attempt {}): {} lair references, centre ({:.0f},{:.0f}), radius {:.0f}", a_why, g_tries, g_objects.size(), g_centre.x, g_centre.y,
            g_radius);
        g_sawWork = false;
        g_genSeen = false;
        SkyBuild::Navmesh::RequestGeneration();
        if (g_testOnRequest) {
            auto fn = std::move(g_testOnRequest);
            g_testOnRequest = nullptr;
            fn();  // test mode only (a closure that moves the player out of the command cell)
        }
    }

    void Drive()
    {
        using namespace std::chrono_literals;
        const auto now = clock::now();
        const auto age = now - g_since;
        const auto st = SkyBuild::Navmesh::GetStatus();
        switch (g_phase) {
        case Phase::kIdle:
            break;
        case Phase::kInstalled:
            if (g_owner == Owner::kBase && age > 5s && !GamePaused() && PlayerNearLair(0.0f) && PlayerCellID() != g_genCell) {
                logger::info("Navmesh: the player crossed into another cell of the base; generating there too");
                SetPhase(Phase::kWaitRaise);
            }
            break;
        case Phase::kWaitRaise:
            {
                if (age < 2s || GamePaused() || SkyBuild::Terrain::NavigationBusy()) {
                    if (age > 90s) {
                        logger::warn("Navmesh: the lair did not finish loading in 90 s; staying on the follower assist fallback");
                        SetPhase(Phase::kIdle);
                    }
                    break;
                }
                std::size_t with3D = 0, total = 0;
                const bool loaded = LairLoaded(with3D, total);
                if (!PlayerNearLair(1024.0f)) {
                    break;  // generated around the player's cell: wait until the player is at the lair
                }
                if (g_owner != Owner::kBase && g_leaves > 0 && g_genCell != 0 && PlayerCellID() != g_genCell) {
                    break;  // 0.25.0: after a leave, wait until the player is back in the lair's cell (not the neighbouring cell's navmesh)
                }
                if (!loaded && age < 15s) {
                    break;
                }
                if (!loaded) {
                    logger::info("Navmesh: {} of {} lair references have 3D after 15 s; generating with those", with3D, total);
                }
                g_tries = 0;
                g_genCell = PlayerCellID();
                Request(g_owner == Owner::kBase ? "generating the base navmesh" : "generating the lair navmesh");
                SetPhase(Phase::kRequested);
                break;
            }
        case Phase::kRequested:
        case Phase::kRestoreRequested:
            {
                const bool restoring = g_phase == Phase::kRestoreRequested;
                if (st.stage == SkyBuild::Navmesh::RuntimeStage::kCapturing || st.stage == SkyBuild::Navmesh::RuntimeStage::kBuilding ||
                    SkyBuild::Navmesh::GenerationPresentationActive()) {
                    g_sawWork = true;
                }
                if (!restoring && g_sawWork && !g_genSeen && st.stage == SkyBuild::Navmesh::RuntimeStage::kGenerated) {
                    g_genSeen = true;
                    ++g_generatedCount;
                }
                if (age < 1s) {
                    break;
                }
                if (g_sawWork && st.stage == SkyBuild::Navmesh::RuntimeStage::kGenerated && st.installedInEngine && !SkyBuild::Navmesh::GenerationPresentationActive()) {
                    if (restoring) {
                        logger::info("Navmesh: the cell's own navmesh is back in place ({} triangles)", st.triangles);
                        SkyBuild::Navmesh::ForgetCommittedCache();
                        g_installed = false;
                        SetPhase(Phase::kIdle);
                        if (g_refreshPending && g_owner == Owner::kBase) {
                            g_refreshPending = false;
                            g_tries = 0;
                            SetPhase(Phase::kWaitRaise);
                        }
                    } else {
                        logger::info("Navmesh: lair navmesh installed in the engine: {} vertices, {} triangles, {} new navmesh forms", st.vertices, st.triangles,
                            st.pendingNativeForms);
                        g_installed = true;
                        g_leaves = 0;
                        SetPhase(Phase::kInstalled);
                        if (g_refreshPending && g_owner == Owner::kBase) {
                            g_refreshPending = false;
                            logger::info("Navmesh: pieces moved while it was generating; generating again");
                            g_tries = 0;
                            SetPhase(Phase::kWaitRaise);
                        }
                    }
                    break;
                }
                // 0.24.4: the player left before the navmesh was in place (walked away, crossed into another
                // cell, fast travel). Cancel cleanly on this (the main) thread and generate again when the player
                // comes back. SkyBuild's capture is main-thread only, its worker owns copies of its input and is
                // drained (its result rejected) here, and its native install runs as one paused transaction, so
                // nothing is freed while the engine or a worker still uses it and no half-attached navmesh is left.
                if (!restoring && !GamePaused() && (!PlayerNearLair(1024.0f) || PlayerCellID() != g_genCell)) {
                    const bool active = st.stage == SkyBuild::Navmesh::RuntimeStage::kCapturing ||
                                        st.stage == SkyBuild::Navmesh::RuntimeStage::kBuilding ||
                                        SkyBuild::Navmesh::GenerationPresentationActive();
                    if (active && SkyBuild::Navmesh::NativeSynchronization::PendingAction()) {
                        break;  // a native step is mid-transaction: let it finish (or time out below) first
                    }
                    if (active) {
                        SkyBuild::Navmesh::AbortGeneration("the player left the lair before its navmesh was ready");
                    }
                    ++g_leaves;
                    ++g_leavesTotal;
                    if (g_leaves > 6) {
                        logger::warn("Navmesh: the player left mid-generation {} times; staying on the follower assist fallback", g_leaves);
                        SetPhase(Phase::kIdle);
                    } else {
                        logger::info("Navmesh: the player left before the navmesh was ready ({}); it is generated again when the player is back",
                            active ? "generation cancelled" : st.message);
                        SetPhase(Phase::kWaitRaise);
                    }
                    break;
                }
                const bool failed = st.stage == SkyBuild::Navmesh::RuntimeStage::kFailed;
                const bool stuck = !g_sawWork && age > 15s;
                if ((failed || stuck) && g_tries < 3 && !GamePaused()) {
                    logger::warn("Navmesh: {} ({}); retrying", failed ? "generation failed" : "request was not taken", st.message);
                    Request(restoring ? "restoring the cell's own navmesh" : "generating the lair navmesh");
                    g_since = now;
                } else if ((failed || stuck) || age > 60s) {
                    logger::warn("Navmesh: giving up after {} attempt(s) ({}){}", g_tries, st.message,
                        restoring ? "; forgetting the cached lair navmesh so the cell reloads its own" : "; the follower assist fallback stays on");
                    if (restoring) {
                        SkyBuild::Navmesh::ForgetCommittedCache();
                        g_installed = false;
                    }
                    SetPhase(Phase::kIdle);
                }
                break;
            }
        case Phase::kWaitRestore:
            {
                if (age < 2s || GamePaused() || SkyBuild::Terrain::NavigationBusy()) {
                    if (age > 90s) {
                        SkyBuild::Navmesh::ForgetCommittedCache();
                        g_installed = false;
                        SetPhase(Phase::kIdle);
                    }
                    break;
                }
                if (PlayerNearLair(2048.0f)) {
                    g_tries = 0;
                    Request("restoring the cell's own navmesh");
                    SetPhase(Phase::kRestoreRequested);
                } else {
                    logger::info("Navmesh: lair dismissed away from the player; dropping the cached lair navmesh (the cell reloads its own when it attaches)");
                    SkyBuild::Navmesh::ForgetCommittedCache();
                    g_installed = false;
                    SetPhase(Phase::kIdle);
                }
                break;
            }
        }
    }
}

namespace SkyBuild::BuildingManager
{
    bool IsPlacedObject(RE::FormID a_formID)
    {
        std::scoped_lock l(g_lock);
        return g_ids.contains(a_formID);
    }

    std::vector<RE::NiPointer<RE::TESObjectREFR>> GetResolvedPlacedObjects()
    {
        std::vector<RE::NiPointer<RE::TESObjectREFR>> out;
        std::scoped_lock l(g_lock);
        for (const auto id : g_objects) {
            auto* ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
            if (ref && !ref->IsDisabled() && !ref->IsDeleted()) {
                out.emplace_back(ref);
            }
        }
        return out;
    }
}

namespace HW::Navmesh
{
    bool Enabled() { return g_enabled; }
    bool Installed() { return g_installed; }

    void Install()
    {
        g_enabled = Settings::Get().lairNavmesh;
        if (!g_enabled) {
            logger::info("Navmesh: off (bLairNavmesh=0)");
            return;
        }
        if (::HW::Integrations::DllLoaded(L"SkyBuild.dll")) {
            g_enabled = false;
            logger::warn("Navmesh: SkyBuild.dll is loaded; it already rebuilds navmesh. Hearthward's copy of its navmesh code stays off to avoid running it twice.");
            return;
        }
        // 0.39.0: SkyBuild's native navmesh publication reads engine-internal navmesh structures at offsets taken from the
        // AE executables (1.6.1170 / 1.7.104). They aren't verified on SE 1.5.97 or AE before 1.6.629, so there the lair
        // navmesh stays off and followers use the follower assist (the same fallback as with bLairNavmesh=0).
        if (SkyBuild::Terrain::TerrainRuntime() != SkyBuild::Terrain::RuntimeFamily::AE16 &&
            SkyBuild::Terrain::TerrainRuntime() != SkyBuild::Terrain::RuntimeFamily::AE17) {
            g_enabled = false;
            logger::info("Navmesh: the runtime lair navmesh needs Skyrim AE 1.6.629+ or 1.7; this runtime uses the follower assist only");
            return;
        }
        if (!SkyBuild::Navmesh::NativeAuthoredBasis::Initialize()) {
            g_enabled = false;
            logger::warn("Navmesh: could not observe navmesh loading on this runtime; lair navmesh off, follower assist only");
            return;
        }
        logger::info("Navmesh: navmesh load observer installed (SkyBuild runtime navmesh port)");
    }

    void OnDataLoaded()
    {
        if (!g_enabled || g_initialized) {
            return;
        }
        SkyBuild::Navmesh::Initialize();
        g_initialized = true;
    }

    void SetSceneLoaded(bool a_loaded)
    {
        if (!g_enabled || !g_initialized) {
            return;
        }
        g_sceneLoaded = a_loaded;
        SkyBuild::Navmesh::SetSceneLoaded(a_loaded);
        if (!a_loaded) {
            std::scoped_lock l(g_lock);
            g_objects.clear();
            g_ids.clear();
            g_installed = false;
            g_phase = Phase::kIdle;
            g_owner = Owner::kNone;
            g_lastStatus.clear();
        }
    }

    void Update()
    {
        if (!g_enabled || !g_initialized || !g_sceneLoaded) {
            return;
        }
        try {
            if (!SkyBuild::Navmesh::GenerationGameplayPause::Ready()) {
                SkyBuild::Navmesh::Update();
            }
            Drive();
            LogStatus();
        } catch (const std::exception& e) {
            logger::error("Navmesh: {}", e.what());
            SkyBuild::Navmesh::AbortGeneration(e.what());
            SetPhase(Phase::kIdle);
        }
    }

    void LairRaised(const std::vector<RE::FormID>& a_objects, RE::FormID a_dome, const RE::NiPoint3& a_centre, float a_radius, bool a_afterLoad)
    {
        if (!g_enabled || !g_initialized) {
            return;
        }
        {
            std::scoped_lock l(g_lock);
            g_objects.clear();
            for (const auto id : a_objects) {
                if (id && id != a_dome) {
                    g_objects.push_back(id);
                }
            }
            g_ids = std::set<RE::FormID>(g_objects.begin(), g_objects.end());
            g_centre = a_centre;
            g_radius = a_radius;
            g_owner = Owner::kLair;
        }
        logger::info("Navmesh: lair {} with {} references; navmesh will be generated once it has loaded", a_afterLoad ? "standing after a load" : "raised",
            g_objects.size());
        g_tries = 0;
        g_leaves = 0;
        SetPhase(Phase::kWaitRaise);
    }

    namespace
    {
        void Release()
        {
            g_refreshPending = false;
            const bool had = g_installed || g_phase == Phase::kRequested || g_phase == Phase::kInstalled;
            {
                std::scoped_lock l(g_lock);
                g_objects.clear();
                g_ids.clear();
                g_owner = Owner::kNone;
            }
            if (had) {
                g_tries = 0;
                SetPhase(Phase::kWaitRestore);
            } else {
                SetPhase(Phase::kIdle);
            }
        }
    }

    bool LairOwned() { return g_owner == Owner::kLair; }

    // 0.24.4 test mode
    int TestGeneratedCount() { return g_generatedCount; }
    int TestLeaveCount() { return g_leavesTotal; }
    unsigned TestStartedCount() { return SkyBuild::Navmesh::GetGenerationCounters().started; }
    unsigned TestCancelledCount() { return SkyBuild::Navmesh::GetGenerationCounters().cancelled; }
    void TestOnNextRequest(std::function<void()> a_fn) { g_testOnRequest = std::move(a_fn); }
    void TestOnPauseBegin(std::function<void()> a_fn) { SkyBuild::Navmesh::SetTestAfterPauseBegin(std::move(a_fn)); }
    std::string TestState()
    {
        const auto st = SkyBuild::Navmesh::GetStatus();
        return std::format("phase {}, stage {}, installed {}: {}", Name(g_phase), StageName(st.stage), st.installedInEngine, st.message);
    }
    bool TestRegenerate()
    {
        if (!g_enabled || !g_initialized || g_owner != Owner::kLair || g_objects.empty()) {
            return false;
        }
        logger::info("Navmesh: test mode asks for the lair navmesh again");
        g_tries = 0;
        g_leaves = 0;
        SetPhase(Phase::kWaitRaise);
        return true;
    }

    void BaseNear(std::int32_t a_base, const std::vector<RE::FormID>& a_objects, const RE::NiPoint3& a_centre, float a_radius)
    {
        if (!g_enabled || !g_initialized || !g_sceneLoaded || g_owner == Owner::kLair) {
            return;
        }
        if (g_owner == Owner::kBase && g_baseId == a_base && g_objects.size() == a_objects.size() && g_phase != Phase::kIdle) {
            return;  // already generating or installed for this base as it stands
        }
        if (g_phase == Phase::kWaitRestore || g_phase == Phase::kRestoreRequested) {
            return;  // let the cell's own navmesh come back first
        }
        {
            std::scoped_lock l(g_lock);
            g_objects.clear();
            for (const auto id : a_objects) {
                if (id) {
                    g_objects.push_back(id);
                }
            }
            g_ids = std::set<RE::FormID>(g_objects.begin(), g_objects.end());
            g_centre = a_centre;
            g_radius = a_radius;
            g_owner = Owner::kBase;
            g_baseId = a_base;
        }
        logger::info("Navmesh: base {} with {} references, radius {:.0f}; navmesh will be generated around the player's cell", a_base, g_objects.size(), a_radius);
        g_tries = 0;
        SetPhase(Phase::kWaitRaise);
    }

    void BaseLeft(std::int32_t a_base)
    {
        if (!g_enabled || !g_initialized || g_owner != Owner::kBase || (a_base && g_baseId != a_base)) {
            return;
        }
        logger::info("Navmesh: leaving base {}", g_baseId);
        Release();
    }

    void LairDismissed()
    {
        if (!g_enabled || !g_initialized) {
            return;
        }
        if (g_owner == Owner::kBase) {
            return;  // a base took over the navmesh (the lair's own was already released)
        }
        const bool had = g_installed || g_phase == Phase::kRequested || g_phase == Phase::kInstalled;
        {
            std::scoped_lock l(g_lock);
            g_objects.clear();
            g_ids.clear();
        }
        if (had) {
            g_tries = 0;
            SetPhase(Phase::kWaitRestore);
        } else {
            SetPhase(Phase::kIdle);
        }
    }

    bool Refresh(std::int32_t a_base, const std::vector<RE::FormID>& a_objects, const RE::NiPoint3& a_centre, float a_radius)
    {
        if (!g_enabled || !g_initialized || !g_sceneLoaded || g_owner == Owner::kLair) {
            return false;
        }
        {
            std::scoped_lock l(g_lock);
            g_objects.clear();
            for (const auto id : a_objects) {
                if (id) {
                    g_objects.push_back(id);
                }
            }
            g_ids = std::set<RE::FormID>(g_objects.begin(), g_objects.end());
            g_centre = a_centre;
            g_radius = a_radius;
            g_owner = Owner::kBase;
            g_baseId = a_base;
        }
        ++g_refreshCount;
        if (g_phase == Phase::kRequested || g_phase == Phase::kWaitRestore || g_phase == Phase::kRestoreRequested) {
            g_refreshPending = true;
            logger::info("Navmesh: base {} changed ({} references, radius {:.0f}); generating again once the current run is in", a_base, g_objects.size(), a_radius);
            return true;
        }
        logger::info("Navmesh: base {} changed ({} references, radius {:.0f}); generating again", a_base, g_objects.size(), a_radius);
        g_tries = 0;
        g_leaves = 0;
        SetPhase(Phase::kWaitRaise);
        return true;
    }
    std::int32_t OwnerBase() { return g_owner == Owner::kBase ? g_baseId : 0; }
    int          TestRefreshCount() { return g_refreshCount; }
}

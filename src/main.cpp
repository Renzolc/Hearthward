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

#include <filesystem>
#include "Arrange.h"
#include "CampingXP.h"
#include "Ground.h"
#include "DevShots.h"
#include "Lair.h"
#include "Menu.h"
#include "NavmeshBridge.h"
#include "Settings.h"
#include "TestMode.h"
#include "terrain/TerrainTool.h"  // SkyBuild terrain port (GPL-3.0-or-later)

namespace
{
    bool g_ok = false;

    void InitializeLogging()
    {
        auto path = SKSE::log::log_directory();
        if (!path) {
            return;
        }
        *path /= "Hearthward.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto log = std::make_shared<spdlog::logger>("global log", std::move(sink));
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(log));
        spdlog::set_pattern("[%T] [%l] %v");
    }

    void OnMessage(SKSE::MessagingInterface::Message* a_msg)
    {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            SKSE::AllocTrampoline(256);  // 0.32.0: the first call sets the size (grass hook, terrain hook, input dispatch hook)
            g_ok = HW::Lair::Install();
            HW::Menu::Register();  // 0.7.0: "Hearthward" section in SKSE Menu Framework
            if (g_ok) {
                HW::CampingXP::Install();  // 0.7.2: Tentapalooza conjured shelters
                HW::Arrange::Install();    // 0.27.0: arrange mode (input sink)
                SKSE::AllocTrampoline(64);
                SkyBuild::Terrain::Initialize();
                HW::Navmesh::OnDataLoaded();  // 0.16.4
                HW::Dev::Start();  // 0.8.0 dev-only, does nothing unless [Dev] bDevAutoShots=1
                HW::Test::Start();  // 0.24.2: the built-in test mode, does nothing unless [Test] bAutoTest=1
            }
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            SkyBuild::Terrain::SetSceneLoaded(false);
            HW::Navmesh::SetSceneLoaded(false);
            HW::Test::OnPreLoad();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            SkyBuild::Terrain::SetSceneLoaded(true);
            HW::Navmesh::SetSceneLoaded(true);
            HW::Dev::OnPostLoad();
            HW::Test::OnPostLoad();  // 0.24.2: inert unless [Test] bAutoTest=1
            if (g_ok) {
                HW::Lair::OnGameReady(a_msg->type == SKSE::MessagingInterface::kNewGame);
            }
            break;
        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    InitializeLogging();
    SKSE::Init(a_skse);
    {
        // 0.39.0: one DLL for SE 1.5.97, AE 1.6.x and 1.7.x (Address Library IDs per runtime, CommonLibSSE-NG runtime layouts)
        const auto v = REL::Module::get().version();
        logger::info("Hearthward " HW_VERSION_STRING " lairs (Address Library) on Skyrim {} ({})", v.string("."),
            REL::Module::IsAE() ? (v.minor() >= 7 ? "1.7 runtime" : "Anniversary Edition runtime") : REL::Module::IsSE() ? "Special Edition 1.5.97 runtime" : "unknown runtime");
    }
    {
        // 0.46.0 (bug 6) hardened load: every hook and form lookup goes through the Address Library. Without the database for this
        // runtime CommonLib stops the game with an error box at the first lookup; instead Hearthward stays off and says why in its log
        // (SKSE lists it as not loaded). The same file name CommonLib's IDDB::load opens.
        const auto        v = REL::Module::get().version();
        const std::string file = std::format("Data/SKSE/Plugins/{}-{}.bin", REL::Module::IsAE() ? "versionlib" : "version", v.string());
        std::error_code   ec;
        if (!std::filesystem::exists(std::filesystem::path(file), ec)) {
            logger::critical("Hearthward is OFF: {} is missing. Install Address Library for SKSE Plugins for Skyrim {} (the \"All in one\" file covers 1.5.97, 1.6.x and 1.7.x).",
                file, v.string("."));
            return false;
        }
        logger::info("Address Library: {} found", file);
    }
    HW::Settings::Get().Load();
    HW::Lair::InstallSerialization();
    HW::Navmesh::Install();  // 0.16.4: navmesh load observer (SkyBuild runtime navmesh port), before forms load
    // 0.5.0: grass under a lair is handled by the SkyBuild terrain port (its own AddGroup hook).
    if (auto* messaging = SKSE::GetMessagingInterface()) {
        messaging->RegisterListener(OnMessage);
    }
    return true;
}

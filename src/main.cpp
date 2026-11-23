#include "Ground.h"
#include "Lair.h"
#include "Settings.h"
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
        *path /= "Renzo-Hearthward.log";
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
            g_ok = HW::Lair::Install();
            if (g_ok) {
                SKSE::AllocTrampoline(64);
                SkyBuild::Terrain::Initialize();
            }
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            SkyBuild::Terrain::SetSceneLoaded(false);
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            SkyBuild::Terrain::SetSceneLoaded(true);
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
    logger::info("Renzo-Hearthward " HW_VERSION_STRING " lairs (Address Library, Skyrim 1.7.104)");
    HW::Settings::Get().Load();
    HW::Lair::InstallSerialization();
    // 0.5.0: grass under a lair is handled by the SkyBuild terrain port (its own AddGroup hook).
    if (auto* messaging = SKSE::GetMessagingInterface()) {
        messaging->RegisterListener(OnMessage);
    }
    return true;
}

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

// Renzo-Hearthward - DEV ONLY screenshot harness (see DevShots.h).
#include "DevShots.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>

#include "Bundles.h"
#include "Settings.h"

namespace HW::Dev
{
    namespace
    {
        using namespace std::chrono_literals;
        std::atomic<bool>          g_postLoad{ false };
        std::atomic<std::uint32_t> g_loadCount{ 0 };

        std::filesystem::path Dir()
        {
            auto p = SKSE::log::log_directory();
            return p ? *p : std::filesystem::path{ "." };
        }
        void Mark(const std::string& a_file, const std::string& a_body)
        {
            std::ofstream o(Dir() / a_file, std::ios::trunc);
            o << a_body << "\n";
        }
        void Sleep(int a_ms) { std::this_thread::sleep_for(std::chrono::milliseconds(a_ms)); }

        // run on the game's main thread (task queue) and wait for the result
        template <class F>
        auto OnMain(F&& a_fn, int a_timeoutMs = 60000) -> decltype(a_fn())
        {
            using R = decltype(a_fn());
            auto prom = std::make_shared<std::promise<R>>();
            auto fut = prom->get_future();
            SKSE::GetTaskInterface()->AddTask([prom, fn = std::forward<F>(a_fn)]() mutable {
                try {
                    prom->set_value(fn());
                } catch (...) {
                    prom->set_value(R{});
                }
            });
            if (fut.wait_for(std::chrono::milliseconds(a_timeoutMs)) != std::future_status::ready) {
                return R{};
            }
            return fut.get();
        }

        bool MenuOpen(const char* a_name)
        {
            return OnMain([a_name] {
                auto* ui = RE::UI::GetSingleton();
                return ui && ui->IsMenuOpen(a_name);
            });
        }

        void Say(const std::string& a_msg) { logger::info("Dev: {}", a_msg); }

        int g_seq = 0;
        // ask the host script for a screenshot and wait (bounded) for its ack
        void Shot(int a_tier, const char* a_label)
        {
            ++g_seq;
            const auto id = std::format("{:02d}", g_seq);
            Mark(std::format("HW-shot-request-{}.txt", id), std::format("tier={}\nlabel={}\nseq={}", a_tier, a_label, id));
            Say(std::format("shot {} requested (tier {} {})", id, a_tier, a_label));
            const auto ack = Dir() / std::format("HW-shot-ack-{}.txt", id);
            for (int i = 0; i < 240; ++i) {  // up to 60 s
                if (std::filesystem::exists(ack)) {
                    Say(std::format("shot {} acknowledged", id));
                    return;
                }
                Sleep(250);
            }
            Say(std::format("shot {} ack timed out", id));
        }

        // Place the player at camp-local (lx, ly), facing camp-local (tx, ty), third person
        bool Vantage(float a_lx, float a_ly, float a_tx, float a_ty)
        {
            return OnMain([=] {
                auto*        player = RE::PlayerCharacter::GetSingleton();
                RE::NiPoint3 from{};
                RE::NiPoint3 to{};
                float        h = 0.0f;
                if (!player || !Bundles::DebugCampLocal(a_lx, a_ly, from, h) || !Bundles::DebugCampLocal(a_tx, a_ty, to, h)) {
                    return false;
                }
                from.z += 90.0f;  // drop onto the ground
                player->SetPosition(from, true);
                const float yaw = std::atan2(to.x - from.x, to.y - from.y);
                player->SetHeading(yaw);
                player->data.angle.z = yaw;
                if (auto* cam = RE::PlayerCamera::GetSingleton()) {
                    cam->ForceThirdPerson();
                }
                return true;
            });
        }

        void Run()
        {
            Say("harness started; waiting for the main menu");
            bool atMenu = false;
            for (int i = 0; i < 1200 && !atMenu; ++i) {  // 10 min
                Sleep(500);
                atMenu = MenuOpen("Main Menu");
            }
            if (!atMenu) {
                Mark("HW-dev-failed.txt", "main menu never appeared");
                return;
            }
            Sleep(6000);
            Say("main menu is up; loading the most recent save");
            Mark("HW-dev-stage.txt", "loading save");
            // Newest .ess in the Saves folder (Continue's own choice). Prefer Load(name) - the same call the Load menu makes;
            // LoadMostRecentSaveGame() answered false when called this early from the harness.
            std::string newest;
            {
                std::error_code ec;
                auto            saves = Dir().parent_path() / "Saves";
                std::filesystem::file_time_type best{};
                for (const auto& e : std::filesystem::directory_iterator(saves, ec)) {
                    if (e.path().extension() == ".ess" && e.last_write_time() > best) {
                        best = e.last_write_time();
                        newest = e.path().stem().string();
                    }
                }
            }
            Say(std::format("newest save: '{}'", newest));
            bool loadOk = false;
            if (!newest.empty()) {
                loadOk = OnMain([newest] {
                    auto* mgr = RE::BGSSaveLoadManager::GetSingleton();
                    if (!mgr) {
                        return false;
                    }
                    mgr->Load(newest.c_str(), false);
                    return true;
                });
                Say(std::format("BGSSaveLoadManager::Load('{}') issued -> {}", newest, loadOk));
            }
            if (!loadOk) {
                loadOk = OnMain([] {
                    auto* mgr = RE::BGSSaveLoadManager::GetSingleton();
                    return mgr && mgr->LoadMostRecentSaveGame();
                });
                Say(std::format("LoadMostRecentSaveGame -> {}", loadOk));
            }
            if (!loadOk) {
                Mark("HW-dev-failed.txt", "LoadMostRecentSaveGame failed");
                return;
            }
            bool ready = false;
            for (int i = 0; i < 1200 && !ready; ++i) {  // 10 min
                Sleep(500);
                if (!g_postLoad.load()) {
                    continue;
                }
                ready = OnMain([] {
                    auto* p = RE::PlayerCharacter::GetSingleton();
                    auto* ui = RE::UI::GetSingleton();
                    return p && p->Is3DLoaded() && p->GetParentCell() && ui && !ui->IsMenuOpen("Loading Menu") && !ui->IsMenuOpen("Main Menu");
                });
            }
            if (!ready) {
                Mark("HW-dev-failed.txt", "save never finished loading");
                return;
            }
            Say("save loaded; settling 20 s");
            Sleep(20000);
            Mark("HW-dev-stage.txt", "save loaded");
            Say(OnMain([] {
                auto* p = RE::PlayerCharacter::GetSingleton();
                auto  pos = p->GetPosition();
                return std::format("player at {:.0f},{:.0f},{:.0f} cell {} interior {}", pos.x, pos.y, pos.z,
                    p->GetParentCell() ? p->GetParentCell()->GetFormID() : 0, p->GetParentCell() && p->GetParentCell()->IsInteriorCell());
            }));

            bool up = false;
            for (int attempt = 1; attempt <= 3 && !up; ++attempt) {
                up = OnMain([] {
                    Bundles::DebugSetHunterTier(0);  // learns Set up Camp, tier 0 mask, 24h buff
                    return Bundles::DebugSetUpHunter();
                });
                Say(std::format("Set up Camp attempt {} -> {}", attempt, up));
                if (!up) {
                    Sleep(10000);
                }
            }
            if (!up) {
                Mark("HW-dev-failed.txt", "Set up Camp refused (see the HUD lines in the log)");
                return;
            }
            Sleep(12000);
            Mark("HW-dev-stage.txt", "camp up");
            for (int tier = 0; tier <= 5; ++tier) {
                OnMain([tier] {
                    Bundles::DebugSetHunterTier(tier);
                    return true;
                });
                Sleep(10000);
                if (tier == 1) {
                    OnMain([] {
                        Bundles::DebugSpawnWolf();
                        return true;
                    });
                    Sleep(6000);
                }
                Say(std::format("tier {}: {}", tier, OnMain([] { return Bundles::DebugBuffReport(); })));
                if (!Vantage(0.0f, -480.0f, 0.0f, 60.0f)) {
                    Say("vantage A failed");
                }
                Sleep(5000);
                Shot(tier, "front");
                if (!Vantage(430.0f, -330.0f, 0.0f, 60.0f)) {
                    Say("vantage B failed");
                }
                Sleep(5000);
                Shot(tier, "oblique");
                Mark("HW-dev-stage.txt", std::format("tier {} done", tier));
            }
            Say(std::format("final: {}", OnMain([] { return Bundles::DebugBuffReport(); })));
            Mark("HW-dev-done.txt", "all tiers captured");
            Say("sequence complete; quitting the game from inside (RE::Main::quitGame)");
            Sleep(4000);
            OnMain([] {
                if (auto* m = RE::Main::GetSingleton()) {
                    m->quitGame = true;
                }
                return true;
            });
        }
    }

    void Start()
    {
        if (!Settings::Get().devAutoShots) {
            return;
        }
        logger::warn("Dev: bDevAutoShots=1 - the test harness is ON (this must be 0 in anything shipped)");
        std::thread([] {
            try {
                Run();
            } catch (const std::exception& e) {
                logger::error("Dev: harness died: {}", e.what());
            }
        }).detach();
    }

    void OnPostLoad()
    {
        if (Settings::Get().devAutoShots) {
            g_postLoad = true;
            ++g_loadCount;
        }
    }
}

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

// Hearthward - built-in test mode (see TestMode.h).
#include "TestMode.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <sstream>
#include <thread>

#include "Bundles.h"
#include "Lair.h"
#include "NavmeshBridge.h"
#include "Settings.h"
#include "Sites.h"

namespace HW::Test
{
    namespace
    {
        namespace fs = std::filesystem;
        using Lines = std::vector<Sites::TestLine>;

        std::atomic<bool> g_postLoad{ false };
        std::atomic<bool> g_started{ false };
        Sites::ChainSnap  g_snap;  // written at kPostLoadGame (main thread), read after the save has settled
        std::mutex        g_snapLock;

        fs::path Dir()
        {
            auto p = SKSE::log::log_directory();
            return p ? *p : fs::path{ "." };
        }
        fs::path SavesDir() { return Dir().parent_path() / "Saves"; }
        void     Sleep(int a_ms) { std::this_thread::sleep_for(std::chrono::milliseconds(a_ms)); }
        void     Mark(const std::string& a_file, const std::string& a_body)
        {
            std::ofstream o(Dir() / a_file, std::ios::trunc);
            o << a_body << "\n";
        }

        // Run on the game's main thread and wait for the result. Before a save has loaded (the main menu) that is SKSE's task queue,
        // which is fine for reading the UI. Once a player exists it is Hearthward's own queue, drained inside the player update on the
        // real main thread: the SKSE tasks of this build ran on job threads (the 0.24.3 first run crashed in the engine's navmesh obstacle
        // job after a lair and camps were placed from one), and placing or editing references is only safe from the main thread.
        std::atomic<bool> g_mainQueue{ false };
        template <class F>
        auto OnMain(F&& a_fn, int a_timeoutMs = 60000) -> decltype(a_fn())
        {
            using R = decltype(a_fn());
            auto prom = std::make_shared<std::promise<R>>();
            auto fut = prom->get_future();
            auto task = [prom, fn = std::forward<F>(a_fn)]() mutable {
                try {
                    prom->set_value(fn());
                } catch (...) {
                    prom->set_value(R{});
                }
            };
            if (g_mainQueue.load()) {
                Lair::RunOnMain(std::move(task));
            } else {
                SKSE::GetTaskInterface()->AddTask(std::move(task));
            }
            if (fut.wait_for(std::chrono::milliseconds(a_timeoutMs)) != std::future_status::ready) {
                return R{};
            }
            return fut.get();
        }

        // ---- the results log ----
        struct Results
        {
            std::ofstream out;
            int           pass{ 0 }, fail{ 0 }, warn{ 0 }, skip{ 0 };
            std::string   firstFail;

            void Open()
            {
                out.open(Dir() / "Hearthward-Test.log", std::ios::trunc);
            }
            void Raw(const std::string& a_line)
            {
                if (out.is_open()) {
                    out << a_line << "\n";
                    out.flush();
                }
                logger::info("Test: {}", a_line);
            }
            void Add(const Sites::TestLine& a_l, const std::string& a_phase = {})
            {
                if (a_l.status == "PASS") {
                    ++pass;
                } else if (a_l.status == "FAIL") {
                    ++fail;
                    if (firstFail.empty()) {
                        firstFail = a_l.name;
                    }
                } else if (a_l.status == "WARN") {
                    ++warn;
                } else if (a_l.status == "SKIP") {
                    ++skip;
                }
                Raw(std::format("{}{}: {}{}{}", a_l.status, a_phase.empty() ? "" : " [" + a_phase + "]", a_l.name, a_l.detail.empty() ? "" : " - ", a_l.detail));
            }
            void Add(const char* a_status, const std::string& a_name, const std::string& a_detail = {}, const std::string& a_phase = {})
            {
                Add(Sites::TestLine{ a_status, a_name, a_detail }, a_phase);
            }
            void AddAll(const Lines& a_ls, const std::string& a_phase = {})
            {
                for (const auto& l : a_ls) {
                    Add(l, a_phase);
                }
            }
        };

        std::string Now()
        {
            const auto t = std::time(nullptr);
            char       buf[32]{};
            std::tm    tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            tm = *std::localtime(&t);
#endif
            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
            return buf;
        }

        struct SaveId
        {
            std::string name;
            std::string key;  // name + size + mtime: the same file, unchanged
        };
        SaveId IdOf(const std::string& a_name)
        {
            std::error_code ec;
            const auto      p = SavesDir() / (a_name + ".ess");
            const auto      sz = fs::file_size(p, ec);
            const auto      mt = fs::last_write_time(p, ec).time_since_epoch().count();
            return { a_name, std::format("{}|{}|{}", a_name, ec ? 0 : sz, ec ? 0 : mt) };
        }
        // the newest .ess in the Saves folder (what Continue loads), never the harness's own round-trip save
        std::string NewestSave()
        {
            std::string                newest;
            std::error_code            ec;
            fs::file_time_type         best{};
            for (const auto& e : fs::directory_iterator(SavesDir(), ec)) {
                const auto stem = e.path().stem().string();
                if (e.path().extension() == ".ess" && stem.rfind("HWTest", 0) != 0 && e.last_write_time() > best) {
                    best = e.last_write_time();
                    newest = stem;
                }
            }
            return newest;
        }

        bool MenuOpen(const char* a_name)
        {
            return OnMain([a_name] {
                auto* ui = RE::UI::GetSingleton();
                return ui && ui->IsMenuOpen(a_name);
            });
        }
        bool WaitMainMenu(int a_seconds)
        {
            for (int i = 0; i < a_seconds * 2; ++i) {
                if (MenuOpen("Main Menu")) {
                    return true;
                }
                Sleep(500);
            }
            return false;
        }
        // load by name (the call the Load menu makes); a_name empty = the engine's own most-recent-save call
        bool IssueLoad(const std::string& a_name)
        {
            return OnMain([a_name] {
                auto* mgr = RE::BGSSaveLoadManager::GetSingleton();
                if (!mgr) {
                    return false;
                }
                if (a_name.empty()) {
                    return mgr->LoadMostRecentSaveGame();
                }
                mgr->Load(a_name.c_str(), false);
                return true;
            });
        }
        bool WaitLoaded(int a_seconds)
        {
            for (int i = 0; i < a_seconds * 2; ++i) {
                Sleep(500);
                if (!g_postLoad.load()) {
                    continue;
                }
                const bool ready = OnMain([] {
                    auto* p = RE::PlayerCharacter::GetSingleton();
                    auto* ui = RE::UI::GetSingleton();
                    return p && p->Is3DLoaded() && p->GetParentCell() && ui && !ui->IsMenuOpen("Loading Menu") && !ui->IsMenuOpen("Main Menu");
                });
                if (ready) {
                    return true;
                }
            }
            return false;
        }

        struct ChainOut
        {
            Lines lines;
            bool  settled{ false };
        };
        Lines Checked(const char* a_what, Lines a_l)
        {
            if (a_l.empty()) {
                a_l.push_back({ "FAIL", a_what, "the check did not answer on the game's main thread" });
            }
            return a_l;
        }

        // the in-save checks; a_phase tags the lines ("loaded", "after reload")
        void RunChecks(Results& R, const std::string& a_phase, bool a_reapply, bool a_chain = true)
        {
            Sites::ChainSnap snap;
            {
                std::scoped_lock l(g_snapLock);
                snap = g_snap;
            }
            ChainOut chain;
            for (int i = 0; i < (a_chain ? 30 : 0); ++i) {  // the chain mirrors the journal every 2 s; the native Start is dispatched, not immediate
                chain = OnMain([snap] {
                    ChainOut o;
                    o.lines = Sites::TestChain(snap, o.settled);
                    return o;
                });
                if (chain.settled) {
                    break;
                }
                Sleep(2000);
            }
            if (a_chain) {
                R.AddAll(Checked("The Hearthward Road quest", chain.lines), a_phase);
            } else {
                R.Add("INFO", "The Hearthward Road quest", "not checked here: the spawned sites are synthetic, so the quest follows no real ownership", a_phase);
            }
            R.AddAll(Checked("counts", OnMain([] { return Sites::TestCounts(); })), a_phase);
            R.AddAll(Checked("add-ons", OnMain([] { return Sites::TestAddons(); })), a_phase);
            R.AddAll(Checked("lair hearts", OnMain([] { return Sites::TestLairHearts(); })), a_phase);
            R.AddAll(Checked("camp crafting spots", OnMain([] { return Sites::TestSlots(); })), a_phase);  // 0.36.0
            R.AddAll(Checked("Alchemy totem and planters", OnMain([] { return Sites::TestGarden(); })), a_phase);  // 0.38.0
            R.AddAll(Checked("0.47.0 fixes", OnMain([] { return Sites::TestGgma196(); })), a_phase);  // 0.47.0 (GGMA-196)
            R.AddAll(Checked("Camp well", OnMain([] { return Sites::TestWell(); })), a_phase);  // 0.41.0
            R.AddAll(Checked("Set up Camp rules", OnMain([] { return Sites::TestPitch(); })), a_phase);  // 0.42.0
            R.AddAll(Checked("Customize", OnMain([a_reapply] { return Sites::TestCustomize(a_reapply); })), a_phase);
            R.AddAll(Checked("refs", OnMain([] { return Sites::TestRefs(); })), a_phase);
            R.AddAll(Checked("dome", OnMain([] { return Sites::TestDome(); })), a_phase);
        }

        std::string ReadAll(const fs::path& a_p)
        {
            std::ifstream in(a_p);
            std::stringstream ss;
            ss << in.rdbuf();
            return ss.str();
        }
        std::string FirstDiff(const std::string& a, const std::string& b)
        {
            std::istringstream ia(a), ib(b);
            std::string        la, lb;
            int                n = 0;
            while (true) {
                const bool ga = static_cast<bool>(std::getline(ia, la)), gb = static_cast<bool>(std::getline(ib, lb));
                ++n;
                if (!ga && !gb) {
                    return "(no line differs)";
                }
                if (!ga || !gb || la != lb) {
                    return std::format("line {}: '{}' vs '{}'", n, ga ? la : "(none)", gb ? lb : "(none)");
                }
            }
        }


        struct Here
        {
            bool         ok{ false };
            bool         outdoors{ false };
            RE::NiPoint3 pos{};
            float        heading{ 0.0f };
            std::string  where;
        };
        Here PlayerHere()
        {
            return OnMain([] {
                Here h;
                auto* p = RE::PlayerCharacter::GetSingleton();
                auto* cell = p ? p->GetParentCell() : nullptr;
                if (!p || !cell) {
                    return h;
                }
                h.ok = true;
                h.outdoors = !cell->IsInteriorCell() && p->GetWorldspace();
                h.pos = p->GetPosition();
                h.heading = p->GetAngleZ();
                h.where = std::format("{} cell {:08X}", p->GetWorldspace() ? p->GetWorldspace()->GetFormEditorID() : "interior", cell->GetFormID());
                return h;
            });
        }
        // 0.24.4: the player walks instead of jumping 74 m. Each frame the player is moved a short step along the ground with the engine's
        // own SetPosition (no input, no keypresses) at a jogging pace, so cells stream in and out the way they do on foot. The 0.24.3 runs
        // crashed after 74 m SetPosition jumps: the engine's navmesh obstacle job read trees of a cell row that had been loaded for 8 s
        // and was dropped again by the next jump.
        RE::NiPoint3 Side(const Here& a_from, float a_dx)
        {
            return { a_from.pos.x + std::cos(a_from.heading) * a_dx, a_from.pos.y - std::sin(a_from.heading) * a_dx, a_from.pos.z };
        }
        bool WalkTo(const RE::NiPoint3& a_to, float a_speed = 320.0f)
        {
            const auto start = std::chrono::steady_clock::now();
            auto       last = start;
            for (int guard = 0; guard < 20000; ++guard) {
                const auto now = std::chrono::steady_clock::now();
                const float dt = std::clamp(std::chrono::duration<float>(now - last).count(), 0.016f, 0.1f);
                last = now;
                const float step = a_speed * dt;
                const float left = OnMain([a_to, step] {
                    auto* p = RE::PlayerCharacter::GetSingleton();
                    if (!p) {
                        return -1.0f;
                    }
                    const auto at = p->GetPosition();
                    const float dx = a_to.x - at.x, dy = a_to.y - at.y;
                    const float d = std::hypot(dx, dy);
                    if (d < 1.0f) {
                        return 0.0f;
                    }
                    const float k = std::min(1.0f, step / d);
                    RE::NiPoint3 next{ at.x + dx * k, at.y + dy * k, at.z };
                    float h = 0.0f;
                    if (auto* tes = RE::TES::GetSingleton(); tes && tes->GetLandHeight(RE::NiPoint3{ next.x, next.y, at.z + 600.0f }, h) && std::abs(h - at.z) < 600.0f) {
                        next.z = h + 5.0f;
                    }
                    p->SetPosition(next, true);
                    return std::max(0.0f, d - step);
                }, 30000);
                if (left < 0.0f) {
                    return false;  // no player (or the main thread did not answer)
                }
                if (left <= 0.5f) {
                    return true;
                }
                if (now - start > std::chrono::minutes(3)) {
                    return false;
                }
                Sleep(16);
            }
            return false;
        }
        // Wait for the lair navmesh to reach SkyBuild's stage "generated" (Hearthward.log: "Navmesh: stage generated") or time out.
        bool WaitNavmeshGenerated(int a_before, int a_timeoutMs, std::string& a_state)
        {
            for (int t = 0; t < a_timeoutMs; t += 500) {
                if (OnMain([] { return Navmesh::TestGeneratedCount(); }) > a_before) {
                    a_state = OnMain([] { return Navmesh::TestState(); });
                    return true;
                }
                Sleep(500);
            }
            a_state = OnMain([] { return Navmesh::TestState(); });
            return false;
        }

        // The temporary sites. Returns false when nothing could be spawned. Nothing here saves; the sites live in memory for this run.
        bool SpawnSites(Results& R, Here& a_here)
        {
            const auto here = PlayerHere();
            a_here = here;
            if (!here.ok || !here.outdoors) {
                R.Add("FAIL", "spawn test sites", "the player is not standing outdoors (" + here.where + "): a lair and a camp can only be raised outdoors", "spawn");
                return false;
            }
            R.Raw(std::format("spawn: player at ({:.0f}, {:.0f}, {:.0f}) heading {:.0f} deg in {}", here.pos.x, here.pos.y, here.pos.z, here.heading * 57.29578f, here.where));
            constexpr float kSide = 4000.0f;  // 57 m: clear of a lair's hold-off and of a camp's disk, and inside the 8000 units a site needs to rebuild
            OnMain([] {
                Sites::TestForceClaims(true);
                return true;
            });
            bool any = false;
            // 1. the lair with a dome, at the start spot
            const bool navmesh = OnMain([] { return Navmesh::Enabled(); });
            const int  gen0 = OnMain([] { return Navmesh::TestGeneratedCount(); });
            const bool lair = OnMain([] { return Lair::DebugSummon(0); });
            if (lair) {
                Sleep(2000);
            }
            const std::string lairId = OnMain([] { return std::string(Lair::StandingLair()); });
            R.Add(lair && !lairId.empty() ? "PASS" : "FAIL", "spawn: lair", lair ? "the " + lairId + " lair is raised (dome placed)" : "Lair::Summon did not raise it (see Hearthward.log for the reason)", "spawn");
            any |= lair;
            if (lair && navmesh) {
                Mark("HW-test-stage.txt", "waiting for the lair navmesh");
                std::string st;
                const bool gen = WaitNavmeshGenerated(gen0, 60000, st);
                R.Add(gen ? "PASS" : "WARN", "lair navmesh before moving", gen ? "stage generated (" + st + ")" : "not generated within 60 s (" + st + "); moving on", "spawn");
                if (gen) {
                    bool inst = false;
                    for (int t = 0; t < 20000 && !inst; t += 250) {
                        inst = OnMain([] { return Navmesh::Installed(); });
                        if (!inst) {
                            Sleep(250);
                        }
                    }
                    st = OnMain([] { return Navmesh::TestState(); });
                    R.Add(inst ? "PASS" : "WARN", "lair navmesh installed in the engine", inst ? "published (" + st + ")" : "generated but not installed within 20 s (" + st + ")", "spawn");
                }
            } else if (lair) {
                R.Add("INFO", "lair navmesh before moving", "bLairNavmesh is off (or SkyBuild.dll is loaded); nothing to wait for", "spawn");
            }
            // 2. a War Camp to one side (walked there)
            Mark("HW-test-stage.txt", "walking to the War Camp spot");
            const bool w1 = WalkTo(Side(here, kSide));
            Sleep(3000);
            const bool war = OnMain([] { return Bundles::DebugSetUpKind(1); });
            R.Add(war ? "PASS" : "FAIL", "spawn: War Camp", war ? std::format("stands 57 m to the side (walked there{})", w1 ? "" : ", walk cut short") : "Bundles refused (see Hearthward.log for the reason)", "spawn");
            any |= war;
            // 3. the neutral camp to the other side (walked back through the start spot)
            Mark("HW-test-stage.txt", "walking to the neutral camp spot");
            WalkTo(Side(here, 0.0f));
            const bool w2 = WalkTo(Side(here, -kSide));
            Sleep(3000);
            const bool neutral = OnMain([] { return Bundles::DebugSetUpKind(4); });
            R.Add(neutral ? "PASS" : "FAIL", "spawn: neutral camp", neutral ? std::format("stands 57 m to the other side (walked there{})", w2 ? "" : ", walk cut short") : "Bundles refused (see Hearthward.log for the reason)", "spawn");
            any |= neutral;
            // back to the middle: every site is within the 8000 units its pieces are built at
            Mark("HW-test-stage.txt", "walking back to the start spot");
            WalkTo(Side(here, 0.0f));
            Sleep(5000);
            R.Raw("spawn: back at the start spot (walked)");
            return any;
        }

        // 0.24.4: the old crash path on purpose. Ask for the lair navmesh again, and the moment it is generating, run across the nearest cell
        // border (out of the command cell). The generation must be cut off cleanly (no crash, nothing half attached), and generated again
        // once the player walks back.
        void LeaveMidGeneration(Results& R, const Here& a_here)
        {
            constexpr const char* kPh = "leave mid-generation";
            R.Raw("--- leave mid-generation (the 0.24.3 crash path, on purpose) ---");
            Mark("HW-test-stage.txt", "leave mid-generation");
            if (!OnMain([] { return Navmesh::Enabled(); })) {
                R.Add("SKIP", "leave mid-generation", "bLairNavmesh is off (or SkyBuild.dll is loaded)", kPh);
                return;
            }
            struct C
            {
                bool         ok{ false };
                RE::NiPoint3 c{};
                float        r{ 0.0f };
            };
            const auto lc = OnMain([] {
                C c;
                RE::FormID ws = 0;
                c.ok = Lair::StandingCenter(c.c, ws, c.r);
                return c;
            });
            if (!lc.ok) {
                R.Add("SKIP", "leave mid-generation", "no lair stands", kPh);
                return;
            }
            // the nearest cell border to the lair centre
            constexpr float kCell = 4096.0f;
            const float     fx = lc.c.x - std::floor(lc.c.x / kCell) * kCell, fy = lc.c.y - std::floor(lc.c.y / kCell) * kCell;
            struct Opt
            {
                float d, ux, uy;
            };
            const Opt opts[4] = { { fx, -1, 0 }, { kCell - fx, 1, 0 }, { fy, 0, -1 }, { kCell - fy, 0, 1 } };
            Opt       best = opts[0];
            for (const auto& o : opts) {
                if (o.d < best.d) {
                    best = o;
                }
            }
            const float reach = lc.r + 1024.0f - 200.0f;  // the navmesh is only asked for while the player is this close to the lair
            const float in = std::min(best.d - 40.0f, reach);  // close to the border: leaving is one quick step
            const RE::NiPoint3 S{ lc.c.x + best.ux * in, lc.c.y + best.uy * in, lc.c.z };
            const RE::NiPoint3 E{ lc.c.x + best.ux * (best.d + 700.0f), lc.c.y + best.uy * (best.d + 700.0f), lc.c.z };
            R.Raw(std::format("leave: lair centre ({:.0f}, {:.0f}), nearest cell border {:.0f} units away; waiting {:.0f} units from the centre, running {:.0f} units out",
                lc.c.x, lc.c.y, best.d, in, best.d + 700.0f - in));
            // A generation holds the game paused (SkyBuild's own gameplay pause), so the player cannot be walked out of the cell while it
            // runs: the test thread's moves wait in the main-thread queue until it is over. 0.25.0: the move out runs INSIDE SkyBuild,
            // on the main thread, right after the generation has taken its pause and chosen the command cell (0.24.5 queued it before
            // the pick-up, so SkyBuild simply generated the neighbouring cell): SkyBuild's next update sees the player outside the
            // command cell and cuts the generation off. The cut-off only counts when SkyBuild picked the request up (its capture started) and
            // then reports the generation cut off, and no navmesh was generated by it. SKIP when nothing was ever picked up.
            const RE::NiPoint3 X{ lc.c.x + best.ux * (best.d + 90.0f), lc.c.y + best.uy * (best.d + 90.0f), lc.c.z };
            bool         cut = false, picked = false;
            int          gen0 = 0;
            std::string  lastState;
            for (int attempt = 1; attempt <= 3 && !cut && !(picked && !cut); ++attempt) {
                WalkTo(S);
                Sleep(4000);
                gen0 = OnMain([] { return Navmesh::TestGeneratedCount(); });
                const unsigned started0 = Navmesh::TestStartedCount(), cancelled0 = Navmesh::TestCancelledCount();
                OnMain([X] {
                    Navmesh::TestOnPauseBegin([X] {  // 0.25.0: inside SkyBuild, right after the generation pause begins
                        auto* p = RE::PlayerCharacter::GetSingleton();
                        if (!p) {
                            return;
                        }
                        RE::NiPoint3 to = X;
                        float        h = 0.0f;
                        if (auto* tes = RE::TES::GetSingleton(); tes && tes->GetLandHeight(RE::NiPoint3{ to.x, to.y, p->GetPositionZ() + 600.0f }, h) && std::abs(h - p->GetPositionZ()) < 600.0f) {
                            to.z = h + 5.0f;
                        } else {
                            to.z = p->GetPositionZ();
                        }
                        p->SetPosition(to, true);
                    });
                    return true;
                });
                if (!OnMain([] { return Navmesh::TestRegenerate(); })) {
                    R.Add("SKIP", "leave mid-generation", "the lair navmesh could not be asked for again (" + OnMain([] { return Navmesh::TestState(); }) + ")", kPh);
                    return;
                }
                // the request is made after the bridge's own load checks (a few seconds); then SkyBuild picks it up
                for (int t = 0; t < 40000 && Navmesh::TestStartedCount() == started0; t += 20) {
                    Sleep(20);
                }
                picked = Navmesh::TestStartedCount() > started0;
                if (picked) {
                    for (int t = 0; t < 10000 && Navmesh::TestCancelledCount() == cancelled0; t += 20) {
                        Sleep(20);
                    }
                }
                Sleep(3000);
                OnMain([] {
                    Navmesh::TestOnNextRequest({});  // never leave the hooks armed
                    Navmesh::TestOnPauseBegin({});
                    return true;
                });
                const int gen1 = OnMain([] { return Navmesh::TestGeneratedCount(); });
                lastState = OnMain([] { return Navmesh::TestState(); });
                const unsigned started1 = Navmesh::TestStartedCount(), cancelled1 = Navmesh::TestCancelledCount();
                R.Raw(std::format("leave: try {}: picked up {} (started {} -> {}), cut off {} (cancelled {} -> {}), generated {} -> {} ({})", attempt, picked, started0, started1,
                    cancelled1 > cancelled0, cancelled0, cancelled1, gen0, gen1, lastState));
                if (picked && cancelled1 > cancelled0 && gen1 == gen0) {
                    cut = true;
                    R.Add("PASS", "leave mid-generation: cut off cleanly", "SkyBuild picked the request up, the player was across the cell border, and the generation was cancelled with no navmesh built or installed from it (" + lastState + ")", kPh);
                } else if (picked) {
                    R.Add("FAIL", "leave mid-generation: cut off cleanly", std::format("the request was picked up with the player outside the command cell but the generation was not cut off (cancelled {} -> {}, generated {} -> {}; {})", cancelled0, cancelled1, gen0, gen1, lastState), kPh);
                } else {
                    R.Raw(std::format("leave: try {}: the request was never picked up ({})", attempt, lastState));
                }
                if (!cut) {
                    WalkTo(S);
                }
            }
            if (!cut) {
                if (!picked) {
                    R.Add("SKIP", "leave mid-generation: cut off cleanly", "no request was ever picked up by SkyBuild, so there was nothing to cut off (" + lastState + ")", kPh);
                }
                WalkTo(Side(a_here, 0.0f));
                Sleep(3000);
                return;
            }
            Mark("HW-test-stage.txt", "leave mid-generation: away for 20 s");
            Sleep(20000);
            R.Add("PASS", "leave mid-generation: still running 20 s later", "no crash while away (" + OnMain([] { return Navmesh::TestState(); }) + ")", kPh);
            Mark("HW-test-stage.txt", "leave mid-generation: walking back");
            WalkTo(S);
            std::string st2;
            const bool  again = WaitNavmeshGenerated(gen0, 60000, st2);
            R.Add(again ? "PASS" : "FAIL", "leave mid-generation: generated again after coming back", again ? "stage generated (" + st2 + ")" : "not generated within 60 s of coming back (" + st2 + ")", kPh);
            WalkTo(Side(a_here, 0.0f));
            Sleep(3000);
        }

        // 0.26.0: ask the host's screenshot watcher (pass-hw080-install/hw_shots_watch.py) for a capture and wait (bounded) for its ack.
        // Without a watcher running the ack times out after 15 s and the run goes on (the shots are for private review only).
        int  g_shotSeq = 0;
        bool g_shotHost = true;
        bool Shot(int a_tier, const std::string& a_label)
        {
            if (!g_shotHost) {
                return false;
            }
            // nothing over the picture: close a message box or dialogue left open (a guest, a notification menu)
            OnMain([] {
                auto* ui = RE::UI::GetSingleton();
                auto* q = RE::UIMessageQueue::GetSingleton();
                if (ui && q) {
                    if (ui->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME)) {
                        q->AddMessage(RE::MessageBoxMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
                    }
                    if (ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
                        q->AddMessage(RE::DialogueMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
                    }
                }
                return true;
            });
            Sleep(400);
            ++g_shotSeq;
            const auto id = std::format("{:02d}", g_shotSeq);
            Mark(std::format("HW-shot-request-{}.txt", id), std::format("tier={}\nlabel={}\nseq={}", a_tier, a_label, id));
            const auto ack = Dir() / std::format("HW-shot-ack-{}.txt", id);
            for (int i = 0; i < 60; ++i) {
                if (fs::exists(ack)) {
                    return true;
                }
                Sleep(250);
            }
            if (g_shotSeq == 1) {
                g_shotHost = false;  // no watcher: skip the rest quickly
            }
            return false;
        }
        void TeleportTo(const RE::NiPoint3& a_to)
        {
            OnMain([a_to] {
                if (auto* p = RE::PlayerCharacter::GetSingleton()) {
                    p->SetPosition(a_to, true);
                }
                return true;
            });
        }
        // rank I/III/V of every standing site: two views each, then the placement check at rank V
        int ShotsOfStanding(Results& R, std::int32_t a_rank, const std::string& a_prefix)
        {
            int n = 0;
            for (const auto& key : OnMain([] { return Sites::TestStandingKeys(); })) {
                for (int v = 0; v < 2; ++v) {
                    if (OnMain([key, v] { return Sites::TestView(key, v); })) {
                        Sleep(3500);
                        n += Shot(a_rank, std::format("{}{}-view{}", a_prefix, key, v + 1)) ? 1 : 0;
                    }
                }
            }
            (void)R;
            return n;
        }
        void BenchRun(Results& R, const Here& a_here)
        {
            constexpr const char* kPh = "0.26.0";
            R.Raw("--- 0.26.0 building bench, sleep-buff stack, placement and screenshots ---");
            int shots = 0;
            for (const std::int32_t rank : { 1, 3, 5 }) {
                Mark("HW-test-stage.txt", std::format("0.26.0: sites at rank {}", rank));
                R.AddAll(Checked("bench rank", OnMain([rank] { return Sites::TestBenchRank(rank); })), kPh);
                Sleep(12000);  // the rebuild, the 3D and the snap pass
                shots += ShotsOfStanding(R, rank, "");
                TeleportTo(a_here.pos);
                if (rank == 5) {
                    Sleep(6000);
                    Mark("HW-test-stage.txt", "0.26.0: placement");
                    R.AddAll(Checked("placement", OnMain([] { return Sites::TestPlacement(); })), kPh);
                }
            }
            Mark("HW-test-stage.txt", "0.26.0: bench and stack");
            R.AddAll(Checked("bench flow", OnMain([] { return Sites::TestBenchFlow(); })), kPh);
            Sleep(4000);
            R.Add("INFO", "screenshots (spawned sites)", std::format("{} captured{}", shots, g_shotHost ? "" : " (no screenshot watcher answered; skipped)"), kPh);
        }
        // the other styles: each camp kind at the War Camp's spot, each lair at the start spot, rank I/III/V views of each
        void GalleryRun(Results& R, const Here& a_here)
        {
            constexpr const char* kPh = "gallery";
            constexpr float       kSide = 4000.0f;
            R.Raw("--- 0.26.0 gallery: every camp style and lair at rank I, III and V (screenshots for private review) ---");
            if (!g_shotHost) {
                R.Add("SKIP", "gallery", "no screenshot watcher answered", kPh);
                return;
            }
            int shots = 0;
            OnMain([] {
                Bundles::PackUpNoReturn(1);
                return true;
            });
            Sleep(3000);
            constexpr std::int32_t kKindsShown[] = { 0, 2, 3, 5 };  // Hunter, Roost, Caravan, Arcane (War was shown with the spawned sites)
            for (const auto kind : kKindsShown) {
                Mark("HW-test-stage.txt", std::format("gallery: camp kind {}", kind));
                WalkTo(Side(a_here, kSide));
                Sleep(2000);
                const bool up = OnMain([kind] { return Bundles::DebugSetUpKind(kind); });
                if (!up) {
                    R.Add("WARN", std::format("gallery: camp kind {}", kind), "could not be set up (see Hearthward.log)", kPh);
                    continue;
                }
                Sleep(8000);
                for (const std::int32_t rank : { 1, 3, 5 }) {
                    if (kind == 0) {
                        OnMain([rank] {
                            Bundles::DebugSetHunterTier(rank);
                            return true;
                        });
                        Sleep(8000);
                        const bool at = OnMain([] {
                            auto*        player = RE::PlayerCharacter::GetSingleton();
                            RE::NiPoint3 from{}, to{};
                            float        h = 0.0f;
                            if (!player || !Bundles::DebugCampLocal(0.0f, -900.0f, from, h) || !Bundles::DebugCampLocal(0.0f, 0.0f, to, h)) {
                                return false;
                            }
                            from.z += 90.0f;
                            player->SetPosition(from, true);
                            const float yaw = std::atan2(to.x - from.x, to.y - from.y);
                            player->SetHeading(yaw);
                            player->data.angle.z = yaw;
                            if (auto* cam = RE::PlayerCamera::GetSingleton()) {
                                cam->ForceThirdPerson();
                            }
                            return true;
                        });
                        if (at) {
                            Sleep(3500);
                            shots += Shot(rank, "Hunter-view1") ? 1 : 0;
                        }
                    } else {
                        OnMain([rank] { return Sites::TestBenchRank(rank); });
                        Sleep(10000);
                        shots += ShotsOfStanding(R, rank, "");
                    }
                    WalkTo(Side(a_here, kSide));
                }
                OnMain([kind] {
                    Bundles::PackUpNoReturn(kind);
                    return true;
                });
                Sleep(3000);
            }
            WalkTo(Side(a_here, 0.0f));
            for (std::int32_t idx = 0; idx < 6; ++idx) {
                Mark("HW-test-stage.txt", std::format("gallery: lair {}", idx));
                OnMain([] { return Lair::DebugDismiss(); });
                Sleep(4000);
                TeleportTo(a_here.pos);
                if (!OnMain([idx] { return Lair::DebugSummon(idx); })) {
                    R.Add("WARN", std::format("gallery: lair {}", idx), "could not be raised (see Hearthward.log)", kPh);
                    continue;
                }
                Sleep(8000);
                for (const std::int32_t rank : { 1, 3, 5 }) {
                    OnMain([rank] { return Sites::TestBenchRank(rank); });
                    Sleep(10000);
                    shots += ShotsOfStanding(R, rank, "");
                    TeleportTo(a_here.pos);
                }
            }
            OnMain([] { return Lair::DebugDismiss(); });
            Sleep(3000);
            TeleportTo(a_here.pos);
            OnMain([] { return Lair::DebugSummon(0); });  // the start spot's lair again for the checks after this
            Sleep(6000);
            R.Add(shots > 0 ? "PASS" : "WARN", "gallery screenshots", std::format("{} captured", shots), kPh);
        }

        void DumpPair(Results& R, const std::string& a_label, const std::string& a_a, const std::string& a_b)
        {
            R.Add(!a_a.empty() && a_a == a_b ? "PASS" : "FAIL", a_label, a_a == a_b ? "identical before and after" : FirstDiff(a_a, a_b), "spawned");
        }

        void SpawnRun(Results& R, bool a_reapply)
        {
            Mark("HW-test-stage.txt", "spawning test sites");
            R.Raw("--- temporary test sites (bAutoTestSpawnSite=1): in memory only, the run never saves ---");
            if (OnMain([] { return Sites::TestSiteNear(); })) {
                R.Add("INFO", "spawn test sites", "a site already stands near the player in this save, so none is spawned; the checks above ran on it", "spawn");
                return;
            }
            Here here;
            if (!SpawnSites(R, here)) {
                return;
            }
            R.AddAll(Checked("spawned sites", OnMain([] { return Sites::TestSpawned(); })), "spawned");
            R.Raw("--- 0.25.0 objectives (no gold) ---");
            Mark("HW-test-stage.txt", "spawned sites: objectives");
            R.AddAll(Checked("objectives", OnMain([] { return Sites::TestObjectives(); })), "objectives");
            R.AddAll(Checked("catalog", OnMain([] { return Sites::TestCatalog(); })), "catalog");  // 0.28.0
            R.Raw("--- Customize choices, set 1 ---");
            Mark("HW-test-stage.txt", "spawned sites: choices 1");
            R.AddAll(Checked("choices 1", OnMain([] { return Sites::TestApplyChoices(1); })), "spawned");
            Sleep(20000);  // the sites' own upkeep places what the choices need
            const auto a1 = OnMain([] { return Sites::TestCustomizeDump(); });
            RunChecks(R, "spawned, choices 1", false, false);
            R.AddAll(Checked("dome NIF", OnMain([] { return Sites::TestDomeNif(); })), "spawned, choices 1");
            DumpPair(R, "Customize choices unchanged by the checks (set 1)", a1, OnMain([] { return Sites::TestCustomizeDump(); }));

            R.Raw("--- Customize choices, set 2 (re-apply) ---");
            Mark("HW-test-stage.txt", "spawned sites: choices 2");
            R.AddAll(Checked("choices 2", OnMain([] { return Sites::TestApplyChoices(2); })), "spawned");
            Sleep(20000);
            const auto a2 = OnMain([] { return Sites::TestCustomizeDump(); });
            R.Add(a1 != a2 ? "PASS" : "FAIL", "choices 2 differ from choices 1", a1 != a2 ? "the second set changed the choices" : "nothing changed", "spawned");
            RunChecks(R, "spawned, choices 2", a_reapply, false);
            R.AddAll(Checked("dome NIF", OnMain([] { return Sites::TestDomeNif(); })), "spawned, choices 2");
            DumpPair(R, "Customize choices unchanged by the checks and the re-apply (set 2)", a2, OnMain([] { return Sites::TestCustomizeDump(); }));
            R.Add("INFO", "base choices (bed style, stage decor)", "not covered: a permanent base needs a rank V site and a built compound, which the test does not fabricate", "spawned");
            BenchRun(R, here);  // 0.26.0
            OnMain([] {
                Sites::TestBenchRestore();
                return true;
            });
            Sleep(8000);
            LeaveMidGeneration(R, here);  // 0.24.4: after the main checks
            GalleryRun(R, here);          // 0.26.0: the other styles (screenshots)
            OnMain([] {
                Sites::TestBenchRestore();
                return true;
            });
            Sleep(5000);
            R.Raw("--- 0.25.0 dedication without gold ---");
            Mark("HW-test-stage.txt", "dedicate the neutral camp");
            R.AddAll(Checked("dedicate", OnMain([] { return Sites::TestDedicate(); })), "objectives");
            Sleep(8000);
            R.Raw("--- 0.29.0 camp-to-base migration (retires the spawned sites) ---");
            Mark("HW-test-stage.txt", "camp-to-base migration");
            R.AddAll(Checked("migration", OnMain([] { return Sites::TestMigration(); })), "migration");
            Sleep(5000);
            R.AddAll(Checked("migration after", OnMain([] { return Sites::TestMigrationAfter(); })), "migration");
            R.Raw("--- 0.30.0 bases built piece by piece ---");
            Mark("HW-test-stage.txt", "base built piece by piece");
            for (int hop = 0; hop <= 3; ++hop) {  // 0.31.3 bAutoTestFlatSite
                const auto flat = OnMain([hop] { return Sites::TestFlatSite(hop); });
                if (flat.empty()) {
                    break;
                }
                const auto bar = flat.find('|');
                const auto status = flat.substr(0, bar);
                R.Add(status == "HOP" ? "INFO" : status.c_str(), "flat test site", bar == std::string::npos ? flat : flat.substr(bar + 1), "base build");
                if (status == "HOP") {
                    Sleep(25000);  // the move (and any loading screen) finishes and the land around loads
                    continue;
                }
                if (status == "PASS") {
                    Sleep(12000);  // the land around the new spot loads
                }
                break;
            }
            if (OnMain([] { return Sites::TestBaseBuildPrep(); })) {
                Sleep(10000);  // 0.31.2: the anchor and the levelled ground settle before the founding spot is checked
            }
            // 0.36.0: the arrange-key flow is gone with the keys; camp crafting's spots are checked in the "camp crafting spots" group
            R.AddAll(Checked("camp replace", OnMain([] { return Sites::TestCampReplace(); })), "arrange");  // 0.31.6
            Sleep(9000);                                                                                     // the new camp's pieces and the ground cast settle
            R.AddAll(Checked("camp placement", OnMain([] { return Sites::TestCampPlacement(); })), "arrange");  // 0.31.5
            Sleep(3000);
            R.AddAll(Checked("base build", OnMain([] { return Sites::TestBaseBuild(); })), "base build");
            Sleep(8000);
            R.AddAll(Checked("base build after", OnMain([] { return Sites::TestBaseBuildAfter(); })), "base build");
            Sleep(8000);
            R.AddAll(Checked("base build moved", OnMain([] { return Sites::TestBaseBuildMoved(); })), "base build");
            R.Raw("--- 0.31.0 home defense raids ---");
            Mark("HW-test-stage.txt", "home defense raid");
            R.AddAll(Checked("home raid", OnMain([] { return Sites::TestHomeRaid(); })), "home defense");
            Sleep(6000);
            R.AddAll(Checked("home raid won", OnMain([] { return Sites::TestHomeRaidWon(); })), "home defense");
            Sleep(6000);
            R.AddAll(Checked("home raid after", OnMain([] { return Sites::TestHomeRaidAfter(); })), "home defense");
            OnMain([] {
                Sites::TestForceClaims(false);
                return true;
            });
        }

        void Finish(Results& R, bool a_quit)
        {
            const bool ok = R.fail == 0;
            const auto line = std::format("RESULT: {} - {} pass, {} fail, {} warn, {} skip{}", ok ? "PASS" : "FAIL", R.pass, R.fail, R.warn, R.skip, ok ? "" : ", first failure: " + R.firstFail);
            R.Raw(line);
            R.Raw("finished " + Now());
            Mark("HW-test-done.txt", line);
            Mark("HW-test-stage.txt", "done");
            if (a_quit) {
                R.Raw("quitting the game from inside (RE::Main::quitGame), as bAutoTestQuit=1");
                Sleep(3000);
                OnMain([] {
                    if (auto* m = RE::Main::GetSingleton()) {
                        m->quitGame = true;
                    }
                    return true;
                });
            }
        }

        void Run()
        {
            const auto& S = Settings::Get();
            // spawning test sites changes the live game state, so such a run must never save and always quits to the desktop
            const bool  spawn = S.autoTestSpawnSite;
            const bool  campRun = S.autoTestCamp && !spawn;  // 0.31.6
            const bool  quit = S.autoTestQuit || spawn || campRun;
            const bool  roundTrip = S.autoTestRoundTrip && !spawn && !campRun;
            Settings::Get().testMode = true;  // 0.36.2: the shipped INI has bTestMode=0; this run turns it on itself (in memory only, never saved)
            Results     R;
            R.Open();
            std::error_code ec;
            fs::remove(Dir() / "HW-test-done.txt", ec);
            R.Raw("Hearthward " HW_VERSION_STRING " test mode, started " + Now());
            R.Raw(std::format("settings: save '{}', settle {} s, reapply {}, roundtrip {}, quit {}", S.autoTestSave.empty() ? "(newest)" : S.autoTestSave, S.autoTestSettleSeconds, S.autoTestReapply,
                S.autoTestRoundTrip, S.autoTestQuit));
            if (spawn) {
                R.Raw(std::format("bAutoTestSpawnSite=1: quit forced on{}; this run never saves", S.autoTestRoundTrip ? ", round trip refused" : ""));
                if (S.autoTestRoundTrip) {
                    R.Add("INFO", "round trip", "refused together with bAutoTestSpawnSite: a save would keep the temporary sites");
                }
            }
            Mark("HW-test-stage.txt", "waiting for the main menu");
            if (!WaitMainMenu(600)) {
                R.Add("FAIL", "main menu", "never appeared within 10 minutes");
                Finish(R, false);
                return;
            }
            Sleep(6000);
            std::string name = S.autoTestSave;
            if (!name.empty() && !fs::exists(SavesDir() / (name + ".ess"), ec)) {
                R.Add("FAIL", "named save", std::format("'{}' is not in {}", name, SavesDir().string()));
                Finish(R, quit);
                return;
            }
            if (name.empty()) {
                name = NewestSave();
            }
            const auto id = IdOf(name);
            R.Raw(std::format("loading save '{}' with BGSSaveLoadManager", name.empty() ? "(engine's most recent)" : name));
            Mark("HW-test-stage.txt", "loading save");
            g_postLoad = false;
            if (!IssueLoad(name) && !(name.empty() ? false : IssueLoad({}))) {
                R.Add("FAIL", "load save", "the game's load call refused");
                Finish(R, quit);
                return;
            }
            if (!WaitLoaded(600)) {
                R.Add("FAIL", "load save", "the save never finished loading (10 minutes)");
                Finish(R, quit);
                return;
            }
            R.Add("PASS", "load save", std::format("'{}' loaded through the engine's load-game call, no input sent", name));
            R.Raw(std::format("settling {} s", S.autoTestSettleSeconds));
            Mark("HW-test-stage.txt", "settling");
            Sleep(S.autoTestSettleSeconds * 1000);
            Mark("HW-test-stage.txt", "checking");

            const auto dumpA = OnMain([] { return Sites::TestCustomizeDump(); });
            if (dumpA.empty()) {
                R.Add("FAIL", "Customize snapshot", "no answer from the main thread");
            }
            RunChecks(R, "loaded", S.autoTestReapply);
            const auto dumpB = OnMain([] { return Sites::TestCustomizeDump(); });
            R.Add(dumpA == dumpB ? "PASS" : "FAIL", "Customize choices unchanged by the checks and the re-apply", dumpA == dumpB ? "identical before and after" : FirstDiff(dumpA, dumpB));

            // the same save loaded in an earlier run: the choices must read back identically (the co-save round trip across sessions)
            const auto snapFile = Dir() / "HW-test-snapshot.txt";
            if (const auto prev = ReadAll(snapFile); !prev.empty()) {
                const auto nl = prev.find('\n');
                const auto head = prev.substr(0, nl);
                const auto body = nl == std::string::npos ? std::string() : prev.substr(nl + 1);
                if (head == "save=" + id.key) {
                    R.Add(body == dumpA ? "PASS" : "FAIL", "Customize choices read back like the previous run's",
                        body == dumpA ? "the same save file loaded twice gives identical choices" : FirstDiff(body, dumpA));
                } else {
                    R.Add("INFO", "Customize choices read back like the previous run's", "the previous run loaded a different save (or this save changed), so nothing to compare");
                }
            }
            {
                std::ofstream o(snapFile, std::ios::trunc);
                o << "save=" << id.key << "\n" << dumpA;
            }

            if (spawn) {
                SpawnRun(R, S.autoTestReapply);
            }
            if (campRun) {  // 0.31.6: the camp standing in the save, packed up and pitched again where the player stands; never saves
                R.Raw("bAutoTestCamp=1: quit forced on; this run never saves");
                Mark("HW-test-stage.txt", "camp on the spot");
                R.Raw("--- 0.31.6 camp pitched again on the spot ---");
                R.AddAll(Checked("camp placement (as loaded)", OnMain([] { return Sites::TestCampPlacement(); })), "camp spot");
                Sleep(2000);
                R.AddAll(Checked("camp replace", OnMain([] { return Sites::TestCampReplace(); })), "camp spot");
                Sleep(9000);
                R.AddAll(Checked("camp placement (9 s after)", OnMain([] { return Sites::TestCampPlacement(); })), "camp spot");
                Sleep(40000);  // the 3, 10, 25 and 60 s re-seat passes
                R.AddAll(Checked("camp placement (50 s after)", OnMain([] { return Sites::TestCampPlacement(); })), "camp spot");
            }

            if (roundTrip) {
                Mark("HW-test-stage.txt", "round trip: saving");
                const std::string rt = "HWTest-roundtrip";
                const auto        rtPath = SavesDir() / (rt + ".ess");
                fs::remove(rtPath, ec);
                R.Raw("round trip: BGSSaveLoadManager::Save('" + rt + "')");
                OnMain([rt] {
                    if (auto* mgr = RE::BGSSaveLoadManager::GetSingleton()) {
                        mgr->Save(rt.c_str());
                    }
                    return true;
                });
                bool wrote = false;
                std::uintmax_t last = 0;
                for (int i = 0; i < 120 && !wrote; ++i) {  // up to 60 s; the file must stop growing
                    Sleep(500);
                    const auto sz = fs::exists(rtPath, ec) ? fs::file_size(rtPath, ec) : 0;
                    wrote = sz > 0 && sz == last;
                    last = sz;
                }
                if (!wrote) {
                    R.Add("FAIL", "round trip: save", "the engine did not write " + rt + ".ess within 60 s (saving may be blocked where the player stands)");
                } else {
                    R.Add("PASS", "round trip: save", std::format("{}.ess written, {} bytes", rt, last));
                    Sleep(3000);
                    g_postLoad = false;
                    Mark("HW-test-stage.txt", "round trip: loading");
                    if (!IssueLoad(rt) || !WaitLoaded(600)) {
                        R.Add("FAIL", "round trip: load", "the saved copy did not load back");
                    } else {
                        Sleep(S.autoTestSettleSeconds * 1000);
                        const auto dumpC = OnMain([] { return Sites::TestCustomizeDump(); });
                        R.Add(!dumpC.empty() && dumpC == dumpA ? "PASS" : "FAIL", "round trip: Customize choices survive a save and load",
                            dumpC == dumpA ? "identical before the save and after the reload" : FirstDiff(dumpA, dumpC));
                        RunChecks(R, "after reload", S.autoTestReapply);
                    }
                }
                fs::remove(rtPath, ec);
                fs::remove(SavesDir() / (rt + ".skse"), ec);  // the harness's own temporary save and co-save
            }
            Finish(R, quit);
        }
    }

    void Start()
    {
        if (!Settings::Get().autoTest || g_started.exchange(true)) {
            return;
        }
        logger::warn("Test: bAutoTest=1 - the built-in test mode is ON (it loads a save and writes Hearthward-Test.log)");
        std::thread([] {
            try {
                Run();
            } catch (const std::exception& e) {
                logger::error("Test: harness died: {}", e.what());
                Mark("HW-test-done.txt", std::format("RESULT: FAIL - the harness died: {}", e.what()));
            }
        }).detach();
    }

    void OnPreLoad()
    {
        if (Settings::Get().autoTest) {
            g_postLoad = false;
        }
    }

    void OnPostLoad()
    {
        if (!Settings::Get().autoTest) {
            return;
        }
        {
            std::scoped_lock l(g_snapLock);
            g_snap = Sites::TestChainSnapshot();
        }
        g_mainQueue = true;  // a player exists: the player update runs, so Hearthward's main-thread queue drains
        g_postLoad = true;
    }
}

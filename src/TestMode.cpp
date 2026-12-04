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

// Renzo-Hearthward - built-in test mode (see TestMode.h).
#include "TestMode.h"

#include <atomic>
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
                out.open(Dir() / "Renzo-Hearthward-Test.log", std::ios::trunc);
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
        // move the player on the ground (like the dev harness): the same rotation, a spot a_dx units to the side of a_from
        bool Teleport(const Here& a_from, float a_dx)
        {
            return OnMain([a_from, a_dx] {
                auto* p = RE::PlayerCharacter::GetSingleton();
                if (!p) {
                    return false;
                }
                RE::NiPoint3 to{ a_from.pos.x + std::cos(a_from.heading) * a_dx, a_from.pos.y - std::sin(a_from.heading) * a_dx, a_from.pos.z };
                if (std::abs(a_dx) > 1.0f) {
                    float h = 0.0f;
                    if (auto* tes = RE::TES::GetSingleton(); tes && tes->GetLandHeight(RE::NiPoint3{ to.x, to.y, a_from.pos.z + 1500.0f }, h) && std::abs(h - a_from.pos.z) < 1500.0f) {
                        to.z = h + 40.0f;
                    }
                }
                p->SetPosition(to, true);
                return true;
            });
        }

        // The temporary sites. Returns false when nothing could be spawned. Nothing here saves; the sites live in memory for this run.
        bool SpawnSites(Results& R)
        {
            const auto here = PlayerHere();
            if (!here.ok || !here.outdoors) {
                R.Add("FAIL", "spawn test sites", "the player is not standing outdoors (" + here.where + "): a lair and a camp can only be raised outdoors", "spawn");
                return false;
            }
            R.Raw(std::format("spawn: player at ({:.0f}, {:.0f}, {:.0f}) heading {:.0f} deg in {}", here.pos.x, here.pos.y, here.pos.z, here.heading * 57.29578f, here.where));
            constexpr float kSide = 5200.0f;  // 74 m: clear of a lair's hold-off and of a camp's disk, and inside the 8000 units a site needs to rebuild
            OnMain([] {
                Sites::TestForceClaims(true);
                return true;
            });
            bool any = false;
            // 1. the lair with a dome, at the start spot
            const bool lair = OnMain([] { return Lair::DebugSummon(0); });
            if (lair) {
                Sleep(2000);
            }
            const std::string lairId = OnMain([] { return std::string(Lair::StandingLair()); });
            R.Add(lair && !lairId.empty() ? "PASS" : "FAIL", "spawn: lair", lair ? "the " + lairId + " lair is raised (dome placed)" : "Lair::Summon did not raise it (see Renzo-Hearthward.log for the reason)", "spawn");
            any |= lair;
            // 2. a War Camp to one side
            Mark("HW-test-stage.txt", "spawning a War Camp");
            Teleport(here, kSide);
            Sleep(8000);
            const bool war = OnMain([] { return Bundles::DebugSetUpKind(1); });
            R.Add(war ? "PASS" : "FAIL", "spawn: War Camp", war ? "stands 74 m to the side" : "Bundles refused (see Renzo-Hearthward.log for the reason)", "spawn");
            any |= war;
            // 3. the neutral camp to the other side
            Mark("HW-test-stage.txt", "spawning the neutral camp");
            Teleport(here, -kSide);
            Sleep(8000);
            const bool neutral = OnMain([] { return Bundles::DebugSetUpKind(4); });
            R.Add(neutral ? "PASS" : "FAIL", "spawn: neutral camp", neutral ? "stands 74 m to the other side" : "Bundles refused (see Renzo-Hearthward.log for the reason)", "spawn");
            any |= neutral;
            // back to the middle: every site is within the 8000 units its pieces are built at
            Teleport(here, 0.0f);
            Sleep(8000);
            R.Raw("spawn: back at the start spot");
            return any;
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
            if (!SpawnSites(R)) {
                return;
            }
            R.AddAll(Checked("spawned sites", OnMain([] { return Sites::TestSpawned(); })), "spawned");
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
            const bool  quit = S.autoTestQuit || spawn;
            const bool  roundTrip = S.autoTestRoundTrip && !spawn;
            Results     R;
            R.Open();
            std::error_code ec;
            fs::remove(Dir() / "HW-test-done.txt", ec);
            R.Raw("Renzo-Hearthward " HW_VERSION_STRING " test mode, started " + Now());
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
        logger::warn("Test: bAutoTest=1 - the built-in test mode is ON (it loads a save and writes Renzo-Hearthward-Test.log)");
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

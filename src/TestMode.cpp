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
        void RunChecks(Results& R, const std::string& a_phase, bool a_reapply)
        {
            Sites::ChainSnap snap;
            {
                std::scoped_lock l(g_snapLock);
                snap = g_snap;
            }
            ChainOut chain;
            for (int i = 0; i < 30; ++i) {  // the chain mirrors the journal every 2 s; the native Start is dispatched, not immediate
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
            R.AddAll(Checked("The Hearthward Road quest", chain.lines), a_phase);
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
            Results     R;
            R.Open();
            std::error_code ec;
            fs::remove(Dir() / "HW-test-done.txt", ec);
            R.Raw("Renzo-Hearthward " HW_VERSION_STRING " test mode, started " + Now());
            R.Raw(std::format("settings: save '{}', settle {} s, reapply {}, roundtrip {}, quit {}", S.autoTestSave.empty() ? "(newest)" : S.autoTestSave, S.autoTestSettleSeconds, S.autoTestReapply,
                S.autoTestRoundTrip, S.autoTestQuit));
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
                Finish(R, S.autoTestQuit);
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
                Finish(R, S.autoTestQuit);
                return;
            }
            if (!WaitLoaded(600)) {
                R.Add("FAIL", "load save", "the save never finished loading (10 minutes)");
                Finish(R, S.autoTestQuit);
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

            if (S.autoTestRoundTrip) {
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
            Finish(R, S.autoTestQuit);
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
        g_postLoad = true;
    }
}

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

#pragma once
// 0.40.2: the bench exit guard and the "menu key did nothing" log limiter (no game types; host-tested by tests/test_benchguard.cpp).
// Guard: after a camp crafting menu closes, the player must leave the bench furniture on their own within kGrace seconds (the game's own
// exit animation). If they are still occupying a Hearthward bench then, the caller asks the engine to take them out (at most kMaxTries
// times, kRetry seconds apart). The guard never acts while the crafting menu is open.
#include <cstdint>

namespace HW::BenchGuard
{
    constexpr double kGrace = 3.0;     // the game's own exit gets this long after the menu is gone
    constexpr double kRetry = 2.0;
    constexpr double kMaxWait = 40.0;  // armed but nothing to do for this long (menu closed): drop it
    constexpr int    kMaxTries = 2;

    enum class Act : std::uint8_t
    {
        kNone,
        kExit,    // ask the engine to take the player out of the bench now
        kClear,   // the player is out (or the guard timed out): disarmed
        kGiveUp,  // still in the bench after kMaxTries asks: disarmed (the caller logs it)
    };
    struct State
    {
        bool   armed{ false };
        double armedAt{ 0 };
        double closedAt{ -1 };  // when the crafting menu was first seen closed after arming (-1: not yet)
        double lastTry{ -1e9 };
        int    tries{ 0 };
    };
    // arm it (a menu hide was sent / the crafting menu just closed / a menu key did nothing while at a bench: a_now_ok = no grace)
    inline void Arm(State& a_s, double a_now, bool a_noGrace)
    {
        if (a_s.armed && !a_noGrace) {
            return;
        }
        a_s = {};
        a_s.armed = true;
        a_s.armedAt = a_now;
        a_s.closedAt = a_noGrace ? a_now - kGrace : -1.0;
    }
    inline Act Step(State& a_s, double a_now, bool a_craftOpen, bool a_inBench)
    {
        if (!a_s.armed) {
            return Act::kNone;
        }
        if (a_craftOpen) {  // still crafting (or the hide has not landed yet): the clock starts when it is gone
            a_s.closedAt = -1.0;
            a_s.armedAt = a_now;
            return Act::kNone;
        }
        if (a_s.closedAt < 0.0) {
            a_s.closedAt = a_now;
        }
        if (!a_inBench) {
            a_s = {};
            return Act::kClear;
        }
        if (a_now - a_s.armedAt > kMaxWait && a_s.tries == 0) {
            a_s = {};
            return Act::kClear;
        }
        if (a_now - a_s.closedAt < kGrace || a_now - a_s.lastTry < kRetry) {
            return Act::kNone;
        }
        if (a_s.tries >= kMaxTries) {
            a_s = {};
            return Act::kGiveUp;
        }
        ++a_s.tries;
        a_s.lastTry = a_now;
        return Act::kExit;
    }

    // log limiter for the diagnostic: at most kMax lines a session, kGap seconds apart
    struct Limiter
    {
        double last{ -1e9 };
        int    n{ 0 };
        static constexpr int    kMax = 30;
        static constexpr double kGap = 15.0;
        bool Allow(double a_now)
        {
            if (n >= kMax || a_now - last < kGap) {
                return false;
            }
            ++n;
            last = a_now;
            return true;
        }
    };
}

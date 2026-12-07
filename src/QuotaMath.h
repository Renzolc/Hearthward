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
// 0.40.0: a real-time use limit (no game types; host-tested by tests/test_quota.cpp).
// A window allows `cap` uses. The use that fills it starts a cooldown of `cooldownSec` real seconds (wall clock, Unix time); while
// it runs nothing may be used, and when it is over the window is empty again. Kept per save in the co-save (Quota.cpp, HWQ1).
#include <algorithm>
#include <cstdint>
#include <string>

namespace HW::QuotaMath
{
    struct Window
    {
        std::uint32_t used{ 0 };   // uses in the current window
        std::int64_t  until{ 0 };  // Unix seconds the cooldown ends (0: no cooldown)
    };

    // a cooldown that is over empties the window; true if anything changed
    inline bool Settle(Window& a_w, std::int64_t a_now)
    {
        if (a_w.until != 0 && a_now >= a_w.until) {
            a_w = Window{};
            return true;
        }
        return false;
    }
    // seconds of cooldown left (0: none)
    inline std::int64_t Left(const Window& a_w, std::int64_t a_now) { return a_w.until > a_now ? a_w.until - a_now : 0; }
    // uses left in this window (0 while cooling down). A cap of 0 or less means no limit (returns a large number).
    inline std::int32_t Remaining(Window& a_w, std::int32_t a_cap, std::int64_t a_now)
    {
        Settle(a_w, a_now);
        if (a_cap <= 0) {
            return 1 << 30;
        }
        if (Left(a_w, a_now) > 0) {
            return 0;
        }
        if (a_w.used >= static_cast<std::uint32_t>(a_cap)) {  // the cap was lowered below a window with no cooldown: start over
            a_w = Window{};
        }
        return std::max<std::int32_t>(0, a_cap - static_cast<std::int32_t>(a_w.used));
    }
    // one use; true if it was allowed. The use that fills the window starts the cooldown.
    inline bool Use(Window& a_w, std::int32_t a_cap, std::int64_t a_cooldownSec, std::int64_t a_now)
    {
        if (Remaining(a_w, a_cap, a_now) <= 0) {
            return false;
        }
        if (a_cap <= 0) {
            return true;
        }
        ++a_w.used;
        if (static_cast<std::int32_t>(a_w.used) >= a_cap) {
            a_w.until = a_now + std::max<std::int64_t>(a_cooldownSec, 0);
            if (a_w.until <= a_now) {  // no cooldown at all: the window simply starts over
                a_w = Window{};
            }
        }
        return true;
    }
    // a save loaded in the same game session: a cooldown still running from what was played since is kept (reloading an
    // earlier save does not hand the uses back)
    inline Window Merge(const Window& a_loaded, const Window& a_session, std::int64_t a_now)
    {
        if (a_session.until > a_now && a_session.until > a_loaded.until) {
            return a_session;
        }
        return a_loaded;
    }
    // "29 min 5 s", "45 s"
    inline std::string LeftText(std::int64_t a_sec)
    {
        a_sec = std::max<std::int64_t>(a_sec, 0);
        const auto m = a_sec / 60, s = a_sec % 60;
        if (m <= 0) {
            return std::to_string(s) + " s";
        }
        return std::to_string(m) + " min" + (s ? " " + std::to_string(s) + " s" : std::string{});
    }
}

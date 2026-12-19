// Hearthward - camp Missive Board job classification (pure; host-testable)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace HW::MissivesMath
{
    // 0.53.16: CommonLibSSE-NG's TESQuest::IsRunning() is `!IsStopping() && !promoteTask`, which is true for a quest that was never
    // started (not enabled, not stopping). Live() is the real "running" test.
    constexpr bool Live(bool a_enabled, bool a_stopping, bool a_promoting) { return a_enabled && !a_stopping && !a_promoting; }

    enum class Job
    {
        kFree,        // not running: start it on the camp board
        kOnThis,      // running, unclaimed, on this camp board
        kElsewhere,   // running, unclaimed, on another board with its note: take it over
        kStale,       // running, unclaimed, but its note is gone: stop, reset and start it again here
        kUnderway,    // taken by the player (stage > 0) or still starting
    };

    struct State
    {
        bool enabled{ false }, stopping{ false }, promoting{ false }, starting{ false };
        unsigned stage{ 0 };
        bool onThisBoard{ false };
        bool hasNote{ false };
    };

    constexpr Job Classify(const State& s)
    {
        if (!Live(s.enabled, s.stopping, s.promoting)) {
            return s.starting || s.stopping || s.promoting ? Job::kUnderway : Job::kFree;
        }
        if (s.stage != 0) {
            return Job::kUnderway;
        }
        if (s.onThisBoard) {
            return s.hasNote ? Job::kOnThis : Job::kStale;
        }
        return s.hasNote ? Job::kElsewhere : Job::kStale;
    }
}

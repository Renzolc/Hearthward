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

#include "Quota.h"
#include "Settings.h"
#include <array>
#include <cmath>
#include <format>

namespace HW::Quota
{
    namespace
    {
        constexpr std::uint32_t kVersion = 1;
        constexpr std::size_t   kKinds = static_cast<std::size_t>(Kind::kTotal);
        std::mutex                                  g_lock;
        std::array<QuotaMath::Window, kKinds>       g_w{};
        std::array<QuotaMath::Window, kKinds>       g_session{};  // what this game session has seen (not cleared by a load)
        std::string                                 g_sessionName;  // the character the session windows belong to

        std::string PlayerName()
        {
            auto* p = RE::PlayerCharacter::GetSingleton();
            const char* n = p ? p->GetName() : nullptr;
            return n ? n : "";
        }
        std::int64_t CooldownSec(Kind a_k)
        {
            const auto& s = Settings::Get();
            const float m = a_k == Kind::kBrew ? s.alchemyTotemCooldownMinutes : s.dummyCooldownMinutes;
            return static_cast<std::int64_t>(std::lround(std::max(m, 0.0f) * 60.0f));
        }
        const char* Name(Kind a_k) { return a_k == Kind::kBrew ? "Alchemy totem" : "training dummy"; }
    }

    std::int64_t Now()
    {
        return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    }
    std::int32_t Cap(Kind a_k)
    {
        const auto& s = Settings::Get();
        return a_k == Kind::kBrew ? s.alchemyTotemPotions : s.dummyLevelUps;
    }
    std::int32_t Remaining(Kind a_k)
    {
        std::scoped_lock l(g_lock);
        return QuotaMath::Remaining(g_w[static_cast<std::size_t>(a_k)], Cap(a_k), Now());
    }
    std::int64_t SecondsLeft(Kind a_k)
    {
        std::scoped_lock l(g_lock);
        auto& w = g_w[static_cast<std::size_t>(a_k)];
        QuotaMath::Settle(w, Now());
        return QuotaMath::Left(w, Now());
    }
    bool Use(Kind a_k)
    {
        std::scoped_lock l(g_lock);
        const auto i = static_cast<std::size_t>(a_k);
        const bool ok = QuotaMath::Use(g_w[i], Cap(a_k), CooldownSec(a_k), Now());
        if (ok) {
            g_session[i] = g_w[i];
            g_sessionName = PlayerName();
            if (g_w[i].until) {
                logger::info("Quota: {} window used up ({} of {}); resting {} s of real time", Name(a_k), Cap(a_k), Cap(a_k), CooldownSec(a_k));
            }
        }
        return ok;
    }
    std::string StatusLine(Kind a_k)
    {
        const auto cap = Cap(a_k);
        if (cap <= 0) {
            return "no limit";
        }
        const auto left = SecondsLeft(a_k);
        if (left > 0) {
            return "resting, " + QuotaMath::LeftText(left) + " of real time left";
        }
        return std::to_string(Remaining(a_k)) + " of " + std::to_string(cap) + " left";
    }
    void Save(SKSE::SerializationInterface* a_intfc)
    {
        std::scoped_lock l(g_lock);
        if (!a_intfc->OpenRecord(kRecord, kVersion)) {
            return;
        }
        const auto n = static_cast<std::uint32_t>(kKinds);
        a_intfc->WriteRecordData(n);
        for (const auto& w : g_w) {
            a_intfc->WriteRecordData(w.used);
            a_intfc->WriteRecordData(w.until);
        }
    }
    bool LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type != kRecord) {
            return false;
        }
        if (a_version != kVersion) {
            logger::warn("Co-save: HWJ1 version {} not understood; use limits start empty", a_version);
            return true;
        }
        std::scoped_lock l(g_lock);
        std::uint32_t n{};
        a_intfc->ReadRecordData(n);
        const auto now = Now();
        const bool same = !g_sessionName.empty() && g_sessionName == PlayerName();
        for (std::uint32_t i = 0; i < n; ++i) {
            QuotaMath::Window w{};
            a_intfc->ReadRecordData(w.used);
            a_intfc->ReadRecordData(w.until);
            if (i < kKinds) {
                g_w[i] = same ? QuotaMath::Merge(w, g_session[i], now) : w;
            }
        }
        logger::info("Co-save: HWJ1 v1: Alchemy totem {} / {} used, until {}; training dummy {} / {} used, until {}", g_w[0].used, Cap(Kind::kBrew),
            g_w[0].until, g_w[1].used, Cap(Kind::kDummy), g_w[1].until);
        return true;
    }
    void Revert()
    {
        std::scoped_lock l(g_lock);
        // a new game or a save without HWJ1 (made before 0.40.0): empty windows; a save with the record merges what this session saw
        g_w.fill(QuotaMath::Window{});
    }
    void DebugReset()
    {
        std::scoped_lock l(g_lock);
        g_w.fill(QuotaMath::Window{});
        g_session.fill(QuotaMath::Window{});
    }
}

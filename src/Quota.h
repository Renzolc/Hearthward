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
// 0.40.0: real-time use limits and day gates kept per save (co-save 'HWJ1').
//   Brew:  potions the Alchemy totem boosts (iAlchemyTotemPotions per window, then fAlchemyTotemCooldownMinutes real minutes)
//   Dummy: skill level-ups the training dummy grants (iDummyLevelUps per window, then fDummyCooldownMinutes real minutes)
#include "QuotaMath.h"

namespace HW::Quota
{
    constexpr std::uint32_t kRecord = 'HWJ1';
    enum class Kind : std::uint8_t
    {
        kBrew = 0,
        kDummy = 1,
        kTotal
    };
    std::int64_t Now();                                       // Unix seconds (wall clock)
    std::int32_t Remaining(Kind a_k);                          // uses left now (0 while cooling down)
    std::int64_t SecondsLeft(Kind a_k);                        // cooldown left (0: none)
    bool         Use(Kind a_k);                                // one use (false if none left); the last one starts the cooldown
    std::int32_t Cap(Kind a_k);
    std::string  StatusLine(Kind a_k);                         // "3 of 5 left" / "resting: 12 min 5 s"
    void         Save(SKSE::SerializationInterface* a_intfc);
    bool         LoadRecord(SKSE::SerializationInterface* a_intfc, std::uint32_t a_type, std::uint32_t a_version);
    void         Revert();
    void         DebugReset();                                 // test mode: empty every window
}

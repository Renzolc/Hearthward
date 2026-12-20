// Hearthward - summoned lairs for Skyrim Special Edition (SKSE plugin, uses CommonLibSSE-NG)
// Copyright (C) 2026 Renzo
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// 0.55.7 Campfire state persistence across camp breakdown and setup (host-testable; tests/test_campfire_state.cpp).
// Mirrors CampCampfire.psc's GetRemainingDisplayTime() and SetFuel() math 1:1:
//   EMBERS_DURATION = 4 h, ASH_DURATION = 24 h (28 h total after the fire burns down to embers).
//   In CampCampfire.LightFire(): remaining_time = burn_duration + 28, last_update_registration_time = Utility.GetCurrentGameTime().
//   At any later time nowDays: remaining_burn_hours = (remaining_time - 28) - (nowDays - last_update_registration_time) * 24.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace HW::CampfireState
{
    constexpr float kEmbersHours = 4.0f;
    constexpr float kAshHours = 24.0f;
    constexpr float kPostBurnHours = kEmbersHours + kAshHours;  // 28.0 h
    constexpr float kMinActiveHours = 0.05f;                    // 3 game minutes; below this treat as burned out

    // Remaining active burn hours on a live burning CampCampfire (stage == 2).
    // Falls back to burn_duration if remaining_time was not yet populated.
    inline float RemainingBurnHours(float a_remainingTime, float a_lastRegDays, float a_burnDuration, float a_nowDays) noexcept
    {
        const float elapsed = std::max(0.0f, (a_nowDays - a_lastRegDays) * 24.0f);
        const float totalBurn = (a_remainingTime > 0.0f) ? (a_remainingTime - kPostBurnHours) : a_burnDuration;
        return totalBurn - elapsed;
    }

    // Absolute game time (days passed) when this active campfire will burn down to embers.
    inline float BurnEndDays(float a_remBurnHours, float a_nowDays) noexcept
    {
        return a_nowDays + std::max(0.0f, a_remBurnHours) / 24.0f;
    }

    // Remaining active burn hours when setting up camp at a_setupDays.
    // Returns <= kMinActiveHours when the fire burned out while packed up.
    inline float RemainingAtSetup(float a_burnEndDays, float a_setupDays) noexcept
    {
        return (a_burnEndDays - a_setupDays) * 24.0f;
    }

    // Whether a saved active campfire still has enough burn time left to restore.
    inline bool IsStillActive(float a_burnEndDays, float a_setupDays) noexcept
    {
        return RemainingAtSetup(a_burnEndDays, a_setupDays) > kMinActiveHours;
    }

    // Integer aiBurnDuration argument for CampCampfire.SetFuel(), compensating for Campfire's Resourceful perk multiplier:
    //   burn_duration = aiBurnDuration * (ResourcefulRank * 0.25 + 1.0)
    inline std::int32_t SetFuelHours(float a_remBurnHours, std::int32_t a_resourcefulRank) noexcept
    {
        const float mult = 1.0f + 0.25f * static_cast<float>(std::max<std::int32_t>(0, a_resourcefulRank));
        const auto  h = static_cast<std::int32_t>(std::lround(std::max(0.0f, a_remBurnHours) / mult));
        return std::max<std::int32_t>(1, h);
    }

    inline std::int32_t ClampSize(std::int32_t a_size) noexcept
    {
        return std::clamp<std::int32_t>(a_size, 1, 4);
    }
}

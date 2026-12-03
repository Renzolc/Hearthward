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
// 0.17.0 day and night (docs/plans/planned-features.md #15): one night factor for the dome, the site lights and the
// Night Roost's after-dark buffs. 0 by day (7-18 h), 1 at night (21-4 h), linear ramps at dusk and dawn.
#include "Settings.h"

namespace HW::DayNight
{
    inline float Night()
    {
        if (!Settings::Get().siteDayNight) {
            return 0.0f;
        }
        auto*       cal = RE::Calendar::GetSingleton();
        const float h = cal ? cal->GetHour() : 12.0f;
        if (h >= 21.0f || h < 4.0f) {
            return 1.0f;
        }
        if (h >= 18.0f) {
            return (h - 18.0f) / 3.0f;
        }
        if (h < 7.0f) {
            return (7.0f - h) / 3.0f;
        }
        return 0.0f;
    }
    inline bool  Dark() { return Night() >= 0.5f; }  // 19:30 - 5:30
    inline float DomeGain() { return 1.0f + 0.5f * Night(); }
    inline float LightGain() { return 1.0f + 0.35f * Night(); }
}
